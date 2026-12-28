#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include "oblivionphysicalpose.hpp"

#include "apps/openmw/mwphysics/physicssystem.hpp"
#include "games/oblivion/scene/oblivionragdoll.hpp"
#include "apps/openmw/mwrender/animation.hpp"
#include <apps/openmw/mwrender/actorutil.hpp>

#include <components/nifbullet/actorragdollphysics.hpp>

#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <apps/openmw/mwphysics/mtphysics.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <components/esm3/loadnpc.hpp>
#include <components/esm4/physicalframe.hpp>
#include <components/misc/resourcehelpers.hpp>
#include <components/resource/resourcesystem.hpp>

#include <stdexcept>

namespace MWWorld
{
    VFS::Path::Normalized physicalActorModel(const Ptr& actor, const VFS::Manager* vfs)
    {
        // Match NpcAnimation::updateNpcBase. The player record keeps its
        // original stock model when RaceSexMenu changes the race. Bind the
        // current full-body skeleton unless the record supplies a custom one.
        if (actor.getType() == ESM::REC_NPC_)
        {
            const auto& model = actor.get<ESM::NPC>()->mBase->mModel;
            if (!model.empty())
            {
                const auto path = Misc::ResourceHelpers::correctMeshPath(model.getNormalized());
                if (!MWRender::isDefaultActorSkeleton(path))
                    return Misc::ResourceHelpers::correctActorModelPath(path, vfs);
            }
        }
        return actor.getClass().getCorrectedModel(actor);
    }

    struct PreparedNativeActorPhysicalPose::Data
    {
        MWPhysics::PhysicsSystem* mPhysics;
        MWRender::Animation* mAnimation;
        Ptr mActor;
        std::weak_ptr<const char> mActorIdentity;
        ESM::Position mPosition;
        NifBullet::ActorRagdollDefinition mDefinition;
        std::unique_ptr<MWRender::Animation::PreparedPhysicalPose> mRenderer;
        std::unique_ptr<MWPhysics::PreparedActorRagdoll> mBodies;
    };

    PreparedNativeActorPhysicalPose::PreparedNativeActorPhysicalPose(std::unique_ptr<Data> data)
        : mData(std::move(data)) {}
    PreparedNativeActorPhysicalPose::~PreparedNativeActorPhysicalPose() = default;

    std::unique_ptr<PreparedNativeActorPhysicalPose> PreparedNativeActorPhysicalPose::prepare(
        MWPhysics::PhysicsSystem& physics, MWRender::Animation& animation,
        const Ptr& actor, const NifBullet::ActorRagdollDefinition& authored,
        const Nif::NiTransform& placement, std::span<const std::uint32_t> resolvedPackedFilters,
        const ESM4::PhysicalBlendGainTable& resolvedGains, int collisionGroup, int collisionMask,
        const NifBullet::RagdollInternalCollisionFilter* internalFilter)
    {
        if (actor.isEmpty() || !physics.getActor(actor)
            || animation.hasPhysicalPose() || physics.hasActorRagdoll(actor))
            throw std::invalid_argument("invalid or already bound native physical actor");
        const auto linked = NifBullet::ragdollDefinitionWithNativeLinkedBlendState(
            authored, resolvedPackedFilters, resolvedGains);
        auto scaled = NifBullet::ragdollDefinitionWithNativeScaledProperties(linked, placement.mScale);
        auto renderer = animation.prepareNativePhysicalPose(
            scaled, placement, MWRender::PhysicalPoseAnimation::AnimatedTargets);
        const auto poses = NifBullet::ragdollBodyWorldPoses(
            scaled, renderer->initialBones(), Nif::NativeTransformPrecision::Single);
        auto bodies = physics.prepareActorRagdoll(actor, scaled, NifBullet::RagdollNativeLengthScale,
            poses, collisionGroup, collisionMask, internalFilter, MWPhysics::ActorRagdollCapsulePolicy::Retain);
        auto data = std::make_unique<Data>(Data{&physics, &animation, actor,
            actor.getRefData().prepareRuntimeIdentity(), actor.getRefData().getPosition(), std::move(scaled), std::move(renderer), std::move(bodies)});
        return std::unique_ptr<PreparedNativeActorPhysicalPose>(new PreparedNativeActorPhysicalPose(std::move(data)));
    }

