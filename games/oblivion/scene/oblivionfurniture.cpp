#include <components/esm4/furnituremarkers.hpp>
#include <games/oblivion/scene/idleresources.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/runtimestorage.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwworld/cellstore.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/ptr.hpp>
#include <apps/openmw/mwworld/refdata.hpp>
#include <apps/openmw/mwworld/worldmodel.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <games/oblivion/mechanics/oblivionai.hpp>
#include <games/oblivion/mechanics/oblivionaidestination.hpp>
#include <games/oblivion/scene/oblivionnpcanimation.hpp>
#include <components/esm4/loadpack.hpp>
#include <apps/openmw/mwphysics/actor.hpp>
#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <apps/openmw/mwrender/camera.hpp>
#include <apps/openmw/mwrender/renderingmanager.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm4/loadfurn.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadrefr.hpp>
#include <limits>
#include <games/oblivion/state/runtimestate.hpp>
#include <components/misc/convert.hpp>
#include <components/misc/resourcehelpers.hpp>
#include <components/nif/extra.hpp>
#include <components/resource/niffilemanager.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/sceneutil/keyframe.hpp>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace MWWorld
{
    namespace
    {
        struct FurnitureMotion
        {
            std::uint8_t mPosition;
            float mHeading;
            std::array<std::string_view, ESM4::FurnitureMarker::PhaseCount> mPhases;
            std::string_view mFeedGroup;
        };

        // The NIF position selects both actors' clips. The bedroll can be
        // approached from its side or crawled onto from the foot.
        const FurnitureMotion BedMotions[] = {
            { 1, osg::PI_2f, { "bedleft_enter.kf", "dynamicidle_sleep.kf", "bedleft_exit.kf" },
                "vampirefeedbedleft" },
            { 2, -osg::PI_2f, { "bedright_enter.kf", "dynamicidle_sleep.kf", "bedright_exit.kf" },
                "vampirefeedbedright" },
            { 3, osg::PI_2f, { "bedrollentry_side.kf", "dynamicidle_sleepbedroll.kf", "bedrollexit_side.kf" },
                "vampirefeedbedroll_side" },
            { 4, 0.f, { "bedrollentry_crawl.kf", "dynamicidle_sleepbedroll.kf", "bedrollexit_crawl.kf" },
                "vampirefeedbedroll_crawl" },
        };
        const FurnitureMotion ChairMotions[] = {
            { 11, osg::PI_2f, { "chair_leftenter.kf", "dynamicidle_sit.kf", "chair_leftexit.kf" }, {} },
            { 12, -osg::PI_2f, { "chair_rightenter.kf", "dynamicidle_sit.kf", "chair_rightexit.kf" }, {} },
            { 13, 0.f, { "chair_forwardenter.kf", "dynamicidle_sit.kf", "chair_forwardexit.kf" }, {} },
            { 14, osg::PIf, { "chair_backenter.kf", "dynamicidle_sit.kf", "chair_backexit.kf" }, {} },
        };

        std::string hexHash(std::string_view bytes)
        {
            constexpr char digits[] = "0123456789abcdef";
            std::string out;
            for (unsigned char c : bytes) { out += digits[c >> 4]; out += digits[c & 15]; }
            return out;
        }
        bool samePlacement(const ESM::Position& a, const ESM::Position& b)
        {
            for (unsigned i = 0; i < 3; ++i)
                if (a.pos[i] != b.pos[i] || a.rot[i] != b.rot[i]) return false;
            return true;
        }

        // A Travel package can name the chair itself as the exact destination.
        // Nearby-radius destinations only require the actor to be in the area.
        bool usesLocationChair(ESM4::AIPackageType type)
        {
            return type == ESM4::AIPackageType::UseItemAt || type == ESM4::AIPackageType::Travel;
        }

        const ESM4::Reference* packageChair(const ESMStore& store, const ESM::FormKey& key)
        {
            const auto* pack = store.search<ESM4::AIPackage>(key);
            if (!pack || pack->mLocationData.mKind != ESM4::PackageLocationKind::NearReference
                || pack->mLocationData.mRadius != 0)
                return nullptr;
            const auto* ref = store.search<ESM4::Reference>(pack->mLocationData.mReferenceKey);
            const auto* chair = ref ? store.search<ESM4::Furniture>(ref->mBaseKey) : nullptr;
            const auto flag = pack->mPackageType == ESM4::AIPackageType::Sleep ? ESM4::FurnitureMarker::Bed
                                                                               : ESM4::FurnitureMarker::Chair;
            return chair && (chair->mActiveMarkerFlags & flag) ? ref : nullptr;
        }
    }

    struct OblivionFurnitureResources
    {
        ESM4::RuntimePlayerFurniture mIdentity;
        osg::Vec3f mMarkerOffset;
        std::string_view mFeedGroup;
        float mEntryYaw = 0;
        float mIdleYaw = 0;
        std::array<std::shared_ptr<const MWRender::Animation::NativeIdleResource>, ESM4::FurnitureMarker::PhaseCount>
            mClips;

        mutable std::array<std::string, ESM4::FurnitureMarker::PhaseCount> mBoundGroups;

        float span(unsigned i) const
        {
            const auto& m = mClips[i]->metadata();
            return m.mStopTime - m.mStartTime;
        }

        osg::Vec3f position(unsigned index, float frame) const
        {
            const auto root = index == 1 ? mClips[0]->rootTranslation(mClips[0]->metadata().mStopTime)
                                         : mClips[index]->rootTranslation(frame);
            if (!root) throw std::runtime_error("Furniture lost its retained root sample");
            const osg::Quat entryRotation(mEntryYaw, osg::Vec3f(0, 0, -1));
            return mIdentity.mPlacement.asVec3() + Misc::Convert::makeOsgQuat(mIdentity.mPlacement)
                * (mMarkerOffset * mIdentity.mScale + entryRotation * *root);
        }

        bool bind(MWRender::Animation& view, unsigned index, float frame, bool player) const
        {
            auto& group = mBoundGroups[index];
            if (group.empty() || !view.hasAnimation(group))
            {
                auto source = view.prepareNativeIdleSource(*mClips[index]);
                if (!source) return false;
                group = source->group();
                if (!source->commit()) return false;
            }
            const MWRender::Animation::NativeSequenceLayer body{.mGroup = group, .mTime = frame,
                .mAccumulateRootMotion = index != 1};
            // Chair clips belong to the body skeleton, including in first person.
            return player ? view.setNativeSequenceLayersForViews(std::span(&body, 1), {})
                          : view.setNativeSequenceLayers(std::span(&body, 1));
        }
    };

    // Per-rendered-actor projection of the saved package, placement and phase.
    // Releasing the scene releases the clip resources and the marker reservation.
    struct OblivionPackageSeat
    {
        std::shared_ptr<const OblivionFurnitureResources> mResources;
        unsigned mPhase = ESM4::FurnitureMarker::Enter;
        float mElapsed = 0.f;
    };

    std::shared_ptr<const OblivionFurnitureResources> World::Game::prepareFurnitureResources(const World& gameWorld,
        const ESM4::RuntimePlayerFurniture& seat, bool verifyHashes)
    {
        if (seat.mPhase < ESM4::FurnitureMarker::Enter || seat.mPhase > ESM4::FurnitureMarker::Leave)
            throw std::invalid_argument("Invalid Player furniture phase");
        const auto* base = gameWorld.mStore.search<ESM4::Furniture>(seat.mBase);
        const auto type = base ? ESM4::FurnitureMarker::kind(base->mActiveMarkerFlags) : 0u;
        const bool bed = type == ESM4::FurnitureMarker::Bed;
        // Saved furniture identities belong to the player's chair. NPC beds
        // are reconstructed from their sleep package on every scene load.
        if (!base || (base->mFlags & ESM4::Rec_Deleted)
            || (type != ESM4::FurnitureMarker::Chair && !(bed && !verifyHashes))
            || !ESM4::FurnitureMarker::active(base->mActiveMarkerFlags, seat.mMarker))
            throw std::invalid_argument("Furniture requires a supported active marker");
        const auto model = Misc::ResourceHelpers::correctMeshPath(base->mModel.getNormalized());
        const auto file = gameWorld.mResourceSystem->getNifFileManager()->get(model);
        const Nif::FileView view(*file);
        const Nif::BSFurnitureMarker* markers = nullptr;
        for (std::size_t i = 0; i < view.numRecords(); ++i)
            if (const auto* found = dynamic_cast<const Nif::BSFurnitureMarker*>(view.getRecord(i)))
            {
                if (markers) throw std::invalid_argument("Ambiguous furniture marker bank");
                markers = found;
            }
        if (!markers || seat.mMarker >= markers->mLegacyMarkers.size())
            throw std::invalid_argument("Missing Player furniture marker");
        const auto& marker = markers->mLegacyMarkers[seat.mMarker];
        // PositionRef selects the entrance clip. The NIF stores its orientation
        // separately in thousandths of a radian. A rotated stool uses the same
        // forward entry as a chair with a different local heading.
        const auto& motions = bed ? BedMotions : ChairMotions;
        const auto motion = std::ranges::find(motions, marker.mPositionRef, &FurnitureMotion::mPosition);
        if (motion == std::end(motions) || marker.mOrientation > 6284
            || seat.mPlacement.rot[0] != 0 || seat.mPlacement.rot[1] != 0)
            throw std::invalid_argument("Unsupported furniture entry marker");
        auto result = std::make_shared<OblivionFurnitureResources>();
        result->mIdentity = seat;
        result->mIdentity.mModelHash = hexHash(view.getHash());
        result->mMarkerOffset = marker.mOffset;
        result->mFeedGroup = motion->mFeedGroup;
        const float entry = marker.mOrientation * 0.001f;
        // Preserve authored cardinal headings exactly across save/reload.
        const float quarterTurns = std::round(entry / osg::PI_2f);
        result->mEntryYaw = std::remainder(std::abs(entry - quarterTurns * osg::PI_2f) < 0.001f
            ? quarterTurns * osg::PI_2f : entry, 2.f * osg::PIf);
        result->mIdleYaw = std::remainder(result->mEntryYaw - motion->mHeading, 2.f * osg::PIf);
        const auto& clips = motion->mPhases;
        const auto actorModel = VFS::Path::normalizeFilename(seat.mActorModel);
        const auto slash = actorModel.rfind('/');
        if (slash == std::string::npos || actorModel.find("..") != std::string::npos)
            throw std::invalid_argument("Furniture has no native actor animation bank");
        const auto directory = actorModel.substr(0, slash + 1) + "idleanims/";
        for (std::size_t i = 0; i < clips.size(); ++i)
        {
            auto& clip = result->mClips[i];
            clip = MWRender::Animation::acquireNativeIdleResource(*gameWorld.mResourceSystem, directory + std::string(clips[i]));
            if (!clip || !clip->rootTranslation(clip->metadata().mStartTime)
                || !clip->rootTranslation(clip->metadata().mStopTime)
                || clip->metadata().mStopTime <= clip->metadata().mStartTime)
                throw std::invalid_argument("Furniture clip lacks its authored root motion");
            result->mIdentity.mClipHashes[i] = hexHash(clip->fileHash());
        }
        if (verifyHashes && (seat.mModelHash != result->mIdentity.mModelHash
                || seat.mClipHashes != result->mIdentity.mClipHashes))
            throw std::invalid_argument("Saved Player furniture assets changed");
        const auto& clip = result->mClips[seat.mPhase - ESM4::FurnitureMarker::Enter]->metadata();
        if (!std::isfinite(seat.mElapsed) || seat.mElapsed < 0 || seat.mElapsed >= clip.mStopTime - clip.mStartTime)
            throw std::invalid_argument("Saved Player furniture clock is outside its clip");
        return result;
    }

    std::shared_ptr<const OblivionFurnitureResources> World::Game::prepareFurnitureState(const World& gameWorld,
        const ESM4::RuntimeState& state)
    {
        if (!state.mNativePlayerFurniture) return {};
        const auto& seat = *state.mNativePlayerFurniture;
        const auto authored = gameWorld.mStore.findEsm4FormKey("Player");
        const auto* base = authored ? gameWorld.mStore.search<ESM4::Npc>(*authored) : nullptr;
        if (!base || !base->mIsTES4 || seat.mActorModel != base->mModel.getOriginal())
            throw std::invalid_argument("Furniture Player actor model no longer resolves");
        return MWWorld::Game::prepareFurnitureResources(gameWorld, seat, true);
    }

    unsigned World::Game::getPlayerSitting(const World& gameWorld)
    {
        return activeSnapshot(gameWorld) && activeSnapshot(gameWorld)->mNativePlayerFurniture
            ? activeSnapshot(gameWorld)->mNativePlayerFurniture->mPhase : 0;
    }

    std::shared_ptr<const OblivionFurnitureResources> World::Game::chooseChairMarker(const World& gameWorld,
        const Ptr& furniture, const Ptr& actor, std::string_view actorModel, bool& occupied)
    {
        ESM4::RuntimePlayerFurniture seat;
        seat.mReference = furniture.getCellRef().getFormKey();
        seat.mBase = ESM::FormKeyResolver(gameWorld.mContentFiles).toFormKey(furniture.get<ESM4::Furniture>()->mBase->mId);
        seat.mCell = furniture.getCell()->getCell()->getEsm4().mFormKey;
        seat.mPlacement = furniture.getRefData().getPosition(); seat.mScale = furniture.getCellRef().getScale();
        seat.mActorModel = actorModel;
        std::uint32_t reserved = 0;
        if (MWWorld::Game::getPlayerSitting(gameWorld) && actor != gameWorld.mPlayer->getPlayer())
        {
            const auto& playerSeat = *activeSnapshot(gameWorld)->mNativePlayerFurniture;
            if (playerSeat.mReference == seat.mReference)
                reserved |= 1u << playerSeat.mMarker;
        }
        furniture.getCell()->forEachType<ESM4::Npc>([&](const Ptr& other) {
            if (other != actor)
                if (const auto* view = dynamic_cast<const MWRender::OblivionNpcAnimation*>(gameWorld.getAnimation(ConstPtr(other)));
                    view && view->mPackageSeat)
                {
                    const auto& used = view->mPackageSeat->mResources->mIdentity;
                    if (used.mReference == seat.mReference)
                        reserved |= 1u << used.mMarker;
                }
            return true;
        });
        occupied = reserved != 0;
        const auto available = furniture.get<ESM4::Furniture>()->mBase->mActiveMarkerFlags & ~reserved;
        std::shared_ptr<const OblivionFurnitureResources> resources;
        float distance = std::numeric_limits<float>::max();
        for (std::uint8_t i = 0; i < ESM4::FurnitureMarker::Count; ++i)
        {
            if (!(available & (1u << i))) continue;
            seat.mMarker = i;
            try
            {
                auto candidate = MWWorld::Game::prepareFurnitureResources(gameWorld, seat, false);
                const auto entry = seat.mPlacement.asVec3()
                    + Misc::Convert::makeOsgQuat(seat.mPlacement) * (candidate->mMarkerOffset * seat.mScale);
                const float d = (entry - actor.getRefData().getPosition().asVec3()).length2();
                if (d < distance) { distance = d; resources = std::move(candidate); }
            }
            catch (const std::exception& error)
            {
                Log(Debug::Verbose) << "Native furniture marker unavailable: " << error.what();
            }
        }
        return resources;
    }

    bool World::Game::activateFurniture(World& gameWorld, const Ptr& furniture, const Ptr& actor)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || actor.isEmpty() || actor != gameWorld.getPlayerPtr()
            || MWWorld::Game::getPlayerSitting(gameWorld) || furniture.isEmpty() || furniture.getType() != ESM::REC_FURN4
            || !furniture.isInCell() || actor.getCell() != furniture.getCell()
            || !furniture.getRefData().isEnabled() || furniture.mRef->isDeleted()
            || actor.getClass().getCreatureStats(actor).isDead()) return false;
        const auto* physics = gameWorld.mPhysics->getActor(actor);
        if (!physics || physics->isMovementSuspended() || physics->isCollisionSuspended()) return false;
        if (ESM4::FurnitureMarker::kind(furniture.get<ESM4::Furniture>()->mBase->mActiveMarkerFlags)
            != ESM4::FurnitureMarker::Chair)
            return false;
        const auto authored = MWWorld::Game::getReferenceBaseKey(gameWorld, ESM::FormKey::dynamic("player", 1));
        const auto* playerBase = authored ? gameWorld.mStore.search<ESM4::Npc>(*authored) : nullptr;
        if (!playerBase || !playerBase->mIsTES4) return false;
        bool occupied = false;
        const auto resources = MWWorld::Game::chooseChairMarker(gameWorld, furniture, actor, playerBase->mModel.getOriginal(), occupied);
        if (!resources) return false;
        if (!activeSnapshot(gameWorld)) gameWorld.runtimeStorage()->mSnapshots.mActive = std::make_unique<ESM4::RuntimeState>();
        activeSnapshot(gameWorld)->mVersion = ESM4::CurrentRuntimeStateVersion;
        activeSnapshot(gameWorld)->mNativePlayerFurniture = resources->mIdentity;
        gameWorld.runtimeStorage()->mOblivionFurnitureResources = std::move(resources);
        Log(Debug::Info) << "Native Player furniture: phase=2 ref=" << furniture.getCellRef().getFormKey().serialize();
        return true;
    }

    bool World::Game::rotateFurnitureView(World& gameWorld, float yaw, bool absolute)
    {
        if (!MWWorld::Game::getPlayerSitting(gameWorld)) return false;
        auto& seat = *activeSnapshot(gameWorld)->mNativePlayerFurniture;
        seat.mLookYaw = std::remainder(absolute ? yaw - gameWorld.getPlayerPtr().getRefData().getPosition().rot[2]
                                                : seat.mLookYaw + yaw, 2 * osg::PIf);
        gameWorld.mRendering->getCamera()->setNativeFurnitureYaw(-seat.mLookYaw);
        return true;
    }

    bool World::Game::requestFurnitureExit(World& gameWorld)
    {
        if (MWWorld::Game::getPlayerSitting(gameWorld) != ESM4::FurnitureMarker::Occupied) return false;
        auto& seat = *activeSnapshot(gameWorld)->mNativePlayerFurniture;
        seat.mPhase = ESM4::FurnitureMarker::Leave; seat.mElapsed = 0;
        Log(Debug::Info) << "Native Player furniture: phase=4 ref=" << seat.mReference.serialize();
        return true;
    }

    bool World::Game::updatePlayerFurniture(World& gameWorld, MWRender::Animation& animation, const Ptr& actor, float duration,
        bool interrupted)
    {
        if (actor != gameWorld.getPlayerPtr() || !MWWorld::Game::getPlayerSitting(gameWorld)) return false;
        auto& seat = *activeSnapshot(gameWorld)->mNativePlayerFurniture;
        const auto* placed = gameWorld.mStore.search<ESM4::Reference>(seat.mReference);
        const auto furniture = placed ? gameWorld.mWorldModel.getPtr(placed->mId) : Ptr();
        bool invalid = interrupted || actor.getClass().getCreatureStats(actor).isDead()
            || furniture.isEmpty() || !furniture.isInCell() || furniture.getCell() != actor.getCell()
            || !furniture.getRefData().isEnabled() || furniture.mRef->isDeleted()
            || !samePlacement(seat.mPlacement, furniture.getRefData().getPosition())
            || seat.mScale != furniture.getCellRef().getScale();
        if (invalid)
        {
            activeSnapshot(gameWorld)->mNativePlayerFurniture.reset(); gameWorld.runtimeStorage()->mOblivionFurnitureResources.reset();
            if (!interrupted) animation.setNativeSequenceLayersForViews({}, {});
            gameWorld.mRendering->getCamera()->setNativeFurnitureYaw(0);
            gameWorld.mPhysics->setActorMovementSuspended(actor, false);
            Log(Debug::Info) << "Native Player furniture: cancelled";
            return false;
        }
        if (!gameWorld.runtimeStorage()->mOblivionFurnitureResources
            || gameWorld.runtimeStorage()->mOblivionFurnitureResources->mIdentity.mReference != seat.mReference
            || gameWorld.runtimeStorage()->mOblivionFurnitureResources->mIdentity.mClipHashes != seat.mClipHashes)
            gameWorld.runtimeStorage()->mOblivionFurnitureResources = MWWorld::Game::prepareFurnitureResources(gameWorld, seat, true);
        const auto& resources = *gameWorld.runtimeStorage()->mOblivionFurnitureResources;
        unsigned index = seat.mPhase - ESM4::FurnitureMarker::Enter;
        seat.mElapsed += duration;
        bool finished = false;
        if (seat.mElapsed >= resources.span(index))
        {
            if (seat.mPhase == ESM4::FurnitureMarker::Enter)
            {
                seat.mPhase = ESM4::FurnitureMarker::Occupied;
                seat.mElapsed = std::fmod(seat.mElapsed - resources.span(0), resources.span(1));
                index = 1;
                Log(Debug::Info) << "Native Player furniture: phase=3 ref=" << seat.mReference.serialize();
            }
            else if (seat.mPhase == ESM4::FurnitureMarker::Occupied)
                seat.mElapsed = std::fmod(seat.mElapsed, resources.span(1));
            else { seat.mElapsed = resources.span(2); finished = true; }
        }
        const auto& clip = resources.mClips[index];
        const float frame = clip->metadata().mStartTime + seat.mElapsed;
        const auto position = resources.position(index, frame);
        const auto look = actor.getClass().getRotationVector(actor);
        seat.mLookYaw = std::remainder(seat.mLookYaw + look.z(), 2 * osg::PIf);
        gameWorld.mRendering->getCamera()->setNativeFurnitureYaw(-seat.mLookYaw);
        gameWorld.mPhysics->setActorMovementSuspended(actor, true);
        gameWorld.moveObject(actor, position);
        const auto pitch = actor.getRefData().getPosition().rot[0] + look.x();
        const float entryYaw = index == 1 ? resources.mIdleYaw : resources.mEntryYaw;
        gameWorld.rotateObject(actor, osg::Vec3f(pitch, 0, seat.mPlacement.rot[2] + entryYaw + (finished ? osg::PIf : 0)));
        if (auto* session = gameWorld.mPlayer->session())
            session->discardRequests();
        if (finished)
        {
            activeSnapshot(gameWorld)->mNativePlayerFurniture.reset(); gameWorld.runtimeStorage()->mOblivionFurnitureResources.reset();
            animation.setNativeSequenceLayersForViews({}, {});
            gameWorld.mRendering->getCamera()->setNativeFurnitureYaw(0);
            gameWorld.mPhysics->setActorMovementSuspended(actor, false);
            Log(Debug::Info) << "Native Player furniture: phase=0";
            return false;
        }
        if (!resources.bind(animation, index, frame, true))
            throw std::runtime_error("Furniture pose could not be published");
        return true;
    }

    unsigned World::Game::getSleeping(const World& gameWorld, const ESM::FormKey& actor, const Ptr& resident)
    {
        if (actor == ESM::FormKey::dynamic("player", 1))
        {
            auto* windows = MWBase::Environment::get().getWindowManagerOrNull();
            return windows && windows->getPlayerSleeping() ? 3 : 0;
        }
        const auto* view = resident.isEmpty() ? nullptr
            : dynamic_cast<const MWRender::OblivionNpcAnimation*>(gameWorld.getAnimation(ConstPtr(resident)));
        if (view && view->mPackageSeat)
        {
            const auto* base = gameWorld.mStore.search<ESM4::Furniture>(view->mPackageSeat->mResources->mIdentity.mBase);
            return base && (base->mActiveMarkerFlags & ESM4::FurnitureMarker::Bed) ? view->mPackageSeat->mPhase : 0;
        }
        const auto* ai = MWMechanics::packageService(gameWorld) ? MWMechanics::packageService(gameWorld)->state(actor) : nullptr;
        if (ai && ai->mPackageType == ESM4::AIPackageType::Sleep
            && (ai->mPhase == ESM4::PackagePhase::Act || ai->mPhase == ESM4::PackagePhase::Wait))
            return 3;
        return 0;
    }

    unsigned World::Game::getSitting(const World& gameWorld, const ESM::FormKey& actor, const Ptr& resident)
    {
        if (actor == ESM::FormKey::dynamic("player", 1))
            return MWWorld::Game::getPlayerSitting(gameWorld);
        const auto* view = resident.isEmpty() ? nullptr
            : dynamic_cast<const MWRender::OblivionNpcAnimation*>(gameWorld.getAnimation(ConstPtr(resident)));
        if (view && view->mPackageSeat)
        {
            const auto* base = gameWorld.mStore.search<ESM4::Furniture>(view->mPackageSeat->mResources->mIdentity.mBase);
            return base && (base->mActiveMarkerFlags & ESM4::FurnitureMarker::Bed) ? 1 : view->mPackageSeat->mPhase;
        }
        const auto* ai = MWMechanics::packageService(gameWorld) ? MWMechanics::packageService(gameWorld)->state(actor) : nullptr;
        if (!ai || (ai->mPhase != ESM4::PackagePhase::Act && ai->mPhase != ESM4::PackagePhase::Wait
            && ai->mPhase != ESM4::PackagePhase::Complete))
            return 0;
        if (ai->mPackageType == ESM4::AIPackageType::Sleep && ai->mPhase != ESM4::PackagePhase::Complete)
            return 1;
        if (!view && usesLocationChair(ai->mPackageType) && packageChair(gameWorld.mStore, ai->mPackage)
            && !MWWorld::Game::hasCombatController(gameWorld, actor).value_or(false))
            return ESM4::FurnitureMarker::Occupied;
        return 0;
    }

    bool World::Game::updateNpcFurniture(World& gameWorld, MWRender::Animation& animation, const Ptr& actor, float duration,
        bool interrupted)
    {
        if (actor.getType() != ESM::REC_NPC_4 || !MWMechanics::packageService(gameWorld))
            return false;
        auto* view = dynamic_cast<MWRender::OblivionNpcAnimation*>(&animation);
        if (!view) return false;
        auto& seat = view->mPackageSeat;
        const auto* ai = MWMechanics::packageService(gameWorld)->state(actor);
        const bool atLocation = ai && (usesLocationChair(ai->mPackageType) || ai->mPackageType == ESM4::AIPackageType::Sleep)
            && (ai->mPhase == ESM4::PackagePhase::Arrive || ai->mPhase == ESM4::PackagePhase::Act
                || ai->mPhase == ESM4::PackagePhase::Wait || ai->mPhase == ESM4::PackagePhase::Complete);
        if (!seat && !atLocation) return false;
        const auto& stats = actor.getClass().getCreatureStats(actor);
        const bool cancelled = interrupted || stats.isDead() || stats.getAiSequence().isInCombat()
            || !actor.isInCell();
        const bool continuingSeat = bool(seat);
        const ESM4::Reference* placed = nullptr;
        if (atLocation && !cancelled)
            placed = ai->mPackageType == ESM4::AIPackageType::Sleep
                ? gameWorld.mStore.search<ESM4::Reference>(ai->mTarget) : packageChair(gameWorld.mStore, ai->mPackage);
        // A native combat controller can interrupt a completed Travel while the
        // saved base package still names the chair. Play the normal exit once.
        const Ptr chair = placed && !MWWorld::Game::hasCombatController(gameWorld, ai->mActor).value_or(false)
            ? gameWorld.mWorldModel.getPtr(placed->mId) : Ptr();
        const bool eligible = !chair.isEmpty() && chair.getType() == ESM::REC_FURN4
            && chair.getCell() == actor.getCell() && chair.getRefData().isEnabled() && !chair.mRef->isDeleted();
        if (!seat)
        {
            if (!eligible || (actor.getRefData().getPosition().asVec3() - chair.getRefData().getPosition().asVec3()).length2()
                    > MWMechanics::sOblivionFurnitureUseDistance * MWMechanics::sOblivionFurnitureUseDistance
                || view->mUnsupportedPackageSeat == placed->mFormKey)
                return false;
            if (view->mPackageSeatRetry > 0.f)
            {
                view->mPackageSeatRetry -= duration;
                return false;
            }
            bool occupied = false;
            const auto resources = MWWorld::Game::chooseChairMarker(gameWorld, chair, actor, actor.get<ESM4::Npc>()->mBase->mModel.getOriginal(), occupied);
            if (!resources)
            {
                if (occupied)
                {
                    view->mPackageSeatRetry = 1.f;
                    return false;
                }
                view->mUnsupportedPackageSeat = placed->mFormKey;
                Log(Debug::Info) << "Native NPC furniture: unsupported marker ref=" << placed->mFormKey.serialize();
                return false;
            }
            seat = std::make_shared<OblivionPackageSeat>();
            seat->mResources = resources;
            // Actors promoted while waiting are already using the chair.
            seat->mPhase = ai->mPhase == ESM4::PackagePhase::Wait || ai->mPhase == ESM4::PackagePhase::Complete
                || (ai->mPackageType == ESM4::AIPackageType::Sleep && ai->mPhase == ESM4::PackagePhase::Act)
                ? ESM4::FurnitureMarker::Occupied : ESM4::FurnitureMarker::Enter;
            actor.getClass().getCreatureStats(actor).setDrawState(MWMechanics::DrawState::Nothing);
            view->showWeapons(false);
            Log(Debug::Info) << "Native NPC furniture: actor=" << ai->mActor.serialize()
                << " ref=" << placed->mFormKey.serialize() << " phase=" << seat->mPhase;
        }
        const auto& resources = *seat->mResources;
        const auto& identity = resources.mIdentity;
        const unsigned currentClip = seat->mPhase - ESM4::FurnitureMarker::Enter;
        const float currentFrame = resources.mClips[currentClip]->metadata().mStartTime + seat->mElapsed;
        const float useDistance = MWMechanics::sOblivionFurnitureUseDistance;
        // Waiting can realize the next package at a new position while the old
        // furniture animation is paused. Its exit cannot own that position.
        const bool movedAway = continuingSeat
            && (actor.getRefData().getPosition().asVec3() - resources.position(currentClip, currentFrame)).length2()
                > useDistance * useDistance;
        if (cancelled || identity.mCell != actor.getCell()->getCell()->getEsm4().mFormKey || movedAway)
        {
            seat.reset();
            if (!interrupted) animation.setNativeSequenceLayers({});
            gameWorld.mPhysics->setActorMovementSuspended(actor, false);
            return false;
        }
        if ((!eligible || placed->mFormKey != identity.mReference) && seat->mPhase != ESM4::FurnitureMarker::Leave)
        {
            seat->mElapsed = 0.f;
            seat->mPhase = ESM4::FurnitureMarker::Leave;
        }
        unsigned index = seat->mPhase - ESM4::FurnitureMarker::Enter;
        seat->mElapsed += duration;
        bool finished = false;
        if (seat->mElapsed >= resources.span(index))
        {
            if (index == 2) { seat->mElapsed = resources.span(2); finished = true; }
            else
            {
                if (index == 0) Log(Debug::Info) << "Native NPC furniture: actor=" << actor.getCellRef().getFormKey().serialize() << " phase=3";
                seat->mElapsed = std::fmod(seat->mElapsed - resources.span(index), resources.span(1));
                seat->mPhase = ESM4::FurnitureMarker::Occupied;
                index = 1;
            }
        }
        const float frame = resources.mClips[index]->metadata().mStartTime + seat->mElapsed;
        const auto position = resources.position(index, frame);
        const float yaw = std::remainder(identity.mPlacement.rot[2] + (index == 1 ? resources.mIdleYaw : resources.mEntryYaw)
            + (finished ? osg::PIf : 0.f), 2 * osg::PIf);
        gameWorld.mPhysics->setActorMovementSuspended(actor, true);
        if (actor.getRefData().getPosition().asVec3() != position) gameWorld.moveObject(actor, position);
        if (actor.getRefData().getPosition().rot[2] != yaw) gameWorld.rotateObject(actor, {0.f, 0.f, yaw});
        if (finished)
        {
            seat.reset();
            animation.setNativeSequenceLayers({});
            gameWorld.mPhysics->setActorMovementSuspended(actor, false);
            Log(Debug::Info) << "Native NPC furniture: actor=" << actor.getCellRef().getFormKey().serialize() << " phase=0";
            return false;
        }
        if (!resources.bind(animation, index, frame, false))
        {
            view->mUnsupportedPackageSeat = identity.mReference;
            Log(Debug::Warning) << "Native chair clip unavailable for actor " << actor.getCellRef().getFormKey().serialize();
            seat.reset();
            animation.setNativeSequenceLayers({});
            gameWorld.mPhysics->setActorMovementSuspended(actor, false);
            return false;
        }
        return true;
    }
}

