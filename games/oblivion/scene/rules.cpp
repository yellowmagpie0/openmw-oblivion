#include <games/oblivion/world/pathgrids.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include "rules.hpp"
#include "obliviondooranimation.hpp"

#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <apps/openmw/mwworld/cellstore.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>

#include <components/debug/debuglog.hpp>
#include <components/detournavigator/navigator.hpp>
#include <components/esm4/loadnpc.hpp>
#include <games/oblivion/rules/npcplacement.hpp>
#include <games/oblivion/rules/pathgriddata.hpp>
#include <games/oblivion/state/runtimestate.hpp>

namespace MWWorld
{
    void World::Game::retainPhysicalState(World& gameWorld)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !gameWorld.mPhysics)
            return;
        const auto owners = gameWorld.mPhysics->actorRagdollOwners();
        if (owners.empty() && gameWorld.mPhysics->looseObjectOwners().empty() && gameWorld.mPhysics->animatedReferenceOwners().empty())
            return;
        if (!MWMechanics::combatService(gameWorld))
            throw std::logic_error("native physical retention requires combat authority");
        ESM4::RuntimeState state;
        MWMechanics::combatService(gameWorld)->capture(state);
        const auto previous = state.mNativeActorRagdolls;
        const auto player = gameWorld.getPlayerPtr();
        // Capture validates every current asset/body binding before replacing
        // local projections. No authority or scene ownership changes on failure.
        MWWorld::Game::normalizeEnableParents(gameWorld, state);
        MWWorld::Game::capturePhysicalState(gameWorld, state, player);
        auto looseWeapons = std::make_shared<const NativeLooseWeaponStates>(std::move(state.mNativeLooseWeapons));
        auto animatedReferences = std::make_shared<const NativeAnimatedReferenceStates>(std::move(state.mNativeAnimatedReferences));
        MWMechanics::OblivionCombatService::PhysicalPoseUpdates updates;
        for (const auto& owner : owners)
        {
            const auto key = owner == player ? ESM::FormKey::dynamic("player", 1)
                                             : owner.getCellRef().getFormKey();
            updates.emplace(key, std::make_pair(
                std::optional(previous.at(key)), std::optional(state.mNativeActorRagdolls.at(key))));
        }
        // Publish every loaded projection, including numerically equal signed
        // zero lanes, before releasing any bodies. Other retained actors survive.
        if (!MWMechanics::combatService(gameWorld)->syncActorRagdolls(updates))
            throw std::runtime_error("native physical authority changed during scene retention");
        gameWorld.runtimeStorage()->mOblivionLooseWeaponStates = std::move(looseWeapons);
        gameWorld.runtimeStorage()->mOblivionAnimatedReferenceStates = std::move(animatedReferences);
    }
}

namespace Oblivion
{
    using namespace MWWorld;

    osg::Quat makeActorNodeRotation(const ConstPtr& actor)
    {
        const float yaw = actor.getRefData().getPosition().rot[2];
        if (actor.getType() == ESM::REC_NPC_4 && actor.get<ESM4::Npc>()->mBase->mIsTES4)
        {
            ESM::Position position{};
            position.rot[2] = yaw;
            if (const auto native = ESM4::npcPlacementRoot(position, 1, std::nullopt))
            {
                const auto& matrix = native->mRotation.mValues;
                return osg::Quat(std::atan2(double(matrix[0][1]), double(matrix[0][0])), osg::Vec3(0, 0, -1));
            }
        }
        return osg::Quat(yaw, osg::Vec3(0, 0, -1));
    }

    namespace
    {
        // Detour's pathgrid adapter still consumes ESM3's cell wrapper. The
        // native TES4 graph remains owned by PathgridService; this short-lived
        // cell view only supplies coordinate-conversion policy for the call.
        ESM::Cell makeNavigatorCell(const ESM4::Cell& cell)
        {
            ESM::Cell result;
            result.mId = cell.mId;
            result.mName = cell.mEditorId;
            result.mData.mFlags = cell.isExterior() ? 0 : ESM::Cell::Interior;
            result.mData.mX = cell.mX;
            result.mData.mY = cell.mY;
            return result;
        }

