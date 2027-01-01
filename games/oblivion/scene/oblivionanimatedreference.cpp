#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include "../scripts/oblivionscriptmanager.hpp"
#include <games/oblivion/scene/oblivionanimatedreference.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <apps/openmw/mwphysics/object.hpp>
#include <apps/openmw/mwphysics/collisiontype.hpp>
#include <games/oblivion/scene/oblivionragdoll.hpp>
#include <apps/openmw/mwrender/animation.hpp>
#include <components/esm4/loadacti.hpp>
#include <components/esm4/loadflor.hpp>
#include <components/esm4/loadrefr.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <games/oblivion/rules/trapdamage.hpp>
#include <components/misc/convert.hpp>
#include <components/misc/strings/lower.hpp>
#include <components/misc/resourcehelpers.hpp>
#include <components/nif/physics.hpp>
#include <components/nifbullet/actorragdoll.hpp>
#include <components/nifbullet/actorragdollphysics.hpp>
#include <components/resource/niffilemanager.hpp>
#include <components/resource/keyframemanager.hpp>
#include <components/vfs/manager.hpp>
#include <components/resource/bulletshapemanager.hpp>
#include <components/resource/bulletshape.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/detournavigator/navigator.hpp>
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace MWWorld
{
    std::optional<ESM::AnimationState::ScriptedAnimation> pendingOblivionSceneryAnimation(
        const ConstPtr& ptr, Resource::ResourceSystem* resources, std::string_view group)
    {
        if (!resources || (ptr.getType() != ESM::REC_ACTI4 && ptr.getType() != ESM::REC_STAT4) || group.empty())
            return std::nullopt;
        const auto model = ptr.getClass().getCorrectedModel(ptr);
        if (model.empty() || !resources->getVFS()->exists(model))
            return std::nullopt;
        const auto frames = resources->getKeyframeManager()->get(model);
        const auto groupName = Misc::StringUtils::lowerCase(group);
        if (!frames || !frames->mTextKeys.hasGroupStart(groupName))
            return std::nullopt;
        ESM::AnimationState::ScriptedAnimation pending;
        pending.mGroup = groupName;
        const auto sequence = std::ranges::find(frames->mControllerSequences, groupName,
            &SceneUtil::ControllerSequenceMetadata::mGroup);
        if (sequence != frames->mControllerSequences.end() && sequence->mCycleType == 0)
            pending.mLoopCount = std::numeric_limits<uint32_t>::max();
        return pending;
    }

    bool isOblivionAnimatedReferenceAsset(Nif::FileView file)
    {
        unsigned keyframedBodies = 0;
        for (std::size_t i = 0; i < file.numRecords(); ++i)
            if (const auto* body = dynamic_cast<const Nif::bhkRigidBody*>(file.getRecord(i)))
            {
                const auto motion = body->mInfo.mMotionType;
                if (body->mInfo.mMass == 0 && motion == Nif::HkMotionType::Motion_Fixed)
                    continue;
                if (!std::isfinite(body->mInfo.mMass) || body->mInfo.mMass <= 0)
                    return false;
                if (motion == Nif::HkMotionType::Motion_Keyframed)
                    ++keyframedBodies;
                // The crumbling ruin door includes a BoxInertia piece alongside
                // its keyframed pieces. They enter the same physics release.
                else if (motion != Nif::HkMotionType::Motion_BoxInertia)
                    return false;
            }
        return keyframedBodies > 1;
    }

    namespace
    {
        Nif::NiTransform placement(const Ptr& ptr)
        {
            Nif::NiTransform result = Nif::NiTransform::getIdentity();
            const auto& pos = ptr.getRefData().getPosition();
            const auto matrix = osg::Matrixf::rotate(Misc::Convert::makeOsgQuat(pos));
            for (unsigned i = 0; i < 3; ++i)
                for (unsigned j = 0; j < 3; ++j) result.mRotation.mValues[i][j] = matrix(j, i);
            result.mTranslation = pos.asVec3();
            result.mScale = ptr.getCellRef().getScale();
            return result;
        }

        ESM::FormKey baseKey(const Ptr& ptr)
        {
            const auto* ref = ptr.getCellRef().getNativeReference();
            if (!ref || ptr.getType() != ESM::REC_ACTI4 || ref->mBaseKey.isNull())
                throw std::invalid_argument("animated scenery requires a native ACTI reference");
            return ref->mBaseKey;
        }

        NifBullet::ActorRagdollDefinition definition(Nif::FileView file, float scale)
        {
            if (!isOblivionAnimatedReferenceAsset(file))
                throw std::runtime_error("saved animated reference asset is no longer eligible");
            auto result = NifBullet::loadReferenceRagdollDefinition(file);
            for (const auto& body : result.mBodies)
                if (body.mBlend || body.mBlendController || !(body.mCollisionFlags & 1))
                    throw std::runtime_error("animated reference has unsupported blend or scene dispatch");
            return NifBullet::ragdollDefinitionWithNativeScaledProperties(result, scale);
        }

        void publishPose(MWPhysics::PhysicsSystem& physics, MWRender::Animation& animation,
            const Ptr& ptr, const NifBullet::ActorRagdollDefinition& graph)
        {
            const auto states = physics.captureAnimatedReferenceBodies(ptr);
            std::vector<NifBullet::RagdollBoneWorldPose> bones;
            bones.reserve(graph.mBodies.size());
            for (const auto& body : graph.mBodies)
            {
                const auto found = std::find_if(states.begin(), states.end(),
                    [&](const auto& state) { return state.mRecord == body.mRecord; });
                if (found == states.end()) throw std::logic_error("animated reference body disappeared");
                const auto origin = found->mPose.getOrigin() / NifBullet::RagdollNativeLengthScale;
                const auto q = found->mPose.getRotation();
                const NifBullet::RagdollNativeTargetPose physical{
                    {float(origin.x()), float(origin.y()), float(origin.z())},
                    {float(q.x()), float(q.y()), float(q.z()), float(q.w())}};
                bones.push_back({body.mNodeRecord, NifBullet::ragdollBoneWorldFromNativePose(
                    NifBullet::ragdollNativeSceneTargetFromBodyPose(physical, body))});
            }
            animation.applyPhysicalPose(bones, placement(ptr));
        }

        void admit(MWPhysics::PhysicsSystem& physics, MWRender::Animation& animation, const Ptr& ptr,
            const NifBullet::ActorRagdollDefinition& graph, const ESM4::RuntimeActorRagdoll* saved)
        {
            const auto base = baseKey(ptr);
            const auto model = ptr.getClass().getCorrectedModel(ptr);
            auto renderer = animation.prepareNativePhysicalPose(graph, placement(ptr));
            const auto poses = NifBullet::ragdollBodyWorldPoses(graph, renderer->initialBones());
            std::vector<NifBullet::RagdollNativeMotionRequest> motions;
            for (const auto& body : graph.mBodies)
                motions.push_back({body.mRecord, body.mFixed
                    ? NifBullet::RagdollNativeMotion::Fixed : NifBullet::RagdollNativeMotion::Dynamic});
            if (!renderer->isValid()) throw std::runtime_error("animated reference renderer changed during preparation");
            physics.addAnimatedReferenceBodies(ptr, graph, NifBullet::RagdollNativeLengthScale, poses,
                MWPhysics::CollisionType_World | MWPhysics::CollisionType_LooseObject,
                MWPhysics::CollisionType_AnyPhysical, motions, saved, base, model.value());
            // Physics publication calls no renderer callbacks. The prepared
            // renderer remains valid and its commit only moves prepared storage.
            if (!animation.commitPhysicalPose(*renderer))
                throw std::logic_error("animated reference renderer changed during physics publication");
            publishPose(physics, animation, ptr, graph);
        }
    }

    void World::Game::updateAnimatedReference(World& gameWorld, const Ptr& ptr)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || ptr.getType() != ESM::REC_ACTI4
            || gameWorld.mPhysics->hasAnimatedReferenceBodies(ptr)) return;
        auto* animation = gameWorld.getAnimation(ptr);
        float progress = 0;
        if (!animation || !animation->getInfo("unequip", &progress) || progress < 1.f) return;
        const auto model = ptr.getClass().getCorrectedModel(ptr);
        if (model.empty()) return;
        const auto file = gameWorld.mResourceSystem->getNifFileManager()->get(model);
        if (!isOblivionAnimatedReferenceAsset(*file)) return;
        const auto graph = definition(*file, ptr.getCellRef().getScale());
        const auto* old = gameWorld.mPhysics->getObject(ptr);
        const auto oldId = DetourNavigator::ObjectId(old);
        admit(*gameWorld.mPhysics, *animation, ptr, graph, nullptr);
        if (old) gameWorld.mNavigator->removeObject(oldId, nullptr);
        Log(Debug::Info) << "TES4 animated reference released: " << ptr.getCellRef().getFormKey().serialize()
            << " bodies=" << graph.mBodies.size();
    }

    bool World::Game::restoreAnimatedReferenceScene(const World& gameWorld, const Ptr& ptr)
    {
        if (!gameWorld.runtimeStorage()->mOblivionAnimatedReferenceStates) return false;
        const auto found = gameWorld.runtimeStorage()->mOblivionAnimatedReferenceStates->find(ptr.getCellRef().getFormKey());
        if (found == gameWorld.runtimeStorage()->mOblivionAnimatedReferenceStates->end()) return false;
        auto* animation = const_cast<World*>(&gameWorld)->getAnimation(ptr);
        if (!animation) throw std::runtime_error("saved animated reference has no renderer");
        const auto file = gameWorld.mResourceSystem->getNifFileManager()->get(ptr.getClass().getCorrectedModel(ptr));
        const auto graph = definition(*file, ptr.getCellRef().getScale());
        admit(*gameWorld.mPhysics, *animation, ptr, graph, &found->second);
        return true;
    }

    void World::Game::synchronizeAnimatedReferencePoses(World& gameWorld)
    {
        for (const auto& ptr : gameWorld.mPhysics->animatedReferenceOwners())
        {
            auto* animation = gameWorld.getAnimation(ptr);
            if (!animation) throw std::logic_error("live animated reference has no renderer");
            const auto file = gameWorld.mResourceSystem->getNifFileManager()->get(ptr.getClass().getCorrectedModel(ptr));
            publishPose(*gameWorld.mPhysics, *animation, ptr, definition(*file, ptr.getCellRef().getScale()));
        }
    }

    void World::Game::processTrapContacts(World& gameWorld)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !MWMechanics::combatService(gameWorld) || !scriptHost(gameWorld)) return;
        const auto* state = activeSnapshot(gameWorld);
        const auto steps = gameWorld.mPhysics->takeAnimatedReferenceContacts(!state || !state->mNativeTrapContacts.empty());
        if (steps.empty()) return; // No physics step is not a separation event.
        gameWorld.ensureActiveSnapshot();
        auto& previous = activeSnapshot(gameWorld)->mNativeTrapContacts;
        for (const auto& step : steps)
        {
            std::set<ESM4::RuntimeTrapContact> overlaps;
            for (const auto& contact : step.mContacts)
            {
                const auto& trap = contact.mReference;
                const auto& actor = contact.mActor;
                if (trap.isEmpty() || actor.isEmpty() || trap.mRef->isDeleted() || actor.mRef->isDeleted()
                    || !trap.getRefData().isEnabled() || !actor.getRefData().isEnabled()
                    || actor.getClass().getCreatureStats(actor).isDead()) continue;
                const auto variable = [&](std::string_view name) {
                    return scriptHost(gameWorld)->scriptVariable(trap, name).value_or(0.0);
                };
                if (!scriptHost(gameWorld)->scriptVariable(trap, "fTrapDamage")) continue;
                const bool continuous = variable("bTrapContinuous") != 0;
                const bool player = actor == gameWorld.getPlayerPtr();
                const auto actorKey = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
                const ESM4::RuntimeTrapContact key{trap.getCellRef().getFormKey(), contact.mBodyRecord, actorKey};
                if (previous.contains(key) && (!continuous || !contact.mTouching))
                {
                    overlaps.insert(key);
                    continue;
                }
                if (!contact.mTouching) continue;
                overlaps.insert(key);
                const ESM4::TrapImpactSettings settings{static_cast<float>(variable("fTrapDamage")),
                    static_cast<float>(variable("fLevelledDamage")),
                    contact.mPhantom ? 0.f : static_cast<float>(variable("fTrapMinVelocity"))};
                // The sigil ring arms continuous contact with zero damage. The native
                // nonpositive-damage exit also skips the controller pushback.
                if (settings.mDamage == 0.f && settings.mLevelledDamage == 0.f) continue;
                const auto resistanceValue = contact.mLayer == 16 ? 67 : 65;
                const float resistance = player ? MWMechanics::combatService(gameWorld)->getPlayerValue(resistanceValue)
                    : MWMechanics::combatService(gameWorld)->getNonPlayerValue(actor, resistanceValue);
                const auto level = static_cast<std::uint32_t>(std::max(0, actor.getClass().getCreatureStats(actor).getLevel()));
                // The original non-rigid branch uses contact geometry for its
                // push direction and does not apply the rigid-body speed gate.
                const float speed = contact.mPhantom ? 0.f : contact.mIncomingVelocity.length();
                const float damage = ESM4::trapImpactDamage(settings, level, speed, resistance)
                    * (continuous ? step.mDuration : 1.f);
                const float pushback = static_cast<float>(variable("fTrapPushBack"));
                // Allocate the latch before Health publication, and roll it
                // back if the native transaction rejects the impact. Earlier
                // successful impacts in this step must never replay on error.
                const auto [entry, inserted] = previous.insert(key);
                bool changed = false;
                try
                {
                    if (damage > 0)
                    {
                        auto adoption = MWMechanics::combatService(gameWorld)->guardLifeAdoption(actor, player ? gameWorld.mPlayer.get() : nullptr);
                        MWWorld::Game::adoptActorLife(gameWorld, actor);
                        changed = MWMechanics::combatService(gameWorld)->applyTrapImpact(actor, player ? gameWorld.mPlayer.get() : nullptr,
                            damage, {contact.mIncomingVelocity.x(), contact.mIncomingVelocity.y(), contact.mIncomingVelocity.z()},
                            pushback, actor.getClass().isEssential(actor), resolveOblivionEssentialRecoverySettings(gameWorld.mStore),
                            resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore), player && gameWorld.getGodModeState());
                        adoption.commit();
                    }
                }
                catch (...)
                {
                    if (inserted) previous.erase(entry);
                    throw;
                }
                if (changed)
                    Log(Debug::Info) << "TES4 trap impact: reference=" << key.mReference.serialize()
                        << " body=" << key.mBodyRecord << " actor=" << key.mActor.serialize()
                        << " speed=" << speed << " damage=" << damage
                        << " pushback=" << pushback << (contact.mPhantom ? " kind=phantom" : "");
            }
            previous.swap(overlaps);
        }
    }

    void World::Game::captureAnimatedReferenceState(const World& gameWorld, ESM4::RuntimeState& state)
    {
        state.mNativeAnimatedReferences = gameWorld.runtimeStorage()->mOblivionAnimatedReferenceStates
            ? *gameWorld.runtimeStorage()->mOblivionAnimatedReferenceStates : NativeAnimatedReferenceStates{};
        if (!gameWorld.mPhysics) return;
        std::erase_if(state.mNativeTrapContacts, [&](const auto& contact) {
            if (state.mNativeAnimatedReferences.contains(contact.mReference)) return false;
            const auto reference = std::find_if(state.mReferences.begin(), state.mReferences.end(),
                [&](const auto& ref) { return ref.mKey == contact.mReference; });
            if (reference == state.mReferences.end()) return false;
            const auto type = reference->mCustomState.find("record_type");
            const auto* value = type == reference->mCustomState.end()
                ? nullptr : std::get_if<std::int64_t>(&type->second);
            if (!value || (*value != ESM::REC_FLOR4 && *value != ESM::REC_ACTI4)) return false;
            if (reference->mDeleted || !reference->mEnabled) return true;
            if (*value == ESM::REC_ACTI4)
                reference->mCustomState["native.trap.phantom"] = true;
            return false;
        });
        for (const auto& ptr : gameWorld.mPhysics->animatedReferenceOwners())
        {
            const auto key = ptr.getCellRef().getFormKey();
            if (ptr.mRef->isDeleted() || ptr.getCellRef().getCount() <= 0)
            {
                state.mNativeAnimatedReferences.erase(key);
                std::erase_if(state.mNativeTrapContacts,
                    [&](const auto& contact) { return contact.mReference == key; });
                continue;
            }
            const auto base = baseKey(ptr);
            const auto model = ptr.getClass().getCorrectedModel(ptr);
            state.mNativeAnimatedReferences[key] = gameWorld.mPhysics->captureAnimatedReferenceSnapshot(ptr, base, model.value());
        }
    }

    void World::Game::validateAnimatedReferenceState(const World& gameWorld, const ESM4::RuntimeState& state)
    {
        for (const auto& contact : state.mNativeTrapContacts)
        {
            if (state.mNativeAnimatedReferences.contains(contact.mReference)) continue;
            const auto reference = std::find_if(state.mReferences.begin(), state.mReferences.end(),
                [&](const auto& ref) { return ref.mKey == contact.mReference; });
            if (reference == state.mReferences.end() || !gameWorld.mPhysics)
                throw std::runtime_error("phantom trap contact has no reference");
            const auto* flora = gameWorld.mStore.get<ESM4::Flora>().search(reference->mBase);
            const auto* activator = gameWorld.mStore.get<ESM4::Activator>().search(reference->mBase);
            if ((!flora || (flora->mFlags & ESM4::Rec_Deleted) || flora->mModel.empty())
                && (!activator || (activator->mFlags & ESM4::Rec_Deleted) || activator->mModel.empty()))
                throw std::runtime_error("phantom trap contact has no winning model");
            const auto model = Misc::ResourceHelpers::correctActorModelPath(
                Misc::ResourceHelpers::correctMeshPath((flora ? flora->mModel : activator->mModel).getNormalized()),
                gameWorld.mResourceSystem->getVFS());
            const auto shape = gameWorld.mPhysics->getShapeManager()->getShape(model);
            if (!shape
                || std::none_of(shape->mTriggerBodies.begin(), shape->mTriggerBodies.end(), [&](const auto& body) {
                    return body.second.mRecord == contact.mBodyRecord
                        && body.second.isTrapVolume();
                }))
                throw std::runtime_error("phantom trap contact has no matching bound body");
        }
        for (const auto& [key, snapshot] : state.mNativeAnimatedReferences)
        {
            const auto* base = gameWorld.mStore.get<ESM4::Activator>().search(snapshot.mBase);
            if (!base || (base->mFlags & ESM4::Rec_Deleted) || base->mModel.empty()
                || Misc::ResourceHelpers::correctMeshPath(base->mModel.getNormalized()).value() != snapshot.mModel)
                throw std::runtime_error("animated reference snapshot has no matching winning ACTI model");
            const auto reference = std::find_if(state.mReferences.begin(), state.mReferences.end(),
                [&](const auto& ref) { return ref.mKey == key; });
            if (reference == state.mReferences.end() || reference->mBase != snapshot.mBase)
                throw std::runtime_error("animated reference snapshot has no matching owner");
            const auto file = gameWorld.mResourceSystem->getNifFileManager()->get(VFS::Path::Normalized(snapshot.mModel));
            // Full snapshot/controller admission also runs against detached
            // physics before scene publication. Here validate the winning asset.
            const auto graph = definition(*file, 1.f);
            MWPhysics::restoreNativeActorRagdoll(snapshot, snapshot.mBase, snapshot.mModel, graph);
        }
    }
}