namespace MWRender
{
    std::string_view OblivionNpcAnimation::vampireFeedGroup() const
    {
        if (!mPackageSeat || mPackageSeat->mPhase != ESM4::FurnitureMarker::Occupied)
            return {};
        return mPackageSeat->mResources->mFeedGroup;
    }

    void OblivionNpcAnimation::alignFeedingPlayer(MWWorld::World& world) const
    {
        if (vampireFeedGroup().empty())
            return;
        const auto& resources = *mPackageSeat->mResources;
        const auto& placement = resources.mIdentity.mPlacement;
        const auto entrance = placement.asVec3()
            + Misc::Convert::makeOsgQuat(placement) * (resources.mMarkerOffset * resources.mIdentity.mScale);
        const auto player = world.getPlayerPtr();
        const auto start = player.getRefData().getPosition();
        auto* physicsView = MWWorld::Game::physics(world);
        if (!physicsView || (start.asVec3() - entrance).length() > world.getMaxActivationDistance())
            return;
        // A second bed or an intervening actor can obstruct the authored
        // approach. In that case keep the current position.
        const auto extent = world.getHalfExtents(player);
        const auto feet = entrance + osg::Vec3f(0.f, 0.f, 2.f);
        if (!physicsView->isActorPlacementClear(player, feet, feet, extent))
            return;
        const float yaw = std::remainder(placement.rot[2] + resources.mEntryYaw, 2 * osg::PIf);
        world.moveObject(player, entrance);
        world.rotateObject(player, { start.rot[0], 0.f, yaw });
        Log(Debug::Verbose) << "Native vampire approach: marker=" << resources.mIdentity.mReference.serialize()
                            << " yaw=" << yaw;
    }

    std::optional<float> OblivionNpcAnimation::vampireFeedProgress(const MWWorld::World& world)
    {
        const auto* view = world.getAnimation(world.getPlayerConstPtr());
        if (view)
        {
            const auto group = view->getActiveGroup(BoneGroup_LowerBody);
            float progress = 0.f;
            if (group.starts_with("vampirefeed") && view->isPlaying(group) && view->getInfo(group, &progress))
                return progress;
        }
        return std::nullopt;
    }
}