        void unloadPathgrid(World& world, DetourNavigator::Navigator& navigator,
            const ESM4::Cell& c, const DetourNavigator::UpdateGuard* navigatorUpdateGuard)
        {
            if (c.mFormKey.isNull())
                Log(Debug::Warning) << "Cannot unload TES4 pathgrid for a cell without a stable key";
            else
            {
                ESM4::PathgridService& service = MWWorld::gamePathgrids(world.getStore());
                if (const ESM4::PathgridGraph* graph = service.graphForCell(c.mFormKey))
                    if (const ESM::Pathgrid* pathgrid = service.navigatorPathgrid(graph->pathgridKey()))
                        navigator.removeObject(DetourNavigator::ObjectId(pathgrid), navigatorUpdateGuard);
                service.cellUnloaded(c.mFormKey);
            }
        }

        void loadPathgrid(World& world, DetourNavigator::Navigator& navigator,
            const ESM4::Cell& c)
        {
            if (c.mFormKey.isNull())
                Log(Debug::Warning) << "Cannot load TES4 pathgrid for a cell without a stable key";
            else
            {
                ESM4::PathgridService& service = MWWorld::gamePathgrids(world.getStore());
                service.cellLoaded(c.mFormKey);
                if (const ESM4::PathgridGraph* graph = service.graphForCell(c.mFormKey))
                    if (const ESM::Pathgrid* pathgrid = service.navigatorPathgrid(graph->pathgridKey()))
                        navigator.addPathgrid(makeNavigatorCell(c), *pathgrid);
            }
        }

        void refreshPathgrid(World& world, DetourNavigator::Navigator& navigator,
            const Scene::CellStoreCollection& activeCells, const ESM::FormKey& pathgrid)
        {
            ESM4::PathgridService& service = MWWorld::gamePathgrids(world.getStore());
            const ESM4::PathgridGraph* graph = service.graph(pathgrid);
            const ESM::Pathgrid* nativeView = service.navigatorPathgrid(pathgrid);
            if (graph == nullptr || nativeView == nullptr)
                return;

            for (CellStore* cell : activeCells)
            {
                if (cell == nullptr)
                    continue;
                ESM::visit(ESM::VisitOverload{
                               [&](const ESM::Cell&) {},
                               [&](const ESM4::Cell& value) {
                                   if (value.mFormKey != graph->cellKey())
                                       return;
                                   navigator.removePathgrid(*nativeView);
                                   navigator.addPathgrid(makeNavigatorCell(value), *nativeView);
                               },
                           },
                    *cell->getCell());
            }
        }
    }

    const SceneRules& sceneRules()
    {
        static const SceneRules rules{
            .mConfigureObjects = &configureObjects,
            .mConfigureCamera = &configureCamera,
            .mActorRotation = &makeActorNodeRotation,
            .mRestoreObject = [](const World& world, const Ptr& ptr, MWRender::Objects& objects,
                                  MWPhysics::PhysicsSystem& physics, const VFS::Path::Normalized& model,
                                  const osg::Quat& rotation) {
                return MWWorld::Game::restoreLooseWeaponScene(world, ptr, objects, physics, model, rotation);
            },
            .mAfterInsert = [](const World& world, const Ptr& ptr) { MWWorld::Game::restoreAnimatedReferenceScene(world, ptr); },
            .mRetain = [](World& world) { MWWorld::Game::retainPhysicalState(world); },
            .mRecordCellDeparture = [](World& world, CellStore& cell) {
                if (cell.getCell()->isEsm4() && !cell.getCell()->isExterior())
                    cell.setOblivionInteriorDeparture(world.getTimeStamp());
            },
            .mResetCell = [](World& world, CellStore& cell) { MWWorld::Game::applyInteriorReset(world, cell); },
            .mBeforeInsertCell = [](World& world, CellStore& cell) { MWWorld::Game::synchronizeEnableParents(world, &cell); },
            .mLoadPathgrid = &loadPathgrid,
            .mUnloadPathgrid = &unloadPathgrid,
            .mRefreshPathgrid = &refreshPathgrid,
            .mAnimateDoor = [](World& world, const Ptr& door, std::optional<DoorState> state) {
                if (!state)
                {
                    const auto current = oblivionAnimatedDoorState(world, door);
                    if (!current)
                        return false;
                    state = *current <= 2 ? DoorState::Closing : DoorState::Opening;
                }
                return playOblivionDoorAnimation(world, door, *state);
            },
            .mRefineFocus = &refineFocus,
            .mLimitInteriorDrop = true,
            .mLimitActorDrop = true,
        };
        return rules;
    }
}