    bool PreparedNativeActorPhysicalPose::isValid() const
    {
        // Each subordinate handle checks its own weak owner identity before
        // dereferencing a borrowed owner, including after owner destruction.
        if (!mData || mData->mActorIdentity.expired()
            || !mData->mRenderer->isValid() || !mData->mBodies->isValid()) return false;
        const auto& position = mData->mActor.getRefData().getPosition();
        for (unsigned i = 0; i < 3; ++i)
            if (position.pos[i] != mData->mPosition.pos[i] || position.rot[i] != mData->mPosition.rot[i]) return false;
        return true;
    }

    NifBullet::ActorRagdollPhysics& PreparedNativeActorPhysicalPose::physics()
    {
        if (!isValid()) throw std::invalid_argument("consumed, stale or expired native physical preparation");
        return mData->mBodies->physics();
    }

    void PreparedNativeActorPhysicalPose::restoreSnapshot(const ESM4::RuntimeActorRagdoll& snapshot,
        const ESM::FormKey& base, std::string_view model)
    {
        MWPhysics::restoreNativeActorRagdollSnapshot(physics(), snapshot, base, model, mData->mDefinition);
    }

    ESM4::RuntimeActorRagdoll PreparedNativeActorPhysicalPose::captureSnapshot(
        const ESM::FormKey& base, std::string_view model)
    {
        return MWPhysics::captureNativeActorRagdollSnapshot(physics(), base, model, mData->mDefinition);
    }

    bool PreparedNativeActorPhysicalPose::commit()
    {
        if (!isValid() || !mData->mBodies->commit()) return false;
        // Physics commit invokes no renderer callback. Both guards were checked
        // before publication; renderer commit only moves prepared storage.
        if (!mData->mAnimation->commitPhysicalPose(*mData->mRenderer))
        {
            mData->mPhysics->removeActorRagdoll(mData->mActor);
            throw std::logic_error("renderer changed during native physics publication");
        }
        return true;
    }

    void beginNativeActorPhysicalPose(MWPhysics::PhysicsSystem& physics, MWRender::Animation& animation,
        const Ptr& actor, const NifBullet::ActorRagdollDefinition& authored,
        const Nif::NiTransform& placement, std::span<const std::uint32_t> resolvedPackedFilters,
        const ESM4::PhysicalBlendGainTable& resolvedGains, int collisionGroup, int collisionMask,
        const NifBullet::RagdollInternalCollisionFilter* internalFilter)
    {
        auto prepared = PreparedNativeActorPhysicalPose::prepare(physics, animation, actor, authored,
            placement, resolvedPackedFilters, resolvedGains, collisionGroup, collisionMask, internalFilter);
        if (!prepared->commit())
            throw std::invalid_argument("native physical actor changed before admission");
    }

    void endNativeActorPhysicalPose(MWPhysics::PhysicsSystem& physics, MWRender::Animation& animation,
        const Ptr& actor)
    {
        try
        {
            animation.endPhysicalPose();
        }
        catch (...)
        {
            // Release bodies and restore capsule collision even if external
            // renderer controllers fail to rebuild during teardown. Report
            // the renderer failure; this is cleanup, not successful recovery.
            physics.removeActorRagdoll(actor);
            throw;
        }
        physics.removeActorRagdoll(actor);
    }

    const ESM4::PhysicalBlendProfilesConfiguration& World::Game::getPhysicalBlendConfiguration(const World& gameWorld)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !gameWorld.runtimeStorage()->mOblivionPhysicalBlendConfiguration)
            throw std::logic_error("native physical configuration requires a loaded Oblivion world");
        return *gameWorld.runtimeStorage()->mOblivionPhysicalBlendConfiguration;
    }

    void World::Game::loadPhysicalBlendConfiguration(World& gameWorld,
        std::uint32_t version, const ESM4::PhysicalBlendProfilesValues& processedValues)
    {
        auto candidate = std::make_unique<ESM4::PhysicalBlendProfilesConfiguration>(
            ESM4::loadPhysicalBlendProfiles(MWWorld::Game::getPhysicalBlendConfiguration(gameWorld), version, processedValues));
        gameWorld.runtimeStorage()->mOblivionPhysicalBlendConfiguration.swap(candidate);
    }

    void World::Game::beginActorPhysicalPose(World& gameWorld, MWRender::Animation& animation, const Ptr& actor,
        const NifBullet::ActorRagdollDefinition& authored, const Nif::NiTransform& placement,
        std::span<const std::uint32_t> resolvedPackedFilters, int collisionGroup, int collisionMask,
        const NifBullet::RagdollInternalCollisionFilter* internalFilter)
    {
        const auto& configuration = MWWorld::Game::getPhysicalBlendConfiguration(gameWorld);
        if (!gameWorld.mPhysics)
            throw std::logic_error("native physical admission requires initialized World physics");
        beginNativeActorPhysicalPose(*gameWorld.mPhysics, animation, actor, authored, placement, resolvedPackedFilters,
            configuration.mPostLink, collisionGroup, collisionMask, internalFilter);
    }

    std::vector<NifBullet::RagdollNativeKnockdownBlendDisposition> World::Game::prepareActorKnockdownControllers(World& gameWorld,
        const Ptr& actor, std::span<const OblivionPhysicalDownRequest> requests)
    {
        const auto& configuration = MWWorld::Game::getPhysicalBlendConfiguration(gameWorld);
        if (!gameWorld.mPhysics)
            throw std::logic_error("native Down setup requires initialized World physics");
        std::vector<NifBullet::RagdollNativeKnockdownControllerSetupRequest> prepared;
        prepared.reserve(requests.size());
        for (const auto& request : requests)
            prepared.push_back({request.mNodeRecord, request.mWorldVector,
                ESM4::physicalBlendDurationForFilter(configuration.mDurations, request.mResolvedPackedFilter, false)});
        const auto& settings = configuration.mProfiles.mDefault;
        return gameWorld.mPhysics->prepareActorRagdollKnockdownControllerSetup(
            actor, prepared, {settings.mPassOutForce, settings.mPassOutTime});
    }

    std::vector<NifBullet::RagdollNativeHitBlendDisposition> World::Game::prepareActorHitBlendControllers(World& gameWorld,
        const Ptr& actor, std::span<const OblivionPhysicalHitBlendRequest> requests, bool useQuadHit)
    {
        const auto& configuration = MWWorld::Game::getPhysicalBlendConfiguration(gameWorld);
        if (!gameWorld.mPhysics)
            throw std::logic_error("native HIT blend setup requires initialized World physics");
        const auto& gains = useQuadHit ? configuration.mQuadHit : configuration.mHit.mGains;
        std::vector<NifBullet::RagdollNativeHitBlendSetupRequest> prepared;
        prepared.reserve(requests.size());
        for (const auto& request : requests)
            prepared.push_back({request.mNodeRecord, gains[(request.mResolvedPackedFilter >> 8) & 31u]});
        return gameWorld.mPhysics->prepareActorRagdollHitBlends(actor, prepared);
    }

    std::vector<NifBullet::RagdollNativeHitBlendDisposition> World::Game::prepareActorHitControllers(World& gameWorld,
        const Ptr& actor, std::span<const OblivionPhysicalHitBlendRequest> blends, bool useQuadHit,
        std::span<const OblivionPhysicalHitVelocityRequest> velocities)
    {
        const auto& configuration = MWWorld::Game::getPhysicalBlendConfiguration(gameWorld);
        if (!gameWorld.mPhysics)
            throw std::logic_error("native HIT setup requires initialized World physics");
        const auto& gains = useQuadHit ? configuration.mQuadHit : configuration.mHit.mGains;
        std::vector<NifBullet::RagdollNativeHitBlendSetupRequest> preparedBlends;
        preparedBlends.reserve(blends.size());
        for (const auto& request : blends)
            preparedBlends.push_back({request.mNodeRecord, gains[(request.mResolvedPackedFilter >> 8) & 31u]});
        std::vector<NifBullet::RagdollNativeHitVelocitySetupRequest> preparedVelocities;
        preparedVelocities.reserve(velocities.size());
        for (const auto& request : velocities)
            preparedVelocities.push_back({request.mNodeRecord, request.mNativeSourceVector, request.mResolvedMassMultiplier});
        return gameWorld.mPhysics->prepareActorRagdollHitControllerSetup(actor, preparedBlends, preparedVelocities);
    }

    void World::Game::beginActorPhysicalPose(World& gameWorld, MWRender::Animation& animation, const Ptr& actor,
        const Nif::NiTransform& placement, std::span<const std::uint32_t> resolvedPackedFilters,
        int collisionGroup, int collisionMask, const NifBullet::RagdollInternalCollisionFilter* internalFilter)
    {
        const auto& configuration = MWWorld::Game::getPhysicalBlendConfiguration(gameWorld);
        if (!gameWorld.mPhysics || !MWMechanics::combatService(gameWorld) || actor.isEmpty() || animation.getPtr() != actor)
            throw std::invalid_argument("native physical admission requires its live actor and renderer");
        const bool player = actor == gameWorld.getPlayerPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto* values = MWMechanics::combatService(gameWorld)->findActorValues(key);
        const auto* life = MWMechanics::combatService(gameWorld)->findActorLife(key);
        const auto base = player && values ? values->mBase : nativeActorBase(actor);
        if (!values || !life || base.isNull() || values->mBase != base || life->mBase != base)
            throw std::invalid_argument("native physical admission requires matching actor/base/lifecycle authority");
        const auto model = physicalActorModel(actor, gameWorld.mResourceSystem->getVFS());
        const auto source = animation.captureNativePhysicalSource(model);
        if (!source || !animation.isCurrentNativePhysicalSource(*source))
            throw std::invalid_argument("native physical admission requires the actual rendered actor NIF");
        const auto previous = MWMechanics::combatService(gameWorld)->actorRagdoll(key);
        auto resources = PreparedNativeActorPhysicalPose::prepare(*gameWorld.mPhysics, animation, actor,
            *source->definition(), placement, resolvedPackedFilters, configuration.mPostLink,
            collisionGroup, collisionMask, internalFilter);
        if (previous)
            resources->restoreSnapshot(*previous, base, model.value());
        const auto current = resources->captureSnapshot(base, model.value());
        auto cache = MWMechanics::combatService(gameWorld)->prepareActorRagdollUpdate(key, previous, current);
        if (!animation.isCurrentNativePhysicalSource(*source) || !cache || !cache->isValid()
            || !resources->isValid())
            throw std::runtime_error("native physical admission lost its renderer or authority binding");
        if (!resources->commit())
            throw std::invalid_argument("native physical actor changed before admission");
        // All restoration, DTO allocation and ownership checks finished before
        // publication. Neither resource commit invokes an external callback;
        // this validated cache commit only swaps storage or inserts its map node.
        if (!cache->commit())
        {
            endNativeActorPhysicalPose(*gameWorld.mPhysics, animation, actor);
            throw std::logic_error("native physical cache changed during resource publication");
        }
    }

    std::vector<NifBullet::RagdollNativeGetUpNodeResult> World::Game::setupActorGetUp(World& gameWorld,
        MWRender::Animation& animation, const Ptr& actor, float startKey)
    {
        const auto& configuration = MWWorld::Game::getPhysicalBlendConfiguration(gameWorld);
        if (!gameWorld.mPhysics || !MWMechanics::combatService(gameWorld) || actor.isEmpty() || animation.getPtr() != actor
            || animation.getPtr().mCell != actor.mCell || !animation.hasPhysicalPose())
            throw std::invalid_argument("native GetUp requires its live physical actor and renderer");
        const bool player = actor == gameWorld.getPlayerPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        auto* combat = MWMechanics::combatService(gameWorld);
        const auto* values = combat->findActorValues(key);
        const auto* life = combat->findActorLife(key);
        const auto base = player && values ? values->mBase : nativeActorBase(actor);
        const auto previous = combat->actorRagdoll(key);
        if (!values || !life || base.isNull() || values->mBase != base || life->mBase != base || !previous
            || previous->mBase != base)
            throw std::invalid_argument("native GetUp requires matching physical and actor/base authority");
        const auto model = physicalActorModel(actor, gameWorld.mResourceSystem->getVFS());
        if (previous->mModel != model.value())
            throw std::invalid_argument("native GetUp cached model differs from the current actor");
        const auto source = animation.captureNativePhysicalSource(model);
        if (!source) throw std::invalid_argument("native GetUp cannot bind the rendered actor NIF");
        const auto plan = animation.captureNativeGetUpPlan(*source);
        return gameWorld.mPhysics->setupActorRagdollGetUpSnapshot(actor, base, model.value(), plan,
            configuration.mDurations, configuration.mPostLink, startKey,
            [&](const ESM4::RuntimeActorRagdoll& next) {
                if (MWMechanics::combatService(gameWorld) != combat || !animation.isCurrentNativePhysicalSource(*source)
                    || next.mAssetHash != previous->mAssetHash)
                    throw std::invalid_argument("native GetUp lost its renderer or cached asset binding");
                auto cache = combat->prepareActorRagdollUpdate(key, previous, next);
                if (!cache || !cache->isValid() || !cache->commit())
                    throw std::invalid_argument("native GetUp cache changed before physical publication");
                // This nonthrowing cache swap is the last caller operation.
                // Physical setup has staged all validation and allocation.
            });
    }

    void World::Game::endActorPhysicalPose(World& gameWorld, MWRender::Animation& animation, const Ptr& actor)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !gameWorld.mPhysics || !MWMechanics::combatService(gameWorld)
            || actor.isEmpty() || animation.getPtr() != actor)
            throw std::invalid_argument("native physical release requires its live actor and renderer");
        const auto key = actor == gameWorld.getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
                                               : actor.getCellRef().getFormKey();
        const auto previous = MWMechanics::combatService(gameWorld)->actorRagdoll(key);
        if (!previous && !animation.hasPhysicalPose() && !gameWorld.mPhysics->hasActorRagdoll(actor))
            return;
        if (!previous || !animation.hasPhysicalPose() || !gameWorld.mPhysics->hasActorRagdoll(actor))
            throw std::invalid_argument("native physical release has incomplete ownership");
        endNativeActorPhysicalPose(*gameWorld.mPhysics, animation, actor);
        if (!MWMechanics::combatService(gameWorld)->syncActorRagdoll(key, previous, std::nullopt))
            throw std::runtime_error("native physical authority changed during release");
    }

    void World::updatePreparedNativePhysics(const ESM4::PhysicalFrameResult& frame, float remaining,
        bool paused, osg::Timer_t frameStart, unsigned int frameNumber, osg::Stats& stats)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion)
            throw std::invalid_argument("prepared native physics requires an Oblivion World");
        const auto prepared = frame;
        MWPhysics::PhysicsTaskScheduler::validatePreparedNativeFrame(prepared, remaining);
        if (!mPhysics || (!paused && !mProjectileManager))
            throw std::logic_error("prepared native physics requires initialized World services");
        updatePhysicsImpl(prepared.mInputDelta, paused, frameStart, frameNumber, stats, &prepared, remaining);
    }
}
