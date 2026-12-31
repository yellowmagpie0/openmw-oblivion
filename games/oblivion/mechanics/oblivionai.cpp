#include <games/oblivion/rules/scriptqueries.hpp>
#include <games/oblivion/ui/windows.hpp>
#include <games/oblivion/rules/movementdefaults.hpp>
#include <games/oblivion/rules/ailimits.hpp>
#include <games/oblivion/rules/actorclock.hpp>
#include <components/esm4/packagefilters.hpp>
#include <components/esm4/randomdraw.hpp>
#include <components/esm4/furnituremarkers.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <components/esm4/oblivioncondition.hpp>
#include <games/oblivion/world/pathgrids.hpp>
#include <games/oblivion/scene/climate.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/merchantterms.hpp>
#include <games/oblivion/world/oblivionenablestate.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <games/oblivion/world/magicitems.hpp>
#include <games/oblivion/world/runtimestorage.hpp>
#include <games/oblivion/world/oblivionroles.hpp>
#include <games/oblivion/world/obliviontrespass.hpp>
#include <games/oblivion/state/trespass.hpp>
/*
  Copyright (C) 2026 OpenMW contributors

  This file is part of OpenMW.

  OpenMW is free software: you can redistribute it and/or modify it under the
  terms of the GNU General Public License version 3, or (at your option) any
  later version.
*/
#include "oblivionai.hpp"
#include "packagedoor.hpp"
#include "../scripts/oblivionscriptmanager.hpp"

#include <games/oblivion/rules/cellcondition.hpp>
#include <components/settings/values.hpp>
#include "oblivioncombat.hpp"
#include "oblivionaidestination.hpp"
#include "oblivionaigait.hpp"
#include "oblivionmelee.hpp"
#include <games/oblivion/mechanics/combatselection.hpp>
#include "oblivionscriptlos.hpp"

#include <components/esm4/loadacti.hpp>
#include <components/esm4/loadbsgn.hpp>
#include <components/esm4/script.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <iomanip>
#include <iterator>
#include <limits>
#include <queue>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <tuple>
#include <utility>

#include <components/debug/debuglog.hpp>
#include <components/detournavigator/navigatorutils.hpp>
#include <components/esm/attr.hpp>
#include <components/esm/formkey.hpp>
#include <components/esm/refid.hpp>
#include <components/esm/util.hpp>
#include <games/oblivion/rules/inventorymechanics.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadligh.hpp>
#include <components/esm4/loadinfo.hpp>
#include <components/esm4/loadspel.hpp>
#include <components/esm4/loadstat.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <components/sceneutil/positionattitudetransform.hpp>
#include <games/oblivion/rules/combatsettings.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadachr.hpp>
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loadcell.hpp>
#include <components/esm4/loadclas.hpp>
#include <components/esm4/loadclot.hpp>
#include <components/esm4/loadcont.hpp>
#include <components/esm4/loadglob.hpp>
#include <components/esm4/loadfurn.hpp>
#include <components/esm4/loadingr.hpp>
#include <games/oblivion/rules/crimerules.hpp>
#include <components/esm4/loadmisc.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadfact.hpp>
#include <games/oblivion/rules/factionrules.hpp>
#include <components/esm4/loadrefr.hpp>
#include <components/esm4/loadrace.hpp>
#include <games/oblivion/state/playerfencing.hpp>
#include <games/oblivion/rules/playermechanics.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>
#include <components/esm4/loadwthr.hpp>

#include <games/oblivion/scene/obliviondooranimation.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/mechanicsmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwgui/mode.hpp>
#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <apps/openmw/mwphysics/object.hpp>
#include <apps/openmw/mwphysics/movementsolver.hpp>
#include <apps/openmw/mwrender/camera.hpp>
#include <apps/openmw/mwrender/renderingmanager.hpp>
#include <apps/openmw/mwworld/cellstore.hpp>
#include <apps/openmw/mwworld/scene.hpp>
#include <apps/openmw/mwworld/containerstore.hpp>
#include <apps/openmw/mwworld/datetimemanager.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <apps/openmw/mwworld/globalvariablename.hpp>
#include <apps/openmw/mwworld/action.hpp>
#include <apps/openmw/mwworld/actionteleport.hpp>
#include <games/oblivion/world/oblivioninteraction.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <games/oblivion/world/oblivionownership.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <apps/openmw/mwworld/worldmodel.hpp>

#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwmechanics/activespells.hpp>
#include <apps/openmw/mwmechanics/magiceffects.hpp>
#include <apps/openmw/mwmechanics/movement.hpp>
#include <apps/openmw/mwmechanics/npcstats.hpp>
#include <apps/openmw/mwmechanics/steering.hpp>

#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <games/oblivion/mechanics/oblivioncharactergen.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/weather.hpp>

namespace MWMechanics
{
    namespace
    {
        bool actorIncapacitated(const OblivionCombatService* combat, const ESM::FormKey& key,
            const MWWorld::Ptr& actor, const ESM4::Npc* authoredNpc = nullptr)
        {
            if (const auto* life = combat ? combat->findActorLife(key) : nullptr)
                return life->mPhase != ESM4::ActorLifePhase::Alive;
            if (!actor.isEmpty() && actor.getRefData().getCustomData())
                return actor.getClass().getCreatureStats(actor).isDead();
            // The offscreen package scheduler can see a placed corpse before
            // its physical actor and native life state have been constructed.
            return authoredNpc && !(authoredNpc->mBaseConfig.tes4.flags & ESM4::Npc::TES4_AutoCalcStats)
                && authoredNpc->mData.health == 0;
        }

        bool hasDeadFindTarget(const MWWorld::World& world, const ESM4::AIPackage& package,
            const ESM::FormKey& target)
        {
            if (package.mPackageType != ESM4::AIPackageType::Find
                || package.mTargetData.mKind != ESM4::PackageTargetKind::SpecificReference || target.isNull())
                return false;
            const auto* combat = MWMechanics::combatService(world);
            const auto* life = combat ? combat->findActorLife(target) : nullptr;
            return life && life->mPhase == ESM4::ActorLifePhase::Dead;
        }

        constexpr float sFixedStep = 1.f / 30.f;
        constexpr int sMaxStepsPerUpdate = 8;
        constexpr float sLowProcessInterval = .25f;
        constexpr unsigned sLowProcessStaggerSlots = 32;
        constexpr float sMaxElapsedSeconds = 5.f;
        constexpr float sFastForwardPathSeconds = 300.f;
        constexpr float sNearestNodeSearchRadius = 4096.f;
        constexpr float sLocalNodeSearchRadius = 2048.f;
        constexpr float sPathNodeRetentionRadius = 2048.f;
        constexpr float sDefaultNpcFindRange = 128.f;
        constexpr float sDisabledActivatorRange = 128.f;
        constexpr float sDoorArrivalRadius = 128.f;
        constexpr float sVerticalSeparation = 128.f;
        constexpr float sDefaultFollowDistance = 128.f;
        constexpr float sArrivalTolerance = 64.f;
        constexpr float sDoorLookAheadDistance = 2.f * sArrivalTolerance;
        constexpr float sRouteTailApproachDistance = 2.f * sDoorLookAheadDistance;
        // Physical doors can be opened up to 192 units ahead, and their
        // authored origins can sit above the actor's feet. Keep the exception
        // through that approach and release once clear of the doorway.
        constexpr float sPhysicalDoorReleaseDistance = 2.f * sDoorLookAheadDistance;
        constexpr float sMaximumFrameCatchup = sMaxStepsPerUpdate * sFixedStep;

        std::optional<std::uint32_t> interiorTravelEntry(
            const ESM4::PathgridGraph& graph, std::uint32_t nearestNode, const ESM::Position& position)
        {
            if (!graph.contains(nearestNode)
                || std::abs(graph.worldPoint(nearestNode).mZ - position.pos[2]) <= sOblivionPathgridVerticalTolerance)
                return std::nullopt;
            // Enter at floor level. An intermediate stair tread can be closer
            // in three dimensions while still being above the actor's route in.
            constexpr float entryHeightTolerance = 32.f;
            return graph.nearestEnabledNode({ position.pos[0], position.pos[1], position.pos[2] },
                sRouteTailApproachDistance, entryHeightTolerance);
        }

        const ESM4::PathgridObjectLink* travelDoorLink(
            const ESM4::PathgridGraph& graph, const ESM4::RuntimeActorAiState& state)
        {
            if (state.mPackageType != ESM4::AIPackageType::Travel || state.mTarget.isNull()
                || state.mCell != state.mDestinationCell)
                return nullptr;
            const auto& links = graph.objectLinks();
            const auto found = std::ranges::find_if(links, [&](const auto& link) {
                return link.mKind == ESM4::PathgridObjectKind::Door && link.mObject == state.mTarget;
            });
            return found != links.end() ? &*found : nullptr;
        }

        bool skipsLowProcess(const MWWorld::ESMStore& store, const ESM::FormKey& base)
        {
            if (const auto* creature = store.search<ESM4::Creature>(base))
                return (creature->mBaseConfig.tes4.flags & ESM4::Creature::TES4_NoLowLevelProc) != 0;
            if (const auto* npc = store.search<ESM4::Npc>(base))
                return (npc->mBaseConfig.tes4.flags & ESM4::Npc::TES4_NoLowLevelProc) != 0;
            return false;
        }

        bool hasAbstractPlacement(const ESM4::RuntimeActorAiState& actor)
        {
            return actor.mTier == ESM4::ProcessTier::Low && !actor.mCell.isNull()
                && actor.mLastValidCell == actor.mCell;
        }

        void useResidentPlacement(ESM4::RuntimeActorAiState& actor, const ESM4::RuntimeReferenceState& reference)
        {
            actor.mCell = reference.mCell;
            actor.mLastValidCell = reference.mCell;
            actor.mLastValidPosition = reference.mPosition;
        }

        bool packageActivationTarget(const MWWorld::Ptr& target)
        {
            return !target.isEmpty() && target.isInCell() && (target.getType() == ESM::REC_ACTI4
                || (target.getType() == ESM::REC_DOOR4 && !target.getCellRef().getTeleport()));
        }

        bool targetsPlayerBase(const MWWorld::World& world, const ESM4::PackageTarget& target)
        {
            return target.mKind == ESM4::PackageTargetKind::ObjectId && !target.mReferenceKey.isNull()
                && MWWorld::Game::getReferenceBaseKey(world, ESM::FormKey::dynamic("player", 1)) == target.mReferenceKey;
        }

        float findTargetRange(const ESM4::AIPackage& package, const MWWorld::Ptr& target)
        {
            // An NPC Find with no authored distance (for example a guard
            // relieving their partner) must finish before the bodies collide.
            if (package.mTargetData.mDistance == 0 && !target.isEmpty() && target.getClass().isNpc())
                return sDefaultNpcFindRange;
            return std::max(1.f, static_cast<float>(package.mTargetData.mDistance));
        }

        bool findsReferenceWithoutFixedLocation(const ESM4::AIPackage& package)
        {
            const auto& location = package.mLocationData;
            return package.mPackageType == ESM4::AIPackageType::Find
                && package.mTargetData.mKind == ESM4::PackageTargetKind::SpecificReference
                && (location.mKind == ESM4::PackageLocationKind::None
                    || (location.mKind == ESM4::PackageLocationKind::EditorLocation
                        && location.mReferenceKey.isNull() && location.mRadius == 0));
        }

        bool findsPlayerInCurrentCell(const ESM4::AIPackage& package)
        {
            return package.mPackageType == ESM4::AIPackageType::Find
                && package.mLocationData.mKind == ESM4::PackageLocationKind::CurrentLocation
                && package.mLocationData.mRadius == 0
                && package.mTargetData.mKind == ESM4::PackageTargetKind::SpecificReference
                && ESM4::runtimeReferenceKey(package.mTargetData.mReferenceKey) == ESM::FormKey::dynamic("player", 1);
        }

        std::optional<osg::Vec3f> escortDoorLanding(const MWWorld::ESMStore& store,
            const ESM::FormKeyResolver& resolver, const ESM4::AIPackage& package, const ESM::FormKey& cell)
        {
            const auto& location = package.mLocationData;
            if (package.mPackageType != ESM4::AIPackageType::Escort
                || location.mKind != ESM4::PackageLocationKind::NearReference || location.mRadius != 0)
                return std::nullopt;
            const auto* door = store.search<ESM4::Reference>(location.mReferenceKey);
            if (!door || door->mParentKey != cell || !store.search<ESM4::Door>(door->mBaseKey))
                return std::nullopt;
            const auto* opposite = store.search<ESM4::Reference>(resolver.toFormKey(door->mDoor.destDoor));
            if (!opposite || opposite->mDoor.destDoor != door->mId || !store.search<ESM4::Door>(opposite->mBaseKey))
                return std::nullopt;
            // A zero-radius escort to a load door ends on its walkable arrival side.
            return opposite->mDoor.destPos.asVec3();
        }

        bool searchesForCreatureGroup(const MWWorld::ESMStore& store, const ESM4::AIPackage& package)
        {
            if (package.mPackageType != ESM4::AIPackageType::Find
                || package.mTargetData.mKind != ESM4::PackageTargetKind::ObjectId
                || package.mTargetData.mDistance <= 1)
                return false;
            const auto* creature = store.search<ESM4::Creature>(package.mTargetData.mReferenceKey);
            return creature && !(creature->mFlags & ESM4::Rec_Deleted);
        }

        bool useIdleAtLocation(const ESM4::AIPackage& package)
        {
            return package.mPackageType == ESM4::AIPackageType::UseItemAt && package.mTargetData.isObjectType()
                && package.mTargetData.mObjectType == ESM4::PackageFilter::Unfiltered;
        }

        const ESM4::Spell* packageSelfWeakness(const MWWorld::ESMStore& store, const ESM4::AIPackage& package)
        {
            if (package.mPackageType != ESM4::AIPackageType::UseItemAt
                || package.mTargetData.mKind != ESM4::PackageTargetKind::ObjectId)
                return nullptr;
            const auto* spell = store.get<ESM4::Spell>().search(package.mTargetData.mReferenceKey);
            if (!spell || !MWWorld::resolveOblivionSelfFireWeakness(store, *spell))
                return nullptr;
            return spell;
        }

        bool packageCanUseItem(const MWWorld::ESMStore& store, const ESM4::AIPackage& pack,
            const ESM::RefId& id, const ESM4::InventoryItemDefinition& item)
        {
            if (pack.mTargetData.isObjectType() && !ESM4::packageObjectTypeMatches(
                    pack.mTargetData.mObjectType, static_cast<ESM::RecNameInts>(store.find(id))))
                return false;
            return item.mConsumable || item.mType == ESM4::InventoryItemType::Book;
        }

        bool wandersAtEditorLocation(const ESM4::AIPackage& package)
        {
            return package.mPackageType == ESM4::AIPackageType::Wander
                && package.mLocationData.mKind == ESM4::PackageLocationKind::EditorLocation
                && package.mLocationData.mReferenceKey.isNull();
        }

        bool wandersAtReference(const ESM4::AIPackage& package)
        {
            return package.mPackageType == ESM4::AIPackageType::Wander
                && package.mLocationData.mKind == ESM4::PackageLocationKind::NearReference
                && package.mLocationData.mRadius == 0;
        }

        bool wandersNearPositionMarker(const MWWorld::ESMStore& store, const ESM4::AIPackage& package)
        {
            const auto& location = package.mLocationData;
            if (package.mPackageType != ESM4::AIPackageType::Wander
                || location.mKind != ESM4::PackageLocationKind::NearReference || location.mRadius <= 0)
                return false;
            const auto* reference = store.search<ESM4::Reference>(location.mReferenceKey);
            const auto* marker = reference ? store.get<ESM4::Static>().search(reference->mBaseObj) : nullptr;
            return MWWorld::OblivionRole::classify(marker) != MWWorld::OblivionRole::Marker::Other;
        }

        bool wandersAtCurrentLocation(const ESM4::AIPackage& package)
        {
            return package.mPackageType == ESM4::AIPackageType::Wander
                && package.mLocationData.mKind == ESM4::PackageLocationKind::CurrentLocation;
        }

        void restrictWanderToReferenceRoom(const MWWorld::ESMStore& store, const ESM4::PackageLocation& location,
            const ESM4::PathgridGraph& graph, const osg::Vec3f& origin, std::vector<std::uint32_t>& candidates)
        {
            if (location.mKind != ESM4::PackageLocationKind::NearReference || candidates.empty())
                return;
            const auto* cell = store.get<ESM4::Cell>().search(graph.cellKey());
            if (!cell || cell->isExterior())
                return;
            const auto start = graph.nearestEnabledNode({origin.x(), origin.y(), origin.z()});
            if (!start)
                return;

            // A radius can overlap a walled-off passage with its own entrance.
            // Wander locally from the package reference within the interior.
            const auto& service = MWWorld::gamePathgrids(store);
            service.retainReachableNodes({graph.pathgridKey(), *start}, candidates);
        }

        bool returnsToEditorLocation(const ESM4::AIPackage& package)
        {
            return package.mPackageType == ESM4::AIPackageType::Travel
                && package.mLocationData.mKind == ESM4::PackageLocationKind::EditorLocation
                && package.mLocationData.mReferenceKey.isNull();
        }

        std::optional<float> travelMarkerHeading(const MWWorld::ESMStore& store, const ESM4::AIPackage& package)
        {
            const auto& location = package.mLocationData;
            if ((package.mPackageType != ESM4::AIPackageType::Travel && !useIdleAtLocation(package))
                || location.mKind != ESM4::PackageLocationKind::NearReference || location.mRadius != 0)
                return {};
            const auto* marker = store.search<ESM4::Reference>(location.mReferenceKey);
            const auto* base = marker ? store.get<ESM4::Static>().search(marker->mBaseObj) : nullptr;
            if (MWWorld::OblivionRole::classify(base) == MWWorld::OblivionRole::Marker::Heading)
                return marker->mPos.rot[2];
            return {};
        }

        const ESM4::Reference* escortDeliveryLocation(const MWWorld::ESMStore& store, const ESM4::AIPackage& package)
        {
            const auto& target = package.mTargetData;
            if (package.mPackageType != ESM4::AIPackageType::Escort
                || target.mKind != ESM4::PackageTargetKind::ObjectId || target.mDistance <= 0
                || package.mLocationData.mKind != ESM4::PackageLocationKind::NearReference)
                return nullptr;
            return store.search<ESM4::Reference>(package.mLocationData.mReferenceKey);
        }

        bool deliversToContainer(const MWWorld::ESMStore& store, const ESM4::AIPackage& package)
        {
            const auto* placed = escortDeliveryLocation(store, package);
            return placed && store.get<ESM4::Container>().search(placed->mBaseObj)
                && MWWorld::OblivionProfileServices::itemDefinition(
                    store, ESM::RefId(package.mTargetData.mReference)).has_value();
        }

        bool dropsIngredientAtMarker(const MWWorld::ESMStore& store, const ESM4::AIPackage& package)
        {
            const auto* placed = escortDeliveryLocation(store, package);
            const auto* marker = placed ? store.get<ESM4::Static>().search(placed->mBaseObj) : nullptr;
            const auto* ingredient = store.search<ESM4::Ingredient>(package.mTargetData.mReferenceKey);
            return ingredient && ingredient->mScriptId.isZeroOrUnset()
                && MWWorld::OblivionRole::classify(marker) != MWWorld::OblivionRole::Marker::Other;
        }

        bool carriesEscortDelivery(const MWWorld::ESMStore& store, const ESM4::AIPackage& package)
        {
            return deliversToContainer(store, package) || dropsIngredientAtMarker(store, package);
        }

        ESM4::ConditionValue residentItemCount(const MWWorld::World& world, const MWWorld::Ptr& owner,
            const ESM::FormKey& item)
        {
            const auto id = ESM::FormKeyResolver(world.getContentFiles()).toFormId(item);
            if (!id)
                return ESM4::ConditionValue::missing();
            const auto shared = MWWorld::OblivionProfileServices::sharedItemId(world.getStore(), ESM::RefId(*id));
            return ESM4::ConditionValue::value(
                MWWorld::oblivionInventoryItemCount(owner.getClass().getContainerStore(owner), shared));
        }

        void faceHeading(MWWorld::World& world, const MWWorld::Ptr& actor, float heading)
        {
            auto pose = actor.getRefData().getPosition();
            pose.rot[2] = heading;
            if (actor.getRefData().getBaseNode())
                world.rotateObject(actor, pose.asRotationVec3());
            else
                actor.getRefData().setPosition(pose);
        }

        bool sameCoordinateSpace(const MWWorld::ESMStore& store, const ESM::FormKey& left, const ESM::FormKey& right)
        {
            if (left == right)
                return !left.isNull();
            const auto* a = store.search<ESM4::Cell>(left);
            const auto* b = store.search<ESM4::Cell>(right);
            return a && b && a->isExterior() && b->isExterior()
                && !a->mParentKey.isNull() && a->mParentKey == b->mParentKey;
        }

        ESM::FormKey doorLandingCell(const MWWorld::ESMStore& store, const ESM::FormKey& markerCell,
            const osg::Vec3f& position)
        {
            const auto& cells = store.get<ESM4::Cell>();
            // The paired door identifies the worldspace. Its landing point
            // can sit across an exterior grid boundary from the door itself.
            if (const auto* cell = cells.search(markerCell); cell && cell->isExterior())
            {
                const auto location = ESM::positionToExteriorCellLocation(position.x(), position.y(), cell->mParent);
                if (location.mX != cell->mX || location.mY != cell->mY)
                    if (const auto* landing = cells.searchExterior(location))
                        return landing->mFormKey;
            }
            return markerCell;
        }

        bool reachedExteriorTravelRadius(const MWWorld::ESMStore& store, const ESM4::RuntimeActorAiState& state,
            const osg::Vec3f& position, float radius)
        {
            // A Travel radius can straddle exterior cells in the same worldspace.
            return state.mPackageType == ESM4::AIPackageType::Travel
                && (state.mPhase == ESM4::PackagePhase::Path || state.mPhase == ESM4::PackagePhase::Stalled)
                && radius > 0.f && state.mHasDestination && state.mCell != state.mDestinationCell
                && sameCoordinateSpace(store, state.mCell, state.mDestinationCell)
                && oblivionDestinationReached(state.mCell, position, state.mDestinationCell,
                    state.mDestinationPosition.asVec3(), sArrivalTolerance, state.mPackageType, radius, true);
        }

        ESM::FormKey mealItem(const MWWorld::World& world, const MWWorld::Ptr& holder, const ESM::FormKey& requested)
        {
            const ESM::FormKeyResolver resolver(world.getContentFiles());
            ESM::FormKey selected;
            for (const auto item : holder.getClass().getContainerStore(holder))
            {
                const auto id = MWWorld::OblivionProfileServices::nativeItemId(world.getStore(), item.getCellRef().getRefId());
                const auto* form = id.getIf<ESM::FormId>();
                if (!form || item.getCellRef().getCount() <= 0)
                    continue;
                const auto key = resolver.toFormKey(*form);
                if ((!requested.isNull() && key != requested) || (!selected.isNull() && !(key < selected)))
                    continue;
                const auto definition = MWWorld::OblivionProfileServices::itemDefinition(world.getStore(), id);
                if (definition && (definition->mFood || definition->mType == ESM4::InventoryItemType::Ingredient))
                    selected = key;
            }
            return selected;
        }

        bool canActivatePlacedObject(MWWorld::World& world,
            const MWWorld::Ptr& actor, const MWWorld::Ptr& target, float authoredReach = 0.f,
            bool allowExteriorBoundary = false)
        {
            if (!packageActivationTarget(target) || actor.isEmpty() || !actor.isInCell()
                || target.getCellRef().getCount() <= 0
                || !target.getRefData().isEnabled())
                return false;
            const bool sameCell = actor.getCell() == target.getCell();
            if (!sameCell && (!allowExteriorBoundary || !actor.getCell()->isExterior()
                    || !target.getCell()->isExterior()
                    || actor.getCell()->getCell()->getWorldSpace() != target.getCell()->getCell()->getWorldSpace()))
                return false;
            auto origin = actor.getRefData().getPosition().asVec3();
            // A hinged door can sit at chest height above its approach point.
            if (target.getType() == ESM::REC_DOOR4)
                origin.z() += world.getHalfExtents(actor).z();
            const float reach = std::max(world.getMaxActivationDistance(), authoredReach);
            const auto destination = target.getRefData().getPosition().asVec3();
            if ((destination - origin).length2() > reach * reach)
                return false;
            if (sameCell)
                return true;
            const auto* physics = MWWorld::Game::physics(world);
            if (!physics)
                return false;
            const osg::Vec3f height(0.f, 0.f, world.getHalfExtents(actor).z());
            const auto hit = physics->castRay(actor.getRefData().getPosition().asVec3() + height,
                destination + height, { actor }, {}, MWPhysics::CollisionType_World | MWPhysics::CollisionType_Door);
            return !hit.mHit || hit.mHitObject == target;
        }

        bool canReachFindContainer(const MWWorld::Ptr& actor, const MWWorld::Ptr& target,
            const MWPhysics::PhysicsSystem& physics, float reach)
        {
            if (target.isEmpty() || target.getType() != ESM::REC_CONT4 || target.getCellRef().getCount() <= 0
                || !target.getRefData().isEnabled() || actor.getCell() != target.getCell())
                return false;
            const auto position = actor.getRefData().getPosition().asVec3();
            const auto destination = target.getRefData().getPosition().asVec3();
            if ((position - destination).length2() > reach * reach)
                return false;
            const auto from = position + osg::Vec3f(0.f, 0.f, physics.getHalfExtents(actor).z());
            const auto hit = physics.castRay(from, destination, { actor }, {},
                MWPhysics::CollisionType_World | MWPhysics::CollisionType_Door);
            return !hit.mHit || hit.mHitObject == target;
        }

        bool reevaluateStalledPackage(const ESM4::RuntimeActorAiState& state, const ESM4::AIPackage* package)
        {
            return state.mPhase == ESM4::PackagePhase::Stalled && package
                && !package->mPackageFlags.has(ESM4::PackageFlag::MustComplete);
        }

        bool waitingForPackageAction(const ESM4::RuntimeActorAiState& state)
        {
            return state.mPhase == ESM4::PackagePhase::Wait || state.mPhase == ESM4::PackagePhase::WaitingForM16Action
                || (state.mPhase == ESM4::PackagePhase::ReadyForDialogue
                    && state.mPackageType == ESM4::AIPackageType::Wander);
        }

        bool stageSensitiveAction(const ESM4::RuntimeActorAiState& state)
        {
            return waitingForPackageAction(state) || state.mPackageType == ESM4::AIPackageType::FleeNotCombat;
        }

        bool canReevaluateAfterStage(const ESM4::RuntimeActorAiState& state, const ESM4::AIPackage* package)
        {
            if (!package)
                return false;
            if (package->mPackageFlags.has(ESM4::PackageFlag::MustComplete))
            {
                // Older frames could retire the greeting while its menu was
                // still open, clearing the runtime target before the result.
                return state.mPackageType == ESM4::AIPackageType::Ambush && state.mPhase == ESM4::PackagePhase::Wait
                    && state.mTarget.isNull() && ESM4::runtimeReferenceKey(package->mTargetData.mReferenceKey)
                        == ESM::FormKey::dynamic("player", 1);
            }
            return waitingForPackageAction(state)
                || ((state.mPackageType == ESM4::AIPackageType::Travel
                        || state.mPackageType == ESM4::AIPackageType::FleeNotCombat)
                    && !package->mPackageFlags.has(ESM4::PackageFlag::MustReachLocation));
        }

        void retireCompletedScriptFindOrTravel(
            ESM4::RuntimeActorAiState& state, std::optional<ESM4::PackageCandidate>& overridePackage)
        {
            // A completed scripted Find or Travel no longer supersedes the actor's authored packages.
            if (state.mPhase == ESM4::PackagePhase::Complete && state.mSource == ESM4::PackageSource::Script
                && (state.mPackageType == ESM4::AIPackageType::Find || state.mPackageType == ESM4::AIPackageType::Travel)
                && state.mScriptPackage.isContent()
                && state.mPackage == state.mScriptPackage)
            {
                state.mScriptPackage = {};
                overridePackage.reset();
            }
        }

        bool reevaluateWaitingAmbush(const ESM4::RuntimeActorAiState& state, const ESM4::AIPackage* package)
        {
            return package && state.mPackageType == ESM4::AIPackageType::Ambush
                && !package->mPackageFlags.has(ESM4::PackageFlag::MustComplete)
                && (state.mPhase == ESM4::PackagePhase::Wait
                    || state.mPhase == ESM4::PackagePhase::ReadyForM15Combat
                    || state.mPhase == ESM4::PackagePhase::ReadyForDialogue);
        }

        bool reevaluateFollowContext(const ESM4::AIPackage* package)
        {
            return package && package->mPackageType == ESM4::AIPackageType::Follow
                && !package->mPackageFlags.has(ESM4::PackageFlag::MustComplete);
        }

        bool nativeActor(const MWWorld::ConstPtr& ptr)
        {
            if (ptr.isEmpty())
                return false;
            const unsigned type = ptr.getClass().getType();
            return type == ESM::REC_NPC_4 || type == ESM::REC_CREA4;
        }

        std::int32_t nativeFactionRankDifference(MWWorld::World& world, const ESM::FormKey& actor,
            const ESM::FormKey& faction, const ESM::FormKey& other)
        {
            // The difference is relative to the calling actor.
            const auto first = MWWorld::Game::getFactionRank(world, actor, faction);
            const auto second = MWWorld::Game::getFactionRank(world, ESM4::runtimeReferenceKey(other), faction);
            return first == -1 || second == -1 ? 0 : int(first) - int(second);
        }

        ESM::RefId nativeClassId(MWWorld::World& world, const MWWorld::Ptr& actor,
            const ESM::FormKey& base)
        {
            if (!actor.isEmpty() && actor == world.getPlayerPtr())
                return actor.get<ESM::NPC>()->mBase->mClass;
            const ESM4::Npc* npc = !actor.isEmpty() && actor.getType() == ESM::REC_NPC_4
                ? actor.get<ESM4::Npc>()->mBase : world.getStore().search<ESM4::Npc>(base);
            if (!npc)
                return {};
            if (const auto* combat = MWMechanics::combatService(world))
                if (const auto* saved = combat->findActorBase(npc->mFormKey); saved && saved->mClass)
                    if (const auto* cls = world.getStore().search<ESM4::Class>(*saved->mClass))
                        return ESM::RefId(cls->mId);
            return ESM::RefId(npc->mClass);
        }

        bool nativeHasDisease(MWWorld::World& world, const ESM::FormKey& actor, const ESM::FormKey& base)
        {
            if (const auto* combat = MWMechanics::combatService(world))
                if (const auto* values = combat->findActorValues(actor); values && values->mPassiveAbilities)
                    return std::any_of(values->mPassiveAbilities->begin(), values->mPassiveAbilities->end(),
                        [](const auto& spell) { return spell.mSpellType == 1; });
            const auto& store = world.getStore();
            const ESM::FormKeyResolver resolver(world.getContentFiles());
            const auto disease = [&](ESM::FormId id) {
                const auto* spell = store.search<ESM4::Spell>(resolver.toFormKey(id));
                return spell && spell->mData && spell->mData->mType == ESM4::SpellData::Disease;
            };
            if (const auto* npc = store.search<ESM4::Npc>(base))
                return std::any_of(npc->mSpell.begin(), npc->mSpell.end(), disease);
            if (const auto* creature = store.search<ESM4::Creature>(base))
                return std::any_of(creature->mSpell.begin(), creature->mSpell.end(), disease);
            return false;
        }

        std::optional<bool> nativeNpcFemale(MWWorld::World& world, const MWWorld::Ptr& actor,
            const ESM::FormKey& base)
        {
            if (!actor.isEmpty() && actor == world.getPlayerPtr())
                return !actor.get<ESM::NPC>()->mBase->isMale();
            const ESM4::Npc* npc = !actor.isEmpty() && actor.getType() == ESM::REC_NPC_4
                ? actor.get<ESM4::Npc>()->mBase : world.getStore().search<ESM4::Npc>(base);
            if (!npc) return std::nullopt;
            return (npc->mBaseConfig.tes4.flags & ESM4::Npc::TES4_Female) != 0;
        }

        std::optional<ESM::FormKey> nativeNpcRace(MWWorld::World& world, const MWWorld::Ptr& actor,
            const ESM::FormKey& base)
        {
            const ESM::FormKeyResolver resolver(world.getContentFiles());
            if (!actor.isEmpty() && actor == world.getPlayerPtr())
            {
                const auto& race = actor.get<ESM::NPC>()->mBase->mRace;
                if (race.empty()) return ESM::FormKey{};
                const auto* id = race.getIf<ESM::FormId>();
                return id ? std::optional(resolver.toFormKey(*id)) : std::nullopt;
            }
            const ESM4::Npc* npc = !actor.isEmpty() && actor.getType() == ESM::REC_NPC_4
                ? actor.get<ESM4::Npc>()->mBase : world.getStore().search<ESM4::Npc>(base);
            return npc ? std::optional(resolver.toFormKey(npc->mRace)) : std::nullopt;
        }

        ESM4::ConditionValue nativePlayerSexCondition(MWWorld::World& world, std::int32_t sex)
        {
            const auto player = world.getPlayerPtr();
            if (player.isEmpty()) return ESM4::ConditionValue::missing();
            const bool male = player.get<ESM::NPC>()->mBase->isMale();
            return ESM4::ConditionValue::value(sex == (male ? 0 : 1) ? 1.0 : 0.0);
        }

        ESM4::ConditionValue nativePlayerRaceCondition(MWWorld::World& world, const ESM::FormKey& expected)
        {
            const auto player = world.getPlayerPtr();
            if (player.isEmpty()) return ESM4::ConditionValue::missing();
            return ESM4::ConditionValue::value(!expected.isNull()
                && nativeNpcRace(world, player, {}) == expected ? 1.0 : 0.0);
        }

        ESM4::ConditionValue nativePlayerBirthsignCondition(MWWorld::World& world, const ESM::FormKey& expected)
        {
            const auto& chosen = world.getPlayer().getBirthSign();
            const auto* sign = world.getStore().search<ESM4::BirthSign>(expected);
            const auto* id = chosen.getIf<ESM::FormId>();
            return ESM4::ConditionValue::value(sign && !(sign->mFlags & ESM4::Rec_Deleted) && id
                && ESM::FormKeyResolver(world.getContentFiles()).toFormKey(*id) == expected ? 1.0 : 0.0);
        }

        bool nativeIsGuard(MWWorld::World& world, const MWWorld::Ptr& actor, const ESM::FormKey& base)
        {
            const auto actual = nativeClassId(world, actor, base);
            const auto* id = actual.getIf<ESM::FormId>();
            const auto* cls = id ? world.getStore().search<ESM4::Class>(
                ESM::FormKeyResolver(world.getContentFiles()).toFormKey(*id)) : nullptr;
            return cls && (cls->mData.mFlags & 2u) != 0;
        }

        ESM4::ConditionValue nativeTrespassCondition(MWWorld::World& world, const MWWorld::Ptr& actor,
            const ESM::FormKey& baseKey, const ESM::FormKey& cellKey)
        {
            const auto result = MWWorld::oblivionActorTrespassing(world, actor, baseKey, cellKey);
            return result ? ESM4::ConditionValue::value(*result ? 1.0 : 0.0) : ESM4::ConditionValue::missing();
        }

        ESM4::ConditionValue nativeOwnedCellCondition(MWWorld::World& world, const MWWorld::Ptr& actor)
        {
            if (actor.isEmpty())
                return ESM4::ConditionValue::missing();
            if (!actor.getClass().isActor() || !actor.isInCell())
                return ESM4::ConditionValue::value(0.0);
            try
            {
                return ESM4::ConditionValue::value(MWWorld::oblivionActorHasCellOwnershipClaim(
                    world, actor, *actor.getCell()) ? 1.0 : 0.0);
            }
            catch (const std::invalid_argument&)
            {
                return ESM4::ConditionValue::unsupported();
            }
        }

        float distanceSquared(const osg::Vec3f& left, const osg::Vec3f& right)
        {
            return (left - right).length2();
        }

        float distanceToSegmentSquared(const osg::Vec3f& point, const osg::Vec3f& start, const osg::Vec3f& end)
        {
            const osg::Vec3f segment = end - start;
            const float lengthSquared = segment.length2();
            if (lengthSquared <= 0.f)
                return distanceSquared(point, start);
            const osg::Vec3f offset = point - start;
            const float projection = std::clamp(
                (offset.x() * segment.x() + offset.y() * segment.y() + offset.z() * segment.z()) / lengthSquared,
                0.f, 1.f);
            return distanceSquared(point, start + segment * projection);
        }

        MWWorld::Ptr findBlockingOblivionDoor(const MWWorld::Ptr& actor, const MWPhysics::PhysicsSystem& physics,
            const osg::Vec3f& destination, float maximumDistance, const MWWorld::Ptr& traversedDoor)
        {
            const osg::Vec3f position = actor.getRefData().getPosition().asVec3();
            osg::Vec3f direction(destination.x() - position.x(), destination.y() - position.y(), 0.f);
            const float distance = direction.normalize();
            if (distance <= 0.f)
                return {};

            const osg::Vec3f from = position + osg::Vec3f(0.f, 0.f, 32.f);
            std::vector<MWWorld::ConstPtr> ignore{ actor };
            if (!traversedDoor.isEmpty())
                ignore.push_back(traversedDoor);
            const auto hit = physics.castRay(from,
                from + direction * std::min(distance, maximumDistance), ignore, {},
                MWPhysics::CollisionType_World | MWPhysics::CollisionType_Door);
            const MWWorld::Ptr door = hit.mHitObject;
            if (!hit.mHit || door.isEmpty() || door.getClass().getType() != ESM::REC_DOOR4
                || !door.getRefData().isEnabled() || door.mRef->isDeleted()
                || door.getCellRef().getTeleport()
                || door.getClass().getDoorState(door) != MWWorld::DoorState::Idle)
                return {};
            return door;
        }

        MWWorld::Ptr mutablePtr(const MWWorld::ConstPtr& ptr)
        {
            return MWWorld::Ptr(const_cast<MWWorld::LiveCellRefBase*>(ptr.mRef),
                const_cast<MWWorld::CellStore*>(ptr.mCell));
        }

        float wrapAngle(float angle)
        {
            while (angle > osg::PIf)
                angle -= 2.f * osg::PIf;
            while (angle < -osg::PIf)
                angle += 2.f * osg::PIf;
            return angle;
        }

        std::string jsonQuote(std::string_view value)
        {
            std::string result;
            result.reserve(value.size() + 2);
            result.push_back('"');
            for (const unsigned char character : value)
            {
                switch (character)
                {
                    case '"':
                        result += "\\\"";
                        break;
                    case '\\':
                        result += "\\\\";
                        break;
                    case '\n':
                        result += "\\n";
                        break;
                    case '\r':
                        result += "\\r";
                        break;
                    case '\t':
                        result += "\\t";
                        break;
                    default:
                        if (character < 0x20)
                            result += "?";
                        else
                            result.push_back(static_cast<char>(character));
                        break;
                }
            }
            result.push_back('"');
            return result;
        }

        ESM4::PackagePhaseState toPhaseState(
            const ESM4::RuntimeActorAiState& state, const ESM4::AIPackage* current = nullptr)
        {
            ESM4::PackagePhaseState result;
            result.mActor = state.mActor;
            result.mBase = state.mBase;
            result.mPackage = state.mPackage;
            result.mTarget = state.mTarget;
            result.mCell = state.mCell;
            result.mPathgrid = state.mPathgrid;
            result.mDoor = state.mDoor;
            result.mSource = state.mSource;
            result.mPackageType = state.mPackageType;
            result.mProcedure = state.mProcedure;
            result.mPhase = state.mPhase;
            result.mTier = state.mTier;
            result.mBoundary = state.mBoundary;
            result.mListIndex = state.mListIndex;
            result.mSelectionGeneration = state.mSelectionGeneration;
            result.mRouteGeneration = state.mRouteGeneration;
            result.mTransitionGeneration = state.mTransitionGeneration;
            result.mPathNode = state.mPathNode;
            result.mRepathAttempts = state.mRepathAttempts;
            result.mActionTimer = state.mActionTimer;
            result.mDurationRemaining = state.mDurationRemaining;
            result.mNoProgressSeconds = state.mNoProgressSeconds;
            result.mRestrained = state.mRestrained;
            result.mActionReserved = state.mActionReserved;
            // A merchant's Travel package opens the shop on arrival and
            // runs until the end of its service hours.
            result.mWaitAtServiceLocation = state.mPackageType == ESM4::AIPackageType::Travel
                && state.mSource == ESM4::PackageSource::Base && state.mScheduleWindow && current
                && current->mPackageFlags.has(ESM4::PackageFlag::OffersServices);
            result.mInterruptionReason = state.mInterruptionReason;
            return result;
        }

        void fromPhaseState(ESM4::RuntimeActorAiState& state, const ESM4::PackagePhaseState& phase)
        {
            state.mPackage = phase.mPackage;
            state.mTarget = phase.mTarget;
            state.mCell = phase.mCell;
            state.mPathgrid = phase.mPathgrid;
            state.mDoor = phase.mDoor;
            state.mSource = phase.mSource;
            state.mPackageType = phase.mPackageType;
            state.mProcedure = phase.mProcedure;
            state.mPhase = phase.mPhase;
            state.mTier = phase.mTier;
            state.mBoundary = phase.mBoundary;
            state.mListIndex = phase.mListIndex;
            state.mSelectionGeneration = phase.mSelectionGeneration;
            state.mRouteGeneration = phase.mRouteGeneration;
            state.mTransitionGeneration = phase.mTransitionGeneration;
            state.mPathNode = phase.mPathNode;
            state.mRepathAttempts = phase.mRepathAttempts;
            state.mActionTimer = phase.mActionTimer;
            state.mDurationRemaining = phase.mDurationRemaining;
            state.mNoProgressSeconds = phase.mNoProgressSeconds;
            state.mRestrained = phase.mRestrained;
            state.mActionReserved = phase.mActionReserved;
            state.mInterruptionReason = phase.mInterruptionReason;
        }

        ESM4::ConditionValue value(double number)
        {
            return std::isfinite(number) ? ESM4::ConditionValue::value(number)
                                         : ESM4::ConditionValue::missing();
        }

        const std::array<ESM::RefId, ESM4::AV::SkillCount>& actorValueSkills()
        {
            static const std::array<ESM::RefId, ESM4::AV::SkillCount> skills = {
                ESM::Skill::Armorer,
                ESM::Skill::Athletics,
                ESM::Skill::LongBlade,
                ESM::Skill::Block,
                ESM::Skill::BluntWeapon,
                ESM::Skill::HandToHand,
                ESM::Skill::HeavyArmor,
                ESM::Skill::Alchemy,
                ESM::Skill::Alteration,
                ESM::Skill::Conjuration,
                ESM::Skill::Destruction,
                ESM::Skill::Illusion,
                ESM::Skill::Mysticism,
                ESM::Skill::Restoration,
                ESM::Skill::Acrobatics,
                ESM::Skill::LightArmor,
                ESM::Skill::Marksman,
                ESM::Skill::Mercantile,
                ESM::Skill::Security,
                ESM::Skill::Sneak,
                ESM::Skill::Speechcraft,
            };
            return skills;
        }
    }

    struct OblivionAiService::RetainedRuntime::Data
    {
        OblivionAiService* mOwner;
        std::map<ESM::FormKey, LiveActor> mActors;
        OblivionPackageDoneQueue mEvents;
        std::map<ESM::FormKey, bool> mPackageWaiting;
        decltype(OblivionAiService::mDetectionVectors) mDetection;
        std::uint64_t mNextGeneration = 1;
        std::optional<ESM4::CalendarInstant> mSimulationNow;
        const std::uint64_t mExpectedGeneration;
        bool mDetached = false;
        bool mRetainedSelected = false;

        explicit Data(OblivionAiService& owner)
            : mOwner(&owner)
            , mExpectedGeneration(owner.mNextEvaluationGeneration)
        {
            owner.seedActors(mActors);
        }

        void swap(OblivionAiService& owner) noexcept
        {
            owner.mDoorRegionIndexValid = false;
            mActors.swap(owner.mActors);
            mPackageWaiting.swap(owner.mPackageWaiting);
            mDetection.swap(owner.mDetectionVectors);
            mEvents.mPending.swap(owner.mPendingPackageDone.mPending);
            std::swap(mEvents.mEpoch, owner.mPendingPackageDone.mEpoch);
            std::swap(mNextGeneration, owner.mNextEvaluationGeneration);
            std::swap(mSimulationNow, owner.mSimulationNow);
        }
    };

    void OblivionAiService::requireMutableRuntime() const
    {
        if (mRetainedRuntime && !mRetainedRuntime->mDetached)
            throw std::logic_error("Native AI runtime is retained but not detached");
    }

    OblivionAiService::RetainedRuntime::RetainedRuntime(std::unique_ptr<Data> data)
        : mData(std::move(data))
    {
    }
    OblivionAiService::RetainedRuntime::~RetainedRuntime() { restore(); }
    OblivionAiService::RetainedRuntime::RetainedRuntime(RetainedRuntime&&) noexcept = default;
    OblivionAiService::RetainedRuntime&
    OblivionAiService::RetainedRuntime::operator=(RetainedRuntime&& other) noexcept
    {
        if (this != &other)
        {
            restore();
            mData = std::move(other.mData);
        }
        return *this;
    }

    OblivionAiService::RetainedRuntime OblivionAiService::retainRuntime()
    {
        if (mRetainedRuntime)
            throw std::logic_error("Native AI runtime is already retained");
        if (mPendingPackageDone.mDispatching || mSimulationNow)
            throw std::logic_error("Native AI dispatch or simulation is active");
        auto data = std::make_unique<RetainedRuntime::Data>(*this);
        mRetainedRuntime = data.get();
        return RetainedRuntime(std::move(data));
    }

    bool OblivionAiService::RetainedRuntime::detach() noexcept
    {
        if (!mData || !mData->mOwner || mData->mDetached)
            return false;
        auto& owner = *mData->mOwner;
        if (owner.mPendingPackageDone.mDispatching || owner.mSimulationNow
            || owner.mNextEvaluationGeneration != mData->mExpectedGeneration)
            return false;
        mData->swap(owner);
        mData->mDetached = true;
        return true;
    }

    bool OblivionAiService::RetainedRuntime::exchange() noexcept
    {
        if (!mData || !mData->mOwner || !mData->mDetached)
            return false;
        auto& owner = *mData->mOwner;
        if (owner.mPendingPackageDone.mDispatching || owner.mSimulationNow)
            return false;
        mData->swap(owner);
        mData->mRetainedSelected = !mData->mRetainedSelected;
        return true;
    }

    bool OblivionAiService::RetainedRuntime::restore() noexcept
    {
        if (!mData || !mData->mOwner)
            return false;
        if (mData->mDetached && !mData->mRetainedSelected)
            mData->swap(*mData->mOwner);
        mData->mOwner->mRetainedRuntime = nullptr;
        mData.reset();
        return true;
    }

    void OblivionAiService::RetainedRuntime::discard() noexcept
    {
        if (!mData || !mData->mOwner)
            return;
        if (!mData->mDetached)
        {
            restore();
            return;
        }
        if (mData->mRetainedSelected)
            mData->swap(*mData->mOwner);
        mData->mOwner->mRetainedRuntime = nullptr;
        mData.reset();
    }

    OblivionAiService::OblivionAiService(MWWorld::World& world)
        : mWorld(world)
    {
        if (const char* eventPath = std::getenv("OPENMW_OBLIVION_AI_EVENTS"); eventPath != nullptr
            && *eventPath != '\0')
        {
            mEventStream.open(eventPath, std::ios::out | std::ios::trunc);
            if (!mEventStream)
                Log(Debug::Error) << "Unable to open OPENMW_OBLIVION_AI_EVENTS file " << eventPath;
        }
        if (const char* seed = std::getenv("OPENMW_OBLIVION_AI_SEED"); seed != nullptr && *seed != '\0')
        {
            char* end = nullptr;
            const unsigned long long parsed = std::strtoull(seed, &end, 10);
            if (end != seed && *end == '\0' && parsed != 0)
                mNextEvaluationGeneration = static_cast<std::uint64_t>(parsed);
            else
                Log(Debug::Warning) << "Ignoring invalid OPENMW_OBLIVION_AI_SEED value " << seed;
        }
        seedActors();
        buildUnloadedLocationIndex();
    }

    OblivionAiService::~OblivionAiService()
    {
        if (mRetainedRuntime)
            mRetainedRuntime->mOwner = nullptr;
        flushDiagnosticCounters();
    }

    void OblivionAiService::flushDiagnosticCounters()
    {
        if (!mEventStream)
            return;
        for (const auto& [key, count] : mDiagnosticCounters)
        {
            mEventStream << "{\"event\":\"diagnostic-summary\",\"key\":" << jsonQuote(key)
                         << ",\"count\":" << count << "}\n";
        }
        mEventStream.flush();
        mDiagnosticCounters.clear();
    }

    void OblivionAiService::clear()
    {
        requireMutableRuntime();
        for (auto& [_, live] : mActors)
            releasePhysicalDoorCollision(loadedPtrFor(live.mState.mActor), live);
        mPendingPackageDone.restore({});
        mActors.clear();
        mPackageWaiting.clear();
        mDoorRegionIndexValid = false;
        mDetectionVectors.clear();
        flushDiagnosticCounters();
        mNextEvaluationGeneration = 1;
        seedActors();
    }

    bool OblivionAiService::handles(const MWWorld::ConstPtr& actor) const
    {
        return nativeActor(actor) || (!actor.isEmpty() && actor == mWorld.getPlayerConstPtr());
    }

    ESM::FormKey OblivionAiService::actorKey(const MWWorld::ConstPtr& actor) const
    {
        if (actor.isEmpty())
            return {};
        if (actor == mWorld.getPlayerConstPtr())
            return ESM::FormKey::dynamic("player", 1);
        return actor.getCellRef().getFormKey();
    }

    ESM::FormKey OblivionAiService::baseKey(const MWWorld::ConstPtr& actor) const
    {
        if (actor.isEmpty())
            return {};
        if (actor == mWorld.getPlayerConstPtr())
            return ESM::FormKey::dynamic("player-base", 1);
        if (actor.getClass().getType() == ESM::REC_NPC_4)
        {
            const auto* ref = actor.get<ESM4::Npc>();
            return ref != nullptr && ref->mBase != nullptr ? ref->mBase->mFormKey : ESM::FormKey{};
        }
        if (actor.getClass().getType() == ESM::REC_CREA4)
        {
            const auto* ref = actor.get<ESM4::Creature>();
            return ref != nullptr && ref->mBase != nullptr ? ref->mBase->mFormKey : ESM::FormKey{};
        }
        return {};
    }

    ESM::FormKey OblivionAiService::cellKey(const MWWorld::ConstPtr& actor) const
    {
        if (actor.isEmpty() || !actor.isInCell())
            return {};
        if (actor == mWorld.getPlayerConstPtr() && actor.getCell()->isExterior())
        {
            // The player is backed by the legacy ESM3 NPC projection even in
            // an Oblivion world. Its CellStore may therefore be the
            // persistent/player group rather than the native ESM4 exterior
            // cell containing the current global position. Use the native
            // worldspace and spatial coordinates as the stable identity.
            const ESM::ExteriorCellLocation location = ESM::positionToExteriorCellLocation(
                actor.getRefData().getPosition().pos[0], actor.getRefData().getPosition().pos[1],
                actor.getCell()->getCell()->getWorldSpace());
            if (const ESM4::Cell* cell = mWorld.getStore().get<ESM4::Cell>().searchExterior(location))
                return cell->mFormKey;
        }
        if (const ESM::FormId* id = actor.getCell()->getCell()->getId().getIf<ESM::FormId>())
            return ESM::FormKeyResolver(mWorld.getContentFiles()).toFormKey(*id);
        if (actor.getCell()->getCell()->isEsm4())
            return actor.getCell()->getCell()->getEsm4().mFormKey;
        return {};
    }

    MWWorld::Ptr OblivionAiService::loadedActivatorFor(const ESM::FormKey& key) const
    {
        // Inventory actions carry book, food or equipment bases here. Reject
        // those before looking through resident cells for a placed instance.
        if (!key.isDynamic())
        {
            const auto* ref = mWorld.getStore().search<ESM4::Reference>(key);
            const auto& base = ref ? ref->mBaseKey : key;
            if (!mWorld.getStore().search<ESM4::Activator>(base)
                && !(ref && ref->mDoor.destDoor.isZeroOrUnset() && mWorld.getStore().search<ESM4::Door>(base)))
                return {};
        }
        const auto ptr = loadedPtrFor(key);
        return packageActivationTarget(ptr) ? ptr : MWWorld::Ptr{};
    }

    MWWorld::Ptr OblivionAiService::loadedPtrFor(const ESM::FormKey& key) const
    {
        if (key.isNull())
            return {};
        if (ESM4::runtimeReferenceKey(key) == ESM::FormKey::dynamic("player", 1))
            return mWorld.getPlayerPtr();

        if (key.isDynamic())
            return mWorld.getWorldModel().getDynamicNativePtr(key);

        // Native actor records carry the same RefNum that the world model
        // registers for resident references. Resolve those through the
        // registry first; scanning every resident cell for every actor would
        // make the low-process pass quadratic in a content-sized world.
        if (const ESM4::ActorCharacter* reference = mWorld.getStore().get<ESM4::ActorCharacter>().search(key))
            return mWorld.getWorldModel().getPtr(reference->mId);
        if (const ESM4::ActorCreature* reference = mWorld.getStore().get<ESM4::ActorCreature>().search(key))
            return mWorld.getWorldModel().getPtr(reference->mId);
        if (const ESM4::Reference* reference = mWorld.getStore().get<ESM4::Reference>().search(key))
            return mWorld.getWorldModel().getPtr(reference->mId);

        const ESM::FormKeyResolver resolver(mWorld.getContentFiles());
        const std::optional<ESM::FormId> id = resolver.toFormId(key);
        if (!id)
            return {};

        // CellStore::getPtr intentionally loads an unloaded/preloaded cell.
        // This helper is used by the per-frame scheduler to distinguish high
        // process actors from state-only actors, so allowing that side effect
        // would turn one frame into a scan/load of the entire world. Search
        // only stores that are already resident; ptrFor() remains the explicit
        // force-load path for a destination or an interaction target.
        MWWorld::Ptr result;
        mWorld.getWorldModel().forEachLoadedCellStore([&](MWWorld::CellStore& cell) {
            if (!result.isEmpty() || cell.getState() != MWWorld::CellStore::State_Loaded)
                return;
            result = cell.search(ESM::RefId(*id));
        });
        return result;
    }

    void OblivionAiService::ensureDoorRegionIndex()
    {
        if (mDoorQueryBatch && mDoorRegionIndexValid) return;
        const auto& service = MWWorld::gamePathgrids(mWorld.getStore());
        if (mDoorRegionIndexValid && std::equal(service.graphs().begin(), service.graphs().end(),
                mDoorGraphGenerations.begin(), mDoorGraphGenerations.end(),
                [](const auto& graph, const auto& saved) {
                    return graph.first == saved.first && graph.second.generation() == saved.second;
                }))
            return;
        mDoorRegionIndexValid = false;
        mDoorGraphGenerations.clear();
        mDoorNodeRegions.clear();
        mDoorRegions.clear();
        mDoorEndpoints.clear();
        const auto invalid = std::numeric_limits<std::size_t>::max();
        std::map<ESM::FormKey, std::size_t> offsets;
        std::vector<ESM4::PathgridNodeKey> nodes;
        std::vector<bool> enabled;
        for (const auto& [key, graph] : service.graphs())
        {
            mDoorGraphGenerations.emplace(key, graph.generation());
            offsets.emplace(key, nodes.size());
            mDoorNodeRegions[key].resize(graph.nodeCount(), invalid);
            for (std::uint32_t i = 0; i < graph.nodeCount(); ++i)
            {
                nodes.push_back({key, i});
                enabled.push_back(graph.isEnabled(i));
            }
        }
        std::vector<std::vector<std::size_t>> outgoing(nodes.size()), incoming(nodes.size());
        const auto addEdge = [&](std::size_t from, std::size_t to) {
            if (enabled[from] && enabled[to])
            {
                outgoing[from].push_back(to);
                incoming[to].push_back(from);
            }
        };
        for (const auto& [key, graph] : service.graphs())
        {
            const auto offset = offsets.at(key);
            for (const auto& [from, to] : graph.localEdges())
                addEdge(offset + from, offset + to);
            for (const auto& link : graph.foreignLinks())
            {
                if (link.mAmbiguous || !link.mDestination) continue;
                const auto* destination = service.graph(link.mDestination->mPathgrid);
                if (!destination || !destination->contains(link.mDestination->mNode)) continue;
                // PGRL door edges still require live authorization/activation.
                // Only walking edges belong in a zero-teleport region.
                const bool needsDoor = std::any_of(graph.objectLinks().begin(), graph.objectLinks().end(),
                    [&](const auto& object) {
                        return object.mKind == ESM4::PathgridObjectKind::Door
                            && std::find(object.mNodes.begin(), object.mNodes.end(), link.mSourceNode)
                                != object.mNodes.end();
                    });
                if (!needsDoor)
                    addEdge(offset + link.mSourceNode,
                        offsets.at(link.mDestination->mPathgrid) + link.mDestination->mNode);
            }
        }
        // Iterative Kosaraju keeps one-way edges directed and avoids recursion
        // through a content-sized exterior network. The condensation graph is
        // derived only from enabled native nodes, never from saved actor poses.
        std::vector<bool> visited(nodes.size(), false);
        std::vector<std::size_t> order;
        std::vector<std::pair<std::size_t, std::size_t>> stack;
        for (std::size_t root = 0; root < nodes.size(); ++root)
        {
            if (!enabled[root] || visited[root]) continue;
            visited[root] = true;
            stack.emplace_back(root, 0);
            while (!stack.empty())
            {
                auto& [node, next] = stack.back();
                if (next == outgoing[node].size())
                {
                    order.push_back(node);
                    stack.pop_back();
                    continue;
                }
                const auto to = outgoing[node][next++];
                if (!visited[to])
                {
                    visited[to] = true;
                    stack.emplace_back(to, 0);
                }
            }
        }
        std::vector<std::size_t> regions(nodes.size(), invalid), pending;
        for (auto it = order.rbegin(); it != order.rend(); ++it)
        {
            if (regions[*it] != invalid) continue;
            const auto region = mDoorRegions.size();
            mDoorRegions.emplace_back();
            regions[*it] = region;
            pending.push_back(*it);
            while (!pending.empty())
            {
                const auto node = pending.back(); pending.pop_back();
                mDoorNodeRegions.at(nodes[node].mPathgrid)[nodes[node].mNode] = region;
                for (const auto from : incoming[node])
                    if (regions[from] == invalid)
                    {
                        regions[from] = region;
                        pending.push_back(from);
                    }
            }
        }
        for (std::size_t from = 0; from < nodes.size(); ++from)
            for (const auto to : outgoing[from])
                if (regions[from] != regions[to])
                {
                    mDoorRegions[regions[from]].mOutgoingWalk.push_back(regions[to]);
                    mDoorRegions[regions[to]].mIncomingWalk.push_back(regions[from]);
                }
        for (auto& region : mDoorRegions)
            for (auto* edges : {&region.mIncomingWalk, &region.mOutgoingWalk})
            {
                std::sort(edges->begin(), edges->end());
                edges->erase(std::unique(edges->begin(), edges->end()), edges->end());
            }
        mDoorEndpoints.resize(mUnloadedLocations.size());
        for (std::size_t i = 0; i < mUnloadedLocations.size(); ++i)
        {
            const auto& door = mUnloadedLocations[i];
            if (door.mType != ESM::REC_DOOR4 || door.mTeleportDoor.isNull()) continue;
            const auto marker = mUnloadedLocationByReference.find(door.mTeleportDoor);
            if (marker == mUnloadedLocationByReference.end()) continue;
            const auto* source = service.graphForCell(door.mCell);
            const auto* destination = service.graphForCell(
                doorLandingCell(mWorld.getStore(), mUnloadedLocations[marker->second].mCell, door.mTeleportPosition));
            if (!source || !destination) continue;
            const auto from = service.nearestEnabledNode(source->pathgridKey(),
                {door.mPosition.x(), door.mPosition.y(), door.mPosition.z()}, sNearestNodeSearchRadius);
            const auto to = service.nearestEnabledNode(destination->pathgridKey(),
                { door.mTeleportPosition.x(), door.mTeleportPosition.y(), door.mTeleportPosition.z() },
                sNearestNodeSearchRadius);
            if (!from || !to) continue;
            mDoorEndpoints[i] = std::pair{*from, *to};
            const auto fromRegion = mDoorNodeRegions.at(from->mPathgrid)[from->mNode];
            const auto toRegion = mDoorNodeRegions.at(to->mPathgrid)[to->mNode];
            mDoorRegions[fromRegion].mOutgoingDoors.push_back(i);
            mDoorRegions[fromRegion].mDoorLandings.push_back(toRegion);
            mDoorRegions[toRegion].mIncomingDoors.push_back(i);
        }
        mDoorRegionIndexValid = true;
    }

    void OblivionAiService::buildUnloadedLocationIndex()
    {
        mDoorRegionIndexValid = false;
        mUnloadedLocations.clear();
        mUnloadedLocationByReference.clear();
        mNamedMapMarkers.clear();
        mQuestPackageBases.clear();
        const auto indexQuestPackages = [this](const auto& bases) {
            for (const auto& base : bases)
                for (const auto& key : base.mAIPackageKeys)
                    if (const auto* record = package(key))
                        for (const auto& condition : record->mCanonicalConditions)
                        {
                            const auto function = ESM4::conditionFunctionName(condition.mFunction);
                            if (function == "GetStage" || function == "GetStageDone" || function == "GetQuestRunning")
                                mQuestPackageBases[condition.mParameter1.mReferenceKey].insert(base.mFormKey);
                        }
        };
        indexQuestPackages(mWorld.getStore().get<ESM4::Npc>());
        indexQuestPackages(mWorld.getStore().get<ESM4::Creature>());
        mUnloadedLocationsByBase.clear();
        mUnloadedLocationsByType.clear();
        mBedsByCell.clear();
        mUnloadedDoorsByCell.clear();
        mUnloadedDoorsByDestinationCell.clear();
        mExteriorGatesByDestination.clear();

        const ESM::FormKeyResolver resolver(mWorld.getContentFiles());
        const auto ownerKey = [resolver](const ESM::RefId& owner) {
            if (const ESM::FormId* id = owner.getIf<ESM::FormId>())
                return resolver.toFormKey(*id);
            return ESM::FormKey{};
        };
        const auto cellForParent = [this](const ESM::RefId& parent, const ESM::FormKey& fallback) {
            if (const ESM4::Cell* cell = mWorld.getStore().get<ESM4::Cell>().search(parent))
                return cell->mFormKey;
            if (!fallback.isNull())
                if (const ESM4::Cell* cell = mWorld.getStore().get<ESM4::Cell>().search(fallback))
                    return cell->mFormKey;
            return ESM::FormKey{};
        };
        const auto add = [this](UnloadedLocation location) {
            if (location.mReference.isNull())
                return;
            const std::size_t index = mUnloadedLocations.size();
            mUnloadedLocations.push_back(std::move(location));
            mUnloadedLocationByReference.emplace(mUnloadedLocations.back().mReference, index);
            if (!mUnloadedLocations.back().mBase.isNull())
                mUnloadedLocationsByBase[mUnloadedLocations.back().mBase].push_back(index);
            for (std::uint32_t objectType = ESM4::PackageFilter::Activator; objectType < ESM4::PackageFilter::Count;
                ++objectType)
                if (ESM4::packageObjectTypeMatches(objectType, mUnloadedLocations.back().mType))
                    mUnloadedLocationsByType[objectType].push_back(index);
            const auto& placed = mUnloadedLocations.back();
            if (placed.mType == ESM::REC_FURN4)
                if (const auto* base = mWorld.getStore().search<ESM4::Furniture>(placed.mBase);
                    base && (base->mActiveMarkerFlags & ESM4::FurnitureMarker::Bed))
                    mBedsByCell[placed.mCell].push_back(index);
            if (mUnloadedLocations.back().mType == ESM::REC_DOOR4
                && !mUnloadedLocations.back().mCell.isNull()
                && !mUnloadedLocations.back().mTeleportDoor.isNull())
                mUnloadedDoorsByCell[mUnloadedLocations.back().mCell].push_back(index);
        };

        for (const ESM4::Reference& reference : mWorld.getStore().get<ESM4::Reference>())
        {
            if (reference.mIsMapMarker && !reference.mFullName.empty() && !reference.mFormKey.isNull()
                && !(reference.mFlags & ESM4::Rec_Deleted))
                mNamedMapMarkers.push_back(mUnloadedLocations.size());
            UnloadedLocation location{ reference.mFormKey, resolver.toFormKey(reference.mBaseObj),
                cellForParent(reference.mParent, reference.mParentKey), reference.mPos.asVec3(),
                static_cast<ESM::RecNameInts>(mWorld.getStore().find(reference.mBaseObj)),
                (reference.mFlags & (ESM4::Rec_Disabled | ESM4::Rec_Deleted)) == 0, reference.mIsLocked,
                resolver.toFormKey(reference.mOwner), ESM::RefId(reference.mKey), {}, {} };
            if (location.mType == ESM::REC_DOOR4)
                location.mKey = MWWorld::oblivionDoorLockKey(mWorld.getStore(), reference);
            location.mTeleportDoor = resolver.toFormKey(reference.mDoor.destDoor);
            location.mTeleportPosition = reference.mDoor.destPos.asVec3();
            location.mRuntimeId = reference.mId;
            location.mOpenByDefault = reference.mOpenByDefault;
            add(std::move(location));
        }
        for (const ESM4::ActorCharacter& reference : mWorld.getStore().get<ESM4::ActorCharacter>())
        {
            add(UnloadedLocation{ reference.mFormKey, resolver.toFormKey(reference.mBaseObj),
                cellForParent(reference.mParent, reference.mParentKey), reference.mPos.asVec3(), ESM::REC_ACHR4,
                (reference.mFlags & (ESM4::Rec_Disabled | ESM4::Rec_Deleted)) == 0, false,
                resolver.toFormKey(reference.mOwner), {}, {}, {} });
        }
        for (const ESM4::ActorCreature& reference : mWorld.getStore().get<ESM4::ActorCreature>())
        {
            add(UnloadedLocation{ reference.mFormKey, resolver.toFormKey(reference.mBaseObj),
                cellForParent(reference.mParent, reference.mParentKey), reference.mPos.asVec3(), ESM::REC_ACRE4,
                (reference.mFlags & (ESM4::Rec_Disabled | ESM4::Rec_Deleted)) == 0, false,
                resolver.toFormKey(reference.mOwner), {}, {}, {} });
        }

        // The destination marker is another placed reference. Build the
        // reverse cell index only after all references have been inserted so
        // forward references are resolved independently of record order.
        for (const auto& [_, doors] : mUnloadedDoorsByCell)
            for (const std::size_t index : doors)
            {
                const UnloadedLocation& door = mUnloadedLocations[index];
                const auto destination = mUnloadedLocationByReference.find(door.mTeleportDoor);
                if (destination == mUnloadedLocationByReference.end())
                    continue;
                const UnloadedLocation& marker = mUnloadedLocations[destination->second];
                // Index all authored edges. Availability is mutable and is
                // checked when planning/traversing, not frozen at startup.
                if (marker.mCell.isNull())
                    continue;
                mUnloadedDoorsByDestinationCell[marker.mCell].push_back(index);
                const auto* from = mWorld.getStore().search<ESM4::Cell>(door.mCell);
                const auto* to = mWorld.getStore().search<ESM4::Cell>(marker.mCell);
                if (from && to && from->isExterior() && to->isExterior() && from->mParent != to->mParent)
                    mExteriorGatesByDestination[to->mParent].push_back(index);
            }
        const auto byReference = [this](std::size_t left, std::size_t right) {
            return mUnloadedLocations[left].mReference < mUnloadedLocations[right].mReference;
        };
        for (auto& [_, doors] : mUnloadedDoorsByCell)
            std::sort(doors.begin(), doors.end(), byReference);
        for (auto& [_, doors] : mUnloadedDoorsByDestinationCell)
            std::sort(doors.begin(), doors.end(), byReference);
    }

    void OblivionAiService::seedActors()
    {
        seedActors(mActors);
    }

    void OblivionAiService::seedActors(std::map<ESM::FormKey, LiveActor>& actors)
    {
        const ESM::FormKey playerKey = ESM::FormKey::dynamic("player", 1);
        const ESM::FormKeyResolver resolver(mWorld.getContentFiles());
        const auto add = [&](const ESM4::ActorCharacter& reference) {
            if (reference.mFormKey.isNull() || reference.mFormKey == playerKey)
                return;

            const ESM::FormKey base = resolver.toFormKey(reference.mBaseObj);
            const ESM4::Npc* npc = base.isNull() ? nullptr : mWorld.getStore().search<ESM4::Npc>(base);
            const ESM4::Creature* creature = base.isNull() ? nullptr : mWorld.getStore().search<ESM4::Creature>(base);
            if (npc == nullptr && creature == nullptr)
                return;

            const ESM4::Cell* cell = mWorld.getStore().get<ESM4::Cell>().search(reference.mParent);
            if (cell == nullptr || cell->mFormKey.isNull())
                return;

            LiveActor live;
            live.mState.mActor = reference.mFormKey;
            live.mState.mBase = base;
            live.mState.mCell = cell->mFormKey;
            live.mState.mLastValidCell = cell->mFormKey;
            live.mState.mLastValidPosition = reference.mPos;
            live.mState.mSource = ESM4::PackageSource::None;
            live.mState.mPackageType = ESM4::AIPackageType::Unknown;
            live.mState.mProcedure = ESM4::PackageProcedure::None;
            setPhase(live, ESM4::PackagePhase::Select);
            live.mState.mTier = ESM4::ProcessTier::Low;
            // Keep the 250 ms cadence, but distribute fresh actors across it.
            // Starting every offscreen actor at the same deadline makes all
            // package selection and route planning run in one visible frame.
            // The phase is stable across load orders and saved normally;
            // restoring an existing actor retains its saved deadline.
            live.mState.mNextLowProcessTick = sLowProcessInterval
                * (1.f + static_cast<float>(reference.mFormKey.mValue % sLowProcessStaggerSlots))
                / sLowProcessStaggerSlots;
            live.mLastRiddenHorse = reference.mHorseKey;
            live.mNeedsSelection = true;
            auto& placed = actors.try_emplace(reference.mFormKey, std::move(live)).first->second;
            // These two properties belong to the winning content record,
            // including when the actor's package came from a saved game.
            placed.mPlacedActorId = reference.mId;
            if (reference.mEsp.parent.isZeroOrUnset())
                placed.mRootEnabledByDefault = (reference.mFlags & ESM4::Rec_Disabled) == 0;
        };

        for (const ESM4::ActorCharacter& reference : mWorld.getStore().get<ESM4::ActorCharacter>())
            add(reference);
        for (const ESM4::ActorCreature& reference : mWorld.getStore().get<ESM4::ActorCreature>())
            add(reference);
    }

    OblivionAiService::LiveActor& OblivionAiService::ensure(const MWWorld::ConstPtr& actor)
    {
        requireMutableRuntime();
        const ESM::FormKey key = actorKey(actor);
        if (key.isNull())
            throw std::runtime_error("Native TES4 actor has no stable reference key");
        LiveActor& result = mActors[key];
        if (result.mState.mActor.isNull())
        {
            result.mState.mActor = key;
            result.mState.mSource = ESM4::PackageSource::None;
            result.mState.mPackageType = ESM4::AIPackageType::Unknown;
            result.mState.mProcedure = ESM4::PackageProcedure::None;
            setPhase(result, ESM4::PackagePhase::Select);
            result.mNeedsSelection = true;
        }
        synchronizeIdentity(result, actor);
        return result;
    }

    void OblivionAiService::setPhase(LiveActor& live, ESM4::PackagePhase phase)
    {
        if (phase != ESM4::PackagePhase::ReadyForDialogue)
            live.mConversation.reset();
        if (phase != ESM4::PackagePhase::ReadyForM15Combat)
            live.mGreetingRoute = TargetRoute{};
        if (phase != ESM4::PackagePhase::Path)
            live.mFollowObstacle.clear();
        if (live.mState.mPhase == ESM4::PackagePhase::Door && phase != ESM4::PackagePhase::Door)
            live.mState.mDoorAnimationStarted = false;
        live.mState.mPhase = phase;
    }

    void OblivionAiService::synchronizeIdentity(LiveActor& live, const MWWorld::ConstPtr& actor)
    {
        const ESM::FormKey currentCell = cellKey(actor);
        const osg::Vec3f currentPosition = actor.getRefData().getPosition().asVec3();
        const bool preserveAbstractPosition = !live.mState.mCell.isNull()
            && preserveOblivionAbstractPosition(live.mAbstractPositionDirty, live.mHasObservedPosition,
                currentCell, live.mLastObservedCell, currentPosition, live.mLastObservedPosition);
        if (live.mAbstractPositionDirty && !preserveAbstractPosition)
            live.mAbstractPositionDirty = false;

        live.mState.mActor = actorKey(actor);
        live.mState.mBase = baseKey(actor);
        if (!preserveAbstractPosition)
            live.mState.mCell = currentCell;
        if (!live.mState.mCell.isNull())
        {
            live.mState.mLastValidCell = live.mState.mCell;
            if (!preserveAbstractPosition)
                live.mState.mLastValidPosition = actor.getRefData().getPosition();
        }

        // XHRS is stored on the actor reference, not on the base actor.  It
        // identifies the last-ridden horse and does not by itself mean that
        // the actor is mounted right now. Current mounting is restored from
        // the reciprocal runtime relation instead.
        ESM::FormKey persistedLastRiddenHorse;
        const ESM::RefNum refNum = actor.getCellRef().getRefNum();
        if (const ESM4::ActorCharacter* reference = mWorld.getStore().get<ESM4::ActorCharacter>().search(refNum))
            persistedLastRiddenHorse = reference->mHorseKey;
        if (persistedLastRiddenHorse.isNull())
            if (const ESM4::ActorCreature* reference = mWorld.getStore().get<ESM4::ActorCreature>().search(refNum))
                persistedLastRiddenHorse = reference->mHorseKey;
        // XHRS is the serialized fallback.  A native mount/dismount can be
        // newer than the reference record during the current session, so a
        // null XHRS must not erase the authoritative runtime relationship.
        if (!persistedLastRiddenHorse.isNull() || live.mLastRiddenHorse.isNull())
            live.mLastRiddenHorse = persistedLastRiddenHorse;
    }

    void OblivionAiService::clearPackageRoute(LiveActor& live)
    {
        live.mRoute.clear();
        live.mContinuousRoute.clear();
        live.mRouteCursor = 0;
        live.mContinuousRouteCursor = 0;
        live.mContinuousRouteEndCursor.reset();
        live.mForeignRouteTarget.reset();
        live.mRouteDoor.reset();
    }

    void OblivionAiService::onExternalPlacement(const MWWorld::Ptr& actor)
    {
        requireMutableRuntime();
        if (!nativeActor(actor))
            return;
        const auto found = mActors.find(actorKey(actor));
        if (found == mActors.end())
            return;

        auto& live = found->second;
        // A script can move or enable an actor before AI has observed its
        // physical placement. Promotion must use that placement.
        live.mAbstractPositionDirty = false;
        live.mPendingRealization = false;
        synchronizeIdentity(live, actor);

        clearPackageRoute(live);
        live.mCombatRoute = {};
        live.mGreetingRoute = {};
        live.mEscortRoute = {};
        live.mFollowObstacle.clear();
        releasePhysicalDoorCollision(actor, live);
        live.mPendingDoor = false;
        live.mPhysicalDoorOpened = false;
        // A scripted placement can put the actor back on the approach side of
        // its previous door. The previous crossing no longer limits this route.
        live.mState.mDoorCooldown = 0.f;
        const auto* current = package(live.mState.mPackage);
        const bool reanchorWander = current && wandersAtCurrentLocation(*current)
            && live.mState.mHasDestination && live.mState.mDestinationCell != live.mState.mCell;
        if (reanchorWander)
        {
            live.mDestination.reset();
            live.mDestinationCell = {};
            live.mState.mDestinationCell = {};
            live.mState.mDestinationPosition = {};
            live.mState.mHasDestination = false;
            live.mState.mTarget = {};
            live.mState.mTargetBase = {};
            live.mState.mBoundary = ESM4::PhaseBoundary::None;
        }
        if (reanchorWander || live.mState.mPhase == ESM4::PackagePhase::Path || live.mState.mPhase == ESM4::PackagePhase::Door
            || live.mState.mPhase == ESM4::PackagePhase::Stalled)
        {
            live.mState.mDoor = {};
            live.mState.mPathgrid = {};
            live.mState.mPathNode = 0;
            live.mState.mRouteGeneration = 0;
            live.mState.mNoProgressSeconds = 0.f;
            live.mState.mRepathAttempts = 0;
            live.mState.mInterruptionReason.clear();
            setPhase(live, ESM4::PackagePhase::Resolve);
        }
        if (actor.getRefData().getCustomData())
            stopMovement(actor);
    }

    const ESM4::AIPackage* OblivionAiService::package(const ESM::FormKey& key) const
    {
        return key.isNull() ? nullptr : mWorld.getStore().search<ESM4::AIPackage>(key);
    }

    std::optional<ESM4::PackageCandidate> OblivionAiService::packageCandidate(
        const ESM::FormKey& key, ESM4::PackageSource source) const
    {
        const ESM4::AIPackage* record = package(key);
        if (record == nullptr || record->mPackageType == ESM4::AIPackageType::Unknown)
            return std::nullopt;
        ESM4::PackageCandidate result;
        result.mKey = record->mFormKey;
        result.mType = record->mPackageType;
        result.mSchedule = record->mScheduleData;
        result.mConditions = record->mCanonicalConditions;
        if (record->mTargetData.mKind == ESM4::PackageTargetKind::SpecificReference
            || (source == ESM4::PackageSource::Script && record->mTargetData.hasReference()))
            result.mConditionTarget = record->mTargetData.mReferenceKey;
        return result;
    }

    std::optional<ESM::FormKey> OblivionAiService::spawnPackageTemplate(const LiveActor& live) const
    {
        const auto& key = live.mState.mActor;
        if (!key.isDynamic() || key.mNamespace != "native-reference") return std::nullopt;
        if (const auto* saved = savedReferenceState(key))
        {
            const auto entry = saved->mCustomState.find("native.spawn.template");
            if (entry != saved->mCustomState.end())
                return ESM::FormKey::deserialize(std::get<std::string>(entry->second));
        }
        return std::nullopt;
    }

    std::vector<ESM4::PackageCandidate> OblivionAiService::basePackages(const MWWorld::ConstPtr& actor) const
    {
        std::vector<ESM4::PackageCandidate> result;
        if (actor.isEmpty())
            return result;

        std::span<const ESM::FormKey> keys;
        if (actor.getClass().getType() == ESM::REC_NPC_4)
            keys = actor.get<ESM4::Npc>()->mBase->mAIPackageKeys;
        else if (actor.getClass().getType() == ESM::REC_CREA4)
            keys = actor.get<ESM4::Creature>()->mBase->mAIPackageKeys;
        result.reserve(keys.size());
        for (std::size_t index = 0; index < keys.size(); ++index)
        {
            if (const auto candidate = packageCandidate(keys[index]))
            {
                ESM4::PackageCandidate ordered = *candidate;
                ordered.mListIndex = index;
                result.push_back(std::move(ordered));
            }
            else if (!keys[index].isNull())
            {
                Log(Debug::Warning) << "TES4 actor " << actorKey(actor).serialize() << " references missing PACK "
                                    << keys[index].serialize();
            }
        }
        return result;
    }

    std::vector<ESM4::PackageCandidate> OblivionAiService::basePackages(const ESM::FormKey& base) const
    {
        std::vector<ESM4::PackageCandidate> result;
        std::span<const ESM::FormKey> keys;
        if (const ESM4::Npc* npc = mWorld.getStore().search<ESM4::Npc>(base))
            keys = npc->mAIPackageKeys;
        else if (const ESM4::Creature* creature = mWorld.getStore().search<ESM4::Creature>(base))
            keys = creature->mAIPackageKeys;

        result.reserve(keys.size());
        for (std::size_t index = 0; index < keys.size(); ++index)
            if (const auto candidate = packageCandidate(keys[index]))
            {
                ESM4::PackageCandidate ordered = *candidate;
                ordered.mListIndex = index;
                result.push_back(std::move(ordered));
            }
        return result;
    }

    ESM4::ConditionEvaluationContext OblivionAiService::unloadedConditionContext(
        const LiveActor& live, const ESM::FormKey& boundTarget) const
    {
        struct StableLocation
        {
            ESM::FormKey mReference;
            ESM::FormKey mBase;
            ESM::FormKey mCell;
            osg::Vec3f mPosition;
            ESM::RecNameInts mType = ESM::REC_REFR4;
        };

        ESM4::RuntimeActorAiState snapshot = live.mState;
        if (!boundTarget.isNull())
            snapshot.mTarget = ESM4::runtimeReferenceKey(boundTarget);
        const ESM::FormKeyResolver resolver(mWorld.getContentFiles());
        const auto cellForParent = [this](const ESM::RefId& parent, const ESM::FormKey& fallback) {
            if (const ESM4::Cell* cell = mWorld.getStore().get<ESM4::Cell>().search(parent))
                return cell->mFormKey;
            if (!fallback.isNull())
                if (const ESM4::Cell* cell = mWorld.getStore().get<ESM4::Cell>().search(fallback))
                    return cell->mFormKey;
            return ESM::FormKey{};
        };
        const auto locationFor = [this, resolver, cellForParent](const ESM::FormKey& key)
            -> std::optional<StableLocation> {
            if (key.isNull())
                return std::nullopt;
            if (const auto found = mActors.find(key);
                found != mActors.end() && key != ESM::FormKey::dynamic("player", 1))
                return StableLocation{ key, found->second.mState.mBase,
                    found->second.mState.mLastValidCell.isNull() ? found->second.mState.mCell
                                                                   : found->second.mState.mLastValidCell,
                    found->second.mState.mLastValidPosition.asVec3(),
                    found->second.mState.mBase.isNull() ? ESM::REC_REFR4
                                                        : mWorld.getStore().search<ESM4::Creature>(found->second.mState.mBase)
                            != nullptr
                        ? ESM::REC_ACRE4
                        : ESM::REC_ACHR4 };
            if (const auto found = mUnloadedLocationByReference.find(key);
                found != mUnloadedLocationByReference.end())
            {
                const UnloadedLocation& location = mUnloadedLocations[found->second];
                return StableLocation{ location.mReference, location.mBase, location.mCell, location.mPosition,
                    location.mType };
            }
            if (const MWWorld::Ptr loaded = loadedPtrFor(key); !loaded.isEmpty())
                return StableLocation{ actorKey(loaded), baseKey(loaded), cellKey(loaded), loaded.getRefData().getPosition().asVec3(),
                    static_cast<ESM::RecNameInts>(loaded.getClass().getType()) };

            if (const ESM4::ActorCharacter* reference = mWorld.getStore().get<ESM4::ActorCharacter>().search(key))
            {
                const ESM::FormKey base = resolver.toFormKey(reference->mBaseObj);
                return StableLocation{ key, base, cellForParent(reference->mParent, reference->mParentKey),
                    reference->mPos.asVec3(), ESM::REC_ACHR4 };
            }
            if (const ESM4::ActorCreature* reference = mWorld.getStore().get<ESM4::ActorCreature>().search(key))
            {
                const ESM::FormKey base = resolver.toFormKey(reference->mBaseObj);
                return StableLocation{ key, base, cellForParent(reference->mParent, reference->mParentKey),
                    reference->mPos.asVec3(), ESM::REC_ACRE4 };
            }
            if (const ESM4::Reference* reference = mWorld.getStore().get<ESM4::Reference>().search(key))
            {
                const ESM::FormKey base = resolver.toFormKey(reference->mBaseObj);
                return StableLocation{ key, base, cellForParent(reference->mParent, reference->mParentKey),
                    reference->mPos.asVec3(), static_cast<ESM::RecNameInts>(mWorld.getStore().find(reference->mBaseObj)) };
            }
            return std::nullopt;
        };

        ESM4::ConditionEvaluationContext context;
        context.mHasTarget = locationFor(snapshot.mTarget).has_value();
        context.mHasReference = true;
        context.mHasPlayer = !mWorld.getPlayerPtr().isEmpty();
        context.mResolveGlobal = [this](const ESM::FormKey& key) -> std::optional<double> {
            const ESM4::GlobalVariable* global = mWorld.getStore().search<ESM4::GlobalVariable>(key);
            if (global == nullptr || global->mEditorId.empty())
                return std::nullopt;
            // Native GetGlobalValue reads the fractional clock for GameHour.
            if (Misc::StringUtils::ciEqual(global->mEditorId, "GameHour"))
                return now().mHour;
            return static_cast<double>(MWWorld::Game::globals(mWorld)[MWWorld::GlobalVariableName(global->mEditorId)].getFloat());
        };
        const std::function<std::optional<double>(const ESM::FormKey&)> resolveGlobal = context.mResolveGlobal;
        context.mResolve = [this, snapshot, resolver, locationFor, resolveGlobal](const ESM4::PackageCondition& condition,
                           ESM4::ConditionSubject subject) -> ESM4::ConditionValue {
            if (condition.mFunction == ESM4::FUN_GetAmountSoldStolen)
                return value(ESM4::playerAmountSoldStolen(mWorld.runtimeStorage()->mSnapshots.mActive.get()));
            if (condition.mFunction == ESM4::OblivionCondition::GetPCInfamy)
            {
                const auto* scripts = MWWorld::scriptHost(mWorld);
                return scripts ? ESM4::ConditionValue::value(static_cast<double>(scripts->playerInfamy()))
                               : ESM4::ConditionValue::missing();
            }
            if (condition.mFunction == ESM4::FUN_IsPCAMurderer)
            {
                const auto* scripts = MWWorld::scriptHost(mWorld);
                return scripts ? ESM4::ConditionValue::value(scripts->playerIsMurderer() ? 1.0 : 0.0)
                               : ESM4::ConditionValue::missing();
            }
            if (condition.mFunction == ESM4::FUN_GetIsClassDefault)
                return ESM4::ConditionValue::value(
                    MWWorld::oblivionIsClassDefault(mWorld, condition.mParameter1.mReferenceKey) ? 1.0 : 0.0);
            if (condition.mFunction == ESM4::FUN_GetClassDefaultMatch)
                return ESM4::ConditionValue::value(MWWorld::oblivionClassDefaultMatch(mWorld));
            if (condition.mFunction == ESM4::OblivionCondition::IsTurnArrest)
            {
                auto* combat = MWMechanics::combatService(mWorld);
                return combat ? ESM4::ConditionValue::value(combat->consumeTurnArrest() ? 1.0 : 0.0)
                              : ESM4::ConditionValue::missing();
            }
            ESM::FormKey subjectKey;
            switch (subject)
            {
                case ESM4::ConditionSubject::Self:
                    subjectKey = snapshot.mActor;
                    break;
                case ESM4::ConditionSubject::Target:
                case ESM4::ConditionSubject::CombatTarget:
                    subjectKey = snapshot.mTarget;
                    break;
                case ESM4::ConditionSubject::Reference:
                case ESM4::ConditionSubject::LinkedReference:
                    subjectKey = condition.mRunOnReferenceKey;
                    break;
                case ESM4::ConditionSubject::Player:
                    subjectKey = ESM::FormKey::dynamic("player", 1);
                    break;
            }
            if (condition.mFunction == ESM4::OblivionCondition::GetIsPlayerBirthsign)
                return nativePlayerBirthsignCondition(mWorld, condition.mParameter1.mReferenceKey);
            if (condition.mFunction == ESM4::FUN_GetPCIsSex)
                return nativePlayerSexCondition(mWorld, condition.mParameter1.mNumber);
            if (condition.mFunction == ESM4::FUN_GetPCIsRace)
                return nativePlayerRaceCondition(mWorld, condition.mParameter1.mReferenceKey);
            if (condition.mFunction == ESM4::FUN_GetPlayerInSEWorld)
                return playerRealmCondition();
            const std::optional<StableLocation> subjectLocation = locationFor(subjectKey);
            if (!subjectLocation)
                return ESM4::ConditionValue::missing();

            const ESM4::ConditionParameter& parameter = condition.mParameter1;
            const ESM::FormKey parameterKey = parameter.mReferenceKey;
            const std::string_view function = ESM4::conditionFunctionName(condition.mFunction);
            const auto subjectState = [&]() -> const ESM4::RuntimeActorAiState* {
                if (subjectKey == snapshot.mActor)
                    return &snapshot;
                const auto found = mActors.find(subjectKey);
                return found == mActors.end() ? nullptr : &found->second.mState;
            };
            // Missing reference arguments use the opposite context after the target swap.
            const ESM::FormKey comparisonKey = ESM4::runtimeReferenceKey(!parameterKey.isNull() ? parameterKey
                : subject == ESM4::ConditionSubject::Target ? snapshot.mActor : snapshot.mTarget);
            const auto comparisonLocation = [&]() -> std::optional<StableLocation> {
                return locationFor(comparisonKey);
            };
            const ESM4::Npc* npc = mWorld.getStore().search<ESM4::Npc>(subjectLocation->mBase);
            const ESM4::Creature* creature = mWorld.getStore().search<ESM4::Creature>(subjectLocation->mBase);
            const auto actorValue = [&]() -> ESM4::ConditionValue {
                if (parameter.mNumber < 0 || parameter.mNumber >= ESM4::AV::Count)
                    return ESM4::ConditionValue::unsupported();
                try
                {
                    if (const auto native = MWWorld::Game::getScriptActorValue(mWorld,
                            subjectKey, static_cast<std::uint8_t>(parameter.mNumber), false))
                        return value(*native);
                }
                catch (const std::invalid_argument&)
                {
                    return ESM4::ConditionValue::unsupported();
                }
                const auto attribute = [](const ESM4::AttributeValues& values, std::int32_t index) {
                    switch (index)
                    {
                        case ESM4::AV::Strength: return static_cast<double>(values.strength);
                        case ESM4::AV::Intelligence: return static_cast<double>(values.intelligence);
                        case ESM4::AV::Willpower: return static_cast<double>(values.willpower);
                        case ESM4::AV::Agility: return static_cast<double>(values.agility);
                        case ESM4::AV::Speed: return static_cast<double>(values.speed);
                        case ESM4::AV::Endurance: return static_cast<double>(values.endurance);
                        case ESM4::AV::Personality: return static_cast<double>(values.personality);
                        case ESM4::AV::Luck: return static_cast<double>(values.luck);
                        default: return 0.0;
                    }
                };
                if (parameter.mNumber >= 0 && parameter.mNumber < ESM::Attribute::Length)
                    return value(npc != nullptr ? attribute(npc->mData.attribs, parameter.mNumber)
                                                : creature != nullptr ? attribute(creature->mData.attribs, parameter.mNumber)
                                                                      : 0.0);
                if (parameter.mNumber == ESM4::AV::Health)
                    return value(npc != nullptr ? npc->mData.health : creature != nullptr ? creature->mData.health : 0.0);
                if (parameter.mNumber == ESM4::AV::Magicka)
                    return value(npc != nullptr ? npc->mBaseConfig.tes4.baseSpell
                                                : creature != nullptr ? creature->mBaseConfig.tes4.baseSpell : 0.0);
                if (parameter.mNumber == ESM4::AV::Fatigue)
                    return value(npc != nullptr ? npc->mBaseConfig.tes4.fatigue
                                                : creature != nullptr ? creature->mBaseConfig.tes4.fatigue : 0.0);
                if (parameter.mNumber == ESM4::AV::Encumbrance)
                {
                    double encumbrance = 0.0;
                    const auto addWeight = [&](const std::vector<ESM4::InventoryItem>& inventory) {
                        for (const ESM4::InventoryItem& item : inventory)
                        {
                            const ESM::FormId id = ESM::FormId::fromUint32(item.item);
                            if (const auto definition = MWWorld::OblivionProfileServices::itemDefinition(
                                    mWorld.getStore(), ESM::RefId(id), &mWorld))
                                encumbrance += definition->mWeight * ESM4::inventoryItemCount(item);
                        }
                    };
                    if (npc != nullptr)
                        addWeight(npc->mInventory);
                    else if (creature != nullptr)
                        addWeight(creature->mInventory);
                    return value(encumbrance);
                }
                if (npc != nullptr && ESM4::AV::isSkill(parameter.mNumber))
                {
                    const std::array<std::uint8_t, ESM4::AV::SkillCount> skills
                        = { npc->mData.skills.armorer, npc->mData.skills.athletics, npc->mData.skills.blade,
                              npc->mData.skills.block, npc->mData.skills.blunt, npc->mData.skills.handToHand,
                              npc->mData.skills.heavyArmor, npc->mData.skills.alchemy, npc->mData.skills.alteration,
                              npc->mData.skills.conjuration, npc->mData.skills.destruction, npc->mData.skills.illusion,
                              npc->mData.skills.mysticism, npc->mData.skills.restoration, npc->mData.skills.acrobatics,
                              npc->mData.skills.lightArmor, npc->mData.skills.marksman, npc->mData.skills.mercantile,
                              npc->mData.skills.security, npc->mData.skills.sneak, npc->mData.skills.speechcraft };
                    return value(skills[ESM4::AV::skillIndex(parameter.mNumber)]);
                }
                return ESM4::ConditionValue::unsupported();
            };
            const auto staticInventory = [&]() {
                std::vector<ESM4::RuntimeInventoryItem> inventory;
                const auto add = [&](const std::vector<ESM4::InventoryItem>& source) {
                    for (const ESM4::InventoryItem& item : source)
                    {
                        if (item.count == 0)
                            continue;
                        ESM4::RuntimeInventoryItem projected;
                        projected.mBase = resolver.toFormKey(ESM::FormId::fromUint32(item.item));
                        projected.mCount = ESM4::inventoryItemCount(item);
                        inventory.push_back(std::move(projected));
                    }
                };
                if (npc != nullptr)
                    add(npc->mInventory);
                else if (creature != nullptr)
                    add(creature->mInventory);
                return inventory;
            };
            const auto staticInventoryCount = [&](const ESM::FormKey& itemKey) {
                if (itemKey.isNull())
                    return std::int64_t(0);
                std::int64_t count = 0;
                const auto add = [&](const std::vector<ESM4::InventoryItem>& inventory) {
                    for (const ESM4::InventoryItem& item : inventory)
                        if (resolver.toFormKey(ESM::FormId::fromUint32(item.item)) == itemKey)
                            count += ESM4::inventoryItemCount(item);
                };
                if (npc != nullptr)
                    add(npc->mInventory);
                else if (creature != nullptr)
                    add(creature->mInventory);
                return count;
            };
            const auto nativeItemDefinition = [&](const ESM::FormKey& itemKey) {
                if (itemKey.isNull())
                    return std::optional<ESM4::InventoryItemDefinition>{};
                const std::optional<ESM::FormId> id = resolver.toFormId(itemKey);
                return id ? MWWorld::OblivionProfileServices::itemDefinition(mWorld.getStore(), ESM::RefId(*id))
                           : std::optional<ESM4::InventoryItemDefinition>{};
            };
            const auto staticIsEquipped = [&](const ESM::FormKey& itemKey) {
                if (const MWWorld::Ptr loaded = loadedPtrFor(subjectKey); !loaded.isEmpty())
                {
                    const std::optional<ESM::FormId> id = resolver.toFormId(itemKey);
                    if (!id)
                        return false;
                    return loaded.getClass().getInventoryStore(loaded).isEquipped(ESM::RefId(*id));
                }

                std::vector<ESM4::RuntimeInventoryItem> inventory = staticInventory();
                struct Candidate
                {
                    ESM::FormKey mKey;
                    ESM4::InventoryItemDefinition mDefinition;
                };
                std::vector<Candidate> candidates;
                for (const ESM4::RuntimeInventoryItem& item : inventory)
                {
                    const auto definition = nativeItemDefinition(item.mBase);
                    if (!definition || (definition->mType != ESM4::InventoryItemType::Armor
                                           && definition->mType != ESM4::InventoryItemType::Clothing)
                        || definition->mSlots == 0 || item.mCount <= 0)
                        continue;
                    ESM4::InventoryItemDefinition copy = *definition;
                    copy.mBase = item.mBase;
                    candidates.push_back({ item.mBase, std::move(copy) });
                }
                std::sort(candidates.begin(), candidates.end(), [](const Candidate& left, const Candidate& right) {
                    if (left.mDefinition.mValue != right.mDefinition.mValue)
                        return left.mDefinition.mValue > right.mDefinition.mValue;
                    return left.mKey < right.mKey;
                });
                for (const Candidate& candidate : candidates)
                    static_cast<void>(ESM4::equipInventoryItem(inventory, candidate.mDefinition));
                return std::any_of(inventory.begin(), inventory.end(), [&](const ESM4::RuntimeInventoryItem& item) {
                    return item.mBase == itemKey && item.mEquippedSlots != 0;
                });
            };
            const auto staticArmorRating = [&]() {
                float result = 0.f;
                const std::vector<ESM4::RuntimeInventoryItem> inventory = staticInventory();
                for (const ESM4::RuntimeInventoryItem& item : inventory)
                {
                    if (!staticIsEquipped(item.mBase))
                        continue;
                    const std::optional<ESM::FormId> id = resolver.toFormId(item.mBase);
                    if (!id)
                        continue;
                    if (const ESM4::Armor* armor = mWorld.getStore().get<ESM4::Armor>().search(ESM::RefId(*id)))
                        result += armor->mData.armor;
                }
                return result;
            };
            if (function == "GetCurrentTime")
                return value(now().mHour);
            if (function == "GetDayofWeek")
                return value(ESM4::calendarDayOfWeek(now()));
            if (function == "GetGlobalValue")
            {
                const auto global = resolveGlobal(parameterKey);
                return global ? value(*global) : ESM4::ConditionValue::missing();
            }
            if (function == "GetDistance")
            {
                const auto comparison = comparisonLocation();
                if (!comparison)
                    return ESM4::ConditionValue::missing();
                if (!sameCoordinateSpace(mWorld.getStore(), subjectLocation->mCell, comparison->mCell))
                    return value(std::numeric_limits<float>::max());
                return value((subjectLocation->mPosition - comparison->mPosition).length());
            }
            if (function == "GetLineOfSight")
            {
                const std::optional<StableLocation> comparison = comparisonLocation();
                if (!comparison)
                    return ESM4::ConditionValue::missing();
                const MWWorld::Ptr subjectPtr = loadedPtrFor(subjectKey);
                const MWWorld::Ptr target = loadedPtrFor(comparison->mReference);
                if (!subjectPtr.isEmpty() && !target.isEmpty())
                    return value(oblivionScriptLineOfSight(mWorld, subjectPtr, target) ? 1.0 : 0.0);
                const auto found = mDetectionVectors.find({ subjectKey, comparison->mReference });
                return value(found != mDetectionVectors.end() && found->second.mLineOfSight ? 1.0 : 0.0);
            }
            if (function == "GetIgnoreFriendlyHits")
            {
                const auto ignored = MWWorld::Game::getIgnoreFriendlyHits(mWorld, subjectKey);
                return ignored ? value(*ignored ? 1.0 : 0.0) : ESM4::ConditionValue::missing();
            }
            if (function == "GetIsInSameCell")
            {
                const auto comparison = comparisonLocation();
                return value(comparison && !subjectLocation->mCell.isNull()
                    && subjectLocation->mCell == comparison->mCell ? 1.0 : 0.0);
            }
            if (function == "GetFriendHit")
            {
                const auto hits = MWWorld::Game::getFriendHit(mWorld, subjectKey, comparisonKey);
                return hits ? value(*hits) : ESM4::ConditionValue::missing();
            }
            if (function == "GetDisposition")
            {
                const auto disposition = MWWorld::Game::getScriptDisposition(mWorld, subjectKey, comparisonKey);
                return disposition ? value(*disposition) : ESM4::ConditionValue::missing();
            }
            if (function == "GetIsID")
            {
                const auto base = MWWorld::Game::getReferenceBaseKey(mWorld, subjectKey);
                return value(base && !parameterKey.isNull() && *base == parameterKey ? 1.0 : 0.0);
            }
            if (function == "IsTrespassing")
                return nativeTrespassCondition(mWorld, loadedPtrFor(subjectKey), subjectLocation->mBase,
                    subjectLocation->mCell);
            if (function == "IsInMyOwnedCell")
                return nativeOwnedCellCondition(mWorld, loadedPtrFor(subjectKey));
            if (function == "IsGuard")
                return value(nativeIsGuard(mWorld, loadedPtrFor(subjectKey), subjectLocation->mBase) ? 1.0 : 0.0);
            if (function == "GetIsClass")
                return value(matchesClass(loadedPtrFor(subjectKey), subjectLocation->mBase,
                    parameterKey) ? 1.0 : 0.0);
            if (function == "GetDisease")
                return value(nativeHasDisease(mWorld, subjectKey, subjectLocation->mBase));
            if (function == "SameSexAsPC")
            {
                const auto female = nativeNpcFemale(mWorld, loadedPtrFor(subjectKey), subjectLocation->mBase);
                const auto player = nativeNpcFemale(mWorld, mWorld.getPlayerPtr(), {});
                return value(female && player && *female == *player);
            }
            if (function == "SameSex" || function == "SameRace")
            {
                const auto peer = comparisonLocation();
                if (!peer) return value(0.0);
                if (function == "SameRace")
                {
                    const auto first = nativeNpcRace(mWorld, loadedPtrFor(subjectKey), subjectLocation->mBase);
                    const auto second = nativeNpcRace(mWorld, loadedPtrFor(comparisonKey), peer->mBase);
                    return value(first && second && *first == *second ? 1.0 : 0.0);
                }
                const auto first = nativeNpcFemale(mWorld, loadedPtrFor(subjectKey), subjectLocation->mBase);
                const auto second = nativeNpcFemale(mWorld, loadedPtrFor(comparisonKey), peer->mBase);
                return value(first && second && *first == *second ? 1.0 : 0.0);
            }
            if (function == "GetIsReference")
                return value(!comparisonKey.isNull()
                    && subjectLocation->mReference == ESM4::runtimeReferenceKey(comparisonKey) ? 1.0 : 0.0);
            if (function == "GetInCell")
                return value(ESM4::cellConditionMatches(mWorld.getStore().get<ESM4::Cell>().search(subjectLocation->mCell),
                    mWorld.getStore().get<ESM4::Cell>().search(parameterKey)) ? 1.0 : 0.0);
            if (function == "GetIsCreature")
                return value(subjectLocation->mType == ESM::REC_ACRE4 ? 1.0 : 0.0);
            if (function == "IsActor")
                return value(subjectLocation->mType == ESM::REC_ACHR4 || subjectLocation->mType == ESM::REC_ACRE4
                        || subjectLocation->mType == ESM::REC_NPC_4 || subjectLocation->mType == ESM::REC_CREA4
                    ? 1.0
                    : 0.0);
            if (function == "GetVampire")
            {
                try
                {
                    if (const auto native = MWWorld::Game::getVampire(mWorld, subjectKey))
                        return value(*native ? 1.0 : 0.0);
                }
                catch (const std::invalid_argument&)
                {
                    return ESM4::ConditionValue::unsupported();
                }
                return npc || creature ? ESM4::ConditionValue::missing() : value(0.0);
            }
            if (function == "GetLevel" || function == "GetActorValue")
            {
                if (function == "GetActorValue")
                    return actorValue();
                if (!npc && !creature)
                    return value(1.0);
                const auto* combat = MWMechanics::combatService(mWorld);
                const auto* base = combat ? combat->findActorBase(subjectLocation->mBase) : nullptr;
                const auto config = MWWorld::oblivionActorLevelConfig(npc ? npc->mBaseConfig.tes4 : creature->mBaseConfig.tes4,
                    base && base->mLevel ? &*base->mLevel : nullptr);
                std::optional<std::uint16_t> playerLevel;
                if (config.flags & ESM4::Npc::TES4_PCLevelOffset)
                {
                    const auto player = mWorld.getPlayerPtr();
                    if (player.isEmpty())
                        return ESM4::ConditionValue::missing();
                    playerLevel = player.getClass().getCreatureStats(player).getLevel();
                }
                return value(std::max<int>(1, ESM4::resolveActorLevel(config, playerLevel)));
            }
            if (function == "GetLocked")
            {
                if (const MWWorld::Ptr loaded = loadedPtrFor(subjectKey); !loaded.isEmpty())
                    return value(loaded.getCellRef().isLocked() ? 1.0 : 0.0);
                if (const ESM4::Reference* reference = mWorld.getStore().get<ESM4::Reference>().search(subjectKey))
                    return value(reference->mIsLocked ? 1.0 : 0.0);
                return value(0.0);
            }
            if (function == "GetDisabled")
                return value(MWWorld::Game::getReferenceEnabled(mWorld, subjectKey, mLowProcessReferenceIndex).value_or(true)
                    ? 0.0 : 1.0);
            if (function == "GetCrime")
            {
                const auto* combat = MWMechanics::combatService(mWorld);
                // Check the crime manager's list for this offense.
                return combat && !combat->crimeContracts().hasUnresolvedIncidents()
                    ? value(0.0) : ESM4::ConditionValue::missing();
            }
            if (function == "GetCrimeGold" || function == "CanPayCrimeGold")
            {
                const auto* combat = MWMechanics::combatService(mWorld);
                const auto bounty = combat ? combat->crimeBounty(subjectKey) : std::nullopt;
                if (!bounty)
                    return ESM4::ConditionValue::missing();
                if (function == "GetCrimeGold")
                    return value(*bounty);
                const MWWorld::Ptr loaded = loadedPtrFor(subjectKey);
                if (loaded.isEmpty())
                    return ESM4::ConditionValue::missing(); // Base inventory is not live gold ownership.
                if (!loaded.getClass().isActor())
                    return value(0.0);
                return value(loaded.getClass().getContainerStore(loaded).count(
                    MWWorld::ContainerStore::sGoldId) >= *bounty ? 1.0 : 0.0);
            }
            if (function == "GetGold")
            {
                if (const MWWorld::Ptr loaded = loadedPtrFor(subjectKey); !loaded.isEmpty())
                {
                    const MWWorld::Ptr gold = loaded.getClass().getContainerStore(loaded).search(
                        MWWorld::ContainerStore::sGoldId);
                    return value(gold.isEmpty() ? 0.0 : gold.getCellRef().getCount());
                }
                const auto gold = MWWorld::OblivionProfileServices::nativeItemId(
                    mWorld.getStore(), MWWorld::ContainerStore::sGoldId);
                const auto* id = gold.getIf<ESM::FormId>();
                return value(id ? staticInventoryCount(resolver.toFormKey(*id)) : 0);
            }
            if (function == "GetTalkedToPC")
            {
                const auto* scripts = MWWorld::scriptHost(mWorld);
                return scripts ? value(scripts->hasTalkedToPlayer(subjectKey) ? 1.0 : 0.0)
                               : ESM4::ConditionValue::missing();
            }
            if (function == "GetTrespassWarningLevel")
            {
                auto* state = MWWorld::activeSnapshot(mWorld);
                return value(state ? ESM4::TrespassVisit(state->mPlayer).warningLevel(subjectKey) : -1);
            }
            if (function == "GetScriptVariable")
            {
                if (parameterKey.isNull())
                    return value(0.0);
                const MWWorld::OblivionScriptManager* scripts = MWWorld::scriptHost(mWorld);
                if (scripts == nullptr)
                    return ESM4::ConditionValue::missing();
                const std::optional<double> local = scripts->scriptVariable(parameterKey, condition.mParameter2.mNumber);
                return local ? value(*local) : ESM4::ConditionValue::missing();
            }
            if (function == "GetQuestRunning" || function == "GetStage" || function == "GetStageDone")
            {
                const MWWorld::OblivionScriptManager* scripts = MWWorld::scriptHost(mWorld);
                const ESM4::RuntimeQuestState* quest
                    = scripts == nullptr || parameterKey.isNull() ? nullptr : scripts->findQuestState(parameterKey);
                if (function == "GetQuestRunning")
                    return value(quest != nullptr && quest->mRunning ? 1.0 : 0.0);
                if (function == "GetStage")
                    return value(quest == nullptr ? 0.0 : quest->mStage);
                return value(quest != nullptr
                        && std::binary_search(quest->mCompletedStages.begin(), quest->mCompletedStages.end(),
                            condition.mParameter2.mNumber)
                    ? 1.0
                    : 0.0);
            }
            if (function == "GetPCMiscStat")
            {
                const auto* scripts = MWWorld::scriptHost(mWorld);
                return scripts ? value(scripts->playerMiscStat(condition.mParameter1.mNumber))
                               : ESM4::ConditionValue::missing();
            }
            if (function == "GetQuestVariable")
            {
                if (parameterKey.isNull())
                    return value(0.0);
                const MWWorld::OblivionScriptManager* scripts = MWWorld::scriptHost(mWorld);
                if (scripts == nullptr)
                    return ESM4::ConditionValue::missing();
                const std::optional<double> local = scripts->questVariable(parameterKey, condition.mParameter2.mNumber);
                return local ? value(*local) : ESM4::ConditionValue::missing();
            }
            if (function == "GetItemCount")
            {
                if (!parameter.mIsFormId)
                    return ESM4::ConditionValue::unsupported();
                if (const MWWorld::Ptr loaded = loadedPtrFor(subjectKey); !loaded.isEmpty())
                    return residentItemCount(mWorld, loaded, parameterKey);
                if (const auto* saved = savedReferenceState(subjectKey))
                    return value(ESM4::inventoryCount(saved->mInventory, parameterKey));
                return value(staticInventoryCount(parameterKey));
            }
            if (function == "GetArmorRating")
            {
                if (const MWWorld::Ptr loaded = loadedPtrFor(subjectKey); !loaded.isEmpty())
                    return value(loaded.getClass().getArmorRating(loaded, false));
                return value(staticArmorRating());
            }
            if (function == "GetDetectionLevel" || function == "GetDetected")
            {
                const ESM::FormKey observerKey = subjectKey;
                const ESM::FormKey targetKey = ESM4::runtimeReferenceKey(comparisonKey);
                if (targetKey.isNull())
                    return ESM4::ConditionValue::missing();
                const MWWorld::Ptr observer = loadedPtrFor(observerKey);
                const MWWorld::Ptr target = loadedPtrFor(targetKey);
                ESM4::DetectionResult result;
                if (!observer.isEmpty() && !target.isEmpty())
                    result = detection(observer, target);
                else
                {
                    const auto found = mDetectionVectors.find({ observerKey, targetKey });
                    if (found == mDetectionVectors.end())
                        return value(0.0);
                    result.mLevel = found->second.mScore;
                    result.mDetected = found->second.mDetected;
                }
                return value(function == "GetDetectionLevel" ? result.mLevel
                                                               : ESM4::nativeGetDetected(result) ? 1.0 : 0.0);
            }
            if (function == "GetKnockedState" || function == "IsLeftUp" || function == "IsFacingUp"
                || function == "IsWeaponOut" || function == "GetWeaponAnimType")
            {
                try
                {
                    const auto key = subjectKey;
                    const auto result = function == "IsLeftUp" ? MWWorld::Game::getScriptIsLeftUp(mWorld, key)
                        : function == "IsFacingUp" ? MWWorld::Game::getScriptIsFacingUp(mWorld, key)
                        : function == "IsWeaponOut" ? MWWorld::Game::getScriptIsWeaponOut(mWorld, key)
                        : function == "GetWeaponAnimType" ? MWWorld::Game::getScriptWeaponAnimationType(mWorld, key)
                        : MWWorld::Game::getScriptKnockedState(mWorld, key);
                    return value(result.value_or(0.0));
                }
                catch (const std::invalid_argument&) { return ESM4::ConditionValue::unsupported(); }
            }
            if (function == "GetNoRumors")
                return value(MWWorld::scriptHost(mWorld) && MWWorld::scriptHost(mWorld)->hasNoRumors(subjectKey));
            if (function == "GetIsAlerted")
                return value(MWWorld::Game::getAlerted(mWorld, subjectKey) ? 1.0 : 0.0);
            if (function == "GetDead" || function == "GetAttacked")
            {
                if (const MWWorld::Ptr loaded = loadedPtrFor(subjectKey); !loaded.isEmpty())
                {
                    const CreatureStats& stats = loaded.getClass().getCreatureStats(loaded);
                    if (function == "GetDead")
                        return value(stats.isDead() ? 1.0 : 0.0);
                    return value(stats.getAttacked() ? 1.0 : 0.0);
                }
                return value(0.0);
            }
            if (function == "GetIsGhost")
                return value(MWWorld::scriptHost(mWorld) && MWWorld::scriptHost(mWorld)->isGhost(subjectKey));
            if (function == "GetBarterGold")
                return value(MWWorld::merchantBudget(mWorld, subjectKey));
            if (function == "GetInvestmentGold")
                return value(MWWorld::merchantInvestment(mWorld, subjectKey));
            if (function == "GetOffersServicesNow")
                return value(offersServicesNow(subjectKey));
            if (function == "GetCurrentAIPackage" || function == "GetCurrentAIProcedure"
                || function == "GetIsCurrentPackage" || function == "GetRestrained" || function == "GetUnconscious" || function == "IsRidingHorse"
                || function == "GetSleeping" || function == "GetSitting")
            {
                const ESM4::RuntimeActorAiState* ai = subjectState();
                const bool controller = MWWorld::Game::hasBaseCombatPackage(mWorld, subjectKey).value_or(false);
                if (function == "GetCurrentAIPackage")
                    return value(ESM4::nativeRuntimeCurrentAiPackage(
                        ai ? ai->mPackageType : ESM4::AIPackageType::Unknown, controller));
                if (function == "GetCurrentAIProcedure")
                    return value(controller ? ESM4::ScriptQuery::CombatProcedure
                            : ai == nullptr ? 0.0
                                            : static_cast<double>(ai->mProcedure));
                if (function == "GetIsCurrentPackage")
                    return value(!controller && ai != nullptr && !parameterKey.isNull() && ai->mPackage == parameterKey ? 1.0 : 0.0);
                if (function == "GetRestrained")
                    return value(ai != nullptr && ai->mRestrained ? 1.0 : 0.0);
                if (function == "GetUnconscious")
                    return value(MWWorld::scriptHost(mWorld) && MWWorld::scriptHost(mWorld)->isUnconscious(subjectKey));
                if (function == "GetSitting")
                    return value(MWWorld::Game::getSitting(mWorld, subjectKey, loadedPtrFor(subjectKey)));
                if (function == "GetSleeping")
                    return value(MWWorld::Game::getSleeping(mWorld, subjectKey, loadedPtrFor(subjectKey)));
                return value(ai != nullptr && !ai->mMount.isNull());
            }
            if (function == "GetFactionRank")
                return value(MWWorld::Game::getFactionRank(mWorld, subjectKey, parameterKey));
            if (function == "GetFactionRankDifference")
                return value(nativeFactionRankDifference(mWorld, subjectKey, parameterKey,
                    condition.mParameter2.mReferenceKey));
            if (function == "GetInFaction" || function == "GetPCInFaction")
            {
                const auto member = function == "GetPCInFaction" ? ESM::FormKey::dynamic("player", 1) : subjectKey;
                return value(MWWorld::Game::isInFaction(mWorld, member, parameterKey));
            }
            if (function == "GetDeadCount")
            {
                if (parameterKey.isNull())
                    return value(0.0);
                std::int32_t count = 0;
                for (const auto& [key, liveActor] : mActors)
                {
                    if (liveActor.mState.mBase != parameterKey)
                        continue;
                    if (const MWWorld::Ptr loaded = loadedPtrFor(key); !loaded.isEmpty()
                        && loaded.getClass().getCreatureStats(loaded).isDead())
                        ++count;
                }
                return value(count);
            }
            if (function == "IsInInterior")
            {
                const ESM4::Cell* cell = mWorld.getStore().search<ESM4::Cell>(subjectLocation->mCell);
                return value(cell != nullptr && (cell->mCellFlags & ESM4::CELL_Interior) != 0 ? 1.0 : 0.0);
            }
            if (function == "IsInCombat")
            {
                return value(MWWorld::Game::isInCombat(mWorld, subjectKey).value_or(false) ? 1.0 : 0.0);
            }
            if (function == "IsRaining" || function == "IsSnowing" || function == "IsPleasant")
            {
                const std::uint32_t classification = MWWorld::weatherClassification(mWorld.getCurrentWeather());
                const std::uint32_t flag = function == "IsRaining" ? ESM4::Weather::Classification_Rainy
                    : function == "IsSnowing" ? ESM4::Weather::Classification_Snow
                                               : ESM4::Weather::Classification_Pleasant;
                return value((classification & flag) != 0 ? 1.0 : 0.0);
            }
            if (function == "IsPlayerInJail")
                return value(mWorld.isPlayerInJail() ? 1.0 : 0.0);
            if (function == "GetEquipped")
            {
                if (!parameter.mIsFormId)
                    return ESM4::ConditionValue::unsupported();
                return value(staticIsEquipped(parameterKey) ? 1.0 : 0.0);
            }
            if (const auto flag = ESM4::playerFactionConditionFlag(function))
                return value((MWWorld::Game::getPlayerFactionFlags(mWorld, parameterKey).value_or(0)
                    & static_cast<std::uint8_t>(*flag)) != 0 ? 1.0 : 0.0);
            if (function == "IsSpellTarget")
            {
                if (!parameter.mIsFormId)
                    return ESM4::ConditionValue::unsupported();
                if (const MWWorld::Ptr loaded = loadedPtrFor(subjectKey); !loaded.isEmpty())
                    return value(loaded.getClass().getCreatureStats(loaded).getActiveSpells().isSpellActive(
                                      ESM::RefId(parameter.mReference))
                            ? 1.0
                            : 0.0);
                return value(0.0);
            }
            if (function == "GetInCellParam")
                return value(referenceInCell(condition.mParameter2.mReferenceKey.isNull() ? subjectKey
                    : condition.mParameter2.mReferenceKey, parameterKey));
            if (function == "GetPCFame")
            {
                const MWWorld::Ptr player = mWorld.getPlayerPtr();
                return value(player.isEmpty() || !player.getClass().isNpc()
                        ? 0.0
                        : player.getClass().getNpcStats(player).getReputation());
            }
            if (function == "IsCellOwner")
            {
                const ESM::FormKey factionKey = condition.mParameter2.mReferenceKey;
                const ESM4::Cell* cell = parameterKey.isNull()
                    ? nullptr
                    : mWorld.getStore().search<ESM4::Cell>(parameterKey);
                const std::optional<ESM::FormId> factionId = resolver.toFormId(factionKey);
                return value(cell != nullptr && factionId && subjectLocation->mCell == parameterKey
                        && MWWorld::Game::getCellOwner(mWorld, *cell) == *factionId
                    ? 1.0
                    : 0.0);
            }
            if (function == "GetInWorldspace")
            {
                if (!parameter.mIsFormId)
                    return value(0.0);
                const ESM4::Cell* cell = mWorld.getStore().search<ESM4::Cell>(subjectLocation->mCell);
                return value(cell != nullptr && cell->mParentKey == parameterKey ? 1.0 : 0.0);
            }
            if (function == "IsPlayersLastRiddenHorse")
                return value(isPlayersLastRiddenHorse(subjectKey) ? 1.0 : 0.0);
            if (function == "IsPlayerMovingIntoNewSpace")
                return value((mWorld.isPlayerTraveling() || mWorld.getPlayer().wasTeleported()) ? 1.0 : 0.0);
            if (function == "GetRandomPercent")
                return value(static_cast<double>(
                    stableChoice(snapshot.mActor, snapshot.mSelectionGeneration) % ESM4::RandomDraw::PercentileCount));
            if (function == "GetIsPlayableRace")
                return value(playableRace(loadedPtrFor(subjectKey), subjectLocation->mBase) ? 1.0 : 0.0);
            return ESM4::ConditionValue::unsupported();
        };
        return context;
    }

    ESM4::CalendarInstant OblivionAiService::now() const
    {
        if (mSimulationNow)
            return *mSimulationNow;
        const ESM::EpochTimeStamp stamp = mWorld.getTimeManager()->getEpochTimeStamp();
        return { stamp.mYear, stamp.mMonth, stamp.mDay, stamp.mGameHour };
    }

    bool OblivionAiService::reevaluateWaitingPackage(const LiveActor& live, const ESM4::AIPackage* package) const
    {
        const auto& state = live.mState;
        if (!package || package->mPackageFlags.has(ESM4::PackageFlag::MustComplete))
            return false;
        // A moving Find target can leave the allowed area while the seeker
        // is still on the same path. Recheck eligibility at the normal
        // selection interval, before refreshing the route through a door.
        if ((state.mPhase == ESM4::PackagePhase::Path || state.mPhase == ESM4::PackagePhase::Stalled)
            && findsReferenceWithoutFixedLocation(*package)
            && std::ranges::any_of(package->mCanonicalConditions, [](const auto& condition) {
                   return condition.mFunction == ESM4::FUN_IsInInterior || condition.mFunction == ESM4::FUN_GetInCell
                       || condition.mFunction == ESM4::FUN_GetInCellParam
                       || condition.mFunction == ESM4::FUN_GetInWorldspace;
               }))
            return true;
        const bool waiting = state.mPhase == ESM4::PackagePhase::Wait;
        if (waiting && state.mPackageType == ESM4::AIPackageType::Wander)
            return true;
        // A dialogue result can change an object or quest local used by an active
        // Follow or its stationary replacement without moving either actor.
        if ((waiting || reevaluateFollowContext(package))
            && std::ranges::any_of(package->mCanonicalConditions, [](const auto& condition) {
                   return condition.mFunction == ESM4::FUN_GetScriptVariable
                       || condition.mFunction == ESM4::FUN_GetQuestVariable;
               }))
            return true;
        // A higher priority conditional package can become eligible after a wait.
        if (state.mPackageType == ESM4::AIPackageType::Sleep && state.mSource == ESM4::PackageSource::Base)
            for (const auto& candidate : basePackages(state.mBase))
            {
                if (candidate.mKey == state.mPackage) break;
                if (!candidate.mConditions.empty() && candidate.mSchedule.activeWindow(now())) return true;
            }
        // A rest, fast travel or restored save can end a shift while the
        // actor is still walking to it. An ordinary wander may change course
        // before arrival unless the package requires reaching its location.
        const bool interruptibleWander = state.mPackageType == ESM4::AIPackageType::Wander
            && !package->mPackageFlags.has(ESM4::PackageFlag::MustReachLocation);
        return (waiting || interruptibleWander || state.mPackageType == ESM4::AIPackageType::Eat
                   || state.mPackageType == ESM4::AIPackageType::Sleep)
            && state.mScheduleWindow && ESM4::calendarHoursUntil(now(), state.mScheduleWindow->mEnd) <= 0;
    }

    bool OblivionAiService::hasExpiredOffscreenVisit(const LiveActor& live, const ESM4::AIPackage& package) const
    {
        const auto& state = live.mState;
        return !live.mConversation && state.mSource == ESM4::PackageSource::Base && package.mCanonicalConditions.empty()
            && state.mScheduleWindow && ESM4::calendarHoursUntil(now(), state.mScheduleWindow->mEnd) <= 0;
    }

    MWWorld::Ptr OblivionAiService::ptrFor(const ESM::FormKey& key) const
    {
        if (key.isNull())
            return {};
        if (MWWorld::Ptr result = loadedPtrFor(key); !result.isEmpty())
            return result;
        const ESM::FormKeyResolver resolver(mWorld.getContentFiles());
        const std::optional<ESM::FormId> id = resolver.toFormId(key);
        if (!id)
            return {};
        const auto findPlacedReference = [&](MWWorld::CellStore& cell) {
            MWWorld::Ptr result;
            // CellStore::getPtr(RefId) searches base objects. Here the command
            // names a placed reference, whose RefNum must match exactly.
            cell.forEach([&](const MWWorld::Ptr& ptr) {
                if (ptr.getCellRef().getRefNum() != *id) return true;
                result = ptr;
                return false;
            });
            return result;
        };
        // ESM4RefsStore resolves persistent exterior references from their
        // authored dummy group into the actual runtime cell. Metadata retains
        // the authored group for provenance; force-load the resolved parent.
        ESM::RefId resolvedParent;
        if (const auto* reference = mWorld.getStore().get<ESM4::ActorCharacter>().search(key))
            resolvedParent = reference->mParent;
        else if (const auto* creature = mWorld.getStore().get<ESM4::ActorCreature>().search(key))
            resolvedParent = creature->mParent;
        else if (const auto* object = mWorld.getStore().get<ESM4::Reference>().search(key))
            resolvedParent = object->mParent;
        if (!resolvedParent.empty())
        {
            auto& cell = mWorld.getWorldModel().getCell(resolvedParent);
            if (const MWWorld::Ptr result = findPlacedReference(cell); !result.isEmpty())
                return result;
        }
        const ESM::FormRecordMetadata* metadata = mWorld.getStore().getFormKeyIndex().resolve(key);
        if (metadata != nullptr && metadata->mParent)
            if (const std::optional<ESM::FormId> parent = resolver.toFormId(*metadata->mParent))
            {
                MWWorld::CellStore& cell = mWorld.getWorldModel().getCell(ESM::RefId(*parent));
                return findPlacedReference(cell);
            }
        return {};
    }

    std::optional<MWWorld::Ptr> OblivionAiService::findReference(const MWWorld::ConstPtr& actor,
        const ESM::FormKey& key, std::optional<std::uint32_t> objectType) const
    {
        if (actor.isEmpty() || (key.isNull() && !objectType))
            return std::nullopt;

        // Specific references and dynamic actors are already indexed by the
        // world model. Object IDs, however, name a base record and therefore
        // need the loaded reference scan below.
        if (!key.isNull())
        {
            const MWWorld::Ptr direct = ptrFor(key);
            if (!direct.isEmpty() && direct.getRefData().isEnabled()
                && (!objectType
                    || ESM4::packageObjectTypeMatches(*objectType,
                        static_cast<ESM::RecNameInts>(direct.getClass().getType()))))
                return direct;
        }

        std::vector<MWWorld::ConstPtr> candidates;
        const osg::Vec3f origin = actor.getRefData().getPosition().asVec3();
        const ESM::FormKeyResolver resolver(mWorld.getContentFiles());
        const auto baseOf = [&resolver](const MWWorld::ConstPtr& candidate) {
            const ESM::RefId baseId = candidate.getCellRef().getRefId();
            const ESM::FormId* id = baseId.getIf<ESM::FormId>();
            return id == nullptr ? ESM::FormKey{} : resolver.toFormKey(*id);
        };
        const auto matches = [&](const MWWorld::ConstPtr& candidate) {
            if (candidate.isEmpty() || !candidate.isInCell() || !candidate.getRefData().isEnabled())
                return false;
            if (objectType
                && !ESM4::packageObjectTypeMatches(*objectType,
                    static_cast<ESM::RecNameInts>(candidate.getClass().getType())))
                return false;
            return key.isNull() || baseOf(candidate) == key;
        };
        const auto collect = [&](const MWWorld::CellStore& cell) {
            cell.forEachConst([&](const MWWorld::ConstPtr& candidate) {
                if (matches(candidate))
                    candidates.push_back(candidate);
                return true;
            });
        };

        if (actor.isInCell())
        {
            collect(*actor.getCell());
            mWorld.getWorldModel().forEachLoadedCellStore([&](MWWorld::CellStore& cell) {
                if (&cell != actor.getCell())
                    collect(cell);
            });
        }
        else
            mWorld.getWorldModel().forEachLoadedCellStore([&](MWWorld::CellStore& cell) { collect(cell); });

        std::sort(candidates.begin(), candidates.end(), [&](const MWWorld::ConstPtr& left,
                                                                const MWWorld::ConstPtr& right) {
            const float leftDistance = distanceSquared(origin, left.getRefData().getPosition().asVec3());
            const float rightDistance = distanceSquared(origin, right.getRefData().getPosition().asVec3());
            if (leftDistance != rightDistance)
                return leftDistance < rightDistance;
            return left.getCellRef().getFormKey() < right.getCellRef().getFormKey();
        });
        if (candidates.empty())
            return std::nullopt;
        return mutablePtr(candidates.front());
    }

    ESM4::ConditionResult OblivionAiService::evaluateDialogueConditions(const MWWorld::Ptr& speaker,
        const MWWorld::Ptr& target, std::span<const ESM4::PackageCondition> conditions, bool diagnose,
        const DialogueConditionInputs* inputs, std::optional<int> serviceMenu) const
    {
        if (speaker.isEmpty() || !handles(speaker))
            return ESM4::ConditionResult::MissingContext;
        LiveActor contextActor;
        if (const auto existing = mActors.find(actorKey(speaker)); existing != mActors.end())
            contextActor.mState = existing->second.mState;
        contextActor.mState.mActor = actorKey(speaker);
        contextActor.mState.mBase = baseKey(speaker);
        contextActor.mState.mCell = cellKey(speaker);
        contextActor.mState.mTarget = target.isEmpty() ? ESM::FormKey{} : actorKey(target);
        DialogueConditionInputs immediate;
        if (!inputs)
        {
            immediate.mRandomDraw = [this]() -> unsigned {
                const auto combat = MWMechanics::combatService(mWorld);
                if (!combat)
                    throw std::invalid_argument("native dialogue requires a random authority");
                return combat->drawNativeRandom();
            };
            inputs = &immediate;
        }
        auto context = conditionContext(speaker, contextActor, inputs, &target);
        if (serviceMenu)
        {
            const auto resolve = std::move(context.mResolve);
            context.mResolve = [resolve, menu = *serviceMenu](const auto& condition, auto subject) {
                return condition.mFunction == ESM4::FUN_WhichServiceMenu ? value(menu) : resolve(condition, subject);
            };
        }
        if (diagnose)
        {
            const auto resolve = context.mResolve;
            context.mResolve = [resolve](const auto& condition, auto subject) {
                const auto value = resolve(condition, subject);
                Log(Debug::Info) << "Native dialogue condition: function=" << condition.mFunction
                    << " subject=" << static_cast<int>(subject) << " actual=" << value.mValue
                    << " status=" << static_cast<int>(value.mStatus) << " expected=" << condition.mComparisonValue
                    << " parameter=" << condition.mParameter1.mReferenceKey.serialize();
                return value;
            };
        }
        return ESM4::evaluateConditions(conditions, context);
    }

    ESM4::ConditionResult OblivionAiService::evaluateNativeIdleConditions(const MWWorld::Ptr& actor,
        std::span<const ESM4::PackageCondition> conditions, const DialogueConditionInputs& inputs) const
    {
        if (actor.isEmpty() || !handles(actor)) return ESM4::ConditionResult::MissingContext;
        LiveActor live;
        if (const auto found = mActors.find(actorKey(actor)); found != mActors.end())
            live.mState = found->second.mState;
        live.mState.mActor = actorKey(actor);
        live.mState.mBase = baseKey(actor);
        live.mState.mCell = cellKey(actor);
        live.mState.mTarget = {};
        const MWWorld::Ptr target;
        const auto context = conditionContext(actor, live, &inputs, &target);
        ESM4::NativeConditionEvaluationContext native;
        native.mHasActor = true;
        native.mResolveGlobal = context.mResolveGlobal;
        native.mResolve = [&](const ESM4::PackageCondition& authored, ESM4::ConditionSubject subject,
                              bool defaultReference) -> ESM4::ConditionValue {
            auto condition = authored;
            if (defaultReference && condition.mParameter1.mReferenceKey.isNull())
                condition.mParameter1.mReferenceKey = subject == ESM4::ConditionSubject::Target
                    ? actorKey(actor) : ESM::FormKey{};
            const auto& key = condition.mParameter1.mReferenceKey;
            const auto* scripts = MWWorld::scriptHost(mWorld);
            const auto function = ESM4::nativeConditionFunction(condition.mFunction);
            try
            {
                // These callbacks do not require the selected subject. Keep
                // their actual global/reference owners even when Target is null.
                switch (condition.mFunction)
                {
                    case ESM4::FUN_GetCurrentTime: return value(now().mHour);
                    case ESM4::FUN_GetPCMiscStat:
                        return scripts ? value(scripts->playerMiscStat(condition.mParameter1.mNumber))
                                       : ESM4::ConditionValue::missing();
                    case ESM4::OblivionCondition::GetPCInfamy:
                        return scripts ? value(static_cast<double>(scripts->playerInfamy()))
                                       : ESM4::ConditionValue::missing();
                    case ESM4::FUN_IsPCAMurderer:
                        return scripts ? value(scripts->playerIsMurderer() ? 1.0 : 0.0)
                                       : ESM4::ConditionValue::missing();
                    case ESM4::FUN_GetPCIsSex: return nativePlayerSexCondition(mWorld, condition.mParameter1.mNumber);
                    case ESM4::FUN_GetPCIsRace: return nativePlayerRaceCondition(mWorld, key);
                    case ESM4::OblivionCondition::GetIsPlayerBirthsign: return nativePlayerBirthsignCondition(mWorld, condition.mParameter1.mReferenceKey);
                    case ESM4::FUN_GetMenuMode:
                    {
                        auto* windows = MWBase::Environment::get().getWindowManagerOrNull();
                        if (!windows) return ESM4::ConditionValue::missing();
                        if (const auto active = Oblivion::queryMenuMode(*windows, condition.mParameter1.mNumber))
                            return value(*active);
                        return ESM4::ConditionValue::unsupported();
                    }
                    case ESM4::FUN_GetScriptVariable:
                    case ESM4::FUN_GetQuestVariable:
                    {
                        if (key.isNull()) return value(0);
                        if (!scripts) return ESM4::ConditionValue::missing();
                        const auto local = condition.mFunction == ESM4::FUN_GetScriptVariable
                            ? scripts->scriptVariable(key, condition.mParameter2.mNumber)
                            : scripts->questVariable(key, condition.mParameter2.mNumber);
                        return local ? value(*local) : ESM4::ConditionValue::missing();
                    }
                    case ESM4::FUN_GetQuestRunning:
                    case ESM4::FUN_GetStage:
                    case ESM4::FUN_GetStageDone:
                    {
                        if (!scripts) return ESM4::ConditionValue::missing();
                        const auto* quest = key.isNull() ? nullptr : scripts->findQuestState(key);
                        if (condition.mFunction == ESM4::FUN_GetQuestRunning) return value(quest && quest->mRunning);
                        if (condition.mFunction == ESM4::FUN_GetStage) return value(quest ? quest->mStage : 0);
                        return value(quest && std::binary_search(quest->mCompletedStages.begin(),
                            quest->mCompletedStages.end(), condition.mParameter2.mNumber));
                    }
                    case ESM4::FUN_IsRaining: case ESM4::FUN_IsSnowing: case ESM4::FUN_IsPleasant: case ESM4::FUN_IsCloudy:
                    {
                        const auto flags = MWWorld::weatherClassification(mWorld.getCurrentWeather());
                        const auto mask = condition.mFunction == ESM4::FUN_IsRaining ? ESM4::Weather::Classification_Rainy
                            : condition.mFunction == ESM4::FUN_IsSnowing ? ESM4::Weather::Classification_Snow
                            : condition.mFunction == ESM4::FUN_IsPleasant ? ESM4::Weather::Classification_Pleasant
                            : ESM4::Weather::Classification_Cloudy;
                        return value((flags & mask) != 0);
                    }
                    case ESM4::FUN_GetRandomPercent:
                    {
                        if (!inputs.mRandomDraw) return ESM4::ConditionValue::unsupported();
                        const auto draw = inputs.mRandomDraw();
                        if (!ESM4::RandomDraw::validRaw(draw)) return ESM4::ConditionValue::unsupported();
                        return value(draw % ESM4::RandomDraw::PercentileCount);
                    }
                    case ESM4::FUN_GetDeadCount:
                    {
                        const auto* combat = MWMechanics::combatService(mWorld);
                        return combat ? value(combat->getDeadCount(key)) : ESM4::ConditionValue::missing();
                    }
                    case ESM4::FUN_GetCurrentAIPackage:
                    case ESM4::FUN_IsWaiting:
                    case ESM4::FUN_GetCurrentAIProcedure:
                    {
                        const auto* current = state(actor);
                        const bool controller = MWWorld::Game::hasBaseCombatPackage(mWorld, actorKey(actor)).value_or(false);
                        std::optional<ESM4::NativePackageQueryView> selected;
                        if (current && (!current->mPackage.isNull() || !current->mScriptPackage.isNull()))
                        {
                            // A base controller cannot prove which upper
                            // package wins. Keep that owner distinction, and
                            // do not turn an unselected script slot into null.
                            if (current->mPackage.isNull() || current->mPackage.isDynamic()
                                || (controller && (condition.mFunction != ESM4::FUN_IsWaiting || !current->mScriptPackage.isNull())))
                                return ESM4::ConditionValue::unsupported();
                            const auto* record = package(current->mPackage);
                            if (!record) return ESM4::ConditionValue::missing();
                            if (record->mRawPKDT.size() != 4 && record->mRawPKDT.size() != 8)
                                return ESM4::ConditionValue::unsupported();
                            if (condition.mFunction == ESM4::FUN_IsWaiting && current->mScriptPackage.isNull()
                                && record->mPackageType == ESM4::AIPackageType::Escort
                                && ESM4::runtimeReferenceKey(current->mTarget) == ESM::FormKey::dynamic("player", 1))
                            {
                                // Combat suspends the escort. Otherwise use the same
                                // distance and door-side check that stops its movement.
                                return value(!MWWorld::Game::hasCombatController(mWorld, current->mActor).value_or(false)
                                    && (isPackageWaiting(current->mPackage)
                                        || waitsForEscortedPlayer(*current, *record,
                                            actor.getRefData().getPosition().asVec3())));
                            }
                            const bool hasFollowReference = record->mPackageType == ESM4::AIPackageType::Follow
                                && record->mTargetData.hasReference() && !current->mTarget.isNull()
                                && ESM4::runtimeReferenceKey(record->mTargetData.mReferenceKey)
                                    == ESM4::runtimeReferenceKey(current->mTarget);
                            auto flags = record->mData.flags;
                            if (hasFollowReference)
                            {
                                // Wait and StopWaiting mutate the selected PACK's bit at runtime.
                                constexpr auto waiting = static_cast<std::uint32_t>(ESM4::PackageFlag::Waiting);
                                if (isPackageWaiting(current->mPackage))
                                    flags |= waiting;
                                else
                                    flags &= ~waiting;
                            }
                            selected = ESM4::nativeAuthoredPackageQueryView(
                                record->mData.type, flags, hasFollowReference);
                            if (controller)
                            {
                                // IsWaiting needs no winner when both possible
                                // owners independently give the same answer.
                                // Package/procedure identity remains unresolved.
                                const auto authored = ESM4::nativePackageIsWaiting(selected);
                                const auto combat = ESM4::nativePackageIsWaiting(
                                    ESM4::nativeCombatControllerPackageView());
                                if (authored.mStatus == ESM4::ConditionValueStatus::Value
                                    && combat.mStatus == ESM4::ConditionValueStatus::Value
                                    && authored.mValue == combat.mValue)
                                    return authored;
                                return ESM4::ConditionValue::unsupported();
                            }
                        }
                        else if (controller)
                            selected = ESM4::nativeCombatControllerPackageView();
                        if (condition.mFunction == ESM4::FUN_GetCurrentAIPackage) return ESM4::nativeCurrentAiPackage(selected);
                        if (condition.mFunction == ESM4::FUN_IsWaiting) return ESM4::nativePackageIsWaiting(selected);
                        return ESM4::nativeCurrentAiProcedure(selected);
                    }
                    case ESM4::FUN_GetDayofWeek: return value(ESM4::calendarDayOfWeek(now()));
                    case ESM4::OblivionCondition::IsPlayerInJail: return value(mWorld.isPlayerInJail());
                    case ESM4::FUN_GetAmountSoldStolen: return value(ESM4::playerAmountSoldStolen(mWorld.runtimeStorage()->mSnapshots.mActive.get()));
                    case ESM4::OblivionCondition::GetPCFame:
                    {
                        const auto* combat = MWMechanics::combatService(mWorld);
                        const auto reputation = combat ? combat->playerReputation() : std::nullopt;
                        return reputation ? value(reputation->mFame) : ESM4::ConditionValue::missing();
                    }
                    case ESM4::FUN_GetPlayerInSEWorld: return playerRealmCondition();
                }
                if (subject == ESM4::ConditionSubject::Target) return ESM4::ConditionValue::unsupported();
                // Reject mismatched command labels from extended layouts;
                // they cannot select another game's handler in native TES4.
                if (!function || function->mName != ESM4::conditionFunctionName(condition.mFunction))
                    return ESM4::ConditionValue::unsupported();
                return context.mResolve(condition, subject);
            }
            catch (const std::invalid_argument&) { return ESM4::ConditionValue::unsupported(); }
        };
        return ESM4::evaluateNativeConditions(conditions, native);
    }

    ESM4::ConditionValue OblivionAiService::playerRealmCondition() const
    {
        const auto* combat = MWMechanics::combatService(mWorld);
        const auto realm = combat ? combat->playerInShiveringIsles() : std::nullopt;
        return realm ? value(*realm ? 1.0 : 0.0) : ESM4::ConditionValue::missing();
    }

    bool OblivionAiService::matchesRace(
        const MWWorld::Ptr& actor, const ESM::FormKey& base, const ESM::FormKey& race) const
    {
        return !race.isNull() && nativeNpcRace(mWorld, actor, base) == race;
    }

    bool OblivionAiService::matchesClass(const MWWorld::Ptr& actor, const ESM::FormKey& base,
        const ESM::FormKey& expected) const
    {
        const auto* cls = mWorld.getStore().search<ESM4::Class>(expected);
        const auto actual = nativeClassId(mWorld, actor, base);
        return cls && !(cls->mFlags & ESM4::Rec_Deleted) && actual == ESM::RefId(cls->mId);
    }

    bool OblivionAiService::isGuard(const MWWorld::Ptr& actor) const
    {
        return !actor.isEmpty() && actor.getType() == ESM::REC_NPC_4 && nativeIsGuard(mWorld, actor, baseKey(actor));
    }

    bool OblivionAiService::playableRace(const MWWorld::Ptr& actor, const ESM::FormKey& base) const
    {
        ESM::RefId race;
        if (!actor.isEmpty() && actor == mWorld.getPlayerPtr())
            race = actor.get<ESM::NPC>()->mBase->mRace;
        else
        {
            const ESM4::Npc* npc = !actor.isEmpty() && actor.getClass().getType() == ESM::REC_NPC_4
                ? actor.get<ESM4::Npc>()->mBase : mWorld.getStore().search<ESM4::Npc>(base);
            if (npc == nullptr)
                return false;
            race = ESM::RefId(npc->mRace);
        }
        const auto* definition = mWorld.getStore().get<ESM4::Race>().search(race);
        return definition && (definition->mRaceFlags & 1) != 0;
    }

    ESM4::ConditionEvaluationContext OblivionAiService::conditionContext(
        const MWWorld::Ptr& actor, const LiveActor& live, const DialogueConditionInputs* dialogue,
        const MWWorld::Ptr* boundTarget) const
    {
        ESM4::ConditionEvaluationContext context;
        // Dialogue already owns a resolved listener. Keep that exact context,
        // including valid draft/dynamic references not yet in the AI registry.
        const MWWorld::Ptr target = boundTarget ? *boundTarget : ptrFor(live.mState.mTarget);
        context.mHasTarget = !target.isEmpty();
        // A reference run-on context is always syntactically available.  The
        // resolver still returns MissingContext when the encoded reference
        // cannot be resolved; advertising it here prevents a valid explicit
        // run-on condition from being rejected before its typed resolver is
        // called.
        context.mHasReference = true;
        context.mHasPlayer = !mWorld.getPlayerPtr().isEmpty();
        context.mResolveGlobal = [this](const ESM::FormKey& key) -> std::optional<double> {
            const ESM4::GlobalVariable* global = mWorld.getStore().search<ESM4::GlobalVariable>(key);
            if (global == nullptr || global->mEditorId.empty())
                return std::nullopt;
            if (Misc::StringUtils::ciEqual(global->mEditorId, "GameHour"))
                return now().mHour;
            return static_cast<double>(MWWorld::Game::globals(mWorld)[MWWorld::GlobalVariableName(global->mEditorId)].getFloat());
        };
        const auto resolveGlobal = context.mResolveGlobal;
        context.mResolve = [this, actor, target, &live, resolveGlobal, dialogue](const ESM4::PackageCondition& condition,
                           ESM4::ConditionSubject subject) -> ESM4::ConditionValue {
            if (condition.mFunction == ESM4::FUN_GetAmountSoldStolen)
                return value(ESM4::playerAmountSoldStolen(mWorld.runtimeStorage()->mSnapshots.mActive.get()));
            if (condition.mFunction == ESM4::OblivionCondition::GetPCInfamy)
            {
                const auto* scripts = MWWorld::scriptHost(mWorld);
                return scripts ? ESM4::ConditionValue::value(static_cast<double>(scripts->playerInfamy()))
                               : ESM4::ConditionValue::missing();
            }
            if (condition.mFunction == ESM4::FUN_IsPCAMurderer)
            {
                const auto* scripts = MWWorld::scriptHost(mWorld);
                return scripts ? ESM4::ConditionValue::value(scripts->playerIsMurderer() ? 1.0 : 0.0)
                               : ESM4::ConditionValue::missing();
            }
            if (condition.mFunction == ESM4::FUN_GetIsClassDefault)
                return ESM4::ConditionValue::value(
                    MWWorld::oblivionIsClassDefault(mWorld, condition.mParameter1.mReferenceKey) ? 1.0 : 0.0);
            if (condition.mFunction == ESM4::FUN_GetClassDefaultMatch)
                return ESM4::ConditionValue::value(MWWorld::oblivionClassDefaultMatch(mWorld));
            if (condition.mFunction == ESM4::OblivionCondition::IsTurnArrest)
            {
                auto* combat = MWMechanics::combatService(mWorld);
                return combat ? ESM4::ConditionValue::value(combat->consumeTurnArrest() ? 1.0 : 0.0)
                              : ESM4::ConditionValue::missing();
            }
            MWWorld::Ptr subjectPtr;
            switch (subject)
            {
                case ESM4::ConditionSubject::Self:
                    subjectPtr = actor;
                    break;
                case ESM4::ConditionSubject::Target:
                    subjectPtr = target;
                    break;
                case ESM4::ConditionSubject::Reference:
                    subjectPtr = ptrFor(condition.mRunOnReferenceKey);
                    break;
                case ESM4::ConditionSubject::Player:
                    subjectPtr = mWorld.getPlayerPtr();
                    break;
                case ESM4::ConditionSubject::CombatTarget:
                    // Combat target state belongs to M15.  The M14 context
                    // deliberately advertises no combat target, so this is
                    // normally unreachable; retaining the target adapter
                    // keeps the resolver total for explicit test contexts.
                    subjectPtr = target;
                    break;
                case ESM4::ConditionSubject::LinkedReference:
                    subjectPtr = ptrFor(condition.mRunOnReferenceKey);
                    break;
            }
            if (condition.mFunction == ESM4::OblivionCondition::GetIsPlayerBirthsign)
                return nativePlayerBirthsignCondition(mWorld, condition.mParameter1.mReferenceKey);
            if (condition.mFunction == ESM4::FUN_GetPCIsSex)
                return nativePlayerSexCondition(mWorld, condition.mParameter1.mNumber);
            if (condition.mFunction == ESM4::FUN_GetPCIsRace)
                return nativePlayerRaceCondition(mWorld, condition.mParameter1.mReferenceKey);
            if (condition.mFunction == ESM4::FUN_GetPlayerInSEWorld)
                return playerRealmCondition();
            if (subjectPtr.isEmpty())
                return ESM4::ConditionValue::missing();

            const std::string_view function = ESM4::conditionFunctionName(condition.mFunction);
            const ESM4::ConditionParameter& parameter = condition.mParameter1;
            const ESM::FormKey parameterKey = parameter.mReferenceKey;
            const auto comparisonPtr = [&]() {
                if (!parameterKey.isNull())
                    return ptrFor(parameterKey);
                // Native run-on-target swaps both contexts before the null
                // first reference/actor parameter takes the opposite context.
                return subject == ESM4::ConditionSubject::Target ? actor : target;
            };
            const auto sameCell = [&]() {
                const MWWorld::Ptr comparison = comparisonPtr();
                return !comparison.isEmpty() && subjectPtr.isInCell() && comparison.isInCell()
                    && subjectPtr.getCell() == comparison.getCell();
            };
            const auto nativeStats = [&]() -> const CreatureStats& {
                return subjectPtr.getClass().getCreatureStats(subjectPtr);
            };
            const auto subjectKey = subjectPtr == mWorld.getPlayerPtr()
                ? ESM::FormKey::dynamic("player", 1) : subjectPtr.getCellRef().getFormKey();
            const auto playerPtr = mWorld.getPlayerPtr();
            const auto playerNpcStats = [&]() -> const NpcStats* {
                return !playerPtr.isEmpty() && playerPtr.getClass().isNpc()
                    ? &playerPtr.getClass().getNpcStats(playerPtr)
                    : nullptr;
            };
            const auto actorValue = [&]() -> ESM4::ConditionValue {
                if (parameter.mNumber < 0 || parameter.mNumber >= ESM4::AV::Count)
                    return ESM4::ConditionValue::unsupported();
                if (dialogue && dialogue->mActorValue)
                    if (const auto projected = dialogue->mActorValue(subjectPtr,
                            static_cast<std::uint8_t>(parameter.mNumber)))
                        return *projected;
                try
                {
                    if (const auto native = MWWorld::Game::getScriptActorValue(mWorld,
                            actorKey(subjectPtr), static_cast<std::uint8_t>(parameter.mNumber), false))
                        return value(*native);
                }
                catch (const std::invalid_argument&)
                {
                    return ESM4::ConditionValue::unsupported();
                }
                const std::int32_t index = parameter.mNumber;
                if (index >= 0 && index < ESM::Attribute::Length)
                    return value(nativeStats().getAttribute(ESM::Attribute::indexToRefId(index)).getModified());
                if (index == ESM4::AV::Health)
                    return value(nativeStats().getHealth().getCurrent());
                if (index == ESM4::AV::Magicka)
                    return value(nativeStats().getMagicka().getCurrent());
                if (index == ESM4::AV::Fatigue)
                    return value(nativeStats().getFatigue().getCurrent());
                if (index == ESM4::AV::Encumbrance)
                    return value(subjectPtr.getClass().getEncumbrance(subjectPtr));
                const auto& skills = actorValueSkills();
                if (ESM4::AV::isSkill(index))
                    return value(subjectPtr.getClass().getSkill(subjectPtr, skills[ESM4::AV::skillIndex(index)]));
                return ESM4::ConditionValue::unsupported();
            };
            const ESM4::RuntimeActorAiState* subjectAi = state(actorKey(subjectPtr));
            const ESM4::RuntimeActorAiState emptyAi;
            const ESM4::RuntimeActorAiState& currentAi = actorKey(subjectPtr) == live.mState.mActor
                ? live.mState
                : subjectAi != nullptr ? *subjectAi : emptyAi;
            if (function == "GetCurrentTime")
                return value(now().mHour);
            if (function == "GetLocked")
                return value(subjectPtr.getCellRef().isLocked() ? 1.0 : 0.0);
            if (function == "GetActorValue")
                return actorValue();
            if (function == "GetDistance")
            {
                const MWWorld::Ptr comparison = comparisonPtr();
                if (comparison.isEmpty())
                    return ESM4::ConditionValue::missing();
                if (!subjectPtr.isInCell() || !comparison.isInCell()
                    || subjectPtr.getCell()->getCell()->getWorldSpace() != comparison.getCell()->getCell()->getWorldSpace())
                    return value(std::numeric_limits<float>::max());
                return value((subjectPtr.getRefData().getPosition().asVec3()
                                 - comparison.getRefData().getPosition().asVec3()).length());
            }
            if (function == "GetLineOfSight")
            {
                const MWWorld::Ptr comparison = comparisonPtr();
                return comparison.isEmpty() ? ESM4::ConditionValue::missing()
                    : value(oblivionScriptLineOfSight(mWorld, subjectPtr, comparison) ? 1.0 : 0.0);
            }
            if (function == "GetIgnoreFriendlyHits")
            {
                const auto ignored = MWWorld::Game::getIgnoreFriendlyHits(mWorld, actorKey(subjectPtr));
                return ignored ? value(*ignored ? 1.0 : 0.0) : ESM4::ConditionValue::missing();
            }
            if (function == "GetFriendHit")
            {
                const auto comparison = parameterKey.isNull()
                    ? actorKey(subject == ESM4::ConditionSubject::Target ? actor : target) : parameterKey;
                const auto hits = MWWorld::Game::getFriendHit(mWorld, actorKey(subjectPtr), comparison);
                return hits ? value(*hits) : ESM4::ConditionValue::missing();
            }
            if (function == "GetIsInSameCell")
                return value(sameCell() ? 1.0 : 0.0);
            if (function == "GetDisabled")
                return value(MWWorld::Game::getReferenceEnabled(mWorld, actorKey(subjectPtr)).value_or(true) ? 0.0 : 1.0);
            if (function == "GetKnockedState" || function == "IsLeftUp" || function == "IsFacingUp"
                || function == "IsWeaponOut" || function == "GetWeaponAnimType")
            {
                try
                {
                    const auto key = actorKey(subjectPtr);
                    const auto result = function == "IsLeftUp" ? MWWorld::Game::getScriptIsLeftUp(mWorld, key)
                        : function == "IsFacingUp" ? MWWorld::Game::getScriptIsFacingUp(mWorld, key)
                        : function == "IsWeaponOut" ? MWWorld::Game::getScriptIsWeaponOut(mWorld, key)
                        : function == "GetWeaponAnimType" ? MWWorld::Game::getScriptWeaponAnimationType(mWorld, key)
                        : MWWorld::Game::getScriptKnockedState(mWorld, key);
                    return value(result.value_or(0.0));
                }
                catch (const std::invalid_argument&) { return ESM4::ConditionValue::unsupported(); }
            }
            if (function == "IsInDangerousWater")
                return value(MWWorld::oblivionActorInDangerousWater(mWorld, subjectPtr));
            if (function == "IsSwimming")
                return MWWorld::Game::physics(mWorld) ? value(mWorld.isSwimming(subjectPtr)) : ESM4::ConditionValue::missing();
            if (function == "GetDead")
                return value(nativeStats().isDead() ? 1.0 : 0.0);
            if (function == "GetIsCreature")
                return value(subjectPtr.getClass().getType() == ESM::REC_CREA4 ? 1.0 : 0.0);
            if (function == "GetCrime")
            {
                const auto* combat = MWMechanics::combatService(mWorld);
                // Check the crime manager's list for this offense.
                return combat && !combat->crimeContracts().hasUnresolvedIncidents()
                    ? value(0.0) : ESM4::ConditionValue::missing();
            }
            if (function == "GetCrimeGold" || function == "CanPayCrimeGold")
            {
                if (!subjectPtr.getClass().isActor())
                    return value(0.0);
                const auto* combat = MWMechanics::combatService(mWorld);
                const auto bounty = combat ? combat->crimeBounty(actorKey(subjectPtr)) : std::nullopt;
                if (!bounty)
                    return ESM4::ConditionValue::missing();
                if (function == "GetCrimeGold")
                    return value(*bounty);
                const int gold = subjectPtr.getClass().getContainerStore(subjectPtr).count(
                    MWWorld::ContainerStore::sGoldId);
                return value(gold >= *bounty ? 1.0 : 0.0);
            }
            if (function == "GetGold")
            {
                const MWWorld::Ptr gold = subjectPtr.getClass().getContainerStore(subjectPtr).search(
                    MWWorld::ContainerStore::sGoldId);
                return value(gold.isEmpty() ? 0.0 : gold.getCellRef().getCount());
            }
            if (function == "GetTalkedToPC")
            {
                const auto* scripts = MWWorld::scriptHost(mWorld);
                return scripts ? value(scripts->hasTalkedToPlayer(subjectKey) ? 1.0 : 0.0)
                               : ESM4::ConditionValue::missing();
            }
            if (function == "GetTrespassWarningLevel")
            {
                auto* state = MWWorld::activeSnapshot(mWorld);
                return value(state ? ESM4::TrespassVisit(state->mPlayer).warningLevel(subjectKey) : -1);
            }
            if (function == "GetScriptVariable")
            {
                if (parameterKey.isNull())
                    return value(0.0);
                const MWWorld::OblivionScriptManager* scripts = MWWorld::scriptHost(mWorld);
                if (scripts == nullptr)
                    return ESM4::ConditionValue::missing();
                const std::optional<double> local = scripts->scriptVariable(parameterKey, condition.mParameter2.mNumber);
                return local ? value(*local) : ESM4::ConditionValue::missing();
            }
            if (function == "GetQuestRunning" || function == "GetStage" || function == "GetStageDone")
            {
                const MWWorld::OblivionScriptManager* scripts = MWWorld::scriptHost(mWorld);
                const ESM4::RuntimeQuestState* quest
                    = scripts == nullptr || parameterKey.isNull() ? nullptr : scripts->findQuestState(parameterKey);
                if (function == "GetQuestRunning")
                    return value(quest != nullptr && quest->mRunning ? 1.0 : 0.0);
                if (function == "GetStage")
                    return value(quest == nullptr ? 0.0 : quest->mStage);
                return value(quest != nullptr
                        && std::binary_search(quest->mCompletedStages.begin(), quest->mCompletedStages.end(),
                            condition.mParameter2.mNumber)
                    ? 1.0
                    : 0.0);
            }
            if (function == "GetItemCount")
            {
                if (!parameter.mIsFormId)
                    return ESM4::ConditionValue::unsupported();
                return residentItemCount(mWorld, subjectPtr, parameterKey);
            }
            if (function == "GetLevel")
                return value(nativeStats().getLevel());
            if (function == "GetArmorRating")
                return value(subjectPtr.getClass().getArmorRating(subjectPtr, false));
            if (function == "GetBarterGold")
                return value(MWWorld::merchantBudget(mWorld, actorKey(subjectPtr)));
            if (function == "GetInvestmentGold")
                return value(MWWorld::merchantInvestment(mWorld, actorKey(subjectPtr)));
            if (function == "GetOffersServicesNow")
                return value(offersServicesNow(actorKey(subjectPtr)));
            if (function == "GetCurrentAIPackage")
                return value(ESM4::nativeRuntimeCurrentAiPackage(currentAi.mPackageType,
                    MWWorld::Game::hasBaseCombatPackage(mWorld, actorKey(subjectPtr)).value_or(false)));
            if (function == "GetCurrentAIProcedure")
                return value(MWWorld::Game::hasBaseCombatPackage(mWorld, actorKey(subjectPtr)).value_or(false)
                        ? ESM4::ScriptQuery::CombatProcedure : static_cast<double>(currentAi.mProcedure));
            if (function == "GetIsCurrentPackage")
                return value(!MWWorld::Game::hasBaseCombatPackage(mWorld, actorKey(subjectPtr)).value_or(false)
                    && !parameterKey.isNull() && currentAi.mPackage == parameterKey ? 1.0 : 0.0);
            if (function == "GetDetectionLevel")
            {
                const MWWorld::Ptr comparison = comparisonPtr();
                if (comparison.isEmpty())
                    return ESM4::ConditionValue::missing();
                return value(detection(subjectPtr, comparison).mLevel);
            }
            if (function == "GetDetected")
            {
                const MWWorld::Ptr comparison = comparisonPtr();
                if (comparison.isEmpty())
                    return ESM4::ConditionValue::missing();
                return value(ESM4::nativeGetDetected(detection(subjectPtr, comparison)) ? 1.0 : 0.0);
            }
            if (function == "GetSleeping")
                return value(MWWorld::Game::getSleeping(mWorld, actorKey(subjectPtr), subjectPtr));
            if (function == "GetAttacked")
                return value(nativeStats().getAttacked() ? 1.0 : 0.0);
            if (function == "GetFactionRank")
                return value(MWWorld::Game::getFactionRank(mWorld, subjectKey, parameterKey));
            if (function == "GetFactionRankDifference")
                return value(nativeFactionRankDifference(mWorld, subjectKey, parameterKey,
                    condition.mParameter2.mReferenceKey));
            if (function == "GetInFaction")
                return value(MWWorld::Game::isInFaction(mWorld, subjectKey, parameterKey));
            if (function == "GetPCMiscStat")
            {
                const auto* scripts = MWWorld::scriptHost(mWorld);
                return scripts ? value(scripts->playerMiscStat(condition.mParameter1.mNumber))
                               : ESM4::ConditionValue::missing();
            }
            if (function == "GetQuestVariable")
            {
                if (parameterKey.isNull())
                    return value(0.0);
                const MWWorld::OblivionScriptManager* scripts = MWWorld::scriptHost(mWorld);
                if (scripts == nullptr)
                    return ESM4::ConditionValue::missing();
                const std::optional<double> local = scripts->questVariable(parameterKey, condition.mParameter2.mNumber);
                return local ? value(*local) : ESM4::ConditionValue::missing();
            }
            if (function == "GetDeadCount")
            {
                if (parameterKey.isNull())
                    return value(0.0);
                std::int32_t count = 0;
                mWorld.getWorldModel().forEachLoadedCellStore([&](MWWorld::CellStore& cell) {
                    cell.forEachConst([&](const MWWorld::ConstPtr& candidate) {
                        if (!nativeActor(candidate) || baseKey(candidate) != parameterKey)
                            return true;
                        const MWWorld::Ptr mutableCandidate(
                            const_cast<MWWorld::LiveCellRefBase*>(candidate.mRef),
                            const_cast<MWWorld::CellStore*>(candidate.mCell));
                        if (mutableCandidate.getClass().getCreatureStats(mutableCandidate).isDead())
                            ++count;
                        return true;
                    });
                });
                return value(count);
            }
            if (function == "GetNoRumors")
                return value(MWWorld::scriptHost(mWorld) && MWWorld::scriptHost(mWorld)->hasNoRumors(actorKey(subjectPtr)));
            if (function == "GetIsAlerted")
                return value(MWWorld::Game::getAlerted(mWorld, actorKey(subjectPtr)) ? 1.0 : 0.0);
            if (function == "GetIsGhost")
                return value(MWWorld::scriptHost(mWorld) && MWWorld::scriptHost(mWorld)->isGhost(actorKey(subjectPtr)));
            if (function == "GetUnconscious")
                return value(MWWorld::scriptHost(mWorld) && MWWorld::scriptHost(mWorld)->isUnconscious(actorKey(subjectPtr)));
            if (function == "GetRestrained")
                return value(currentAi.mRestrained ? 1.0 : 0.0);
            if (function == "IsMoving")
            {
                const Movement& movement = subjectPtr.getClass().getMovementSettings(subjectPtr);
                return value(std::hypot(movement.mPosition[0], movement.mPosition[1]) > 0.01 ? 1.0 : 0.0);
            }
            if (function == "IsSneaking")
                return value(nativeStats().getMovementFlag(CreatureStats::Flag_Sneak) ? 1.0 : 0.0);
            if (function == "IsRunning")
                return value(nativeStats().getMovementFlag(CreatureStats::Flag_Run) ? 1.0 : 0.0);
            if (function == "IsInCombat")
            {
                return value(MWWorld::Game::isInCombat(mWorld, actorKey(subjectPtr)).value_or(false) ? 1.0 : 0.0);
            }
            if (function == "IsRaining")
                return value((MWWorld::weatherClassification(mWorld.getCurrentWeather()) & ESM4::Weather::Classification_Rainy)
                        != 0
                    ? 1.0
                    : 0.0);
            if (function == "IsSnowing")
                return value((MWWorld::weatherClassification(mWorld.getCurrentWeather()) & ESM4::Weather::Classification_Snow)
                        != 0
                    ? 1.0
                    : 0.0);
            if (function == "IsInInterior")
                return value(subjectPtr.isInCell() && !subjectPtr.getCell()->isExterior() ? 1.0 : 0.0);
            if (function == "IsRidingHorse")
                return value(!currentAi.mMount.isNull() ? 1.0 : 0.0);
            if (function == "IsActor")
                return value(subjectPtr.getClass().isActor() ? 1.0 : 0.0);
            if (function == "GetVampire")
            {
                if (!subjectPtr.getClass().isActor())
                    return value(0.0);
                try
                {
                    if (const auto native = MWWorld::Game::getVampire(mWorld, actorKey(subjectPtr)))
                        return value(*native ? 1.0 : 0.0);
                }
                catch (const std::invalid_argument&)
                {
                    return ESM4::ConditionValue::unsupported();
                }
                return ESM4::ConditionValue::missing();
            }
            if (function == "IsEssential")
                return value(subjectPtr.getClass().isEssential(subjectPtr) ? 1.0 : 0.0);
            if (function == "GetPCInFaction")
                return value(MWWorld::Game::isInFaction(mWorld, ESM::FormKey::dynamic("player", 1), parameterKey));
            if (function == "GetDisposition")
            {
                const auto peer = comparisonPtr();
                const auto disposition = MWWorld::Game::getScriptDisposition(mWorld, actorKey(subjectPtr),
                    peer.isEmpty() ? ESM::FormKey{} : actorKey(peer));
                return disposition ? value(*disposition) : ESM4::ConditionValue::missing();
            }
            if (function == "GetIsID")
            {
                if (actorKey(subjectPtr).isNull())
                    return value(!parameterKey.isNull() && baseKey(subjectPtr) == parameterKey ? 1.0 : 0.0);
                const auto base = MWWorld::Game::getReferenceBaseKey(mWorld, actorKey(subjectPtr));
                return value(base && !parameterKey.isNull() && *base == parameterKey ? 1.0 : 0.0);
            }
            if (function == "IsTrespassing")
                return nativeTrespassCondition(mWorld, subjectPtr, baseKey(subjectPtr), cellKey(subjectPtr));
            if (function == "IsInMyOwnedCell")
                return nativeOwnedCellCondition(mWorld, subjectPtr);
            if (function == "IsGuard")
                return value(isGuard(subjectPtr) ? 1.0 : 0.0);
            if (function == "GetIsClass")
                return value(matchesClass(subjectPtr, baseKey(subjectPtr), parameterKey) ? 1.0 : 0.0);
            if (function == "GetDisease")
                return value(nativeHasDisease(mWorld, actorKey(subjectPtr), baseKey(subjectPtr)));
            if (function == "SameSex" || function == "SameRace" || function == "SameSexAsPC")
            {
                const auto peer = function == "SameSexAsPC" ? mWorld.getPlayerPtr() : comparisonPtr();
                if (peer.isEmpty()) return value(0.0);
                if (function == "SameRace")
                {
                    const auto first = nativeNpcRace(mWorld, subjectPtr, baseKey(subjectPtr));
                    const auto second = nativeNpcRace(mWorld, peer, baseKey(peer));
                    return value(first && second && *first == *second ? 1.0 : 0.0);
                }
                const auto first = nativeNpcFemale(mWorld, subjectPtr, baseKey(subjectPtr));
                const auto second = nativeNpcFemale(mWorld, peer, baseKey(peer));
                return value(first && second && *first == *second ? 1.0 : 0.0);
            }
            if (function == "GetIsRace")
                return value(matchesRace(subjectPtr, baseKey(subjectPtr), parameterKey) ? 1.0 : 0.0);
            if (function == "GetIsSex")
            {
                // The TES4 player intentionally uses the shared ESM::NPC
                // mechanics proxy. Its current race/sex are authoritative,
                // including character-generation edits and reloads.
                if (subjectPtr == mWorld.getPlayerPtr())
                {
                    const ESM::NPC& player = *subjectPtr.get<ESM::NPC>()->mBase;
                    return value(parameter.mNumber == (player.isMale() ? 0 : 1) ? 1.0 : 0.0);
                }
                if (subjectPtr.getClass().getType() != ESM::REC_NPC_4)
                    return value(0.0);
                const ESM4::Npc& npc = *subjectPtr.get<ESM4::Npc>()->mBase;
                const bool female = (npc.mBaseConfig.tes4.flags & ESM4::Npc::TES4_Female) != 0;
                return value(parameter.mNumber == (female ? 1 : 0) ? 1.0 : 0.0);
            }
            if (function == "GetIsReference")
            {
                const ESM::FormKey comparisonKey = !parameterKey.isNull() ? parameterKey
                    : subject == ESM4::ConditionSubject::Target ? actorKey(actor)
                    : target.isEmpty() ? ESM::FormKey{} : actorKey(target);
                return value(!comparisonKey.isNull()
                    && actorKey(subjectPtr) == ESM4::runtimeReferenceKey(comparisonKey) ? 1.0 : 0.0);
            }
            if (function == "GetInCell")
                return value(ESM4::cellConditionMatches(mWorld.getStore().get<ESM4::Cell>().search(cellKey(subjectPtr)),
                    mWorld.getStore().get<ESM4::Cell>().search(parameterKey)) ? 1.0 : 0.0);
            if (function == "GetDayofWeek")
                return value(ESM4::calendarDayOfWeek(now()));
            if (function == "IsPlayerInJail")
                return value(mWorld.isPlayerInJail() ? 1.0 : 0.0);
            if (function == "GetEquipped")
            {
                if (!parameter.mIsFormId)
                    return ESM4::ConditionValue::unsupported();
                return value(subjectPtr.getClass().getInventoryStore(subjectPtr).isEquipped(
                                  ESM::RefId(parameter.mReference))
                        ? 1.0
                        : 0.0);
            }
            if (const auto flag = ESM4::playerFactionConditionFlag(function))
                return value((MWWorld::Game::getPlayerFactionFlags(mWorld, parameterKey).value_or(0)
                    & static_cast<std::uint8_t>(*flag)) != 0 ? 1.0 : 0.0);
            if (function == "IsSpellTarget")
            {
                if (!parameter.mIsFormId)
                    return ESM4::ConditionValue::unsupported();
                // Active spell identity is already maintained by the shared
                // actor-effects subsystem; M16 owns casting, not this query.
                return value(nativeStats().getActiveSpells().isSpellActive(ESM::RefId(parameter.mReference))
                        ? 1.0
                        : 0.0);
            }
            if (function == "GetInCellParam")
                return value(referenceInCell(condition.mParameter2.mReferenceKey.isNull() ? subjectKey
                    : condition.mParameter2.mReferenceKey, parameterKey));
            if (function == "GetPCFame")
                return value(playerNpcStats() == nullptr ? 0.0 : playerNpcStats()->getReputation());
            if (function == "IsPleasant")
                return value((MWWorld::weatherClassification(mWorld.getCurrentWeather()) & ESM4::Weather::Classification_Pleasant)
                        != 0
                    ? 1.0
                    : 0.0);
            if (function == "IsCellOwner")
            {
                const ESM::FormKey factionKey = condition.mParameter2.mReferenceKey;
                const ESM::FormKey currentCell = cellKey(subjectPtr);
                const ESM4::Cell* cell = parameterKey.isNull() ? nullptr : mWorld.getStore().search<ESM4::Cell>(parameterKey);
                if (cell == nullptr || factionKey.isNull() || currentCell != parameterKey)
                    return value(0.0);
                const std::optional<ESM::FormId> factionId
                    = ESM::FormKeyResolver(mWorld.getContentFiles()).toFormId(factionKey);
                return value(factionId && MWWorld::Game::getCellOwner(mWorld, *cell) == *factionId ? 1.0 : 0.0);
            }
            if (function == "GetInWorldspace")
            {
                if (!parameter.mIsFormId || !subjectPtr.isInCell())
                    return value(0.0);
                return value(subjectPtr.getCell()->getCell()->getWorldSpace() == ESM::RefId(parameter.mReference)
                        ? 1.0
                        : 0.0);
            }
            if (function == "IsPlayersLastRiddenHorse")
                return value(isPlayersLastRiddenHorse(actorKey(subjectPtr)) ? 1.0 : 0.0);
            if (function == "IsPlayerMovingIntoNewSpace")
                return value((mWorld.isPlayerTraveling() || mWorld.getPlayer().wasTeleported()) ? 1.0 : 0.0);
            if (function == "GetIsPlayableRace")
                return value(playableRace(subjectPtr, baseKey(subjectPtr)) ? 1.0 : 0.0);
            if (function == "GetSitting")
                return value(MWWorld::Game::getSitting(mWorld, actorKey(subjectPtr), subjectPtr));
            if (function == "GetGlobalValue")
            {
                const auto global = resolveGlobal(parameterKey);
                return global ? value(*global) : ESM4::ConditionValue::missing();
            }
            if (function == "GetRandomPercent")
            {
                if (dialogue)
                {
                    if (!dialogue->mRandomDraw)
                        return ESM4::ConditionValue::unsupported();
                    const unsigned raw = dialogue->mRandomDraw();
                    if (!ESM4::RandomDraw::validRaw(raw))
                        throw std::invalid_argument("invalid native dialogue condition random draw");
                    return value(raw % ESM4::RandomDraw::PercentileCount);
                }
                return value(static_cast<double>(stableChoice(actorKey(actor), live.mState.mSelectionGeneration)
                    % ESM4::RandomDraw::PercentileCount));
            }
            return ESM4::ConditionValue::unsupported();
        };
        return context;
    }

    void OblivionAiService::recordDailyCompletion(LiveActor& live, bool onlyIfMissing)
    {
        const auto* completed = package(live.mState.mPackage);
        if (!completed || !completed->mPackageFlags.has(ESM4::PackageFlag::OncePerDay)
            || (onlyIfMissing && live.mCompletedDailyPackages.contains(live.mState.mPackage)))
            return;
        auto day = now();
        day.mHour = 0;
        live.mCompletedDailyPackages[live.mState.mPackage] = day;
    }

    void OblivionAiService::prepareDailySelection(LiveActor& live, ESM4::PackageSelectionRequest& request)
    {
        std::erase_if(live.mCompletedDailyPackages, [&](const auto& entry) {
            const auto* current = package(entry.first);
            return !current || !current->mPackageFlags.has(ESM4::PackageFlag::OncePerDay);
        });
        request.mDailyPackageCompletions = live.mCompletedDailyPackages;
    }

    ESM4::PackageSelection OblivionAiService::selectUnloaded(LiveActor& live, bool restart)
    {
        live.mCheckPackageAfterStage = false;
        retireCompletedScriptFindOrTravel(live.mState, live.mScriptPackage);
        ESM4::PackageSelectionRequest request;
        request.mNow = now();
        request.mBasePackages = basePackages(spawnPackageTemplate(live).value_or(live.mState.mBase));
        request.mConditionContext = unloadedConditionContext(live);
        request.mScriptPackage = live.mScriptPackage;
        request.mBindConditionTarget = [this, &live](const ESM::FormKey& key) {
            return unloadedConditionContext(live, key);
        };
        request.mEvaluationGeneration = mNextEvaluationGeneration++;
        if (mNextEvaluationGeneration == 0)
            mNextEvaluationGeneration = 1;

        prepareDailySelection(live, request);
        const ESM4::PackageSelection result = ESM4::selectPackage(request);
        const bool sameSelection = !restart
            && !(live.mState.mPhase == ESM4::PackagePhase::Complete
                && live.mCompletedDailyPackages.contains(result.mPackage))
            && oblivionPackageSelectionMatches(live.mState, live.mSelectedWindow, result, request.mNow);
        if (sameSelection)
        {
            retryInterruptedLocation(live);
            live.mSelectionCheckTimer = 1.0f;
            live.mNeedsSelection = false;
            return result;
        }

        live.mStalledRouteRetryPending = false;
        if (live.mState.mPhase != ESM4::PackagePhase::Complete)
            applyPackageDoorPolicy(live, DoorPolicyEvent::End);
        live.mState.mSelectionGeneration = result.mEvaluationGeneration;
        live.mState.mConditionResult = result.mConditionResult;
        live.mState.mScheduleWindow = result.mWindow;
        live.mState.mSource = result.mSource;
        recordPackageChange(live, result.mPackage);
        live.mState.mPackage = result.mPackage;
        live.mState.mScriptPackage = live.mScriptPackage ? live.mScriptPackage->mKey : ESM::FormKey{};
        if (live.mState.mPackageType == ESM4::AIPackageType::Sleep && result.hasPackage()
            && result.mType != ESM4::AIPackageType::Sleep)
            live.mPendingArmorEquip = true;
        live.mState.mPackageType = result.mType;
        live.mState.mProcedure = ESM4::packageProcedure(result.mType);
        live.mState.mListIndex = static_cast<std::uint32_t>(result.mListIndex);
        setPhase(live, result.hasPackage() ? ESM4::PackagePhase::Select : ESM4::PackagePhase::Wait);
        live.mState.mBoundary = ESM4::PhaseBoundary::None;
        live.mState.mTarget = {};
        live.mState.mTargetBase = {};
        live.mState.mCompanionGroup = {};
        live.mState.mCompanionSideWith = {};
        live.mState.mPathgrid = {};
        live.mState.mPathNode = 0;
        live.mState.mDoor = {};
        live.mState.mDestinationCell = {};
        live.mState.mDestinationPosition = {};
        live.mState.mHasDestination = false;
        live.mState.mActionItem = {};
        live.mState.mActionTimer = 0.f;
        live.mState.mDurationRemaining = result.mWindow
            ? static_cast<float>(std::max(0.0, ESM4::calendarHoursUntil(request.mNow, result.mWindow->mEnd)))
            : 0.f;
        live.mState.mNoProgressSeconds = 0.f;
        live.mState.mRepathAttempts = 0;
        live.mState.mActionReserved = false;
        live.mState.mInterruptionReason.clear();
        live.mRoute.clear();
        live.mContinuousRoute.clear();
        live.mRouteCursor = 0;
        live.mContinuousRouteCursor = 0;
        live.mForeignRouteTarget.reset();
        live.mRouteDoor.reset();
        live.mDestination.reset();
        live.mDestinationCell = {};
        live.mSelectedWindow = result.mWindow;
        live.mSelectionCheckTimer = 1.0f;
        live.mPendingDoor = false;
        live.mNeedsSelection = false;

        std::ostringstream selection;
        selection << "source=" << static_cast<unsigned>(result.mSource) << " type="
                  << static_cast<unsigned>(result.mType) << " list_index=" << result.mListIndex << " low-process=true";
        logEvent("selection", live, selection.str());
        applyPackageDoorPolicy(live, DoorPolicyEvent::Start);
        return result;
    }

    bool OblivionAiService::approachesDisabledActivator(const ESM4::AIPackage& record) const
    {
        if (record.mPackageType != ESM4::AIPackageType::UseItemAt
            || record.mLocationData.mKind != ESM4::PackageLocationKind::NearReference
            || record.mTargetData.mKind != ESM4::PackageTargetKind::SpecificReference
            || record.mLocationData.mReferenceKey != record.mTargetData.mReferenceKey)
            return false;
        const auto& key = record.mTargetData.mReferenceKey;
        const auto* ref = mWorld.getStore().search<ESM4::Reference>(key);
        if (!ref || (ref->mFlags & (ESM4::Rec_Disabled | ESM4::Rec_Deleted)) != ESM4::Rec_Disabled)
            return false;
        const auto* activator = mWorld.getStore().search<ESM4::Activator>(ref->mBaseKey);
        if (!activator || (activator->mFlags & ESM4::Rec_Deleted) || !activator->mScriptId.isZeroOrUnset())
            return false;
        if (const auto* saved = savedReferenceState(key); saved && saved->mDeleted)
            return false;
        return MWWorld::Game::getReferenceEnabled(mWorld, key, mLowProcessReferenceIndex) == false;
    }

    void OblivionAiService::retryInterruptedLocation(LiveActor& live) const
    {
        if (live.mState.mPhase != ESM4::PackagePhase::Interrupted
            || live.mState.mInterruptionReason != "target-unresolved")
            return;
        const auto* current = package(live.mState.mPackage);
        if (!current)
            return;
        if (!searchesForCreatureGroup(mWorld.getStore(), *current)
            && !wandersNearPositionMarker(mWorld.getStore(), *current))
        {
            if (current->mLocationData.mKind != ESM4::PackageLocationKind::NearReference)
                return;
            if (live.mState.mPackageType != ESM4::AIPackageType::Sleep && !approachesDisabledActivator(*current))
                return;
            const auto centre = mUnloadedLocationByReference.find(current->mLocationData.mReferenceKey);
            if (centre == mUnloadedLocationByReference.end()
                || mUnloadedLocations[centre->second].mType == ESM::REC_FURN4)
                return;
        }
        // A bed may become free, or a quest may enable the creatures after
        // its hunters already selected their Find package.
        if (resolveUnloadedDestination(*current, live))
        {
            live.mState.mInterruptionReason.clear();
            setPhase(live, ESM4::PackagePhase::Resolve);
        }
    }

    std::optional<osg::Vec3f> OblivionAiService::resolveUnloadedDestination(
        const ESM4::AIPackage& record, LiveActor& live) const
    {
        using StableLocation = UnloadedLocation;

        const ESM::FormKeyResolver resolver(mWorld.getContentFiles());
        const auto ownerKey = [resolver](const ESM::RefId& owner) {
            if (const ESM::FormId* id = owner.getIf<ESM::FormId>())
                return resolver.toFormKey(*id);
            return ESM::FormKey{};
        };
        const auto locationFor = [this, ownerKey](const ESM::FormKey& key)
            -> std::optional<StableLocation> {
            if (key.isNull())
                return std::nullopt;
            if (const auto found = mActors.find(key); found != mActors.end())
                return StableLocation{ key, found->second.mState.mBase,
                    found->second.mState.mCell, found->second.mState.mLastValidPosition.asVec3(),
                    found->second.mState.mBase.isNull() ? ESM::REC_REFR4
                                                        : mWorld.getStore().search<ESM4::Creature>(found->second.mState.mBase)
                            != nullptr
                        ? ESM::REC_ACRE4
                        : ESM::REC_ACHR4,
                    MWWorld::Game::getReferenceEnabled(mWorld, key, mLowProcessReferenceIndex).value_or(false),
                    false, {}, {}, {}, {} };
            if (const MWWorld::Ptr loaded = loadedPtrFor(key); !loaded.isEmpty())
                return StableLocation{ actorKey(loaded), baseKey(loaded), cellKey(loaded), loaded.getRefData().getPosition().asVec3(),
                    static_cast<ESM::RecNameInts>(loaded.getClass().getType()), loaded.getRefData().isEnabled(),
                    loaded.getCellRef().isLocked(), ownerKey(loaded.getCellRef().getOwner()), {}, {}, {} };
            const auto found = mUnloadedLocationByReference.find(key);
            if (found != mUnloadedLocationByReference.end())
                return mUnloadedLocations[found->second];
            return std::nullopt;
        };
        const bool searchForLivingCreatures = searchesForCreatureGroup(mWorld.getStore(), record);
        const auto findObject = [&](const ESM::FormKey& base, std::optional<std::uint32_t> objectType)
            -> std::optional<StableLocation> {
            const auto matches = [&](const StableLocation& candidate) {
                return candidate.mEnabled && (base.isNull() || candidate.mBase == base)
                    && (!objectType || ESM4::packageObjectTypeMatches(
                           *objectType, candidate.mType))
                    && (!searchForLivingCreatures || !actorIncapacitated(MWMechanics::combatService(mWorld),
                           candidate.mReference, loadedPtrFor(candidate.mReference)));
            };
            const osg::Vec3f origin = live.mState.mLastValidPosition.asVec3();
            std::optional<StableLocation> best;
            const auto consider = [&](std::size_t index) {
                StableLocation candidate = mUnloadedLocations[index];
                // Native actors may have an abstract low-process position
                // newer than their placement record. Use that position while
                // retaining the indexed record for static references.
                if (candidate.mType == ESM::REC_ACHR4 || candidate.mType == ESM::REC_ACRE4)
                {
                    const auto found = mActors.find(candidate.mReference);
                    if (found != mActors.end())
                    {
                        candidate.mBase = found->second.mState.mBase;
                        candidate.mCell = found->second.mState.mCell;
                        candidate.mPosition = found->second.mState.mLastValidPosition.asVec3();
                        candidate.mEnabled = MWWorld::Game::getReferenceEnabled(mWorld,
                            candidate.mReference, mLowProcessReferenceIndex).value_or(false);
                        candidate.mLocked = false;
                    }
                }
                if (!matches(candidate))
                    return;
                if (!best)
                {
                    best = std::move(candidate);
                    return;
                }
                const float candidateDistance = distanceSquared(origin, candidate.mPosition);
                const float bestDistance = distanceSquared(origin, best->mPosition);
                if (candidateDistance < bestDistance
                    || (candidateDistance == bestDistance && candidate.mReference < best->mReference))
                    best = std::move(candidate);
            };

            // A null ObjectId/near-reference has no identity to resolve.
            // Returning no candidate is both deterministic and safe; picking
            // an arbitrary nearest object would be a semantic error and would
            // turn every such package into an O(number of placed references)
            // search in the low-process scheduler.
            if (base.isNull() && !objectType)
                return std::nullopt;
            if (!base.isNull())
            {
                const auto found = mUnloadedLocationsByBase.find(base);
                if (found != mUnloadedLocationsByBase.end())
                    for (const std::size_t index : found->second)
                        consider(index);
            }
            else if (objectType)
            {
                const auto found = mUnloadedLocationsByType.find(*objectType);
                if (found != mUnloadedLocationsByType.end())
                    for (const std::size_t index : found->second)
                        consider(index);
            }
            else
            {
                for (std::size_t index = 0; index < mUnloadedLocations.size(); ++index)
                    consider(index);
            }
            return best;
        };
        if (searchForLivingCreatures)
        {
            const auto& base = record.mTargetData.mReferenceKey;
            auto target = locationFor(live.mState.mTarget);
            if (!target || !target->mEnabled || target->mBase != base
                || actorIncapacitated(MWMechanics::combatService(mWorld), target->mReference, loadedPtrFor(target->mReference)))
                target = findObject(base, std::nullopt);
            live.mState.mTarget = target ? target->mReference : ESM::FormKey{};
            live.mState.mTargetBase = target ? target->mBase : ESM::FormKey{};
            if (!target)
                return std::nullopt;
            live.mDestinationCell = target->mCell;
            return target->mPosition;
        }
        const auto targetFor = [&](const ESM4::PackageTarget& target) -> std::optional<StableLocation> {
            switch (target.mKind)
            {
                case ESM4::PackageTargetKind::SpecificReference:
                case ESM4::PackageTargetKind::LinkedReference:
                    return locationFor(target.mReferenceKey);
                case ESM4::PackageTargetKind::ObjectId:
                    if (targetsPlayerBase(mWorld, target))
                        return locationFor(ESM::FormKey::dynamic("player", 1));
                    return findObject(target.mReferenceKey, std::nullopt);
                case ESM4::PackageTargetKind::ObjectType:
                    return findObject({}, target.mObjectType);
                case ESM4::PackageTargetKind::None:
                case ESM4::PackageTargetKind::Unknown:
                    return std::nullopt;
            }
            return std::nullopt;
        };
        const auto actorOwns = [&](const ESM::FormKey& owner) {
            if (owner.isNull())
                return true;
            if (owner == live.mState.mActor || owner == live.mState.mBase)
                return true;
            const ESM::FormId ownerId = resolver.toFormId(owner).value_or(ESM::FormId{});
            const auto entries = MWWorld::Game::getReferenceFactions(mWorld, live.mState.mActor);
            return std::any_of(entries.begin(), entries.end(), [ownerId](const auto& faction) {
                return ESM::FormId::fromUint32(faction.faction) == ownerId && faction.rank != -1;
            });
        };
        const auto usableFurniture = [&](const StableLocation& furniture) {
            return furniture.mType == ESM::REC_FURN4 && !furniture.mLocked && actorOwns(furniture.mOwner);
        };
        const auto bedNear = [&](const StableLocation& centre, float radius) -> std::optional<StableLocation> {
            const auto beds = mBedsByCell.find(centre.mCell);
            if (beds == mBedsByCell.end())
                return std::nullopt;
            // Barracks shifts can specify a room marker with no search radius.
            // The room bounds the search in that case.
            const auto* cell = mWorld.getStore().search<ESM4::Cell>(centre.mCell);
            if (radius < 0.f || (radius == 0.f && (!cell || cell->isExterior())))
                return std::nullopt;
            std::set<ESM::FormKey> occupied;
            for (const auto& [key, other] : mActors)
                if (key != live.mState.mActor && other.mState.mPackageType == ESM4::AIPackageType::Sleep
                    && !other.mState.mTarget.isNull() && other.mState.mPhase != ESM4::PackagePhase::Complete
                    && other.mState.mPhase != ESM4::PackagePhase::Interrupted
                    && other.mState.mPhase != ESM4::PackagePhase::Stalled)
                    occupied.insert(other.mState.mTarget);

            std::optional<StableLocation> best;
            float bestDistance = radius == 0.f ? std::numeric_limits<float>::max() : radius * radius;
            for (const auto index : beds->second)
            {
                const auto& placed = mUnloadedLocations[index];
                if (occupied.contains(placed.mReference))
                    continue;
                if (const auto* saved = savedReferenceState(placed.mReference); saved && saved->mDeleted)
                    continue;
                const auto bed = locationFor(placed.mReference);
                if (!bed || bed->mCell != centre.mCell || !usableFurniture(*bed)
                    || !MWWorld::Game::getReferenceEnabled(mWorld, bed->mReference, mLowProcessReferenceIndex).value_or(false))
                    continue;
                const float distance = distanceSquared(bed->mPosition, centre.mPosition);
                if (distance < bestDistance
                    || (distance == bestDistance && (!best || bed->mReference < best->mReference)))
                {
                    best = bed;
                    bestDistance = distance;
                }
            }
            return best;
        };

        const bool followLike = record.mPackageType == ESM4::AIPackageType::Follow
            || record.mPackageType == ESM4::AIPackageType::Accompany
            || record.mPackageType == ESM4::AIPackageType::Pursue;
        const bool escort = record.mPackageType == ESM4::AIPackageType::Escort
            && !carriesEscortDelivery(mWorld.getStore(), record);
        // A target names a threat to flee from. Location-only flee packages
        // instead name a place of safety and use the normal location route.
        const bool flee = record.mPackageType == ESM4::AIPackageType::FleeNotCombat
            && record.mTargetData.mKind != ESM4::PackageTargetKind::None;
        const bool targetFallback = record.mPackageType == ESM4::AIPackageType::Find
            || record.mPackageType == ESM4::AIPackageType::Ambush;
        std::optional<StableLocation> target;
        if (followLike || escort || flee || targetFallback)
            target = targetFor(record.mTargetData);
        if (!target && !live.mState.mTarget.isNull() && !carriesEscortDelivery(mWorld.getStore(), record))
            target = locationFor(live.mState.mTarget);
        if (target)
        {
            live.mState.mTarget = target->mReference;
            live.mState.mTargetBase = target->mBase;
            if (record.mPackageType == ESM4::AIPackageType::Follow
                || record.mPackageType == ESM4::AIPackageType::Escort
                || record.mPackageType == ESM4::AIPackageType::Accompany)
                live.mState.mCompanionGroup = target->mReference;
        }

        if (findsReferenceWithoutFixedLocation(record))
        {
            if (!target)
                return std::nullopt;
            live.mDestinationCell = target->mCell;
            return target->mPosition;
        }

        const osg::Vec3f actorPosition = live.mState.mLastValidPosition.asVec3();
        const auto setCurrentDestination = [&]() {
            live.mDestinationCell = live.mState.mCell;
            return actorPosition;
        };
        const auto graphDestination = [&](const ESM::FormKey& cell, std::uint64_t generation)
            -> std::optional<osg::Vec3f> {
            const ESM4::PathgridService& service = MWWorld::gamePathgrids(mWorld.getStore());
            const ESM4::PathgridGraph* graph = service.graphForCell(cell);
            if (graph == nullptr || graph->nodeCount() == 0)
                return std::nullopt;
            std::vector<std::uint32_t> nodes;
            for (std::uint32_t node = 0; node < graph->nodeCount(); ++node)
                if (graph->isEnabled(node))
                    nodes.push_back(node);
            if (nodes.empty())
                return std::nullopt;
            const ESM4::PathgridPoint point = graph->worldPoint(
                nodes[stableChoice(live.mState.mActor, generation) % nodes.size()]);
            live.mDestinationCell = cell;
            return osg::Vec3f(point.mX, point.mY, point.mZ);
        };

        if (followLike)
        {
            if (!target)
                return std::nullopt;
            live.mDestinationCell = target->mCell;
            if (record.mPackageType == ESM4::AIPackageType::Follow
                || record.mPackageType == ESM4::AIPackageType::Accompany)
            {
                const float range = record.mTargetData.mDistance > 0
                    ? static_cast<float>(record.mTargetData.mDistance) : sDefaultFollowDistance;
                // Route to the leader, not a radial point which can land on
                // the wrong side of a wall. Within the authored range, hold
                // the follower's current reachable position.
                return live.mState.mCell == target->mCell
                        && distanceSquared(actorPosition, target->mPosition) <= range * range
                    ? actorPosition : target->mPosition;
            }
            osg::Vec3f offset = actorPosition - target->mPosition;
            offset.z() = 0.f;
            if (offset.length2() <= 1.f)
                offset = osg::Vec3f(0.f, -1.f, 0.f);
            else
                offset.normalize();
            const float requested = static_cast<float>(record.mTargetData.mDistance);
            const float followDistance = requested > 0.f ? requested : sDefaultFollowDistance;
            osg::Vec3f destination = target->mPosition + offset * followDistance;
            destination.z() = target->mPosition.z();
            return destination;
        }

        if (flee)
        {
            if (!target)
                return std::nullopt;
            const ESM4::PathgridService& service = MWWorld::gamePathgrids(mWorld.getStore());
            const ESM4::PathgridGraph* graph = service.graphForCell(live.mState.mCell);
            if (graph == nullptr)
                return std::nullopt;
            const auto start = service.nearestEnabledNode(graph->pathgridKey(),
                { actorPosition.x(), actorPosition.y(), actorPosition.z() }, sLocalNodeSearchRadius);
            if (!start)
                return std::nullopt;
            std::optional<ESM4::PathgridNodeKey> best;
            float bestDistance = -1.f;
            for (const ESM4::PathgridNodeKey& node : service.reachableComponent(*start))
            {
                const ESM4::PathgridGraph* nodeGraph = service.graph(node.mPathgrid);
                if (nodeGraph == nullptr)
                    continue;
                const ESM4::PathgridPoint point = nodeGraph->worldPoint(node.mNode);
                const float distanceFromThreat = distanceSquared(
                    { point.mX, point.mY, point.mZ }, target->mPosition);
                if (!best || distanceFromThreat > bestDistance
                    || (distanceFromThreat == bestDistance && node < *best))
                {
                    best = node;
                    bestDistance = distanceFromThreat;
                }
            }
            if (!best)
                return std::nullopt;
            const ESM4::PathgridGraph* bestGraph = service.graph(best->mPathgrid);
            const ESM4::PathgridPoint point = bestGraph->worldPoint(best->mNode);
            live.mDestinationCell = bestGraph->cellKey();
            return osg::Vec3f(point.mX, point.mY, point.mZ);
        }

        if (escort && record.mLocationData.mKind == ESM4::PackageLocationKind::None)
        {
            if (!target)
                return std::nullopt;
            live.mDestinationCell = target->mCell;
            return target->mPosition;
        }

        if (record.mPackageType == ESM4::AIPackageType::Wander)
        {
            if (wandersAtCurrentLocation(record) && record.mLocationData.mRadius == 0)
                return setCurrentDestination();
            ESM::FormKey centreCell = live.mState.mCell;
            osg::Vec3f origin = actorPosition;
            if (wandersAtEditorLocation(record))
            {
                const auto home = mUnloadedLocationByReference.find(live.mState.mActor);
                if (home == mUnloadedLocationByReference.end() && record.mLocationData.mRadius == 0)
                    return setCurrentDestination();
                if (home != mUnloadedLocationByReference.end())
                {
                    const auto& placement = mUnloadedLocations[home->second];
                    // Travel home before choosing a local wander point. The actor may have
                    // finished a quest package several doors away from its editor placement.
                    // A zero radius holds the editor position even when the
                    // actor and its home already share a pathgrid.
                    if (placement.mCell != centreCell || record.mLocationData.mRadius == 0)
                    {
                        live.mDestinationCell = placement.mCell;
                        return placement.mPosition;
                    }
                    origin = placement.mPosition;
                }
            }
            if (record.mLocationData.mKind == ESM4::PackageLocationKind::InCell)
                centreCell = record.mLocationData.mReferenceKey;
            else if (record.mLocationData.mKind == ESM4::PackageLocationKind::NearReference
                || (record.mLocationData.mKind == ESM4::PackageLocationKind::EditorLocation
                    && !record.mLocationData.mReferenceKey.isNull())
                || record.mLocationData.mKind == ESM4::PackageLocationKind::ObjectId
                || record.mLocationData.mKind == ESM4::PackageLocationKind::ObjectType)
            {
                const auto reference = record.mLocationData.mKind == ESM4::PackageLocationKind::ObjectType
                    ? findObject({}, record.mLocationData.mObjectType)
                    : (record.mLocationData.mKind == ESM4::PackageLocationKind::NearReference
                            || record.mLocationData.mKind == ESM4::PackageLocationKind::EditorLocation)
                        ? locationFor(record.mLocationData.mReferenceKey)
                        : findObject(record.mLocationData.mReferenceKey, std::nullopt);
                if (!reference)
                    return std::nullopt;
                centreCell = reference->mCell;
                origin = reference->mPosition;
                if (wandersAtReference(record))
                {
                    live.mDestinationCell = centreCell;
                    return origin;
                }
            }
            const ESM4::PathgridGraph* graph = MWWorld::gamePathgrids(mWorld.getStore()).graphForCell(centreCell);
            if (graph == nullptr)
            {
                const bool implicitEditorLocation = record.mLocationData.mKind == ESM4::PackageLocationKind::EditorLocation
                    && record.mLocationData.mReferenceKey.isNull();
                if (record.mLocationData.mKind == ESM4::PackageLocationKind::None
                    || record.mLocationData.mKind == ESM4::PackageLocationKind::CurrentLocation
                    || implicitEditorLocation
                    || (record.mLocationData.mKind == ESM4::PackageLocationKind::InCell
                        && record.mLocationData.mReferenceKey == live.mState.mCell))
                    return setCurrentDestination();
                return std::nullopt;
            }
            std::vector<std::uint32_t> candidates;
            const float radius = static_cast<float>(std::max(0, record.mLocationData.mRadius));
            for (std::uint32_t node = 0; node < graph->nodeCount(); ++node)
            {
                if (!graph->isEnabled(node))
                    continue;
                const ESM4::PathgridPoint point = graph->worldPoint(node);
                if (radius <= 0.f || distanceSquared(origin, { point.mX, point.mY, point.mZ }) <= radius * radius)
                    candidates.push_back(node);
            }
            restrictWanderToReferenceRoom(mWorld.getStore(), record.mLocationData, *graph, origin, candidates);
            if (candidates.empty())
            {
                // Sparse exterior grids may omit the small area around a marker.
                // Use the closest enabled point so the actor can still travel there.
                const auto* cell = mWorld.getStore().get<ESM4::Cell>().search(centreCell);
                if (cell && cell->isExterior() && wandersNearPositionMarker(mWorld.getStore(), record))
                    if (const auto nearest = graph->nearestEnabledNode({ origin.x(), origin.y(), origin.z() }))
                        candidates.push_back(*nearest);
            }
            if (candidates.empty())
            {
                // Some stock EditorLocation Wander packages use a small
                // radius around an actor's editor placement. If that cell's
                // graph has no node inside the radius, the native result is
                // an idle current placement, not an unresolved reference.
                if (record.mLocationData.mKind == ESM4::PackageLocationKind::EditorLocation
                    && record.mLocationData.mReferenceKey.isNull())
                    return setCurrentDestination();
                return std::nullopt;
            }
            const ESM4::PathgridPoint point = graph->worldPoint(
                candidates[stableChoice(live.mState.mActor, live.mState.mSelectionGeneration) % candidates.size()]);
            live.mDestinationCell = centreCell;
            return osg::Vec3f(point.mX, point.mY, point.mZ);
        }

        const ESM4::PackageLocation& location = record.mLocationData;
        switch (location.mKind)
        {
            case ESM4::PackageLocationKind::CurrentLocation:
                if (record.mPackageType == ESM4::AIPackageType::Sleep)
                {
                    const auto furniture = findObject({}, ESM4::PackageFilter::Furniture);
                    if (!furniture || !usableFurniture(*furniture))
                        return std::nullopt;
                    live.mState.mTarget = furniture->mReference;
                    live.mState.mTargetBase = furniture->mBase;
                    live.mDestinationCell = furniture->mCell;
                    return furniture->mPosition;
                }
                return setCurrentDestination();
            case ESM4::PackageLocationKind::InCell:
                if (location.mReferenceKey == live.mState.mCell)
                    return setCurrentDestination();
                return graphDestination(location.mReferenceKey, live.mState.mSelectionGeneration);
            case ESM4::PackageLocationKind::AtPackageLocation:
                if (live.mState.mHasDestination)
                {
                    live.mDestinationCell = live.mState.mDestinationCell;
                    return osg::Vec3f(live.mState.mDestinationPosition.pos[0],
                        live.mState.mDestinationPosition.pos[1], live.mState.mDestinationPosition.pos[2]);
                }
                return std::nullopt;
            case ESM4::PackageLocationKind::NearReference:
            case ESM4::PackageLocationKind::EditorLocation:
            case ESM4::PackageLocationKind::ObjectId:
            case ESM4::PackageLocationKind::ObjectType:
            {
                if (location.mKind == ESM4::PackageLocationKind::EditorLocation
                    && location.mReferenceKey.isNull())
                {
                    if (returnsToEditorLocation(record))
                        if (const auto home = mUnloadedLocationByReference.find(live.mState.mActor);
                            home != mUnloadedLocationByReference.end())
                        {
                            const auto& placement = mUnloadedLocations[home->second];
                            live.mDestinationCell = placement.mCell;
                            return placement.mPosition;
                        }
                    return setCurrentDestination();
                }
                auto reference = location.mKind == ESM4::PackageLocationKind::ObjectType
                    ? findObject({}, location.mObjectType)
                    : (location.mKind == ESM4::PackageLocationKind::NearReference
                            || location.mKind == ESM4::PackageLocationKind::EditorLocation)
                        ? locationFor(location.mReferenceKey)
                        : findObject(location.mReferenceKey, std::nullopt);
                if (reference && record.mPackageType == ESM4::AIPackageType::Sleep
                    && location.mKind == ESM4::PackageLocationKind::NearReference
                    && reference->mType != ESM::REC_FURN4 && reference->mEnabled)
                    reference = bedNear(*reference, static_cast<float>(location.mRadius));
                if (reference)
                {
                    if (record.mPackageType == ESM4::AIPackageType::Sleep && !usableFurniture(*reference))
                        return std::nullopt;
                    live.mDestinationCell = reference->mCell;
                    if (record.mPackageType == ESM4::AIPackageType::Sleep
                        || record.mPackageType == ESM4::AIPackageType::Travel)
                    {
                        live.mState.mTarget = reference->mReference;
                        live.mState.mTargetBase = reference->mBase;
                    }
                    if (const auto landing = escortDoorLanding(mWorld.getStore(), resolver, record, live.mDestinationCell))
                        return landing;
                    return reference->mPosition;
                }
                if (targetFallback && target)
                    return target->mPosition;
                return std::nullopt;
            }
            case ESM4::PackageLocationKind::None:
                if (target)
                {
                    live.mDestinationCell = target->mCell;
                    return target->mPosition;
                }
                if (record.mPackageType == ESM4::AIPackageType::Sleep)
                {
                    const auto furniture = findObject({}, ESM4::PackageFilter::Furniture);
                    if (!furniture || !usableFurniture(*furniture))
                        return std::nullopt;
                    live.mState.mTarget = furniture->mReference;
                    live.mState.mTargetBase = furniture->mBase;
                    live.mDestinationCell = furniture->mCell;
                    return furniture->mPosition;
                }
                if (record.mPackageType == ESM4::AIPackageType::Eat
                    || record.mPackageType == ESM4::AIPackageType::UseItemAt
                    || record.mPackageType == ESM4::AIPackageType::CastMagic)
                    return setCurrentDestination();
                return std::nullopt;
            case ESM4::PackageLocationKind::NearLinkedReference:
            case ESM4::PackageLocationKind::Unknown:
                return std::nullopt;
        }
        return std::nullopt;
    }

    ESM4::PackageSelection OblivionAiService::select(const MWWorld::Ptr& actor, LiveActor& live, bool restart)
    {
        live.mCheckPackageAfterStage = false;
        retireCompletedScriptFindOrTravel(live.mState, live.mScriptPackage);
        ESM4::PackageSelectionRequest request;
        request.mNow = now();
        const auto actorTemplate = spawnPackageTemplate(live);
        request.mBasePackages = actorTemplate ? basePackages(*actorTemplate) : basePackages(actor);
        request.mConditionContext = conditionContext(actor, live);
        request.mScriptPackage = live.mScriptPackage;
        request.mBindConditionTarget = [this, &actor, &live](const ESM::FormKey& key) {
            const MWWorld::Ptr target = ptrFor(ESM4::runtimeReferenceKey(key));
            return conditionContext(actor, live, nullptr, &target);
        };
        request.mEvaluationGeneration = mNextEvaluationGeneration++;
        if (mNextEvaluationGeneration == 0)
            mNextEvaluationGeneration = 1;

        prepareDailySelection(live, request);
        const ESM4::PackageSelection result = ESM4::selectPackage(request);
        const bool sameSelection = !restart
            && !(live.mState.mPhase == ESM4::PackagePhase::Complete
                && live.mCompletedDailyPackages.contains(result.mPackage))
            && oblivionPackageSelectionMatches(live.mState, live.mSelectedWindow, result, request.mNow);
        if (sameSelection)
        {
            // Selection is a bounded reevaluation, not a phase restart.  A
            // package that is still the winner keeps its route, reservation,
            // and action boundary intact.
            retryInterruptedLocation(live);
            live.mSelectionCheckTimer = 1.0f;
            live.mNeedsSelection = false;
            return result;
        }

        live.mStalledRouteRetryPending = false;
        if (live.mState.mPhase != ESM4::PackagePhase::Complete)
            applyPackageDoorPolicy(live, DoorPolicyEvent::End);
        live.mState.mSelectionGeneration = result.mEvaluationGeneration;
        live.mState.mConditionResult = result.mConditionResult;
        live.mState.mScheduleWindow = result.mWindow;
        live.mState.mSource = result.mSource;
        recordPackageChange(live, result.mPackage);
        live.mState.mPackage = result.mPackage;
        live.mState.mScriptPackage = live.mScriptPackage ? live.mScriptPackage->mKey : ESM::FormKey{};
        if (live.mState.mPackageType == ESM4::AIPackageType::Sleep && result.hasPackage()
            && result.mType != ESM4::AIPackageType::Sleep)
            live.mPendingArmorEquip = true;
        live.mState.mPackageType = result.mType;
        live.mState.mProcedure = ESM4::packageProcedure(result.mType);
        live.mState.mListIndex = static_cast<std::uint32_t>(result.mListIndex);
        setPhase(live, result.hasPackage() ? ESM4::PackagePhase::Select : ESM4::PackagePhase::Wait);
        live.mState.mBoundary = ESM4::PhaseBoundary::None;
        live.mState.mTarget = {};
        live.mState.mTargetBase = {};
        live.mState.mCompanionGroup = {};
        live.mState.mCompanionSideWith = {};
        live.mState.mPathgrid = {};
        live.mState.mPathNode = 0;
        live.mState.mDoor = {};
        live.mState.mDestinationCell = {};
        live.mState.mDestinationPosition = {};
        live.mState.mHasDestination = false;
        live.mState.mActionItem = {};
        live.mState.mActionTimer = 0.f;
        live.mState.mDurationRemaining = result.mWindow
            ? static_cast<float>(std::max(0.0, ESM4::calendarHoursUntil(request.mNow, result.mWindow->mEnd)))
            : 0.f;
        live.mState.mNoProgressSeconds = 0.f;
        live.mState.mRepathAttempts = 0;
        live.mState.mActionReserved = false;
        live.mState.mInterruptionReason.clear();
        live.mRoute.clear();
        live.mContinuousRoute.clear();
        live.mRouteCursor = 0;
        live.mContinuousRouteCursor = 0;
        live.mForeignRouteTarget.reset();
        live.mRouteDoor.reset();
        live.mDestination.reset();
        live.mDestinationCell = {};
        live.mSelectedWindow = result.mWindow;
        live.mSelectionCheckTimer = 1.0f;
        live.mPendingDoor = false;
        live.mNeedsSelection = false;
        std::ostringstream selection;
        selection << "source=" << static_cast<unsigned>(result.mSource) << " type="
                  << static_cast<unsigned>(result.mType) << " list_index=" << result.mListIndex;
        logEvent("selection", live, selection.str());
        applyPackageDoorPolicy(live, DoorPolicyEvent::Start);
        return result;
    }

    std::optional<osg::Vec3f> OblivionAiService::resolveTarget(const MWWorld::Ptr& actor,
        const ESM4::AIPackage& record, LiveActor& live, ESM::FormKey& targetKey) const
    {
        targetKey = {};
        std::optional<MWWorld::Ptr> target;
        const ESM4::PackageTarget& data = record.mTargetData;
        switch (data.mKind)
        {
            case ESM4::PackageTargetKind::SpecificReference:
            case ESM4::PackageTargetKind::LinkedReference:
                if (!data.mReferenceKey.isNull())
                    target = ptrFor(data.mReferenceKey);
                break;
            case ESM4::PackageTargetKind::ObjectId:
                if (targetsPlayerBase(mWorld, data))
                    target = mWorld.getPlayerPtr();
                else
                    target = findReference(actor, data.mReferenceKey, std::nullopt);
                break;
            case ESM4::PackageTargetKind::ObjectType:
                target = findReference(actor, {}, data.mObjectType);
                break;
            case ESM4::PackageTargetKind::None:
            case ESM4::PackageTargetKind::Unknown:
                break;
        }
        if (!target && !live.mState.mTarget.isNull())
        {
            const MWWorld::Ptr savedTarget = ptrFor(live.mState.mTarget);
            if (!savedTarget.isEmpty())
                target = savedTarget;
        }
        if (!target || target->isEmpty())
            return std::nullopt;

        // Package target identity is the placed reference selected by the
        // runtime, not the base object requested by PTDT. This makes an
        // ObjectId/ObjectType target stable for follow/escort companions while
        // retaining the base identity separately for conditions and reports.
        targetKey = actorKey(*target);
        if (targetKey.isNull())
            return std::nullopt;
        live.mState.mTargetBase = baseKey(*target);
        if (record.mPackageType == ESM4::AIPackageType::Follow
            || record.mPackageType == ESM4::AIPackageType::Escort
            || record.mPackageType == ESM4::AIPackageType::Accompany)
            live.mState.mCompanionGroup = targetKey;
        if (const auto logical = mActors.find(targetKey);
            logical != mActors.end() && logical->second.mAbstractPositionDirty
            && targetKey != ESM::FormKey::dynamic("player", 1))
            return logical->second.mState.mLastValidPosition.asVec3();
        return target->getRefData().getPosition().asVec3();
    }

    std::optional<osg::Vec3f> OblivionAiService::resolveDestination(const MWWorld::Ptr& actor,
        const ESM4::AIPackage& record, LiveActor& live, ESM::FormKey& targetKey) const
    {
        targetKey = {};
        // A package completion script may reveal its target after the actor approaches it.
        if (approachesDisabledActivator(record))
            return resolveUnloadedDestination(record, live);
        if (findsReferenceWithoutFixedLocation(record) || searchesForCreatureGroup(mWorld.getStore(), record))
        {
            const auto destination = resolveUnloadedDestination(record, live);
            targetKey = live.mState.mTarget;
            return destination;
        }
        const osg::Vec3f actorPosition = live.mAbstractPositionDirty
            ? live.mState.mLastValidPosition.asVec3() : actor.getRefData().getPosition().asVec3();
        if (const auto source = findMealContainer(actor, live, record); !source.isEmpty())
        {
            // Walk the normal package route to a floor node within reach of the cupboard.
            const auto position = source.getRefData().getPosition().asVec3();
            const auto* graph = MWWorld::gamePathgrids(mWorld.getStore()).graphForCell(live.mState.mCell);
            const auto node = graph->nearestEnabledNode({position.x(), position.y(), position.z()}, mWorld.getMaxActivationDistance());
            const auto point = graph->worldPoint(*node);
            targetKey = source.getCellRef().getFormKey();
            live.mDestinationCell = live.mState.mCell;
            return osg::Vec3f(point.mX, point.mY, point.mZ);
        }
        const bool followLike = record.mPackageType == ESM4::AIPackageType::Follow
            || record.mPackageType == ESM4::AIPackageType::Accompany
            || record.mPackageType == ESM4::AIPackageType::Pursue;
        const bool escort = record.mPackageType == ESM4::AIPackageType::Escort
            && !carriesEscortDelivery(mWorld.getStore(), record);
        const bool flee = record.mPackageType == ESM4::AIPackageType::FleeNotCombat
            && record.mTargetData.mKind != ESM4::PackageTargetKind::None;
        const bool targetFallback = record.mPackageType == ESM4::AIPackageType::Find
            || record.mPackageType == ESM4::AIPackageType::Ambush;
        std::optional<osg::Vec3f> targetPosition;

        const auto usableFurniture = [&](const MWWorld::Ptr& furniture) {
            if (furniture.isEmpty() || static_cast<ESM::RecNameInts>(furniture.getClass().getType()) != ESM::REC_FURN4
                || !furniture.getRefData().isEnabled() || furniture.getCellRef().isLocked())
                return false;
            const ESM::RefId owner = furniture.getCellRef().getOwner();
            if (owner.empty())
                return true;

            const ESM::FormKeyResolver resolver(mWorld.getContentFiles());
            const ESM::FormKey ownerKey = owner.getIf<ESM::FormId>() != nullptr
                ? resolver.toFormKey(*owner.getIf<ESM::FormId>())
                : ESM::FormKey{};
            if (ownerKey == actorKey(actor) || ownerKey == baseKey(actor)) return true;
            const auto factions = MWWorld::Game::getReferenceFactions(mWorld, actorKey(actor));
            return std::any_of(factions.begin(), factions.end(), [&](const auto& faction) {
                return faction.rank != -1 && ESM::RefId(ESM::FormId::fromUint32(faction.faction)) == owner;
            });
        };
        const auto resolveSleepFurniture = [&](const std::optional<MWWorld::Ptr>& reference)
            -> std::optional<osg::Vec3f> {
            if (!reference || !usableFurniture(*reference))
                return std::nullopt;
            targetKey = actorKey(*reference);
            live.mState.mTarget = targetKey;
            live.mState.mTargetBase = baseKey(*reference);
            live.mDestinationCell = cellKey(*reference);
            return reference->getRefData().getPosition().asVec3();
        };

        if (followLike || escort || flee || targetFallback)
        {
            targetPosition = resolveTarget(actor, record, live, targetKey);
            if (!targetPosition && (followLike || escort || flee))
                return std::nullopt;
        }

        const auto setCurrentDestination = [&]() {
            live.mDestinationCell = live.mState.mCell;
            return actorPosition;
        };
        const auto resolveLocationReference = [&]() -> std::optional<MWWorld::Ptr> {
            const ESM4::PackageLocation& location = record.mLocationData;
            switch (location.mKind)
            {
                case ESM4::PackageLocationKind::NearReference:
                case ESM4::PackageLocationKind::EditorLocation:
                case ESM4::PackageLocationKind::ObjectId:
                    return findReference(actor, location.mReferenceKey, std::nullopt);
                case ESM4::PackageLocationKind::ObjectType:
                    return findReference(actor, {}, location.mObjectType);
                case ESM4::PackageLocationKind::None:
                case ESM4::PackageLocationKind::InCell:
                case ESM4::PackageLocationKind::CurrentLocation:
                case ESM4::PackageLocationKind::NearLinkedReference:
                case ESM4::PackageLocationKind::AtPackageLocation:
                case ESM4::PackageLocationKind::Unknown:
                    return std::nullopt;
            }
            return std::nullopt;
        };
        const auto resolveCellDestination = [&](const ESM::FormKey& destinationCell)
            -> std::optional<osg::Vec3f> {
            if (destinationCell.isNull())
                return std::nullopt;
            const ESM4::PathgridService& service = MWWorld::gamePathgrids(mWorld.getStore());
            const ESM4::PathgridGraph* graph = service.graphForCell(destinationCell);
            if (graph == nullptr || graph->nodeCount() == 0)
                return std::nullopt;
            std::vector<std::uint32_t> nodes;
            for (std::uint32_t node = 0; node < graph->nodeCount(); ++node)
                if (graph->isEnabled(node))
                    nodes.push_back(node);
            if (destinationCell == live.mState.mCell)
            {
                if (const auto start = service.nearestEnabledNode(graph->pathgridKey(),
                        { actorPosition.x(), actorPosition.y(), actorPosition.z() }, sLocalNodeSearchRadius))
                    service.retainReachableNodes(*start, nodes);
            }
            if (nodes.empty())
                return std::nullopt;
            const std::uint32_t node = nodes[stableChoice(actorKey(actor), live.mState.mSelectionGeneration)
                % nodes.size()];
            const ESM4::PathgridPoint point = graph->worldPoint(node);
            live.mDestinationCell = destinationCell;
            return osg::Vec3f(point.mX, point.mY, point.mZ);
        };

        if (followLike)
        {
            const MWWorld::Ptr target = ptrFor(targetKey);
            if (target.isEmpty())
                return std::nullopt;
            live.mDestinationCell = cellKey(target);
            if (const auto logical = mActors.find(targetKey);
                logical != mActors.end() && logical->second.mAbstractPositionDirty
                && targetKey != ESM::FormKey::dynamic("player", 1))
                live.mDestinationCell = logical->second.mState.mCell;
            const float requestedDistance = static_cast<float>(record.mTargetData.mDistance);
            const float followDistance = requestedDistance > 0.f ? requestedDistance : sDefaultFollowDistance;
            if (record.mPackageType == ESM4::AIPackageType::Follow
                || record.mPackageType == ESM4::AIPackageType::Accompany)
                return live.mState.mCell == live.mDestinationCell
                        && distanceSquared(actorPosition, *targetPosition) <= followDistance * followDistance
                    ? actorPosition : *targetPosition;
            osg::Vec3f offset = actorPosition - *targetPosition;
            offset.z() = 0.f;
            if (offset.length2() <= 1.f)
            {
                const float yaw = target.getRefData().getPosition().rot[2];
                offset = osg::Vec3f(-std::sin(yaw), -std::cos(yaw), 0.f);
            }
            else
                offset.normalize();
            osg::Vec3f destination = *targetPosition + offset * followDistance;
            destination.z() = targetPosition->z();
            return destination;
        }

        if (flee)
        {
            const MWWorld::Ptr threat = ptrFor(targetKey);
            if (threat.isEmpty())
                return std::nullopt;
            const ESM4::PathgridService& service = MWWorld::gamePathgrids(mWorld.getStore());
            const ESM4::PathgridGraph* graph = service.graphForCell(live.mState.mCell);
            if (graph == nullptr)
                return std::nullopt;
            const osg::Vec3f threatPosition = threat.getRefData().getPosition().asVec3();
            const auto start = service.nearestEnabledNode(graph->pathgridKey(),
                { actorPosition.x(), actorPosition.y(), actorPosition.z() }, sLocalNodeSearchRadius);
            if (!start)
                return std::nullopt;
            const std::set<ESM4::PathgridNodeKey> reachable = service.reachableComponent(*start);
            const float currentThreatDistance = distanceSquared(actorPosition, threatPosition);
            std::optional<ESM4::PathgridNodeKey> best;
            float bestThreatDistance = -1.f;
            float bestRouteCost = -1.f;
            for (const ESM4::PathgridNodeKey& node : reachable)
            {
                const ESM4::PathgridGraph* nodeGraph = service.graph(node.mPathgrid);
                if (nodeGraph == nullptr)
                    continue;
                const auto route = service.route(*start, node);
                if (!route)
                    continue;
                const ESM4::PathgridPoint point = nodeGraph->worldPoint(node.mNode);
                const float threatDistance = distanceSquared({ point.mX, point.mY, point.mZ }, threatPosition);
                const bool safer = threatDistance > currentThreatDistance + 1.f;
                const bool bestSafer = bestThreatDistance > currentThreatDistance + 1.f;
                if (!best || (safer && !bestSafer)
                    || (safer == bestSafer
                        && (threatDistance > bestThreatDistance + 1.f
                            || (std::abs(threatDistance - bestThreatDistance) <= 1.f
                                && (route.mRoute->mCost > bestRouteCost + 1.f
                                    || (std::abs(route.mRoute->mCost - bestRouteCost) <= 1.f && node < *best))))))
                {
                    best = node;
                    bestThreatDistance = threatDistance;
                    bestRouteCost = route.mRoute->mCost;
                }
            }
            if (!best)
                return std::nullopt;
            const ESM4::PathgridGraph* bestGraph = service.graph(best->mPathgrid);
            const ESM4::PathgridPoint point = bestGraph->worldPoint(best->mNode);
            live.mDestinationCell = bestGraph->cellKey();
            return osg::Vec3f(point.mX, point.mY, point.mZ);
        }

        // Escort keeps its actor target in mTarget while its destination is
        // the package location. If no location was supplied, the target is the
        // only unambiguous destination and is therefore used as a documented
        // fallback rather than silently idling.
        if (escort && record.mLocationData.mKind == ESM4::PackageLocationKind::None)
        {
            const MWWorld::Ptr target = ptrFor(targetKey);
            if (target.isEmpty() || !targetPosition)
                return std::nullopt;
            live.mDestinationCell = cellKey(target);
            return *targetPosition;
        }

        if (record.mPackageType == ESM4::AIPackageType::Wander)
        {
            if (wandersAtCurrentLocation(record) && record.mLocationData.mRadius == 0)
                return setCurrentDestination();
            if (wandersAtEditorLocation(record) || wandersAtReference(record))
                return resolveUnloadedDestination(record, live);
            if (const auto node = chooseWanderNode(actor, record, live))
            {
                const ESM4::PathgridGraph* graph
                    = MWWorld::gamePathgrids(mWorld.getStore()).graph(node->mPathgrid);
                if (graph != nullptr)
                {
                    live.mDestinationCell = graph->cellKey();
                    const ESM4::PathgridPoint point = graph->worldPoint(node->mNode);
                    return osg::Vec3f(point.mX, point.mY, point.mZ);
                }
            }
            if (wandersNearPositionMarker(mWorld.getStore(), record))
                return resolveUnloadedDestination(record, live);
            // A cell without a native graph is a valid idle wander state only
            // when the package has no external centre. An explicit, unresolved
            // location must interrupt the package instead of degrading into a
            // successful idle/teleport-free result at the actor's position.
            if (record.mLocationData.mKind == ESM4::PackageLocationKind::None
                || record.mLocationData.mKind == ESM4::PackageLocationKind::CurrentLocation
                || (record.mLocationData.mKind == ESM4::PackageLocationKind::EditorLocation
                    && record.mLocationData.mReferenceKey.isNull())
                || (record.mLocationData.mKind == ESM4::PackageLocationKind::InCell
                    && record.mLocationData.mReferenceKey == live.mState.mCell))
                return setCurrentDestination();
            return std::nullopt;
        }

        const ESM4::PackageLocation& location = record.mLocationData;
        switch (location.mKind)
        {
            case ESM4::PackageLocationKind::CurrentLocation:
                if (record.mPackageType == ESM4::AIPackageType::Sleep)
                    return resolveSleepFurniture(findReference(actor, {}, ESM4::PackageFilter::Furniture));
                return setCurrentDestination();
            case ESM4::PackageLocationKind::InCell:
                if (location.mReferenceKey == live.mState.mCell)
                    return setCurrentDestination();
                if (const auto destination = resolveCellDestination(location.mReferenceKey))
                    return destination;
                return std::nullopt;
            case ESM4::PackageLocationKind::AtPackageLocation:
                if (live.mState.mHasDestination && live.mState.mDestinationCell == live.mState.mCell)
                {
                    live.mDestinationCell = live.mState.mDestinationCell;
                    return osg::Vec3f(live.mState.mDestinationPosition.pos[0],
                        live.mState.mDestinationPosition.pos[1], live.mState.mDestinationPosition.pos[2]);
                }
                return std::nullopt;
            case ESM4::PackageLocationKind::NearReference:
            case ESM4::PackageLocationKind::EditorLocation:
            case ESM4::PackageLocationKind::ObjectId:
            case ESM4::PackageLocationKind::ObjectType:
            {
                if (location.mKind == ESM4::PackageLocationKind::EditorLocation
                    && location.mReferenceKey.isNull())
                {
                    if (returnsToEditorLocation(record))
                        return resolveUnloadedDestination(record, live);
                    return setCurrentDestination();
                }
                const auto reference = resolveLocationReference();
                if (reference)
                {
                    if (record.mPackageType == ESM4::AIPackageType::Sleep)
                    {
                        // NearReference can name a search centre (e.g. a
                        // barracks marker) rather than the piece of furniture.
                        if (location.mKind == ESM4::PackageLocationKind::NearReference
                            && reference->getType() != ESM::REC_FURN4)
                        {
                            auto destination = resolveUnloadedDestination(record, live);
                            targetKey = live.mState.mTarget;
                            return destination;
                        }
                        return resolveSleepFurniture(reference);
                    }
                    live.mDestinationCell = cellKey(*reference);
                    if (record.mPackageType == ESM4::AIPackageType::Travel)
                    {
                        targetKey = actorKey(*reference);
                        live.mState.mTargetBase = baseKey(*reference);
                    }
                    if (escort)
                        if (const auto landing = escortDoorLanding(mWorld.getStore(),
                                ESM::FormKeyResolver(mWorld.getContentFiles()), record, live.mDestinationCell))
                            return landing;
                    return reference->getRefData().getPosition().asVec3();
                }
                if (targetFallback && targetPosition)
                    return *targetPosition;
                return std::nullopt;
            }
            case ESM4::PackageLocationKind::None:
                if (targetPosition)
                    return *targetPosition;
                if (record.mPackageType == ESM4::AIPackageType::Sleep)
                    return resolveSleepFurniture(findReference(actor, {}, ESM4::PackageFilter::Furniture));
                if (record.mPackageType == ESM4::AIPackageType::Eat
                    || record.mPackageType == ESM4::AIPackageType::UseItemAt
                    || record.mPackageType == ESM4::AIPackageType::CastMagic)
                    return setCurrentDestination();
                return std::nullopt;
            case ESM4::PackageLocationKind::NearLinkedReference:
            case ESM4::PackageLocationKind::Unknown:
                return std::nullopt;
        }
        return std::nullopt;
    }

    bool OblivionAiService::followDestinationReached(const MWWorld::Ptr& actor,
        const ESM4::AIPackage& record, const LiveActor& live, bool highProcess) const
    {
        if (record.mPackageType != ESM4::AIPackageType::Follow
            || record.mLocationData.mKind == ESM4::PackageLocationKind::None)
            return false;

        LiveActor targetProbe = live;
        ESM::FormKey targetKey = live.mState.mTarget;
        if (highProcess)
        {
            ESM::FormKey refreshedTarget;
            if (!resolveTarget(actor, record, targetProbe, refreshedTarget))
                return false;
            targetKey = refreshedTarget;
        }
        else if (!resolveUnloadedDestination(record, targetProbe))
            return false;
        else
            targetKey = targetProbe.mState.mTarget;

        ESM::FormKey targetCell;
        osg::Vec3f targetPosition;
        if (const auto found = mActors.find(targetKey); found != mActors.end())
        {
            targetCell = found->second.mState.mCell;
            targetPosition = found->second.mState.mLastValidPosition.asVec3();
        }
        else if (const MWWorld::Ptr target = loadedPtrFor(targetKey); !target.isEmpty())
        {
            targetCell = cellKey(target);
            targetPosition = target.getRefData().getPosition().asVec3();
        }
        else if (const auto unloaded = mUnloadedLocationByReference.find(targetKey);
            unloaded != mUnloadedLocationByReference.end())
        {
            const UnloadedLocation& unloadedTarget = mUnloadedLocations[unloaded->second];
            targetCell = unloadedTarget.mCell;
            targetPosition = unloadedTarget.mPosition;
        }
        else
            return false;

        if (record.mLocationData.mKind == ESM4::PackageLocationKind::InCell)
            return !targetCell.isNull() && targetCell == record.mLocationData.mReferenceKey;

        ESM4::AIPackage locationRecord = record;
        locationRecord.mPackageType = ESM4::AIPackageType::Travel;
        locationRecord.mTargetData = {};
        LiveActor locationProbe = live;
        std::optional<osg::Vec3f> destination;
        if (highProcess)
        {
            ESM::FormKey ignoredTarget;
            destination = resolveDestination(actor, locationRecord, locationProbe, ignoredTarget);
        }
        else
            destination = resolveUnloadedDestination(locationRecord, locationProbe);
        return destination && oblivionFollowDestinationReached(targetCell, targetPosition,
            locationProbe.mDestinationCell, *destination, record.mLocationData.mRadius);
    }

    bool OblivionAiService::prepareDoorRoute(LiveActor& live, const ESM4::PathgridNodeKey& start,
        const ESM::FormKey& destinationCell, const MWWorld::Ptr* actor)
    {
        const auto& service = MWWorld::gamePathgrids(mWorld.getStore());
        const auto* source = service.graph(start.mPathgrid);
        const auto* destination = service.graphForCell(destinationCell);
        if (!source || source->cellKey() != live.mState.mCell || !source->contains(start.mNode)
            || !source->isEnabled(start.mNode) || !destination || !live.mDestination)
        {
            live.mLastRouteFailure = "door-route-invalid-endpoint";
            return false;
        }
        const auto goal = service.nearestEnabledNode(destination->pathgridKey(),
            {live.mDestination->x(), live.mDestination->y(), live.mDestination->z()}, sNearestNodeSearchRadius);
        if (!goal)
        {
            live.mLastRouteFailure = "door-route-missing-destination-node";
            return false;
        }
        ensureDoorRegionIndex();
        const auto regionFor = [&](const ESM4::PathgridNodeKey& node) {
            return mDoorNodeRegions.at(node.mPathgrid).at(node.mNode);
        };
        const auto startRegion = regionFor(start);
        const auto goalRegion = regionFor(*goal);
        const auto invalid = std::numeric_limits<std::size_t>::max();
        std::vector<std::size_t> remaining(mDoorRegions.size(), invalid);
        std::deque<std::pair<std::size_t, std::size_t>> pending{{goalRegion, 0}};
        remaining[goalRegion] = 0;
        DoorStateCache doorStates;
        const auto available = [&](std::size_t index) {
            const auto& door = mUnloadedLocations[index];
            if (door.mReference == live.mState.mLastTransitionDoor && live.mState.mDoorCooldown > 0.f)
                return false;
            bool locked = false;
            return canUseUnloadedDoor(live, door, locked, actor, &doorStates);
        };
        const auto relax = [&](std::size_t region, std::size_t hops, bool walking) {
            if (remaining[region] <= hops) return;
            remaining[region] = hops;
            if (walking) pending.emplace_front(region, hops);
            else pending.emplace_back(region, hops);
        };
        // Reverse 0-1 search across actual directed walking regions and XTEL
        // landings. A CELL can contain multiple disconnected regions: treating
        // them as one invents through-routes and makes actors bounce between
        // the entrance they just used and a room with no reachable onward exit.
        // A same-cell drop may still reach the destination off the graph.
        if (!oblivionRegionReachable(mDoorRegions, startRegion, goalRegion))
            pending.clear();
        while (!pending.empty())
        {
            const auto [region, hops] = pending.front(); pending.pop_front();
            if (remaining[region] != hops) continue;
            // The deque visits costs in order. Every eligible first exit lands
            // at cost remaining[startRegion] - 1, including ties across walking regions.
            if (hops >= remaining[startRegion]) break;
            for (const auto from : mDoorRegions[region].mIncomingWalk)
                relax(from, hops, true);
            for (const auto index : mDoorRegions[region].mIncomingDoors)
            {
                const auto from = regionFor(mDoorEndpoints[index]->first);
                if (remaining[from] > hops + 1 && available(index))
                    relax(from, hops + 1, false);
            }
        }
        // A same-cell teleport can land on a balcony disconnected from the
        // floor below (Imperial Prison). Only extend a failed resident plan.
        // Keep the normal door access checks and let physics perform the drop.
        if (remaining[startRegion] == invalid && actor && source == destination && !actor->getCell()->isExterior())
        {
            const auto* travel = package(live.mState.mPackage);
            const auto* physics = MWWorld::Game::physics(mWorld);
            if (travel && physics)
            {
                const auto& regions = mDoorNodeRegions.at(source->pathgridKey());
                const osg::Vec3f height(0.f, 0.f, sArrivalTolerance);
                for (const auto index : mDoorRegions[startRegion].mOutgoingDoors)
                {
                    const auto& landing = mDoorEndpoints[index]->second;
                    if (landing.mPathgrid != start.mPathgrid || regionFor(landing) == startRegion || !available(index))
                        continue;
                    for (std::uint32_t i = 0; i < source->nodeCount(); ++i)
                    {
                        if (regions[i] != regionFor(landing))
                            continue;
                        const auto point = source->worldPoint(i);
                        const osg::Vec3f platform(point.mX, point.mY, point.mZ);
                        if (!oblivionTravelDropApproach(*travel, platform, *live.mDestination, sRouteTailApproachDistance)
                            || physics->castRay(platform + height, *live.mDestination + height,
                                MWPhysics::CollisionType_World).mHit)
                            continue;
                        remaining[regionFor(landing)] = 0;
                        remaining[startRegion] = 1;
                        break;
                    }
                }
            }
        }
        if (remaining[startRegion] == invalid || remaining[startRegion] == 0)
        {
            live.mLastRouteFailure = "door-route-no-connected-exit";
        }
        // Enumerate only exits approachable without another teleport, including
        // exits across directed PGRI streets. Evaluate equal-hop candidates by
        // the real approach cost, regardless of which CELL owns the door.
        std::vector<bool> visited(mDoorRegions.size(), false);
        std::vector<std::size_t> walking;
        if (remaining[startRegion] != invalid && remaining[startRegion] != 0)
        {
            walking.push_back(startRegion);
            visited[startRegion] = true;
        }
        std::vector<std::pair<float, std::size_t>> candidates;
        const auto point = source->worldPoint(start.mNode);
        const osg::Vec3f origin(point.mX, point.mY, point.mZ);
        while (!walking.empty())
        {
            const auto region = walking.back(); walking.pop_back();
            for (const auto index : mDoorRegions[region].mOutgoingDoors)
            {
                const auto landing = regionFor(mDoorEndpoints[index]->second);
                if (remaining[landing] == invalid || remaining[landing] + 1 != remaining[startRegion]
                    || !available(index)) continue;
                const auto& node = mDoorEndpoints[index]->first;
                const auto approach = service.graph(node.mPathgrid)->worldPoint(node.mNode);
                candidates.emplace_back((osg::Vec3f(approach.mX, approach.mY, approach.mZ) - origin).length(), index);
            }
            for (const auto to : mDoorRegions[region].mOutgoingWalk)
                if (!visited[to])
                {
                    visited[to] = true;
                    walking.push_back(to);
                }
        }
        std::sort(candidates.begin(), candidates.end());
        std::optional<ESM4::PathgridRoute> bestRoute;
        std::size_t bestDoor = invalid;
        float bestCost = std::numeric_limits<float>::max();
        osg::Vec3f bestApproach;
        for (const auto& [lowerBound, index] : candidates)
        {
            if (lowerBound > bestCost + 1.f) break;
            const auto& door = mUnloadedLocations[index];
            const auto& node = mDoorEndpoints[index]->first;
            auto route = service.route(start, node);
            // A city gate can be dozens of exterior grids away. When shortest-path
            // search exhausts its budget, prefer progress toward that connected exit.
            if (route.mFailure == ESM4::PathgridRouteFailure::SearchLimit && start.mPathgrid != node.mPathgrid)
                route = service.route(start, node, 2.f);
            if (!route)
            {
                if (mEventStream.is_open())
                    logEvent("door-approach-unavailable", live, door.mReference.serialize() + " " + route.mDiagnostic);
                continue;
            }
            const auto point = service.graph(node.mPathgrid)->worldPoint(node.mNode);
            const osg::Vec3f approach(point.mX, point.mY, point.mZ);
            const float cost = route.mRoute->mCost + (approach - door.mPosition).length();
            if (!bestRoute || cost < bestCost
                || (cost == bestCost && door.mReference < mUnloadedLocations[bestDoor].mReference))
            {
                bestRoute = *route.mRoute;
                bestDoor = index;
                bestCost = cost;
                bestApproach = approach;
            }
        }
        const auto* fromCell = mWorld.getStore().search<ESM4::Cell>(source->cellKey());
        const auto* toCell = mWorld.getStore().search<ESM4::Cell>(destinationCell);
        if (!bestRoute && fromCell && !fromCell->isExterior() && toCell && toCell->isExterior())
        {
            // Some small interiors have separate node groups beside the same
            // load door. Keep the authored route to a reachable node, then
            // use the paired door's actual interior arrival for the short
            // final approach. This fallback covers only an exit that lands
            // on a connected outdoor route to the destination.
            const auto localDoors = mUnloadedDoorsByCell.find(source->cellKey());
            if (localDoors != mUnloadedDoorsByCell.end())
                for (const auto index : localDoors->second)
                {
                    if (!mDoorEndpoints[index] || !available(index))
                        continue;
                    const auto& door = mUnloadedLocations[index];
                    const auto& [primary, landing] = *mDoorEndpoints[index];
                    if (regionFor(primary) == startRegion || !service.route(landing, *goal))
                        continue;
                    const auto& paired = mUnloadedLocations[mUnloadedLocationByReference.at(door.mTeleportDoor)];
                    if (paired.mTeleportDoor != door.mReference)
                        continue;
                    const auto& arrival = paired.mTeleportPosition;
                    for (std::uint32_t node = 0; node < source->nodeCount(); ++node)
                    {
                        if (!source->isEnabled(node))
                            continue;
                        const auto point = source->worldPoint(node);
                        const osg::Vec3f approach(point.mX, point.mY, point.mZ);
                        if (!oblivionLocalDoorApproach(approach, door.mPosition, arrival, sDoorLookAheadDistance))
                            continue;
                        auto route = service.route(start, { source->pathgridKey(), node });
                        if (!route)
                            continue;
                        const float cost = route.mRoute->mCost + (approach - arrival).length();
                        if (cost >= bestCost)
                            continue;
                        bestRoute = std::move(*route.mRoute);
                        bestDoor = index;
                        bestCost = cost;
                        bestApproach = arrival;
                    }
                }
        }
        if (!bestRoute)
        {
            if (live.mLastRouteFailure.empty())
                live.mLastRouteFailure = "door-route-no-reachable-approach";
            return false;
        }
        live.mLastRouteFailure.clear();
        live.mRoute = std::move(bestRoute->mNodes);
        live.mRouteCursor = live.mRoute.size() > 1 ? 1 : live.mRoute.size();
        live.mForeignRouteTarget.reset();
        live.mRouteDoor = mUnloadedLocations[bestDoor].mReference;
        live.mRouteDoorPosition = bestApproach;
        live.mState.mDoor = *live.mRouteDoor;
        live.mState.mPathgrid = live.mRoute.front().mPathgrid;
        live.mState.mPathNode = live.mRoute.front().mNode;
        live.mState.mRouteGeneration = bestRoute->mGeneration;
        return true;
    }

    bool OblivionAiService::prepareRoute(const MWWorld::Ptr& actor, LiveActor& live,
        const osg::Vec3f& destination, const ESM::FormKey& destinationCell)
    {
        const bool sameCell = destinationCell.isNull() || destinationCell == live.mState.mCell;
        live.mContinuousRoute.clear();
        live.mContinuousRouteCursor = 0;
        live.mContinuousRouteEndCursor.reset();
        live.mRouteDoor.reset();

        // Recast/Detour is the continuous movement authority for every
        // resident-cell segment, including approaches to doors and seamless
        // PGRI boundaries. Native PGRD remains the stable intent graph.
        const auto prepareContinuousRoute = [&](const osg::Vec3f& target,
                                                std::span<const osg::Vec3f> checkpoints,
                                                std::optional<float> minimumPartialProgress = std::nullopt,
                                                float activationReach = 0.f) {
            bool success = false;
            DetourNavigator::Status status = DetourNavigator::Status::NavMeshNotFound;
            if (DetourNavigator::Navigator* navigator = mWorld.getNavigator())
            {
                DetourNavigator::Flags flags = DetourNavigator::Flag_none;
                if (actor.getClass().canWalk(actor) && actor.getClass().getWalkSpeed(actor) > 0.f)
                    flags |= DetourNavigator::Flag_walk;
                if (actor.getClass().canSwim(actor) && actor.getClass().getSwimSpeed(actor) > 0.f)
                    flags |= DetourNavigator::Flag_swim;
                if (live.mState.mPackageType != ESM4::AIPackageType::Wander)
                    flags |= DetourNavigator::Flag_openDoor;

                if (flags != DetourNavigator::Flag_none)
                {
                    const float walkSpeed = (flags & DetourNavigator::Flag_walk) != 0
                        ? std::max(0.f, actor.getClass().getRunSpeed(actor))
                        : 0.f;
                    const float swimSpeed = (flags & DetourNavigator::Flag_swim) != 0
                        ? std::max(0.f, actor.getClass().getSwimSpeed(actor))
                        : 0.f;
                    const float maxSpeed = std::max(walkSpeed, swimSpeed);
                    DetourNavigator::AreaCosts costs;
                    if (maxSpeed > 0.f)
                    {
                        if (swimSpeed > 0.f)
                            costs.mWater = maxSpeed / swimSpeed;
                        if (walkSpeed > 0.f)
                        {
                            costs.mDoor = maxSpeed / walkSpeed;
                            costs.mPathgrid = maxSpeed / walkSpeed;
                            costs.mGround = maxSpeed / walkSpeed;
                        }
                    }

                    const float tolerance = activationReach > 0.f ? activationReach
                        : sameCell && live.mState.mPackageType == ESM4::AIPackageType::Sleep
                        ? sOblivionFurnitureUseDistance : sArrivalTolerance;
                    status = DetourNavigator::findPath(*navigator, mWorld.getPathfindingAgentBounds(actor),
                        actor.getRefData().getPosition().asVec3(), target, flags, costs, tolerance,
                        checkpoints, std::back_inserter(live.mContinuousRoute));
                    success = status == DetourNavigator::Status::Success && !live.mContinuousRoute.empty();
                    if (activationReach > 0.f)
                        success = (success || status == DetourNavigator::Status::PartialPath)
                            && !live.mContinuousRoute.empty()
                            && distanceSquared(live.mContinuousRoute.back(), destination)
                                <= activationReach * activationReach;
                    if (minimumPartialProgress && status == DetourNavigator::Status::PartialPath
                        && !live.mContinuousRoute.empty())
                    {
                        const auto position = actor.getRefData().getPosition().asVec3();
                        const auto& endpoint = live.mContinuousRoute.back();
                        success = distanceSquared(position, endpoint)
                                > *minimumPartialProgress * *minimumPartialProgress
                            && distanceSquared(endpoint, target) < distanceSquared(position, target);
                    }
                }
            }

            if (mEventStream.is_open())
            {
                std::ostringstream event;
                event << "status=" << DetourNavigator::getMessage(status)
                      << " continuous=" << (success ? "true" : "false");
                if (success || activationReach > 0.f)
                    for (const auto& point : live.mContinuousRoute)
                        event << " (" << point.x() << ',' << point.y() << ',' << point.z() << ')';
                logEvent("route-navmesh", live, event.str());
            }
            if (!success)
                live.mContinuousRoute.clear();
            return success;
        };

        const auto* current = package(live.mState.mPackage);
        const auto activationTarget = !sameCell && current && findsReferenceWithoutFixedLocation(*current)
            ? loadedActivatorFor(live.mState.mTarget) : MWWorld::Ptr{};
        const float exteriorActivationReach = activationTarget.isEmpty() ? 0.f
            : std::max(mWorld.getMaxActivationDistance(), findTargetRange(*current, activationTarget));
        const ESM4::PathgridService& service = MWWorld::gamePathgrids(mWorld.getStore());
        const ESM4::PathgridGraph* graph = service.graphForCell(live.mState.mCell);
        const auto approachExteriorTarget = [&]() {
            if (prepareContinuousRoute(destination, {}, std::nullopt, exteriorActivationReach))
                return true;
            if (!graph || exteriorActivationReach == 0.f)
                return false;
            // An activator can close the crossing before the actor reaches it.
            // Approach its linked point from this side without enabling the crossing.
            for (const auto& link : graph->objectLinks())
            {
                if (link.mObject != live.mState.mTarget)
                    continue;
                for (const auto node : link.mNodes)
                {
                    const auto point = graph->worldPoint(node);
                    if (prepareContinuousRoute({point.mX, point.mY, point.mZ}, {},
                            std::nullopt, exteriorActivationReach))
                        return true;
                }
            }
            return false;
        };
        bool hasContinuousRoute = false;
        if (sameCell)
        {
            hasContinuousRoute = prepareContinuousRoute(destination, {});
        }

        else if ((exteriorActivationReach > 0.f || live.mState.mPackageType == ESM4::AIPackageType::Travel
                || ((live.mState.mPackageType == ESM4::AIPackageType::Follow
                        || live.mState.mPackageType == ESM4::AIPackageType::Accompany)
                    && !loadedPtrFor(live.mState.mTarget).isEmpty()))
            && sameCoordinateSpace(mWorld.getStore(), live.mState.mCell, destinationCell)
            && approachExteriorTarget())
        {
            // The resident navmesh can span an exterior grid line even
            // where no authored pathgrid edge crosses it.
            live.mRoute.clear();
            live.mRouteCursor = 0;
            live.mForeignRouteTarget.reset();
            live.mState.mDoor = {};
            live.mState.mPathgrid = {};
            live.mState.mPathNode = 0;
            live.mState.mRouteGeneration = 0;
            return true;
        }

        if (graph == nullptr)
            return hasContinuousRoute || ((destinationCell.isNull() || destinationCell == live.mState.mCell)
                && distanceSquared(actor.getRefData().getPosition().asVec3(), destination) <= sArrivalTolerance
                    * sArrivalTolerance);
        const auto origin = actor.getRefData().getPosition().asVec3();
        auto start = service.nearestEnabledNode(
            graph->pathgridKey(), { origin.x(), origin.y(), origin.z() }, sLocalNodeSearchRadius);
        if (start && sameCell && !hasContinuousRoute && !actor.getCell()->isExterior()
            && live.mState.mPackageType == ESM4::AIPackageType::Travel && MWWorld::Game::physics(mWorld)->isOnGround(actor))
        {
            const auto entry = graph->worldPoint(start->mNode);
            const osg::Vec3f waypoint(entry.mX, entry.mY, entry.mZ);
            // Recover a traveller trapped below the nearby authored route.
            // Query at the waypoint so a disconnected lower polygon cannot
            // mask the navigable surface above it.
            if (const auto* navigator = mWorld.getNavigator();
                navigator && waypoint.z() - origin.z() > sOblivionPathgridVerticalTolerance
                && distanceSquared(waypoint, origin) <= sRouteTailApproachDistance * sRouteTailApproachDistance)
            {
                const osg::Vec3f search(32.f, 32.f, 32.f);
                const auto surface = DetourNavigator::findNearestNavMeshPosition(*navigator,
                    mWorld.getPathfindingAgentBounds(actor), waypoint, search, DetourNavigator::Flag_walk);
                if (surface && surface->z() - origin.z() > sOblivionPathgridVerticalTolerance
                    && distanceSquared(*surface, waypoint) <= sArrivalTolerance * sArrivalTolerance)
                {
                    const osg::Vec3f padding(0.f, 0.f, 32.f);
                    const auto floor = MWWorld::Game::physics(mWorld)->castRay(
                        *surface + padding, *surface - padding, MWPhysics::CollisionType_World);
                    if (floor.mHit && MWPhysics::isWalkableSlope(floor.mHitNormal))
                    {
                        const auto halfExtents = mWorld.getHalfExtents(actor);
                        for (const float clearance : { 8.f, 16.f, 32.f })
                        {
                            const auto ground = floor.mHitPos + osg::Vec3f(0.f, 0.f, clearance);
                            if (!MWWorld::Game::physics(mWorld)->isActorPlacementClear(actor, ground, ground, halfExtents))
                                continue;
                            mWorld.moveObject(actor, ground);
                            synchronizeIdentity(live, actor);
                            logEvent("travel-recover-position", live, "below-walkable-surface");
                            hasContinuousRoute = prepareContinuousRoute(destination, {});
                            start = service.nearestEnabledNode(
                                graph->pathgridKey(), { ground.x(), ground.y(), ground.z() }, sLocalNodeSearchRadius);
                            break;
                        }
                    }
                }
            }
        }
        const ESM::FormKey targetGraphCell = destinationCell.isNull() ? live.mState.mCell : destinationCell;
        const ESM4::PathgridGraph* endGraph = service.graphForCell(targetGraphCell);
        const auto destinationNode = endGraph
            ? service.nearestEnabledNode(endGraph->pathgridKey(), { destination.x(), destination.y(), destination.z() },
                sNearestNodeSearchRadius)
            : std::nullopt;
        if (!start)
            return hasContinuousRoute || ((destinationCell.isNull() || destinationCell == live.mState.mCell)
                && distanceSquared(actor.getRefData().getPosition().asVec3(), destination) <= sArrivalTolerance
                    * sArrivalTolerance);
        const auto prepareResidentDoorRoute = [&]() {
            if (!prepareDoorRoute(live, *start, targetGraphCell, &actor))
                return false;

            // A district pathgrid can take the scenic route or double back through
            // a crowd. Once the exit is known, walk the mesh to its approach.
            const auto exit = actor.getCell()->isExterior() ? loadedPtrFor(*live.mRouteDoor) : MWWorld::Ptr{};
            const bool localExterior = !exit.isEmpty() && exit.isInCell() && exit.getCell()->isExterior()
                && exit.getCell()->getCell()->getWorldSpace() == actor.getCell()->getCell()->getWorldSpace();
            hasContinuousRoute = localExterior && prepareContinuousRoute(live.mRouteDoorPosition, {});
            std::optional<std::size_t> endCursor = live.mRoute.size();
            if (!hasContinuousRoute)
            {
                std::vector<osg::Vec3f> checkpoints;
                osg::Vec3f segmentEnd = live.mRouteDoorPosition;
                for (std::size_t index = live.mRouteCursor; index < live.mRoute.size(); ++index)
                {
                    const auto* routeGraph = service.graph(live.mRoute[index].mPathgrid);
                    if (!routeGraph)
                        break;
                    const auto point = routeGraph->worldPoint(live.mRoute[index].mNode);
                    if (routeGraph->cellKey() != live.mState.mCell)
                    {
                        endCursor = index;
                        segmentEnd.set(point.mX, point.mY, point.mZ);
                        break;
                    }
                    checkpoints.emplace_back(point.mX, point.mY, point.mZ);
                }
                hasContinuousRoute = prepareContinuousRoute(segmentEnd, checkpoints);
            }
            if (!hasContinuousRoute && !actor.getCell()->isExterior())
            {
                // An XTEL landing can be well outside the first authored
                // node, with bends or a change in elevation on the way in.
                // Join the pathgrid by mesh when the full door route fails.
                const auto point = graph->worldPoint(start->mNode);
                const osg::Vec3f entry(point.mX, point.mY, point.mZ);
                if (distanceSquared(actor.getRefData().getPosition().asVec3(), entry)
                    > sDoorLookAheadDistance * sDoorLookAheadDistance)
                {
                    hasContinuousRoute = prepareContinuousRoute(entry, {}, sDoorLookAheadDistance);
                    if (hasContinuousRoute
                        && distanceSquared(live.mContinuousRoute.back(), entry) <= sArrivalTolerance * sArrivalTolerance)
                        endCursor = live.mRouteCursor;
                    else
                        endCursor.reset();
                }
            }
            if (hasContinuousRoute)
                live.mContinuousRouteEndCursor = endCursor;
            if (mEventStream.is_open())
            {
                std::ostringstream detail;
                detail << "generation=" << live.mState.mRouteGeneration << " nodes=" << live.mRoute.size()
                       << " destination_cell=" << targetGraphCell.serialize() << " door=" << live.mState.mDoor.serialize()
                       << " continuous=" << (hasContinuousRoute ? "true" : "false");
                logEvent("route", live, detail.str());
            }
            return true;
        };
        if (!destinationNode)
            return (!sameCell && prepareResidentDoorRoute()) || hasContinuousRoute || (sameCell
                && distanceSquared(actor.getRefData().getPosition().asVec3(), destination)
                    <= sArrivalTolerance * sArrivalTolerance);
        ESM4::PathgridRouteResult route;
        if (sameCell && !hasContinuousRoute && !actor.getCell()->isExterior()
            && live.mState.mPackageType == ESM4::AIPackageType::Travel)
        {
            // The closest node can be above a staircase the actor is standing under.
            if (const auto entry = interiorTravelEntry(*graph, start->mNode, actor.getRefData().getPosition()))
                route = service.route({ graph->pathgridKey(), *entry }, *destinationNode);
        }
        if (!route)
            route = service.route(*start, *destinationNode);
        bool approachesLinkedDoor = false;
        if (!route && sameCell && !hasContinuousRoute)
        {
            if (const auto* doorLink = travelDoorLink(*graph, live.mState))
            {
                // A closed scripted door can disable its own pathpoint. Actors
                // travelling to that door still need to reach the near side so
                // its activation trigger can run.
                float bestCost = std::numeric_limits<float>::infinity();
                for (const auto& [approach, linked] : graph->localEdges())
                {
                    if (!graph->isEnabled(approach) || graph->isEnabled(linked)
                        || std::ranges::find(doorLink->mNodes, linked) == doorLink->mNodes.end())
                        continue;
                    auto candidate = graph->route(start->mNode, approach);
                    if (candidate && candidate.mRoute->mCost < bestCost)
                    {
                        bestCost = candidate.mRoute->mCost;
                        route = std::move(candidate);
                        approachesLinkedDoor = true;
                    }
                }
            }
        }
        if (!route)
            return hasContinuousRoute || prepareResidentDoorRoute();
        live.mRoute = route.mRoute->mNodes;
        // A nearby entry node can still be across a narrow corner. Let
        // collision-driven movement reach it before following its next edge.
        live.mRouteCursor = hasContinuousRoute && live.mRoute.size() > 1 ? 1 : 0;
        live.mForeignRouteTarget.reset();
        live.mRouteDoor.reset();
        live.mState.mDoor = {};
        live.mState.mPathgrid = live.mRoute.front().mPathgrid;
        live.mState.mPathNode = live.mRoute.front().mNode;
        live.mState.mRouteGeneration = route.mRoute->mGeneration;
        if (approachesLinkedDoor)
        {
            const auto point = graph->worldPoint(live.mRoute.back().mNode);
            const osg::Vec3f approach(point.mX, point.mY, point.mZ);
            // Prefer the collision-aware corridor around bends on the reachable side.
            if (prepareContinuousRoute(approach, {}))
            {
                hasContinuousRoute = distanceSquared(live.mContinuousRoute.back(), approach)
                    <= sArrivalTolerance * sArrivalTolerance;
                if (hasContinuousRoute)
                    live.mContinuousRouteEndCursor = live.mRoute.size();
                else
                    live.mContinuousRoute.clear();
            }
        }
        if (sameCell && !hasContinuousRoute && !actor.getCell()->isExterior()
            && live.mState.mPackageType == ESM4::AIPackageType::Wander)
        {
            // A gate can divide the navmesh even when part of the authored
            // route is walkable. Use the reachable corridor around bends.
            const auto waypoint = [&](std::size_t index) {
                const auto point = graph->worldPoint(live.mRoute[index].mNode);
                return osg::Vec3f(point.mX, point.mY, point.mZ);
            };
            const auto* wander = package(live.mState.mPackage);
            const bool hasWanderArea = wander && wander->mLocationData.mRadius > 0;
            const std::array progressLimits{ std::optional<float>{}, std::optional<float>{sArrivalTolerance} };
            for (const auto minimumProgress : progressLimits)
            {
                if (minimumProgress && !hasWanderArea)
                    break;
                for (std::size_t index = live.mRoute.size() / 2; index > 0; index /= 2)
                {
                    if (live.mRoute[index].mPathgrid != graph->pathgridKey())
                        continue;
                    const auto anchor = waypoint(index);
                    if (!prepareContinuousRoute(anchor, {}, minimumProgress))
                        continue;
                    hasContinuousRoute = true;
                    const auto end = live.mContinuousRoute.back();
                    std::size_t resume = index + 1;
                    if (distanceSquared(end, anchor) > sArrivalTolerance * sArrivalTolerance)
                    {
                        // A partial corridor may reach only the foot of a ramp.
                        // Resume near its endpoint without skipping the next authored waypoint.
                        resume = 0;
                        for (std::size_t candidate = 1; candidate < index; ++candidate)
                            if (live.mRoute[candidate].mPathgrid == graph->pathgridKey()
                                && distanceSquared(end, waypoint(candidate)) < distanceSquared(end, waypoint(resume)))
                                resume = candidate;
                    }
                    live.mContinuousRouteEndCursor = resume;
                    break;
                }
                if (hasContinuousRoute)
                    break;
            }
        }
        if (!sameCell)
        {
            const auto foreign = std::find_if(live.mRoute.begin() + live.mRouteCursor, live.mRoute.end(),
                [&](const ESM4::PathgridNodeKey& node) {
                    const ESM4::PathgridGraph* routeGraph = service.graph(node.mPathgrid);
                    return routeGraph != nullptr && routeGraph->cellKey() != live.mState.mCell;
                });
            if (foreign != live.mRoute.end() && foreign != live.mRoute.begin())
            {
                const std::size_t foreignIndex = static_cast<std::size_t>(foreign - live.mRoute.begin());
                const ESM4::PathgridNodeKey& boundary = live.mRoute[foreignIndex - 1];
                if (const ESM4::PathgridGraph* boundaryGraph = service.graph(boundary.mPathgrid))
                {
                    std::vector<osg::Vec3f> checkpoints;
                    checkpoints.reserve(foreignIndex - live.mRouteCursor);
                    for (std::size_t index = live.mRouteCursor; index < foreignIndex; ++index)
                    {
                        const ESM4::PathgridGraph* routeGraph = service.graph(live.mRoute[index].mPathgrid);
                        if (routeGraph == nullptr)
                            break;
                        const ESM4::PathgridPoint point = routeGraph->worldPoint(live.mRoute[index].mNode);
                        checkpoints.emplace_back(point.mX, point.mY, point.mZ);
                    }
                    const ESM4::PathgridPoint point = boundaryGraph->worldPoint(boundary.mNode);
                    hasContinuousRoute = prepareContinuousRoute(
                        osg::Vec3f(point.mX, point.mY, point.mZ), checkpoints);
                    if (hasContinuousRoute)
                        live.mContinuousRouteEndCursor = foreignIndex;
                }
            }
        }
        std::ostringstream routeEvent;
        routeEvent << "generation=" << live.mState.mRouteGeneration << " nodes=" << live.mRoute.size()
                   << " destination_cell=" << destinationCell.serialize()
                   << " continuous=" << (hasContinuousRoute ? "true" : "false");
        logEvent("route", live, routeEvent.str());
        return true;
    }

    bool OblivionAiService::prepareUnloadedRoute(LiveActor& live)
    {
        live.mLastRouteFailure.clear();
        if (!live.mDestination)
        {
            live.mLastRouteFailure = "missing-destination";
            return false;
        }

        const ESM4::PathgridService& service = MWWorld::gamePathgrids(mWorld.getStore());
        const osg::Vec3f position = live.mState.mLastValidPosition.asVec3();
        const ESM4::PathgridGraph* graph = service.graphForCell(live.mState.mCell);
        const ESM::FormKey destinationCell
            = live.mDestinationCell.isNull() ? live.mState.mCell : live.mDestinationCell;
        if (graph == nullptr)
        {
            if (destinationCell == live.mState.mCell
                && distanceSquared(position, *live.mDestination) <= sArrivalTolerance * sArrivalTolerance)
                return true;
            live.mLastRouteFailure = "missing-source-pathgrid";
            return false;
        }

        const auto start = service.nearestEnabledNode(graph->pathgridKey(),
            { position.x(), position.y(), position.z() }, sLocalNodeSearchRadius);
        const ESM4::PathgridGraph* endGraph = service.graphForCell(destinationCell);
        if (endGraph == nullptr)
        {
            live.mLastRouteFailure = "missing-destination-pathgrid";
            return false;
        }
        const auto destinationNode = endGraph
            ? service.nearestEnabledNode(endGraph->pathgridKey(),
                  { live.mDestination->x(), live.mDestination->y(), live.mDestination->z() }, sNearestNodeSearchRadius)
            : std::nullopt;
        if (!start)
        {
            live.mLastRouteFailure = "missing-source-pathgrid-node";
            return false;
        }
        if (!destinationNode)
        {
            live.mLastRouteFailure = "missing-destination-pathgrid-node";
            return false;
        }

        const ESM4::PathgridRouteResult route = service.route(*start, *destinationNode);
        if (!route)
        {
            if (prepareDoorRoute(live, *start, destinationCell))
            {
                std::ostringstream routeEvent;
                routeEvent << "generation=" << live.mState.mRouteGeneration << " nodes=" << live.mRoute.size()
                           << " destination_cell=" << destinationCell.serialize()
                           << " door=" << live.mState.mDoor.serialize() << " low-process=true";
                logEvent("route", live, routeEvent.str());
                return true;
            }
            if (live.mLastRouteFailure.empty())
                live.mLastRouteFailure = route.mDiagnostic.empty() ? "pathgrid-route-unavailable" : route.mDiagnostic;
            return false;
        }
        live.mRoute = route.mRoute->mNodes;
        live.mRouteCursor = live.mRoute.size() > 1 ? 1 : live.mRoute.size();
        live.mForeignRouteTarget.reset();
        live.mRouteDoor.reset();
        live.mState.mDoor = {};
        live.mState.mPathgrid = live.mRoute.front().mPathgrid;
        live.mState.mPathNode = live.mRoute.front().mNode;
        live.mState.mRouteGeneration = route.mRoute->mGeneration;
        std::ostringstream routeEvent;
        routeEvent << "generation=" << live.mState.mRouteGeneration << " nodes=" << live.mRoute.size()
                   << " destination_cell=" << destinationCell.serialize() << " low-process=true";
        logEvent("route", live, routeEvent.str());
        return true;
    }

    bool OblivionAiService::refreshMovingTargetRoute(
        LiveActor& live, const ESM4::AIPackage& current, const MWWorld::Ptr& residentActor)
    {
        const auto type = live.mState.mPackageType;
        const bool travelToReference = type == ESM4::AIPackageType::Travel
            && current.mLocationData.mKind == ESM4::PackageLocationKind::NearReference;
        const bool findMovingReference = findsReferenceWithoutFixedLocation(current);
        if (type != ESM4::AIPackageType::Follow && type != ESM4::AIPackageType::Accompany
            && type != ESM4::AIPackageType::Pursue && type != ESM4::AIPackageType::Escort && !travelToReference
            && !wandersAtReference(current) && !findMovingReference && !searchesForCreatureGroup(mWorld.getStore(), current))
            return false;
        const bool followBlockedAtDoor = type == ESM4::AIPackageType::Follow && isOblivionDoorInterruption(live.mState);
        // Finish an ongoing transition. Find can abandon an approach, and a
        // blocked follower can abandon the door when its leader changes cells.
        if (live.mPendingDoor || live.mState.mPhase == ESM4::PackagePhase::Door
            || (!followBlockedAtDoor && (live.mForeignRouteTarget || (!findMovingReference && !live.mState.mDoor.isNull()))))
            return false;
        const ESM::FormKey oldCell = live.mDestinationCell;
        ESM::FormKey target;
        const std::optional<osg::Vec3f> destination = residentActor.isEmpty()
            ? resolveUnloadedDestination(current, live)
            : resolveDestination(residentActor, current, live, target);
        if (!destination || (followBlockedAtDoor && live.mDestinationCell == oldCell))
        {
            // Retain the last known route. The existing Wait/Resolve handling
            // reports an unavailable target once that route has been consumed.
            live.mDestinationCell = oldCell;
            return false;
        }
        if (!residentActor.isEmpty())
            live.mState.mTarget = target;
        if (!updateOblivionMovingDestination(live.mState, live.mDestinationCell, *destination))
            return false;
        live.mDestination = destination;
        live.mRoute.clear();
        live.mContinuousRoute.clear();
        live.mRouteCursor = 0;
        live.mContinuousRouteCursor = 0;
        live.mContinuousRouteEndCursor.reset();
        if (followBlockedAtDoor)
        {
            live.mForeignRouteTarget.reset();
            live.mState.mInterruptionReason.clear();
            setPhase(live, ESM4::PackagePhase::Resolve);
        }
        live.mRouteDoor.reset();
        live.mState.mDoor = {};
        live.mState.mPathgrid = {};
        live.mState.mPathNode = 0;
        // Keep no-progress and retry budgets: target motion is not evidence
        // that this actor actually moved. Path prepares the new route once.
        logEvent("target-route-refresh", live, "moving-target");
        return true;
    }

    bool OblivionAiService::shouldRunPackage(const LiveActor& live, const ESM4::AIPackage* current,
        const osg::Vec3f& position) const
    {
        std::optional<float> targetDistance;
        bool differentCell = false;
        if (live.mState.mPackageType == ESM4::AIPackageType::Follow
            || live.mState.mPackageType == ESM4::AIPackageType::Accompany)
        {
            // A low-process target's realized Ptr can lag behind its logical
            // position. Prefer the AI authority, then handle the player and
            // other resident targets that are not in the actor registry.
            if (const auto target = mActors.find(live.mState.mTarget);
                target != mActors.end() && live.mState.mTarget != ESM::FormKey::dynamic("player", 1))
            {
                targetDistance = distanceSquared(position, target->second.mState.mLastValidPosition.asVec3());
                differentCell = live.mState.mCell != target->second.mState.mCell;
            }
            else if (const MWWorld::Ptr targetPtr = loadedPtrFor(live.mState.mTarget); !targetPtr.isEmpty())
            {
                targetDistance = distanceSquared(position, targetPtr.getRefData().getPosition().asVec3());
                differentCell = live.mState.mCell != cellKey(targetPtr);
            }
        }
        return oblivionPackageShouldRun(live.mState.mPackageType,
            current != nullptr ? current->mPackageFlags : ESM4::PackageFlags{},
            current != nullptr ? static_cast<float>(current->mTargetData.mDistance) : 0.f,
            targetDistance, differentCell);
    }

    float OblivionAiService::travelArrivalRadius(const LiveActor& live) const
    {
        if (live.mState.mPackageType == ESM4::AIPackageType::Escort)
        {
            // A delivery's authored point can be offset from the courier's feet.
            const auto* current = package(live.mState.mPackage);
            return current && carriesEscortDelivery(mWorld.getStore(), *current) ? sArrivalTolerance : 0.f;
        }
        if (live.mState.mPackageType == ESM4::AIPackageType::Eat)
        {
            const auto* current = package(live.mState.mPackage);
            return current && current->mLocationData.mKind == ESM4::PackageLocationKind::NearReference
                ? static_cast<float>(std::max(0, current->mLocationData.mRadius)) : 0.f;
        }
        if (live.mState.mPackageType != ESM4::AIPackageType::Travel
            && live.mState.mPackageType != ESM4::AIPackageType::UseItemAt)
            return 0.f;
        const ESM4::AIPackage* current = package(live.mState.mPackage);
        if (current == nullptr && live.mTransientPackage && live.mTransientPackage->mFormKey == live.mState.mPackage)
            current = &*live.mTransientPackage;
        if (current && current->mLocationData.mKind == ESM4::PackageLocationKind::NearReference
            && current->mLocationData.mRadius == 0)
        {
            if (approachesDisabledActivator(*current))
                return sDisabledActivatorRange;
            // A chair origin can be above the floor and inside its collision mesh.
            // Let the chair's entry animation take over from within activation range.
            const auto* ref = mWorld.getStore().search<ESM4::Reference>(current->mLocationData.mReferenceKey);
            const auto* chair = ref ? mWorld.getStore().search<ESM4::Furniture>(ref->mBaseKey) : nullptr;
            return chair && (chair->mActiveMarkerFlags & ESM4::FurnitureMarker::Chair) ? sArrivalTolerance : 0.f;
        }
        return current && live.mState.mPackageType == ESM4::AIPackageType::Travel
            ? static_cast<float>(current->mLocationData.mRadius) : 0.f;
    }

    osg::Vec3f OblivionAiService::clearDiningPosition(const MWWorld::Ptr& actor, const LiveActor& live,
        const osg::Vec3f& position) const
    {
        // Offscreen diners can share a pathgrid node. Keep the package and its
        // action state when placing them back in the occupied dining area.
        if (live.mState.mPackageType != ESM4::AIPackageType::Eat || !live.mState.mHasDestination
            || actor.getType() != ESM::REC_NPC_4 || !MWWorld::Game::physics(mWorld))
            return position;
        const float radius = travelArrivalRadius(live);
        const auto inArea = [&](const osg::Vec3f& feet) {
            return oblivionDestinationReached(live.mState.mCell, feet, live.mState.mDestinationCell,
                live.mState.mDestinationPosition.asVec3(), sArrivalTolerance, ESM4::AIPackageType::Eat, radius);
        };
        if (radius <= 0.f || !inArea(position))
            return position;
        const auto clear = mWorld.findClearDoorArrival(actor, position);
        if (!clear || *clear == position || !inArea(*clear))
            return position;
        // Placement adjusts a resident transform. Cell transitions belong to
        // the package route and cannot run inside the actor update iteration.
        const auto* cell = mWorld.getStore().search<ESM4::Cell>(live.mState.mCell);
        if (!cell)
            return position;
        if (cell->isExterior())
        {
            const auto grid = ESM::positionToExteriorCellLocation(clear->x(), clear->y(), cell->mParent);
            if (grid.mX != cell->mX || grid.mY != cell->mY)
                return position;
        }
        return *clear;
    }

    osg::Vec3f OblivionAiService::clearFollowerPosition(const MWWorld::Ptr& actor, const LiveActor& live,
        const osg::Vec3f& position) const
    {
        if (live.mState.mPackageType != ESM4::AIPackageType::Follow
            && live.mState.mPackageType != ESM4::AIPackageType::Accompany)
            return position;
        if (!actor.isInCell() || !actor.getClass().isNpc() || !MWWorld::Game::physics(mWorld)
            || !MWWorld::Game::scene(mWorld)->isCellActive(*actor.getCell()))
            return position;

        // Waiting can bring several followers to the same pathgrid node.
        auto clear = mWorld.findClearDoorArrival(actor, position);
        if (clear && actor.getCell()->isExterior())
        {
            const auto* cell = actor.getCell()->getCell();
            const auto grid = ESM::positionToExteriorCellLocation(clear->x(), clear->y(), cell->getWorldSpace());
            if (grid.mX != cell->getGridX() || grid.mY != cell->getGridY())
                clear.reset();
        }
        return clear.value_or(actor.getRefData().getPosition().asVec3());
    }

    float OblivionAiService::unloadedMovementSpeed(const LiveActor& live) const
    {
        const ESM4::Npc* npc = mWorld.getStore().search<ESM4::Npc>(live.mState.mBase);
        const ESM4::Creature* creature = npc == nullptr
            ? mWorld.getStore().search<ESM4::Creature>(live.mState.mBase)
            : nullptr;
        if (npc == nullptr && creature == nullptr)
            return 0.f;

        const ESM4::AttributeValues attributes = npc != nullptr ? npc->mData.attribs : creature->mData.attribs;
        const float strength = static_cast<float>(attributes.strength);
        float encumbrance = 0.f;
        const auto addWeight = [&](const std::vector<ESM4::InventoryItem>& inventory) {
            for (const ESM4::InventoryItem& item : inventory)
            {
                if (item.count == 0)
                    continue;
                const ESM::FormId id = ESM::FormId::fromUint32(item.item);
                const auto definition = MWWorld::OblivionProfileServices::itemDefinition(
                    mWorld.getStore(), ESM::RefId(id), &mWorld);
                if (definition)
                    encumbrance += definition->mWeight * static_cast<float>(ESM4::inventoryItemCount(item));
            }
        };
        if (npc != nullptr)
            addWeight(npc->mInventory);
        else
            addWeight(creature->mInventory);

        const ESM4::AIPackage* current = package(live.mState.mPackage);
        if (current == nullptr && live.mTransientPackage && live.mTransientPackage->mFormKey == live.mState.mPackage)
            current = &*live.mTransientPackage;
        const ESM4::AIPackage* script = package(live.mState.mScriptPackage);
        if (current == nullptr)
            current = script;
        const bool sneaking = current != nullptr && current->mPackageFlags.has(ESM4::PackageFlag::AlwaysSneak);
        const bool running = shouldRunPackage(live, current, live.mState.mLastValidPosition.asVec3());
        const float capacity = std::max(0.f, ESM4::Movement::carryingCapacity(strength));
        const float speed = static_cast<float>(attributes.speed);
        return running ? ESM4::playerRunSpeed(speed, encumbrance, capacity)
                       : ESM4::playerWalkSpeed(speed, encumbrance, capacity, sneaking);
    }

    bool OblivionAiService::waitsForEscortedPlayer(const ESM4::RuntimeActorAiState& state,
        const ESM4::AIPackage& current, const osg::Vec3f& position) const
    {
        if (current.mPackageType != ESM4::AIPackageType::Escort
            || ESM4::runtimeReferenceKey(state.mTarget) != ESM::FormKey::dynamic("player", 1))
            return false;
        const auto player = mWorld.getPlayerPtr();
        if (player.isEmpty() || !player.isInCell())
            return false;
        const auto playerCell = cellKey(player);
        const auto sameSpace = [&](const ESM::FormKey& left, const ESM::FormKey& right) {
            return sameCoordinateSpace(mWorld.getStore(), left, right);
        };
        if (sameSpace(state.mCell, playerCell))
        {
            const float range = std::max(64.f, float(current.mTargetData.mDistance));
            return distanceSquared(position, player.getRefData().getPosition().asVec3()) > range * range;
        }
        // Stop just inside a load door when the player is still on its source
        // side. A player who crossed first can still be followed through it.
        const auto from = mUnloadedLocationByReference.find(state.mLastTransitionDoor);
        if (from == mUnloadedLocationByReference.end())
            return false;
        const auto& door = mUnloadedLocations[from->second];
        // An earlier package may have brought the escort through this
        // same pair to meet the player. On the return trip the player
        // on the other side is ahead, so let the planned crossing run.
        if (!state.mDoor.isNull() && state.mDoor == door.mTeleportDoor)
            return false;
        const auto to = mUnloadedLocationByReference.find(door.mTeleportDoor);
        return to != mUnloadedLocationByReference.end() && sameSpace(door.mCell, playerCell)
            && sameSpace(mUnloadedLocations[to->second].mCell, state.mCell);
    }

    bool OblivionAiService::advanceUnloadedMovement(
        LiveActor& live, float duration, bool& reached, std::optional<float> movementSpeed)
    {
        reached = false;
        if (!live.mDestination)
            return false;

        const float radius = travelArrivalRadius(live);
        if ((live.mState.mPackageType == ESM4::AIPackageType::Travel
                || live.mState.mPackageType == ESM4::AIPackageType::Sleep
                || live.mState.mPackageType == ESM4::AIPackageType::Follow
                || radius > 0.f)
            && oblivionDestinationReached(live.mState.mCell, live.mState.mLastValidPosition.asVec3(),
                live.mDestinationCell, *live.mDestination, sArrivalTolerance, live.mState.mPackageType, radius))
        {
            reached = true;
            return true;
        }

        // Failed route preparation must not become a straight abstract
        // movement through disconnected geometry on the next Path tick.
        if (live.mRoute.empty() && !live.mRouteDoor && !live.mLastRouteFailure.empty())
            return false;

        const ESM4::PathgridService& service = MWWorld::gamePathgrids(mWorld.getStore());
        const float speed = movementSpeed ? *movementSpeed : unloadedMovementSpeed(live);
        float remaining = std::max(0.f, duration) * speed;
        auto moveToward = [&](const osg::Vec3f& destination) {
            osg::Vec3f position = live.mState.mLastValidPosition.asVec3();
            const osg::Vec3f delta = destination - position;
            const float length = delta.length();
            if (length <= 0.f)
                return false;
            const float distance = std::min(remaining, length);
            position += delta * (distance / length);
            remaining -= distance;
            live.mState.mLastValidPosition.pos[0] = position.x();
            live.mState.mLastValidPosition.pos[1] = position.y();
            live.mState.mLastValidPosition.pos[2] = position.z();
            live.mAbstractPositionDirty = true;
            return distance > 0.f;
        };

        while (live.mRouteCursor < live.mRoute.size())
        {
            const ESM4::PathgridNodeKey node = live.mRoute[live.mRouteCursor];
            const ESM4::PathgridGraph* nodeGraph = service.graph(node.mPathgrid);
            if (nodeGraph == nullptr || !nodeGraph->contains(node.mNode))
                return false;
            if (nodeGraph->cellKey() != live.mState.mCell)
            {
                const bool followingForeignEdge = live.mForeignRouteTarget && *live.mForeignRouteTarget == node;
                if (!followingForeignEdge)
                {
                    const ESM4::PathgridNodeKey source = live.mRouteCursor == 0
                        ? ESM4::PathgridNodeKey{ live.mState.mPathgrid, live.mState.mPathNode }
                        : live.mRoute[live.mRouteCursor - 1];
                    const ESM4::PathgridGraph* sourceGraph = service.graph(source.mPathgrid);
                    if (sourceGraph == nullptr || !sourceGraph->contains(source.mNode))
                        return false;
                    const ESM4::PathgridPoint point = sourceGraph->worldPoint(source.mNode);
                    const osg::Vec3f sourcePosition(point.mX, point.mY, point.mZ);
                    if (distanceSquared(live.mState.mLastValidPosition.asVec3(), sourcePosition)
                        > sArrivalTolerance * sArrivalTolerance)
                    {
                        static_cast<void>(moveToward(sourcePosition));
                        return true;
                    }
                    const std::optional<ESM::FormKey> door = doorForEdge(source, node);
                    if (door)
                    {
                        live.mForeignRouteTarget.reset();
                        live.mState.mDoor = *door;
                        reached = true;
                        return true;
                    }

                    // PGRI is a walkable connection between pathgrids.  Only
                    // PGRL object links require a door action.  Retain the
                    // target while the low-process position crosses the
                    // boundary so the next tick cannot steer back to source.
                    live.mForeignRouteTarget = node;
                }

                const ESM4::PathgridPoint point = nodeGraph->worldPoint(node.mNode);
                const osg::Vec3f nodePosition(point.mX, point.mY, point.mZ);
                if (distanceSquared(live.mState.mLastValidPosition.asVec3(), nodePosition)
                    > sArrivalTolerance * sArrivalTolerance)
                {
                    static_cast<void>(moveToward(nodePosition));
                    return true;
                }

                // Commit the logical CellStore identity only at the resolved
                // PGRI endpoint.  This is the state-only equivalent of a
                // resident actor walking across the boundary.
                live.mState.mCell = nodeGraph->cellKey();
                live.mState.mLastValidCell = nodeGraph->cellKey();
                live.mState.mPathgrid = node.mPathgrid;
                live.mState.mPathNode = node.mNode;
                live.mForeignRouteTarget.reset();
                ++live.mRouteCursor;
                if (remaining <= 0.f)
                    return true;
                continue;
            }

            const ESM4::PathgridPoint point = nodeGraph->worldPoint(node.mNode);
            const osg::Vec3f nodePosition(point.mX, point.mY, point.mZ);
            live.mState.mPathgrid = node.mPathgrid;
            live.mState.mPathNode = node.mNode;
            if (distanceSquared(live.mState.mLastValidPosition.asVec3(), nodePosition)
                <= sArrivalTolerance * sArrivalTolerance)
            {
                ++live.mRouteCursor;
                if (remaining <= 0.f)
                    return true;
                continue;
            }
            static_cast<void>(moveToward(nodePosition));
            if (distanceSquared(live.mState.mLastValidPosition.asVec3(), nodePosition)
                <= sArrivalTolerance * sArrivalTolerance)
            {
                ++live.mRouteCursor;
                if (remaining > 0.f)
                    continue;
            }
            return true;
        }

        if (live.mRouteDoor)
        {
            if (distanceSquared(live.mState.mLastValidPosition.asVec3(), live.mRouteDoorPosition)
                > sArrivalTolerance * sArrivalTolerance)
            {
                static_cast<void>(moveToward(live.mRouteDoorPosition));
                return true;
            }
            live.mState.mDoor = *live.mRouteDoor;
            live.mRouteDoor.reset();
            reached = true;
            return true;
        }
        if (live.mDestinationCell != live.mState.mCell)
        {
            // Matching coordinates are not sufficient to arrive in another
            // CellStore.  A route may be empty when either endpoint has no
            // usable graph; that must remain a blocked cross-cell intent,
            // never an implicit teleport through the boundary.
            return false;
        }
        // Consuming the last graph node is not package arrival. The nearest
        // node can be hundreds of units from the authored/follow destination.
        // Spend only the remaining movement budget on the actual route tail.
        if (oblivionDestinationReached(live.mState.mCell, live.mState.mLastValidPosition.asVec3(),
                live.mDestinationCell, *live.mDestination, sArrivalTolerance, live.mState.mPackageType, radius))
        {
            reached = true;
            return true;
        }
        static_cast<void>(moveToward(*live.mDestination));
        reached = oblivionDestinationReached(live.mState.mCell, live.mState.mLastValidPosition.asVec3(),
            live.mDestinationCell, *live.mDestination, sArrivalTolerance, live.mState.mPackageType, radius);
        return true;
    }

    bool OblivionAiService::prepareEscortCompletion(LiveActor& live, const ESM4::AIPackage& package, bool arrived)
    {
        const bool groundDelivery = dropsIngredientAtMarker(mWorld.getStore(), package);
        if (!groundDelivery && !deliversToContainer(mWorld.getStore(), package))
            return true;
        if (!arrived)
        {
            setPhase(live, ESM4::PackagePhase::Resolve);
            return false;
        }
        // For carried cargo PTDT supplies a count. Publish the transfer before
        // OnPackageDone inspects the result or chooses a new package.
        auto* scripts = MWWorld::scriptHost(mWorld);
        const auto& target = package.mTargetData;
        const auto actor = ptrFor(live.mState.mActor);
        const auto destination = ptrFor(package.mLocationData.mReferenceKey);
        if (groundDelivery
                ? MWWorld::Game::dropPackageIngredient(mWorld, actor, target.mReferenceKey, target.mDistance, destination)
                : scripts && scripts->deliverPackageItem(actor, destination, target.mReferenceKey, target.mDistance))
            return true;
        live.mState.mInterruptionReason = "delivery-item-unavailable";
        setPhase(live, ESM4::PackagePhase::Interrupted);
        return false;
    }

    bool OblivionAiService::transitionUnloaded(LiveActor& live, const ESM4::PackagePhaseInput& input)
    {
        const ESM4::PackagePhase oldPhase = live.mState.mPhase;
        ESM4::PackagePhaseState phase = toPhaseState(live.mState, package(live.mState.mPackage));
        const ESM4::PackagePhaseTransition transition = ESM4::advancePackagePhase(phase, input);
        fromPhaseState(live.mState, phase);
        if (transition.mFrom != ESM4::PackagePhase::Complete && transition.mTo == ESM4::PackagePhase::Complete)
            recordDailyCompletion(live);
        mPendingPackageDone.record(transition.mFrom, transition.mTo, live.mState.mActor, live.mState.mPackage);
        if (transition.mFrom == ESM4::PackagePhase::Arrive
            && (transition.mTo == ESM4::PackagePhase::Act || transition.mTo == ESM4::PackagePhase::Wait
                || transition.mTo == ESM4::PackagePhase::ReadyForM15Combat))
            applyPackageDoorPolicy(live, DoorPolicyEvent::Location);
        if (transition.mFrom != ESM4::PackagePhase::Complete && transition.mTo == ESM4::PackagePhase::Complete)
            applyPackageDoorPolicy(live, DoorPolicyEvent::End);
        if (oldPhase == ESM4::PackagePhase::Door && live.mState.mPhase != oldPhase)
            live.mState.mDoorAnimationStarted = false;
        if (transition.mFrom != transition.mTo)
            logTransition(live, oldPhase, transition.mReason);
        if (live.mState.mPhase == ESM4::PackagePhase::Interrupted)
        {
            live.mRoute.clear();
            live.mContinuousRoute.clear();
            live.mRouteCursor = 0;
            live.mContinuousRouteCursor = 0;
            live.mForeignRouteTarget.reset();
            live.mRouteDoor.reset();
            live.mDestination.reset();
            live.mState.mActionReserved = false;
            live.mState.mActionItem = {};
            live.mState.mActionTimer = 0.f;
        }
        return transition.mFrom != transition.mTo;
    }

    void OblivionAiService::refreshCreatureGroupTarget(LiveActor& live, const ESM4::AIPackage& record)
    {
        auto& state = live.mState;
        if (state.mTarget.isNull() || state.mPhase == ESM4::PackagePhase::Door
            || !searchesForCreatureGroup(mWorld.getStore(), record))
            return;
        const bool defeated = actorIncapacitated(
            MWMechanics::combatService(mWorld), state.mTarget, loadedPtrFor(state.mTarget));
        if (!defeated) return;
        state.mTarget = {};
        state.mDoor = {};
        state.mHasDestination = false;
        state.mBoundary = ESM4::PhaseBoundary::None;
        state.mInterruptionReason.clear();
        state.mNoProgressSeconds = 0.f;
        state.mRepathAttempts = 0;
        live.mDestinationCell = {};
        live.mForeignRouteTarget.reset();
        setPhase(live, ESM4::PackagePhase::Resolve);
        logEvent("target-route-refresh", live, "creature-group-find");
    }

    void OblivionAiService::executeUnloadedFixedStep(LiveActor& live, float duration)
    {
        if (live.mState.mPhase == ESM4::PackagePhase::ReadyForDialogue
            && live.mState.mPackageType == ESM4::AIPackageType::Wander
            && live.mState.mTarget == ESM::FormKey::dynamic("player", 1))
        {
            // An ordinary greeting no longer holds a wanderer after the
            // actor leaves the active scene. The resident LOS check cannot
            // release it once abstract simulation owns the actor.
            live.mState.mTarget = {};
            live.mState.mBoundary = ESM4::PhaseBoundary::None;
            if (!live.mDestination || live.mDestinationCell.isNull())
                setPhase(live, ESM4::PackagePhase::Resolve);
            else if (oblivionDestinationReached(live.mState.mCell, live.mState.mLastValidPosition.asVec3(),
                         live.mDestinationCell, *live.mDestination, sArrivalTolerance))
                setPhase(live, ESM4::PackagePhase::Wait);
            else
                setPhase(live, ESM4::PackagePhase::Path);
            logEvent("dialogue-resume", live, "actor-left-active-scene");
        }
        if (live.mState.mPhase == ESM4::PackagePhase::Stalled
            && live.mState.mInterruptionReason == "bounded-repath-exhausted"
            && live.mState.mNoProgressSeconds > 0.f)
        {
            // Resident movement can be blocked by physical geometry. Once
            // abstract simulation owns movement, rebuild that same intent
            // against the native graph and current door permissions. A
            // missing route or locked door remains a semantic failure; it
            // must not inherit an unconditional retry from this handoff.
            logEvent("physical-route-retired", live, "abstract-movement-handoff");
            live.mRoute.clear();
            live.mContinuousRoute.clear();
            live.mRouteCursor = live.mContinuousRouteCursor = 0;
            live.mContinuousRouteEndCursor.reset();
            live.mForeignRouteTarget.reset();
            live.mRouteDoor.reset();
            live.mState.mDoor = {};
            live.mState.mNoProgressSeconds = 0.f;
            live.mState.mRepathAttempts = 0;
            live.mState.mInterruptionReason.clear();
            setPhase(live, ESM4::PackagePhase::Resolve);
        }
        live.mSelectionCheckTimer = std::max(0.f, live.mSelectionCheckTimer - duration);
        if (live.mState.mDoorCooldown > 0.f)
            live.mState.mDoorCooldown = std::max(0.f, live.mState.mDoorCooldown - duration);

        const auto* waitingPackage = package(live.mState.mPackage);
        const bool waitingAmbush = reevaluateWaitingAmbush(live.mState, waitingPackage);
        const bool routeChanged = live.mStalledRouteRetryPending || ((live.mState.mPhase == ESM4::PackagePhase::Interrupted
                                      || live.mState.mPhase == ESM4::PackagePhase::Stalled)
            && !live.mState.mPathgrid.isNull()
            && live.mState.mRouteGeneration
                != MWWorld::gamePathgrids(mWorld.getStore()).generation(live.mState.mPathgrid));
        const bool doorRestored = live.mSelectionCheckTimer <= 0.f && doorInterruptionResolved(live);
        if (doorRestored)
            logEvent("door-access-restored", live, "door=" + live.mState.mDoor.serialize());
        else if (live.mSelectionCheckTimer <= 0.f && waitingPackage && isOblivionDoorInterruption(live.mState)
            && live.mState.mPackageType == ESM4::AIPackageType::Follow)
            refreshMovingTargetRoute(live, *waitingPackage);
        if (live.mNeedsSelection
            || (live.mSelectionCheckTimer <= 0.f
                && (live.mState.mPhase == ESM4::PackagePhase::Interrupted
                    || (live.mCheckPackageAfterStage && canReevaluateAfterStage(live.mState, waitingPackage))
                    || reevaluateStalledPackage(live.mState, waitingPackage)
                    || live.mState.mPhase == ESM4::PackagePhase::Complete
                    || (live.mState.mPhase == ESM4::PackagePhase::Wait && live.mState.mPackage.isNull())
                    || routeChanged || reevaluateWaitingPackage(live, waitingPackage) || waitingAmbush)))
        {
            const bool idleWait = live.mState.mPhase == ESM4::PackagePhase::Wait && live.mState.mPackage.isNull();
            const bool restart = live.mNeedsSelection || (!idleWait && (routeChanged || doorRestored));
            selectUnloaded(live, restart);
        }

        const ESM4::AIPackage* current = package(live.mState.mPackage);
        if (current == nullptr && live.mTransientPackage
            && live.mTransientPackage->mFormKey == live.mState.mPackage)
            current = &*live.mTransientPackage;
        if (current == nullptr)
        {
            setPhase(live, ESM4::PackagePhase::Wait);
            return;
        }

        if (isPackageWaiting(current->mFormKey))
        {
            setPhase(live, ESM4::PackagePhase::Wait);
            live.mState.mInterruptionReason = "package-waiting";
            return;
        }
        if (live.mState.mInterruptionReason == "package-waiting")
        {
            live.mState.mInterruptionReason.clear();
            setPhase(live, ESM4::PackagePhase::Resolve);
        }

        refreshCreatureGroupTarget(live, *current);

        if (live.mState.mPhase == ESM4::PackagePhase::Select)
        {
            if (current->mPackageType == ESM4::AIPackageType::Ambush)
                live.mPendingArmorEquip = true;
            transitionUnloaded(live, { duration, true, true, false, false, true, false, false, false, false, false,
                true });
            return;
        }
        if (live.mState.mPhase == ESM4::PackagePhase::Resolve)
        {
            live.mDestination = resolveUnloadedDestination(*current, live);
            if (!live.mDestination)
            {
                transitionUnloaded(live, { duration, false, false, false, false, false, false, false, false, false,
                    false, true });
                return;
            }
            if (live.mDestinationCell.isNull())
                live.mDestinationCell = live.mState.mCell;
            live.mState.mDestinationCell = live.mDestinationCell;
            live.mState.mDestinationPosition = live.mState.mLastValidPosition;
            live.mState.mDestinationPosition.pos[0] = live.mDestination->x();
            live.mState.mDestinationPosition.pos[1] = live.mDestination->y();
            live.mState.mDestinationPosition.pos[2] = live.mDestination->z();
            live.mState.mHasDestination = true;
            live.mRoute.clear();
            live.mContinuousRoute.clear();
            live.mRouteCursor = 0;
            live.mContinuousRouteCursor = 0;
            live.mForeignRouteTarget.reset();
            live.mRouteDoor.reset();
            const bool route = prepareUnloadedRoute(live);
            transitionUnloaded(live, { duration, true, route, false, false, true, false, false, false, false, false,
                true });
            return;
        }
        if (reachedExteriorTravelRadius(mWorld.getStore(), live.mState,
                live.mState.mLastValidPosition.asVec3(), static_cast<float>(current->mLocationData.mRadius)))
        {
            live.mState.mInterruptionReason.clear();
            setPhase(live, ESM4::PackagePhase::Path);
            transitionUnloaded(live,
                { .mElapsedSeconds = duration, .mResolved = true, .mRouteAvailable = true, .mDestinationReached = true });
            return;
        }
        if (live.mState.mPhase == ESM4::PackagePhase::Path)
        {
            if (waitsForEscortedPlayer(live.mState, *current, live.mState.mLastValidPosition.asVec3()))
                return;
            refreshMovingTargetRoute(live, *current);
            if (live.mRoute.empty() && live.mDestination)
                static_cast<void>(prepareUnloadedRoute(live));
            const osg::Vec3f previous = live.mState.mLastValidPosition.asVec3();
            const ESM::FormKey previousCell = live.mState.mCell;
            bool reached = false;
            const bool route = advanceUnloadedMovement(live, duration, reached);
            if (previousCell != live.mState.mCell && reevaluateFollowContext(current))
            {
                selectUnloaded(live, false);
                return;
            }
            const bool foreignDestination = !live.mDestinationCell.isNull()
                && live.mDestinationCell != live.mState.mCell;
            const bool door = reached && !live.mState.mDoor.isNull();
            const bool validReached = reached && (!foreignDestination || door);
            const bool validRoute = route && (!foreignDestination || !reached || door);
            const bool progress = validRoute && (validReached
                || distanceSquared(previous, live.mState.mLastValidPosition.asVec3()) > 0.01f);
            if (foreignDestination && !validRoute)
            {
                const std::string reason = door ? "foreign-edge"
                                                 : (live.mLastRouteFailure.empty()
                                                         ? "foreign-edge-without-door"
                                                         : live.mLastRouteFailure);
                logEvent("route-blocked", live, reason);
            }
            const bool permanentRouteFailure = !validRoute && !live.mLastRouteFailure.empty();
            transitionUnloaded(live, { duration, true, validRoute, validReached, door, !door, false, false, false, false, false,
                progress, validRoute, permanentRouteFailure });
            return;
        }
        if (live.mState.mPhase == ESM4::PackagePhase::Door)
        {
            // An actor with no resident CellStore cannot run the animation
            // action, but it can still commit a resolved, paired XTEL edge as
            // state-only progress. This is a logical door transition, not a
            // free position snap: the source route already reached the
            // source door, and the destination is the winning placed marker
            // from the same XTEL pair. Promotion later realizes the normal
            // resident activation/placement path from this stable state.
            const auto source = mUnloadedLocationByReference.find(live.mState.mDoor);
            if (source == mUnloadedLocationByReference.end())
            {
                transitionUnloaded(live,
                    { duration, true, true, true, true, false, false, false, false, false, false, true, false });
                return;
            }
            const UnloadedLocation& door = mUnloadedLocations[source->second];
            const auto destination = mUnloadedLocationByReference.find(door.mTeleportDoor);
            if (door.mType != ESM::REC_DOOR4
                || destination == mUnloadedLocationByReference.end())
            {
                transitionUnloaded(live,
                    { duration, true, true, true, true, false, false, false, false, false, false, true, false });
                return;
            }
            const UnloadedLocation& marker = mUnloadedLocations[destination->second];
            if (marker.mCell.isNull() || !currentDoorState(marker).mAvailable)
            {
                transitionUnloaded(live,
                    { duration, true, true, true, true, false, false, false, false, false, false, true, false });
                return;
            }
            bool locked = false;
            if (!canUseUnloadedDoor(live, door, locked))
            {
                transitionUnloaded(live,
                    { duration, true, true, true, true, false, locked, false, false, false, false, true, false });
                return;
            }
            live.mState.mLastTransitionDoor = live.mState.mDoor;
            live.mState.mDoorCooldown = 2.f;
            live.mState.mCell = doorLandingCell(mWorld.getStore(), marker.mCell, door.mTeleportPosition);
            live.mState.mLastValidCell = live.mState.mCell;
            live.mState.mLastValidPosition.pos[0] = door.mTeleportPosition.x();
            live.mState.mLastValidPosition.pos[1] = door.mTeleportPosition.y();
            live.mState.mLastValidPosition.pos[2] = door.mTeleportPosition.z();
            live.mAbstractPositionDirty = true;
            live.mRoute.clear();
            live.mContinuousRoute.clear();
            live.mRouteCursor = 0;
            live.mContinuousRouteCursor = 0;
            live.mForeignRouteTarget.reset();
            live.mRouteDoor.reset();
            live.mState.mPathgrid = {};
            live.mState.mPathNode = 0;
            live.mState.mDoor = {};
            logEvent("door-transition", live, "door=" + live.mState.mLastTransitionDoor.serialize()
                + " low-process-state-transition");
            transitionUnloaded(live,
                { duration, true, true, true, true, true, false, false, true, false, false, true, true });
            return;
        }
        if (live.mState.mPhase == ESM4::PackagePhase::Arrive)
        {
            if (returnsToEditorLocation(*current))
            {
                if (const auto* npc = mWorld.getStore().search<ESM4::ActorCharacter>(live.mState.mActor))
                    live.mState.mLastValidPosition.rot[2] = npc->mPos.rot[2];
                else if (const auto* creature = mWorld.getStore().search<ESM4::ActorCreature>(live.mState.mActor))
                    live.mState.mLastValidPosition.rot[2] = creature->mPos.rot[2];
            }
            else if (const auto heading = travelMarkerHeading(mWorld.getStore(), *current))
                live.mState.mLastValidPosition.rot[2] = *heading;
            transitionUnloaded(live, { duration, true, true, true, false, true, false, false, false,
                live.mState.mPackageType == ESM4::AIPackageType::CastMagic, false, true });
            return;
        }
        if (live.mState.mPhase == ESM4::PackagePhase::Act)
        {
            // A dead actor cannot perform the pending visit. Release the
            // package even when it was mandatory so authored conditions can
            // choose a replacement without reporting a successful visit.
            if (hasDeadFindTarget(mWorld, *current, live.mState.mTarget))
            {
                transitionUnloaded(live, { .mInterrupted = true });
                live.mState.mInterruptionReason = "find-target-dead";
                return;
            }
            if (searchesForCreatureGroup(mWorld.getStore(), *current))
            {
                if (refreshMovingTargetRoute(live, *current))
                    setPhase(live, ESM4::PackagePhase::Path);
                return;
            }
            // The cast gesture and its release need the resident caster.
            if (useIdleAtLocation(*current) || packageSelfWeakness(mWorld.getStore(), *current)
                || findsPlayerInCurrentCell(*current))
                return;
            // Keep resident activation and conversation actions pending. An ordinary
            // scheduled NPC visit can end offscreen once its window has elapsed.
            if (live.mState.mPackageType == ESM4::AIPackageType::Find
                && current->mTargetData.hasReference())
            {
                const auto* reference = mWorld.getStore().get<ESM4::Reference>().search(live.mState.mTarget);
                if ((reference && mWorld.getStore().search<ESM4::Activator>(reference->mBaseKey))
                    || (mWorld.getStore().get<ESM4::ActorCharacter>().search(live.mState.mTarget)
                        && !hasExpiredOffscreenVisit(live, *current)))
                    return;
            }
            const bool timed = live.mState.mPackageType == ESM4::AIPackageType::Eat
                || live.mState.mPackageType == ESM4::AIPackageType::Sleep
                || (live.mState.mPackageType == ESM4::AIPackageType::UseItemAt && !approachesDisabledActivator(*current));
            if (timed && live.mState.mActionTimer == 0.f)
            {
                if (live.mState.mPackageType == ESM4::AIPackageType::Eat
                    || live.mState.mPackageType == ESM4::AIPackageType::UseItemAt)
                {
                    const ESM::FormKey requested = current->mTargetData.hasReference()
                        ? current->mTargetData.mReferenceKey
                        : ESM::FormKey{};
                    const ESM::FormKeyResolver resolver(mWorld.getContentFiles());
                    const auto chooseItem = [&](const auto* base) {
                        if (base == nullptr)
                            return ESM::FormKey{};
                        for (const ESM4::InventoryItem& item : base->mInventory)
                        {
                            const ESM::FormKey itemKey = resolver.toFormKey(ESM::FormId::fromUint32(item.item));
                            if (!requested.isNull() && requested != itemKey)
                                continue;
                            const auto definition = MWWorld::OblivionProfileServices::itemDefinition(
                                mWorld.getStore(), ESM::RefId(ESM::FormId::fromUint32(item.item)));
                            if (!definition || (live.mState.mPackageType == ESM4::AIPackageType::Eat
                                    && definition->mType != ESM4::InventoryItemType::Ingredient && !definition->mFood)
                                || (live.mState.mPackageType == ESM4::AIPackageType::UseItemAt
                                    && !packageCanUseItem(mWorld.getStore(), *current, ESM::RefId(ESM::FormId::fromUint32(item.item)), *definition)))
                                continue;
                            return itemKey;
                        }
                        return ESM::FormKey{};
                    };
                    live.mState.mActionItem = chooseItem(mWorld.getStore().search<ESM4::Npc>(live.mState.mBase));
                    if (live.mState.mActionItem.isNull() && canReadPlacedBook(live, *current))
                        live.mState.mActionItem = requested;
                    if (live.mState.mActionItem.isNull())
                        live.mState.mActionItem = chooseItem(mWorld.getStore().search<ESM4::Creature>(live.mState.mBase));
                    if (live.mState.mActionItem.isNull())
                    {
                        live.mState.mInterruptionReason = "action-target-unresolved";
                        transitionUnloaded(live, { duration, true, true, true, false, true, false, false, false,
                            false, true, false });
                        return;
                    }
                }
                live.mState.mActionTimer = live.mState.mPackageType == ESM4::AIPackageType::Sleep
                    ? std::max(1.f, live.mState.mDurationRemaining * static_cast<float>(ESM4::SecondsPerGameHour))
                    : 1.f;
            }
            transitionUnloaded(live, { duration, true, true, true, false, true, false, timed, !timed,
                live.mState.mPackageType == ESM4::AIPackageType::CastMagic, false, true });
            return;
        }
        if (live.mState.mPhase == ESM4::PackagePhase::Wait)
        {
            // Escort has a fixed authored endpoint; unlike Follow, arrival
            // completes it without waiting for the daily schedule to expire.
            const bool escortArrived = live.mState.mPackageType == ESM4::AIPackageType::Escort
                && live.mDestination && oblivionDestinationReached(live.mState.mCell,
                    live.mState.mLastValidPosition.asVec3(),
                    live.mDestinationCell, *live.mDestination, sArrivalTolerance,
                    live.mState.mPackageType, travelArrivalRadius(live));
            if (!prepareEscortCompletion(live, *current, escortArrived))
                return;
            if (escortArrived || followDestinationReached({}, *current, live, false))
            {
                transitionUnloaded(live,
                    { duration, true, true, true, false, true, false, false, true, false, false, true });
                return;
            }
            const bool movingTarget = live.mState.mPackageType == ESM4::AIPackageType::Follow
                || live.mState.mPackageType == ESM4::AIPackageType::Accompany
                || live.mState.mPackageType == ESM4::AIPackageType::Escort
                || live.mState.mPackageType == ESM4::AIPackageType::Pursue || wandersAtReference(*current);
            if (movingTarget
                && live.mState.mDurationRemaining
                    > std::max(0.f, duration) / static_cast<float>(ESM4::SecondsPerGameHour))
            {
                const std::optional<osg::Vec3f> destination = resolveUnloadedDestination(*current, live);
                if (!destination)
                {
                    live.mState.mInterruptionReason = "moving-target-unresolved";
                    transitionUnloaded(live,
                        { duration, true, true, true, false, true, false, false, false, false, true, false });
                    return;
                }
                if (updateOblivionMovingDestination(live.mState, live.mDestinationCell, *destination))
                {
                    live.mDestination = destination;
                    live.mRoute.clear();
                    live.mContinuousRoute.clear();
                    live.mRouteCursor = 0;
                    live.mContinuousRouteCursor = 0;
                    live.mForeignRouteTarget.reset();
                    live.mRouteDoor.reset();
                    live.mState.mPathgrid = {};
                    live.mState.mPathNode = 0;
                    live.mState.mDoor = {};
                    live.mState.mRepathAttempts = 0;
                    setPhase(live, ESM4::PackagePhase::Path);
                    static_cast<void>(prepareUnloadedRoute(live));
                    logTransition(live, ESM4::PackagePhase::Wait, "moving-target-repath");
                    live.mState.mDurationRemaining = std::max(0.f,
                        live.mState.mDurationRemaining
                            - std::max(0.f, duration) / static_cast<float>(ESM4::SecondsPerGameHour));
                    return;
                }
            }
            const bool deferredItem = live.mState.mActionReserved
                && (live.mState.mPackageType == ESM4::AIPackageType::Eat
                    || live.mState.mPackageType == ESM4::AIPackageType::UseItemAt)
                && live.mState.mActionTimer > 0.f
                && live.mState.mActionTimer <= duration;
            if (deferredItem)
            {
                // Keep the reservation as a commit token. It is consumed only
                // after the actor is resident and the M13 inventory authority
                // can validate the exact item stack.
                live.mState.mActionTimer = 0.f;
                live.mState.mDurationRemaining = std::max(0.f,
                    live.mState.mDurationRemaining - duration / static_cast<float>(ESM4::SecondsPerGameHour));
                return;
            }
            const bool actionCompleted = live.mState.mActionReserved
                && live.mState.mPackageType == ESM4::AIPackageType::Sleep
                && live.mState.mActionTimer <= duration;
            transitionUnloaded(live, { .mElapsedSeconds = duration, .mActionCompleted = actionCompleted });
        }
    }

    void OblivionAiService::updateUnloaded(float duration)
    {
        requireMutableRuntime();
        if (!std::isfinite(duration) || duration <= 0.f)
            return;
        // Package callbacks run after this pass. Check graph generations once
        // for the batch; overlay APIs still invalidate the index immediately.
        ensureDoorRegionIndex();
        struct ResetDoorBatch
        {
            bool& mSlot;
            bool mPrevious;
            ~ResetDoorBatch() { mSlot = mPrevious; }
        } doorBatch{mDoorQueryBatch, mDoorQueryBatch};
        mDoorQueryBatch = true;
        // Callbacks are queued, but package door actions can still insert saved
        // references. Refresh the borrowed index at actor/step boundaries when
        // the backing vector changes; in-place state edits remain visible.
        std::optional<OblivionSavedReferenceIndex> references;
        if (mWorld.runtimeStorage()->mSnapshots.mActive)
            references.emplace(std::span<const ESM4::RuntimeReferenceState>(mWorld.runtimeStorage()->mSnapshots.mActive->mReferences));
        struct ResetIndex
        {
            OblivionSavedReferenceIndex*& mSlot;
            OblivionSavedReferenceIndex* mPrevious;
            ~ResetIndex() { mSlot = mPrevious; }
        } reset{mLowProcessReferenceIndex, mLowProcessReferenceIndex};
        mLowProcessReferenceIndex = references ? &*references : nullptr;
        const auto refreshReferences = [&] {
            if (mWorld.runtimeStorage()->mSnapshots.mActive)
            {
                const auto& source = mWorld.runtimeStorage()->mSnapshots.mActive->mReferences;
                if (!references || !references->matches(source))
                    references.emplace(std::span<const ESM4::RuntimeReferenceState>(source));
            }
            else
                references.reset();
            mLowProcessReferenceIndex = references ? &*references : nullptr;
        };
        std::set<ESM::FormKey> visibleCells;
        if (MWWorld::Game::scene(mWorld))
            for (const auto* cell : MWWorld::Game::scene(mWorld)->getActiveCells())
                if (cell->getCell()->isEsm4())
                    visibleCells.insert(cell->getCell()->getEsm4().mFormKey);
        const float elapsed = std::clamp(duration, 0.f, sMaxElapsedSeconds);
        for (auto& [_, live] : mActors)
        {
            if (skipsLowProcess(mWorld.getStore(), live.mState.mBase))
                continue;
            const auto* saved = savedReferenceState(live.mState.mActor);
            if (saved && saved->mCustomState.contains(MWWorld::OblivionScriptManager::ActorAiDisabledKey))
                continue;
            const auto loaded = live.mPlacedActorId.isZeroOrUnset() ? loadedPtrFor(live.mState.mActor)
                : mWorld.getWorldModel().getPtr(live.mPlacedActorId);
            if (actorIncapacitated(MWMechanics::combatService(mWorld), live.mState.mActor, loaded,
                    mWorld.getStore().search<ESM4::Npc>(live.mState.mBase)))
                continue;
            if (!loaded.isEmpty())
            {
                // A CellStore can remain registered after an NPC exits the
                // active scene. It no longer has an Actors update owner; hand
                // noncombat package continuation to the abstract executor.
                if (!MWWorld::Game::scene(mWorld) || !loaded.isInCell()
                    || MWWorld::Game::scene(mWorld)->isCellActive(*loaded.getCell())) continue;
                if (MWWorld::Game::hasCombatController(mWorld, live.mState.mActor).value_or(false))
                {
                    // Inactive CellStores have no combat update to retire
                    // terminal targets. Release an exhausted controller before
                    // deciding whether combat still owns the actor.
                    const auto& targets = mWorld.runtimeStorage()->mSnapshots.mActive->mCombatControllers.at(live.mState.mActor);
                    const auto* combat = MWMechanics::combatService(mWorld);
                    if (!combat || targets.empty() || !std::ranges::all_of(targets, [&](const auto& target) {
                            const auto* life = combat->findActorLife(target.mTarget);
                            return life && life->mPhase == ESM4::ActorLifePhase::Dead;
                        }))
                        continue;
                    if (!MWWorld::Game::executeStopCombat(mWorld, loaded))
                        continue;
                    logEvent("terminal-combat-targets-retired", live, "inactive-cell");
                }
                synchronizeIdentity(live, loaded);
                live.mLastObservedPosition = loaded.getRefData().getPosition().asVec3();
                live.mLastObservedCell = cellKey(loaded);
                live.mHasObservedPosition = true;
            }
            try
            {
                refreshReferences();
                const auto* saved = savedReferenceState(live.mState.mActor);
                if (saved && saved->mDeleted)
                    continue;
                // Read mutable enable flags every pass. Only roots can skip
                // resolving a chain, and a resident override still wins.
                bool enabled;
                if (live.mRootEnabledByDefault.has_value())
                    enabled = !loaded.isEmpty() ? loaded.getRefData().isEnabled()
                        : saved ? saved->mEnabled : *live.mRootEnabledByDefault;
                else
                    enabled = MWWorld::Game::getReferenceEnabled(mWorld, live.mState.mActor, mLowProcessReferenceIndex)
                        .value_or(false);
                if (!enabled)
                    continue;
                // An unloaded sleeper can already be due at their own bed when
                // the player enters its cell. Realize the assigned furniture
                // if intervening locked doors prevented abstract travel.
                if (live.mState.mPackageType == ESM4::AIPackageType::Sleep
                    && live.mState.mCell != live.mState.mDestinationCell && live.mState.mHasDestination
                    && visibleCells.contains(live.mState.mDestinationCell) && !visibleCells.contains(live.mState.mCell)
                    && live.mState.mInterruptionReason == "route-unavailable")
                {
                    const auto* pack = package(live.mState.mPackage);
                    const auto bed = mUnloadedLocationByReference.find(live.mState.mTarget);
                    if (pack && pack->mLocationData.mKind == ESM4::PackageLocationKind::NearReference
                        && pack->mLocationData.mRadius == 0 && pack->mLocationData.mReferenceKey == live.mState.mTarget
                        && bed != mUnloadedLocationByReference.end())
                    {
                        const auto& location = mUnloadedLocations[bed->second];
                        if (location.mType == ESM::REC_FURN4 && location.mOwner == live.mState.mBase
                            && location.mCell == live.mState.mDestinationCell
                            && MWWorld::Game::getReferenceEnabled(mWorld, location.mReference, mLowProcessReferenceIndex).value_or(false))
                        {
                            live.mRoute.clear();
                            live.mState.mCell = live.mState.mLastValidCell = location.mCell;
                            live.mState.mLastValidPosition = live.mState.mDestinationPosition;
                            live.mAbstractPositionDirty = true;
                            live.mPendingRealization = true;
                            live.mState.mInterruptionReason.clear();
                            setPhase(live, ESM4::PackagePhase::Act);
                            continue;
                        }
                    }
                }
                live.mState.mTier = ESM4::ProcessTier::Low;
                if (!std::isfinite(live.mState.mNextLowProcessTick)
                    || live.mState.mNextLowProcessTick < 0.f)
                {
                    Log(Debug::Warning) << "TES4 AI recovered an invalid low-process tick for actor "
                                        << live.mState.mActor.serialize();
                    live.mState.mNextLowProcessTick = sLowProcessInterval;
                }
                else if (live.mState.mNextLowProcessTick == 0.f)
                    live.mState.mNextLowProcessTick = sLowProcessInterval;
                live.mState.mNextLowProcessTick -= elapsed;
                unsigned steps = 0;
                while (live.mState.mNextLowProcessTick <= 0.f && steps < sMaxStepsPerUpdate)
                {
                    refreshReferences();
                    executeUnloadedFixedStep(live, sLowProcessInterval);
                    live.mState.mNextLowProcessTick += sLowProcessInterval;
                    ++steps;
                }
                if (steps == sMaxStepsPerUpdate && live.mState.mNextLowProcessTick < 0.f)
                    live.mState.mNextLowProcessTick = 0.f;
                if (!std::isfinite(live.mState.mNextLowProcessTick)
                    || live.mState.mNextLowProcessTick < 0.f)
                    live.mState.mNextLowProcessTick = 0.f;
                // An arrival can come from a room the player has never loaded.
                // Resolve the original placed actor only when its simulated
                // position enters the active scene, after actor iteration.
                if (live.mAbstractPositionDirty
                    && live.mState.mPhase != ESM4::PackagePhase::Door
                    && visibleCells.contains(live.mState.mCell))
                    live.mPendingRealization = true;
            }
            catch (const std::exception& error)
            {
                Log(Debug::Error) << "TES4 low-process AI update failed for actor "
                                  << live.mState.mActor.serialize() << ": " << error.what();
            }
        }
    }

    std::optional<ESM::FormKey> OblivionAiService::doorForEdge(
        const ESM4::PathgridNodeKey& source, const ESM4::PathgridNodeKey& destination) const
    {
        const auto isDoorReference = [this](const MWWorld::Ptr& candidate, const ESM::FormKey& key) {
            if (candidate.isEmpty() || !candidate.getRefData().isEnabled() || candidate.mRef->isDeleted())
                return false;
            if (candidate.getClass().isDoor())
                return true;

            // A resident pointer normally has the class selected from its
            // resolved base record. Keep the stable-base check as a guard for
            // references loaded during a cell transition, where the pointer
            // can briefly still expose the generic placed-reference class.
            const ESM4::Reference* reference = mWorld.getStore().get<ESM4::Reference>().search(key);
            return reference != nullptr && mWorld.getStore().search<ESM4::Door>(reference->mBaseKey) != nullptr;
        };
        const ESM4::PathgridService& service = MWWorld::gamePathgrids(mWorld.getStore());
        const ESM4::PathgridGraph* graph = service.graph(source.mPathgrid);
        if (graph == nullptr)
            return std::nullopt;

        std::optional<ESM::FormKey> result;
        for (const ESM4::PathgridForeignLink& link : graph->foreignLinks())
        {
            if (link.mSourceNode != source.mNode || link.mAmbiguous || !link.mDestination
                || *link.mDestination != destination)
                continue;
            for (const ESM4::PathgridObjectLink& object : graph->objectLinks())
            {
                if (std::find(object.mNodes.begin(), object.mNodes.end(), source.mNode) == object.mNodes.end())
                    continue;
                if (object.mKind != ESM4::PathgridObjectKind::Door)
                    continue;
                const MWWorld::Ptr candidate = loadedPtrFor(object.mObject);
                if (candidate.isEmpty())
                {
                    // Low-process routing must not force-load a destination
                    // cell just to identify the door at a foreign edge. Use
                    // the immutable placed-reference index first; the store
                    // lookup is retained only for callers that reach this
                    // helper before the index has a matching reference.
                    const auto indexed = mUnloadedLocationByReference.find(object.mObject);
                    if (indexed != mUnloadedLocationByReference.end())
                    {
                        const UnloadedLocation& location = mUnloadedLocations[indexed->second];
                        if (location.mType != ESM::REC_DOOR4 || !currentDoorState(location).mAvailable)
                            continue;
                    }
                    else
                    {
                        const ESM4::Reference* reference
                            = mWorld.getStore().get<ESM4::Reference>().search(object.mObject);
                        if (reference == nullptr
                            || static_cast<ESM::RecNameInts>(mWorld.getStore().find(reference->mBaseObj))
                                != ESM::REC_DOOR4)
                            continue;
                    }
                }
                else if (!isDoorReference(candidate, object.mObject))
                    continue;
                if (!result || object.mObject < *result)
                    result = object.mObject;
            }
        }
        return result;
    }

    bool OblivionAiService::canUseDoor(const MWWorld::Ptr& actor, const LiveActor& live,
        const ESM::FormKey& doorKey, bool& locked) const
    {
        locked = false;
        if (doorKey.isNull())
            return false;
        if (const auto indexed = mUnloadedLocationByReference.find(doorKey);
            indexed != mUnloadedLocationByReference.end())
            return canUseUnloadedDoor(live, mUnloadedLocations[indexed->second], locked, &actor);
        const MWWorld::Ptr door = loadedPtrFor(doorKey);
        ESM::RefId key;
        ESM::FormKey owner;
        const ESM::FormKeyResolver resolver(mWorld.getContentFiles());
        if (door.isEmpty())
        {
            return false;
        }
        else
        {
            const ESM4::Reference* reference = mWorld.getStore().get<ESM4::Reference>().search(doorKey);
            const bool isDoor = door.getClass().isDoor()
                || (reference != nullptr && mWorld.getStore().search<ESM4::Door>(reference->mBaseKey) != nullptr);
            if (!isDoor || !door.getRefData().isEnabled() || door.mRef->isDeleted())
                return false;
            if (!door.getCellRef().getTeleport()
                && MWWorld::oblivionAnimatedDoorState(mWorld, door) == 1)
                return true;
            if (!door.getCellRef().isLocked())
                return true;
            key = door.getCellRef().getKey();
            const ESM::RefId doorOwner = door.getCellRef().getOwner();
            if (const ESM::FormId* id = doorOwner.getIf<ESM::FormId>())
                owner = resolver.toFormKey(*id);
        }
        bool ownsConnectedCell = false;
        if (const auto indexed = mUnloadedLocationByReference.find(doorKey);
            indexed != mUnloadedLocationByReference.end())
        {
            const UnloadedLocation& location = mUnloadedLocations[indexed->second];
            ownsConnectedCell = hasCellOwnershipPermission(live, location.mCell, &actor);
            if (!ownsConnectedCell)
                if (const auto marker = mUnloadedLocationByReference.find(location.mTeleportDoor);
                    marker != mUnloadedLocationByReference.end())
                    ownsConnectedCell
                        = hasCellOwnershipPermission(live, mUnloadedLocations[marker->second].mCell, &actor);
        }
        if (hasDoorOwnershipPermission(live, owner, &actor) || ownsConnectedCell)
            return true;
        const bool hasKey = !key.empty() && !actor.getClass().getContainerStore(actor).search(key).isEmpty();
        locked = !hasKey;
        return hasKey;
    }

    bool OblivionAiService::hasDoorOwnershipPermission(
        const LiveActor& live, const ESM::FormKey& owner, const MWWorld::Ptr* actor, DoorStateCache* cache) const
    {
        if (owner.isNull())
            return false;
        if (owner == live.mState.mActor || owner == live.mState.mBase)
            return true;

        // Oblivion's GenericOwner faction is an ownership/crime marker for
        // the player, not a faction that stock NPCs join. City gates and
        // other scheduled AI boundaries use it on locked doors, so native
        // actors may traverse those routes without silently generalizing the
        // exception to arbitrary owned locks.
        if (owner == MWWorld::OblivionRole::GenericOwner && mWorld.getStore().search<ESM4::Faction>(owner)
            && (mWorld.getStore().search<ESM4::Npc>(live.mState.mBase) != nullptr
                || mWorld.getStore().search<ESM4::Creature>(live.mState.mBase) != nullptr))
            return true;

        const auto matchesFaction = [&](ESM::FormId value) {
            if (value.isZeroOrUnset() || !value.hasContentFile())
                return false;
            std::size_t contentFile = static_cast<std::size_t>(value.mContentFile);
            if (contentFile >= mWorld.getContentFiles().size())
            {
                // Loaded TES4 references use the file-collection index, which
                // includes the builtin script slot that World::mContentFiles omits.
                if (contentFile == 0 || --contentFile >= mWorld.getContentFiles().size())
                    return false;
            }
            return ESM::FormKey::content(mWorld.getContentFiles()[contentFile], value.mIndex) == owner;
        };
        const auto key = actor && !actor->isEmpty() ? actorKey(*actor) : live.mState.mActor;
        std::optional<std::vector<ESM4::ActorFaction>> local;
        auto& factions = cache ? cache->mActorFactions : local;
        if (!factions)
            factions = MWWorld::Game::getReferenceFactions(mWorld, key);
        return std::ranges::any_of(*factions, [&matchesFaction](const auto& item) {
            return item.faction != 0 && item.rank != -1 && matchesFaction(ESM::FormId::fromUint32(item.faction));
        });
    }

    bool OblivionAiService::hasCellOwnershipPermission(
        const LiveActor& live, const ESM::FormKey& cell, const MWWorld::Ptr* actor, DoorStateCache* cache) const
    {
        if (cell.isNull())
            return false;
        const ESM4::Cell* record = mWorld.getStore().search<ESM4::Cell>(cell);
        if (record == nullptr)
            return false;
        const ESM::FormKey owner = ESM::FormKeyResolver(mWorld.getContentFiles()).toFormKey(MWWorld::Game::getCellOwner(mWorld, *record));
        return hasDoorOwnershipPermission(live, owner, actor, cache);
    }

    bool OblivionAiService::admitsVisitors(const ESM::FormKey& cell) const
    {
        // Older snapshots record the unlocked entrance and the proprietor's
        // running shift but have no access bit. Do not replay the arrival or
        // unlock a door that has since been locked by another action.
        const auto servingOwner = [&] {
            const auto* room = mWorld.getStore().search<ESM4::Cell>(cell);
            if (!room)
                return false;
            const auto owner = ESM::FormKeyResolver(mWorld.getContentFiles()).toFormKey(
                MWWorld::Game::getCellOwner(mWorld, *room));
            const auto actors = mUnloadedLocationsByBase.find(owner);
            if (actors == mUnloadedLocationsByBase.end())
                return false;
            return std::ranges::any_of(actors->second, [&](std::size_t index) {
                const auto& reference = mUnloadedLocations[index].mReference;
                const auto* actor = state(reference);
                using Phase = ESM4::PackagePhase;
                if (!actor || actor->mCell != cell || (actor->mPhase != Phase::Act && actor->mPhase != Phase::Wait
                        && actor->mPhase != Phase::ReadyForDialogue))
                    return false;
                const auto* shift = package(actor->mPackage);
                using Flag = ESM4::PackageFlag;
                return shift && shift->mPackageFlags.has(Flag::OffersServices)
                    && shift->mPackageFlags.has(Flag::UnlockDoorsAtLocation)
                    && !shift->mPackageFlags.has(Flag::LockDoorsAtLocation);
            });
        };
        // A boundary may carry its lock on either side. Use the same indices
        // as the package action, including while the other cell is unloaded.
        const auto open = [&](const auto& doors) {
            const auto found = doors.find(cell);
            return found != doors.end() && std::ranges::any_of(found->second, [&](std::size_t index) {
                const auto& door = mUnloadedLocations[index];
                const auto* saved = savedReferenceState(door.mReference);
                if (!saved)
                    return false;
                const auto access = saved->mCustomState.find(DoorAccessKey);
                if (access == saved->mCustomState.end())
                {
                    if (door.mCell != cell || !door.mLocked || saved->mLockLevel >= 0 || !servingOwner())
                        return false;
                    const auto other = mUnloadedLocationByReference.find(door.mTeleportDoor);
                    if (other == mUnloadedLocationByReference.end()
                        || currentDoorState(mUnloadedLocations[other->second]).mLocked)
                        return false;
                }
                else if (!std::holds_alternative<bool>(access->second) || !std::get<bool>(access->second))
                    return false;
                const auto state = currentDoorState(door);
                return state.mAvailable && !state.mLocked;
            });
        };
        return open(mUnloadedDoorsByCell) || open(mUnloadedDoorsByDestinationCell);
    }

    void OblivionAiService::applyPackageDoorPolicy(const LiveActor& live, DoorPolicyEvent event)
    {
        const auto* current = package(live.mState.mPackage);
        if (!current)
            return;
        using Flag = ESM4::PackageFlag;
        const auto [lockFlag, unlockFlag] = event == DoorPolicyEvent::Start
            ? std::pair{Flag::LockDoorsAtStart, Flag::UnlockDoorsAtStart}
            : event == DoorPolicyEvent::Location
            ? std::pair{Flag::LockDoorsAtLocation, Flag::UnlockDoorsAtLocation}
            : std::pair{Flag::LockDoorsAtEnd, Flag::UnlockDoorsAtEnd};
        const bool lock = current->mPackageFlags.has(lockFlag);
        const bool unlock = current->mPackageFlags.has(unlockFlag);
        if (lock == unlock)
            return; // Neither requested, or contradictory authored flags.
        // Low-process travel owns a cell independently of its last resident Ptr.
        const auto& cellKey = live.mState.mCell;
        const auto* cell = mWorld.getStore().search<ESM4::Cell>(cellKey);
        if (!cell || !(cell->mCellFlags & ESM4::CELL_Interior)
            || !hasCellOwnershipPermission(live, cellKey))
            return;

        std::set<std::size_t> doors;
        const auto collect = [&](const auto& index) {
            if (const auto found = index.find(cellKey); found != index.end())
                doors.insert(found->second.begin(), found->second.end());
        };
        collect(mUnloadedDoorsByCell);
        collect(mUnloadedDoorsByDestinationCell);
        for (const auto index : doors)
        {
            const auto& door = mUnloadedLocations[index];
            const auto opposite = mUnloadedLocationByReference.find(door.mTeleportDoor);
            if (door.mTeleportDoor.isNull() || opposite == mUnloadedLocationByReference.end())
                continue;
            const auto& pairedDoor = mUnloadedLocations[opposite->second];
            if (pairedDoor.mType != ESM::REC_DOOR4)
                continue;
            const auto* record = mWorld.getStore().search<ESM4::Reference>(door.mReference);
            if (!record)
                continue;
            const auto state = currentDoorState(door);
            if (!state.mAvailable)
                continue;
            const auto* saved = savedReferenceState(door.mReference);
            // An already unlocked entrance (e.g. picked overnight) still
            // admits customers when the owner's opening action runs.
            const bool admitting = saved && saved->mCustomState.contains(DoorAccessKey);
            if (state.mLocked == lock && admitting == unlock)
                continue;
            auto ptr = loadedPtrFor(door.mReference);
            int level = !ptr.isEmpty() ? ptr.getCellRef().getLockLevel()
                : saved ? saved->mLockLevel : static_cast<int>(record->mLockLevel);
            if (!record->mIsLocked && record->mLockLevel == 0 && record->mKey.isZeroOrUnset()
                && level == 0 && !state.mLocked)
            {
                // A building's inside door can supply the scheduled lock for its exterior half.
                const auto* doorCell = mWorld.getStore().search<ESM4::Cell>(door.mCell);
                if (!lock || !doorCell || (doorCell->mCellFlags & ESM4::CELL_Interior)
                    || pairedDoor.mCell != cellKey || pairedDoor.mTeleportDoor != door.mReference)
                    continue;
                const auto* inside = mWorld.getStore().search<ESM4::Reference>(pairedDoor.mReference);
                if (!inside || !inside->mIsLocked)
                    continue;
                const auto insidePtr = loadedPtrFor(pairedDoor.mReference);
                const auto* insideSaved = savedReferenceState(pairedDoor.mReference);
                level = !insidePtr.isEmpty() ? insidePtr.getCellRef().getLockLevel()
                    : insideSaved ? insideSaved->mLockLevel : static_cast<int>(inside->mLockLevel);
            }
            const int magnitude = static_cast<int>(std::min<std::int64_t>(
                level < 0 ? -std::int64_t(level) : level, std::numeric_limits<int>::max()));
            if (!mWorld.runtimeStorage()->mSnapshots.mActive)
                mWorld.runtimeStorage()->mSnapshots.mActive = std::make_unique<ESM4::RuntimeState>(
                    MWWorld::Game::captureRuntimeState(mWorld));
            auto& references = mWorld.runtimeStorage()->mSnapshots.mActive->mReferences;
            auto* found = MWWorld::Game::findSavedReference(mWorld, door.mReference);
            if (!found)
            {
                auto reference = packageDoorPlacement(*record, door.mCell, ESM::FormKeyResolver(mWorld.getContentFiles()));
                const bool indexed = mLowProcessReferenceIndex && mLowProcessReferenceIndex->matches(references);
                references.push_back(std::move(reference));
                if (indexed)
                    mLowProcessReferenceIndex->afterAppend(references);
                found = &references.back();
            }
            found->mLockLevel = lock ? magnitude : -magnitude;
            found->mCustomState["locked"] = lock;
            if (lock)
                found->mCustomState.erase(DoorAccessKey);
            else
                found->mCustomState[DoorAccessKey] = true;
            if (ptr.isEmpty())
                found->mCustomState["native.package.lock_projection_pending"] = true;
            if (!ptr.isEmpty())
            {
                if (lock) ptr.getCellRef().lock(magnitude);
                else ptr.getCellRef().unlock();
                found->mCustomState.erase("native.package.lock_projection_pending");
            }
            Log(Debug::Info) << "Native package door policy: actor=" << live.mState.mActor.serialize()
                << " package=" << live.mState.mPackage.serialize() << " door=" << door.mReference.serialize()
                << " locked=" << lock << " event=" << static_cast<unsigned>(event);
        }
    }

    void OblivionAiService::applyPendingDoorLockProjection(const MWWorld::Ptr& door)
    {
        // Incoming restore bindings apply their own validated lock values.
        // Do not project the outgoing world's overlay while staging them.
        if (door.isEmpty() || door.getType() != ESM::REC_DOOR4
            || mWorld.runtimeStorage()->mSnapshots.mPending || !mWorld.runtimeStorage()->mSnapshots.mActive)
            return;
        auto& references = mWorld.runtimeStorage()->mSnapshots.mActive->mReferences;
        const auto found = std::find_if(references.begin(), references.end(), [&](const auto& reference) {
            return reference.mKey == door.getCellRef().getFormKey();
        });
        if (found == references.end()) return;
        const auto pending = found->mCustomState.find("native.package.lock_projection_pending");
        if (pending == found->mCustomState.end() || !std::holds_alternative<bool>(pending->second)
            || !std::get<bool>(pending->second)) return;
        const auto locked = found->mCustomState.find("locked");
        if (locked == found->mCustomState.end() || !std::holds_alternative<bool>(locked->second))
            throw std::runtime_error("native package door projection has no lock state");
        door.getCellRef().setLockLevel(found->mLockLevel);
        door.getCellRef().setLocked(std::get<bool>(locked->second));
        found->mCustomState.erase(pending);
    }

    bool OblivionAiService::doorInterruptionResolved(const LiveActor& live, const MWWorld::Ptr* actor) const
    {
        if (!isOblivionDoorInterruption(live.mState))
            return false;
        bool locked = false;
        if (actor != nullptr)
            return canUseDoor(*actor, live, live.mState.mDoor, locked);
        const auto indexed = mUnloadedLocationByReference.find(live.mState.mDoor);
        return indexed != mUnloadedLocationByReference.end()
            && canUseUnloadedDoor(live, mUnloadedLocations[indexed->second], locked);
    }

    const ESM4::RuntimeReferenceState* OblivionAiService::savedReferenceState(const ESM::FormKey& key) const
    {
        if (!mWorld.runtimeStorage()->mSnapshots.mActive)
            return nullptr;
        const auto& references = mWorld.runtimeStorage()->mSnapshots.mActive->mReferences;
        if (mLowProcessReferenceIndex && mLowProcessReferenceIndex->matches(references))
            return mLowProcessReferenceIndex->find(key);
        return MWWorld::Game::findSavedReference(mWorld, key);
    }

    OblivionDoorState OblivionAiService::currentDoorState(const UnloadedLocation& door, DoorStateCache* cache,
        const OblivionSavedReferenceIndex* references) const
    {
        if (cache)
        {
            const auto [it, inserted] = cache->mDoors.try_emplace(&door);
            if (inserted)
            {
                if (mWorld.runtimeStorage()->mSnapshots.mActive)
                {
                    const auto& saved = mWorld.runtimeStorage()->mSnapshots.mActive->mReferences;
                    if (mLowProcessReferenceIndex && mLowProcessReferenceIndex->matches(saved))
                        references = mLowProcessReferenceIndex;
                    else
                    {
                        if (!cache->mReferences)
                            cache->mReferences.emplace(saved);
                        references = &*cache->mReferences;
                    }
                }
                it->second = currentDoorState(door, nullptr, references);
            }
            return it->second;
        }
        OblivionDoorState authored{ door.mEnabled, door.mLocked, door.mKey, door.mOwner };
        authored.mOpen = door.mOpenByDefault && door.mTeleportDoor.isNull();
        const MWWorld::Ptr loadedDoor = !door.mRuntimeId.isZeroOrUnset()
            ? mWorld.getWorldModel().getPtr(door.mRuntimeId) : loadedPtrFor(door.mReference);
        if (!loadedDoor.isEmpty())
        {
            const auto residentKey = loadedDoor.getCellRef().getKey();
            OblivionDoorState resident{ loadedDoor.getRefData().isEnabled() && !loadedDoor.mRef->isDeleted(),
                loadedDoor.getCellRef().isLocked(), residentKey.empty() ? door.mKey : residentKey, {} };
            resident.mOpen = !loadedDoor.getCellRef().getTeleport()
                && MWWorld::oblivionAnimatedDoorState(mWorld, loadedDoor) == 1;
            const ESM::RefId owner = loadedDoor.getCellRef().getOwner();
            if (const ESM::FormId* id = owner.getIf<ESM::FormId>())
            {
                std::size_t contentFile = static_cast<std::size_t>(id->mContentFile);
                if (contentFile >= mWorld.getContentFiles().size() && contentFile > 0)
                    --contentFile;
                if (contentFile < mWorld.getContentFiles().size())
                    resident.mOwner = ESM::FormKey::content(
                        mWorld.getContentFiles()[contentFile], id->mIndex);
            }
            return resolveOblivionDoorState(authored, nullptr, resident);
        }
        else if (const auto* savedDoor = references ? references->find(door.mReference) : savedReferenceState(door.mReference))
        {
            return resolveOblivionDoorState(authored, savedDoor, std::nullopt);
        }
        return authored;
    }

    bool OblivionAiService::canUseUnloadedDoor(
        const LiveActor& live, const UnloadedLocation& door, bool& locked, const MWWorld::Ptr* actor,
        DoorStateCache* cache) const
    {
        locked = false;
        if (door.mType != ESM::REC_DOOR4)
            return false;
        const OblivionDoorState current = currentDoorState(door, cache);
        if (!current.mAvailable)
            return false;
        if (!door.mTeleportDoor.isNull())
        {
            const auto marker = mUnloadedLocationByReference.find(door.mTeleportDoor);
            if (marker == mUnloadedLocationByReference.end()
                || !currentDoorState(mUnloadedLocations[marker->second], cache).mAvailable)
                return false;
        }
        if (!current.mLocked || (door.mTeleportDoor.isNull() && current.mOpen))
            return true;
        bool ownsConnectedCell = hasCellOwnershipPermission(live, door.mCell, actor, cache);
        if (!ownsConnectedCell)
            if (const auto marker = mUnloadedLocationByReference.find(door.mTeleportDoor);
                marker != mUnloadedLocationByReference.end())
                ownsConnectedCell = hasCellOwnershipPermission(live, mUnloadedLocations[marker->second].mCell, actor, cache);
        if (ownsConnectedCell || hasDoorOwnershipPermission(live, current.mOwner, actor, cache))
            return true;

        const ESM::RefId& doorKey = current.mKey;
        const ESM::FormId* keyId = doorKey.getIf<ESM::FormId>();
        if (keyId == nullptr)
        {
            locked = true;
            return false;
        }
        const ESM::FormKeyResolver resolver(mWorld.getContentFiles());
        const ESM::FormKey key = resolver.toFormKey(*keyId);
        if (key.isNull())
        {
            locked = true;
            return false;
        }

        // An empty live/saved inventory is authoritative too. Falling back
        // to the base inventory would resurrect a key removed at runtime.
        const MWWorld::Ptr residentActor = actor != nullptr ? *actor : loadedPtrFor(live.mState.mActor);
        if (!residentActor.isEmpty())
        {
            const bool hasKey = !residentActor.getClass().getContainerStore(residentActor).search(doorKey).isEmpty();
            locked = !hasKey;
            return hasKey;
        }

        const auto containsKey = [key](const auto& inventory) {
            return std::any_of(inventory.begin(), inventory.end(), [key](const auto& item) {
                return item.mCount > 0 && item.mBase == key;
            });
        };
        if (const auto* saved = savedReferenceState(live.mState.mActor))
        {
            const bool hasKey = containsKey(saved->mInventory);
            locked = !hasKey;
            return hasKey;
        }

        if (const ESM4::Npc* npc = mWorld.getStore().search<ESM4::Npc>(live.mState.mBase))
        {
            if (std::any_of(npc->mInventory.begin(), npc->mInventory.end(), [key, &resolver](const auto& item) {
                    return ESM4::inventoryItemCount(item) > 0 && resolver.toFormKey(ESM::FormId::fromUint32(item.item)) == key;
                }))
                return true;
        }
        if (const ESM4::Creature* creature = mWorld.getStore().search<ESM4::Creature>(live.mState.mBase))
        {
            if (std::any_of(creature->mInventory.begin(), creature->mInventory.end(), [key, &resolver](const auto& item) {
                    return ESM4::inventoryItemCount(item) > 0 && resolver.toFormKey(ESM::FormId::fromUint32(item.item)) == key;
                }))
                return true;
        }

        locked = true;
        return false;
    }

    bool OblivionAiService::canReadPlacedBook(const LiveActor& live, const ESM4::AIPackage& record) const
    {
        if (record.mPackageType != ESM4::AIPackageType::UseItemAt
            || record.mTargetData.mKind != ESM4::PackageTargetKind::SpecificReference)
            return false;
        const auto& key = record.mTargetData.mReferenceKey;
        const auto found = mUnloadedLocationByReference.find(key);
        if (found == mUnloadedLocationByReference.end() || mUnloadedLocations[found->second].mType != ESM::REC_BOOK4)
            return false;
        if (const auto book = loadedPtrFor(key); !book.isEmpty())
            return book.isInCell() && cellKey(book) == live.mState.mCell && !book.mRef->isDeleted()
                && book.getRefData().isEnabled();
        const auto* saved = savedReferenceState(key);
        return (!saved || !saved->mDeleted)
            && (saved ? saved->mCell : mUnloadedLocations[found->second].mCell) == live.mState.mCell
            && MWWorld::Game::getReferenceEnabled(mWorld, key, mLowProcessReferenceIndex).value_or(false);
    }

    MWWorld::Ptr OblivionAiService::findMealContainer(const MWWorld::Ptr& actor, const LiveActor& live,
        const ESM4::AIPackage& record) const
    {
        using Location = ESM4::PackageLocationKind;
        const auto& location = record.mLocationData;
        if (record.mPackageType != ESM4::AIPackageType::Eat || actor.isEmpty() || !actor.isInCell()
            || actor.getCell()->isExterior() || cellKey(actor) != live.mState.mCell
            || (location.mKind != Location::CurrentLocation
                && !(location.mKind == Location::InCell && location.mReferenceKey == live.mState.mCell)))
            return {};
        const auto& requested = record.mTargetData.mReferenceKey;
        if (!mealItem(mWorld, actor, requested).isNull())
            return {};
        const auto* cell = mWorld.getStore().search<ESM4::Cell>(live.mState.mCell);
        if (!cell)
            return {};
        const bool sharedCell = MWWorld::Game::getCellOwner(mWorld, *cell).isZeroOrUnset()
            || hasCellOwnershipPermission(live, live.mState.mCell, &actor);
        const ESM::FormKeyResolver resolver(mWorld.getContentFiles());
        const auto origin = actor.getRefData().getPosition().asVec3();
        const auto& paths = MWWorld::gamePathgrids(mWorld.getStore());
        const auto* graph = paths.graphForCell(live.mState.mCell);
        if (!graph)
            return {};
        const auto start = paths.nearestEnabledNode(
            graph->pathgridKey(), { origin.x(), origin.y(), origin.z() }, sLocalNodeSearchRadius);
        if (!start)
            return {};
        const auto reachable = paths.reachableComponent(*start);
        MWWorld::Ptr best;
        float nearest = std::numeric_limits<float>::max();
        actor.getCell()->forEachType<ESM4::Container>([&](const MWWorld::Ptr& container) {
            const auto& ref = container.getCellRef();
            const auto position = container.getRefData().getPosition().asVec3();
            const auto distance = (position - origin).length2();
            if (!container.getRefData().isEnabled() || ref.isLocked() || distance > nearest
                || (live.mState.mPhase == ESM4::PackagePhase::Act && !live.mState.mTarget.isNull()
                    && live.mState.mTarget != ref.getFormKey())
                || (location.mKind == Location::CurrentLocation && location.mRadius > 0
                    && distance > static_cast<float>(location.mRadius) * location.mRadius))
                return true;
            const auto owner = ref.getOwner();
            const auto* form = owner.getIf<ESM::FormId>();
            if (owner.empty() ? !sharedCell : !form || !hasDoorOwnershipPermission(live, resolver.toFormKey(*form), &actor))
                return true;
            const auto node = paths.nearestEnabledNode(graph->pathgridKey(), {position.x(), position.y(), position.z()},
                mWorld.getMaxActivationDistance());
            if (!node || !reachable.contains(*node) || mealItem(mWorld, container, requested).isNull())
                return true;
            if (distance < nearest || best.isEmpty() || ref.getFormKey() < best.getCellRef().getFormKey())
            {
                best = container;
                nearest = distance;
            }
            return true;
        });
        return best;
    }

    bool OblivionAiService::hasMealEvent(const LiveActor& live) const
    {
        const auto* scripts = MWWorld::scriptHost(mWorld);
        return live.mState.mPackageType == ESM4::AIPackageType::Eat && scripts && mWorld.getScriptsEnabled()
            && scripts->hasActorPackageEvent(live.mState.mActor, live.mState.mBase, "onactorequip");
    }

    bool OblivionAiService::reserveAction(
        const MWWorld::Ptr& actor, LiveActor& live, const ESM4::AIPackage& record)
    {
        if (live.mState.mActionReserved)
            return true;
        if (record.mPackageType == ESM4::AIPackageType::Sleep)
            return true;

        const bool eat = record.mPackageType == ESM4::AIPackageType::Eat;
        const bool use = record.mPackageType == ESM4::AIPackageType::UseItemAt;
        if (!eat && !use)
            return true;

        const ESM::FormKey requested = record.mTargetData.hasReference() ? record.mTargetData.mReferenceKey
                                                                           : ESM::FormKey{};
        if (eat)
        {
            auto item = mealItem(mWorld, actor, requested);
            if (item.isNull())
            {
                const auto source = findMealContainer(actor, live, record);
                if (source.isEmpty() || live.mState.mTarget != source.getCellRef().getFormKey()
                    || (actor.getRefData().getPosition().asVec3() - source.getRefData().getPosition().asVec3()).length()
                        > mWorld.getMaxActivationDistance())
                    return false;
                item = mealItem(mWorld, source, requested);
                auto* scripts = MWWorld::scriptHost(mWorld);
                if (item.isNull() || !scripts || !scripts->deliverPackageItem(source, actor, item, 1))
                    return false;
                logEvent("meal-acquired", live, "container=" + live.mState.mTarget.serialize() + " item=" + item.serialize());
            }
            live.mState.mActionItem = item;
            logEvent("action-reserve", live, "item=" + item.serialize());
            return true;
        }
        if (const auto* spell = packageSelfWeakness(mWorld.getStore(), record))
        {
            if (live.mState.mTier != ESM4::ProcessTier::High) return false;
            live.mState.mActionItem = requested;
            const auto mechanics = MWBase::Environment::get().getMechanicsManager();
            const bool played = mechanics->playAnimationGroup(actor, "castself", 1, 1, true);
            MWWorld::playOblivionSelfCastEffect(mWorld, actor, *MWWorld::resolveOblivionSelfFireWeakness(mWorld.getStore(), *spell));
            logEvent("action-reserve", live, "spell=" + requested.serialize() + " castself=" + (played ? "true" : "false"));
            return true;
        }
        // UseItemAt may name a placed activator rather than a consumable.
        // Its script runs after actor iteration, at the action commit boundary.
        if (canReadPlacedBook(live, record))
        {
            live.mState.mActionItem = requested;
            return true;
        }
        const auto target = use ? loadedActivatorFor(requested) : MWWorld::Ptr{};
        if (!target.isEmpty())
        {
            if (!canActivatePlacedObject(mWorld, actor, target)) return false;
            live.mState.mActionItem = requested;
            logEvent("action-reserve", live, "activator=" + requested.serialize());
            return true;
        }
        const ESM::FormKeyResolver resolver(mWorld.getContentFiles());
        std::vector<std::pair<ESM::FormKey, MWWorld::Ptr>> candidates;
        MWWorld::ContainerStore& inventory = actor.getClass().getContainerStore(actor);
        for (MWWorld::ContainerStoreIterator iterator = inventory.begin(); iterator != inventory.end(); ++iterator)
        {
            const MWWorld::Ptr item = *iterator;
            const ESM::RefId nativeId
                = MWWorld::OblivionProfileServices::nativeItemId(mWorld.getStore(), item.getCellRef().getRefId());
            const ESM::FormId* formId = nativeId.getIf<ESM::FormId>();
            if (formId == nullptr)
                continue;
            const ESM::FormKey key = resolver.toFormKey(*formId);
            if (!requested.isNull() && key != requested)
                continue;
            const auto definition = MWWorld::OblivionProfileServices::itemDefinition(mWorld.getStore(), nativeId);
            if (!definition)
                continue;
            if (!packageCanUseItem(mWorld.getStore(), record, nativeId, *definition))
                continue;
            if (item.getCellRef().getCount() <= 0)
                continue;
            candidates.emplace_back(key, item);
        }
        std::sort(candidates.begin(), candidates.end(), [](const auto& left, const auto& right) {
            return left.first < right.first;
        });
        if (candidates.empty())
            return false;
        live.mState.mActionItem = candidates.front().first;
        logEvent("action-reserve", live, "item=" + live.mState.mActionItem.serialize());
        return true;
    }

    bool OblivionAiService::completeAction(const MWWorld::Ptr& actor, LiveActor& live)
    {
        if (live.mState.mActionItem.isNull())
            return true; // Sleep has no inventory side effect.
        const ESM::FormKey itemKey = live.mState.mActionItem;
        if (const auto* current = package(live.mState.mPackage); current && current->mTargetData.mReferenceKey == itemKey)
        {
            if (const auto* spell = packageSelfWeakness(mWorld.getStore(), *current))
            {
                auto* combat = MWMechanics::combatService(mWorld);
                const auto* values = combat ? combat->findActorValues(live.mState.mActor) : nullptr;
                if (!values || values->mProcess != ESM4::ActorValueProcess::Active) return false;
                auto candidate = *values;
                const auto& effect = spell->mEffects.front();
                const float magnitude = effect.mMagnitude
                    * ESM4::nativeEffectResistanceMultiplier(
                        combat->getNonPlayerValue(actor, ESM4::AV::ResistMagic), 0.f);
                if (magnitude > 0.f)
                {
                    auto& active = candidate.mFireWeakness;
                    auto existing = std::find_if(active.begin(), active.end(),
                        [&](const auto& entry) { return entry.mSpell == itemKey; });
                    const float previous = existing == active.end() ? 0.f : existing->mMagnitude;
                    const ESM4::RuntimeTimedSpellMagnitude applied{itemKey, magnitude, static_cast<float>(effect.mDuration)};
                    if (existing == active.end()) active.push_back(applied);
                    else *existing = applied;
                    candidate.mValues[ESM4::AV::ResistFire]
                        = ESM4::changeActorValueModifier(candidate.mValues[ESM4::AV::ResistFire], candidate.mOwner,
                            ESM4::AV::ResistFire, ESM4::ActorValueModifier::Maximum, previous - magnitude);
                    combat->publishNonPlayerValues(actor, std::move(candidate));
                }
                live.mState.mActionItem = {};
                logEvent("action-commit", live, "spell=" + itemKey.serialize());
                return true;
            }
        }
        if (const auto* current = package(live.mState.mPackage);
            current && current->mTargetData.mReferenceKey == itemKey && canReadPlacedBook(live, *current))
        {
            // The NPC studies the world copy in place, without opening the player's reader.
            live.mState.mActionItem = {};
            return true;
        }
        const ESM::FormKeyResolver resolver(mWorld.getContentFiles());
        const std::optional<ESM::FormId> nativeId = resolver.toFormId(itemKey);
        if (!nativeId)
            return false;
        const ESM::RefId sharedId = MWWorld::OblivionProfileServices::sharedItemId(mWorld.getStore(), ESM::RefId(*nativeId));
        const MWWorld::Ptr item = actor.getClass().getContainerStore(actor).search(sharedId);
        if (item.isEmpty())
            return false;
        if (live.mState.mPackageType == ESM4::AIPackageType::Eat)
        {
            // Eating is an M14 inventory transaction. Calling the generic
            // item-use action here would apply potion/alchemy effects and
            // cross the M17 boundary. Remove exactly one reserved stack
            // unit only after the timed action reaches its commit point.
            const int removed = actor.getClass().getContainerStore(actor).remove(item, 1);
            if (removed != 1)
                return false;
            logEvent("action-commit", live, "eat=" + itemKey.serialize());
            live.mState.mActionItem = {};
            return true;
        }
        const auto definition = MWWorld::OblivionProfileServices::itemDefinition(mWorld.getStore(), ESM::RefId(*nativeId));
        if (definition && definition->mType == ESM4::InventoryItemType::Book)
        {
            // NPC reading leaves the book in its stack and does not open the Player's book menu.
            live.mState.mActionItem = {};
            return true;
        }
        std::unique_ptr<MWWorld::Action> action = item.getClass().use(item, true);
        if (!action || action->isNullAction())
            return false;
        action->execute(actor, true);
        logEvent("action-commit", live, "item=" + itemKey.serialize());
        live.mState.mActionItem = {};
        return true;
    }

    bool OblivionAiService::reconcileAbstractPosition(
        const MWWorld::Ptr& actor, LiveActor& live, bool allowCellChange)
    {
        if (!live.mAbstractPositionDirty)
            return true;

        const osg::Vec3f abstractPosition = live.mState.mLastValidPosition.asVec3();
        const ESM::FormKey currentCell = cellKey(actor);
        const ESM4::PathgridService& service = MWWorld::gamePathgrids(mWorld.getStore());
        bool valid = actor.isInCell() && live.mState.mLastValidCell == live.mState.mCell;

        // An intermediate XTEL landing has no remaining source route and is
        // not yet the package destination. It is nevertheless an authored,
        // bounded position from which the resident segment can be rebuilt.
        bool doorLanding = false;
        if (valid && live.mState.mDoorCooldown > 0.f)
            if (const auto source = mUnloadedLocationByReference.find(live.mState.mLastTransitionDoor);
                source != mUnloadedLocationByReference.end())
            {
                const auto& door = mUnloadedLocations[source->second];
                const auto marker = mUnloadedLocationByReference.find(door.mTeleportDoor);
                const bool authored = distanceSquared(abstractPosition, door.mTeleportPosition)
                    <= sDoorArrivalRadius * sDoorArrivalRadius;
                // A saved, already realized clearance position is owned by
                // the resident reference. Do not mistake it for a new warp.
                const float bound = actor.getClass().isNpc() && MWWorld::Game::physics(mWorld)
                    ? mWorld.getDoorArrivalSearchRadius(actor) : sDoorArrivalRadius;
                const bool resident = currentCell == live.mState.mCell
                    && distanceSquared(abstractPosition, actor.getRefData().getPosition().asVec3()) <= 1.f
                    && distanceSquared(abstractPosition, door.mTeleportPosition) <= bound * bound;
                doorLanding = door.mType == ESM::REC_DOOR4 && marker != mUnloadedLocationByReference.end()
                    && doorLandingCell(mWorld.getStore(), mUnloadedLocations[marker->second].mCell,
                           door.mTeleportPosition) == live.mState.mCell
                    && (authored || resident);
            }

        if (valid && !doorLanding)
        {
            constexpr float validationTolerance = 128.f;
            const float validationDistance = validationTolerance * validationTolerance;
            if (!live.mRoute.empty())
            {
                valid = false;
                std::optional<osg::Vec3f> previous;
                for (const ESM4::PathgridNodeKey& node : live.mRoute)
                {
                    const ESM4::PathgridGraph* graph = service.graph(node.mPathgrid);
                    if (graph == nullptr || !graph->contains(node.mNode))
                    {
                        previous.reset();
                        break;
                    }
                    const ESM4::PathgridPoint point = graph->worldPoint(node.mNode);
                    const osg::Vec3f position(point.mX, point.mY, point.mZ);
                    if (previous && distanceToSegmentSquared(abstractPosition, *previous, position)
                        <= validationDistance)
                    {
                        valid = true;
                        break;
                    }
                    previous = position;
                }
                if (!valid && previous)
                {
                    // The low-process mover continues from the final graph node
                    // to the authored destination after consuming the graph route.
                    const bool onFinalLeg = live.mRouteCursor == live.mRoute.size()
                        && live.mState.mHasDestination && live.mState.mDestinationCell == live.mState.mCell;
                    valid = onFinalLeg ? distanceToSegmentSquared(abstractPosition, *previous,
                        live.mState.mDestinationPosition.asVec3()) <= validationDistance
                        : distanceSquared(abstractPosition, *previous) <= validationDistance;
                }
            }
            else if (live.mState.mHasDestination && live.mState.mDestinationCell == live.mState.mCell)
            {
                const osg::Vec3f destination(live.mState.mDestinationPosition.pos[0],
                    live.mState.mDestinationPosition.pos[1], live.mState.mDestinationPosition.pos[2]);
                valid = distanceSquared(abstractPosition, destination) <= validationDistance;
                // A diner can finish the offscreen route at the edge of an
                // authored room. Validate that arrival against the same area
                // as the movement executor when promoting it to the scene.
                if (!valid && live.mState.mPackageType == ESM4::AIPackageType::Eat)
                    valid = oblivionDestinationReached(live.mState.mCell, abstractPosition,
                        live.mState.mDestinationCell, destination, sArrivalTolerance,
                        live.mState.mPackageType, travelArrivalRadius(live));
            }
            else if (!live.mState.mPathgrid.isNull())
            {
                const ESM4::PathgridGraph* graph = service.graph(live.mState.mPathgrid);
                if (graph != nullptr && graph->contains(live.mState.mPathNode))
                {
                    const ESM4::PathgridPoint point = graph->worldPoint(live.mState.mPathNode);
                    valid = distanceSquared(abstractPosition, { point.mX, point.mY, point.mZ })
                        <= sPathNodeRetentionRadius * sPathNodeRetentionRadius;
                }
                else
                    valid = false;
            }
            else
            {
                // Completing a package can retire its route and destination
                // before the scene projects the final low-process position.
                const bool retiredArrival = live.mState.mPackage.isNull()
                    && live.mState.mPhase == ESM4::PackagePhase::Wait && live.mState.mSelectionGeneration != 0;
                // Selecting a new package also retires the old route. At this boundary
                // its new destination has not been resolved, but the last reached
                // position can still be checked against an enabled node in its cell.
                const bool selecting = !live.mState.mPackage.isNull() && live.mState.mSelectionGeneration > 1
                    && (live.mState.mPhase == ESM4::PackagePhase::Select || live.mState.mPhase == ESM4::PackagePhase::Resolve);
                const auto* graph = MWWorld::Game::scene(mWorld) && (retiredArrival || selecting)
                    ? service.graphForCell(live.mState.mLastValidCell) : nullptr;
                valid = graph && graph->nearestEnabledNode(
                    { abstractPosition.x(), abstractPosition.y(), abstractPosition.z() }, validationTolerance).has_value();
            }
        }

        if (!valid)
        {
            logEvent("low-process-reconcile-failed", live, "bounded-position-validation");
            live.mState.mCell = currentCell;
            live.mState.mLastValidCell = currentCell;
            live.mState.mLastValidPosition = actor.getRefData().getPosition();
            live.mAbstractPositionDirty = false;
            live.mRoute.clear();
            live.mContinuousRoute.clear();
            live.mRouteCursor = 0;
            live.mContinuousRouteCursor = 0;
            live.mForeignRouteTarget.reset();
            live.mRouteDoor.reset();
            live.mState.mPathgrid = {};
            live.mState.mPathNode = 0;
            live.mState.mDoor = {};
            live.mState.mRepathAttempts = 0;
            if (live.mState.mPhase == ESM4::PackagePhase::Door)
                setPhase(live, ESM4::PackagePhase::Path);
            return false;
        }

        if (currentCell != live.mState.mCell && !allowCellChange)
        {
            // Changing CellStores can add/remove mechanics actors. Defer it
            // until the actor-update iteration has finished, like door use.
            live.mPendingRealization = true;
            return false;
        }

        try
        {
            const auto destinationId = ESM::FormKeyResolver(mWorld.getContentFiles()).toFormId(live.mState.mCell);
            if (!destinationId)
                throw std::runtime_error("abstract destination cell is not a native cell");
            MWWorld::CellStore& destinationCell = mWorld.getWorldModel().getCell(ESM::RefId(*destinationId));
            auto position = abstractPosition;
            if (doorLanding && actor.getClass().isNpc() && MWWorld::Game::physics(mWorld)
                && MWWorld::Game::scene(mWorld)->isCellActive(destinationCell))
            {
                const auto clear = mWorld.findClearDoorArrival(actor, abstractPosition);
                if (!clear)
                {
                    // The logical door use has already committed. Preserve
                    // that ownership and retry realization without replaying it.
                    live.mPendingRealization = true;
                    live.mState.mDoorCooldown = std::max(live.mState.mDoorCooldown, 2.f);
                    logEvent("low-process-reconcile-failed", live, "occupied-door-landing");
                    return false;
                }
                position = *clear;
                if (distanceSquared(position, abstractPosition) > 1.f)
                    logEvent("door-arrival-clearance", live,
                        "door=" + live.mState.mLastTransitionDoor.serialize());
            }
            if (!doorLanding && MWWorld::Game::scene(mWorld) && MWWorld::Game::scene(mWorld)->isCellActive(destinationCell))
            {
                if (currentCell == live.mState.mCell)
                    position = clearFollowerPosition(actor, live, position);
                position = clearDiningPosition(actor, live, position);
            }
            const MWWorld::Ptr moved = mWorld.moveObject(actor, &destinationCell, position, true, false);
            if (moved.isEmpty())
                throw std::runtime_error("moveObject returned an empty actor pointer");
            if (live.mState.mPhase == ESM4::PackagePhase::Act || live.mState.mPhase == ESM4::PackagePhase::Complete)
            {
                const auto* current = package(live.mState.mPackage);
                if (current && returnsToEditorLocation(*current)
                    && moved.getCellRef().hasContentFile()
                    && distanceSquared(position, moved.getCellRef().getPosition().asVec3())
                        <= sArrivalTolerance * sArrivalTolerance)
                    faceHeading(mWorld, moved, moved.getCellRef().getPosition().rot[2]);
                else if (current)
                    if (const auto heading = travelMarkerHeading(mWorld.getStore(), *current))
                        faceHeading(mWorld, moved, *heading);
            }
            live.mState.mLastValidPosition = moved.getRefData().getPosition();
            live.mState.mLastValidCell = cellKey(moved);
            live.mAbstractPositionDirty = false;
            // Logical routes do not contain a resident Recast corridor. The
            // next update must build one from the newly realized position.
            if (live.mState.mPhase == ESM4::PackagePhase::Path)
                clearPackageRoute(live);
            logEvent("low-process-reconcile", live,
                "bounded-route-position from=" + currentCell.serialize() + " to=" + live.mState.mCell.serialize());
            return true;
        }
        catch (const std::exception& error)
        {
            Log(Debug::Warning) << "TES4 AI low-process position reconciliation failed for actor "
                                << live.mState.mActor.serialize() << ": " << error.what();
            logEvent("low-process-reconcile-failed", live, "move-object");
            live.mState.mCell = currentCell;
            live.mState.mLastValidCell = currentCell;
            live.mState.mLastValidPosition = actor.getRefData().getPosition();
            live.mAbstractPositionDirty = false;
            live.mRoute.clear();
            live.mContinuousRoute.clear();
            live.mRouteCursor = 0;
            live.mContinuousRouteCursor = 0;
            live.mForeignRouteTarget.reset();
            live.mRouteDoor.reset();
            live.mState.mPathgrid = {};
            live.mState.mPathNode = 0;
            live.mState.mDoor = {};
            live.mState.mRepathAttempts = 0;
            if (live.mState.mPhase == ESM4::PackagePhase::Door)
                setPhase(live, ESM4::PackagePhase::Path);
            return false;
        }
    }

    bool OblivionAiService::updateMountedAttachment(const MWWorld::Ptr& rider, LiveActor& live, bool highProcess)
    {
        if (MWWorld::Game::physics(mWorld))
            MWWorld::Game::physics(mWorld)->setActorMovementSuspended(rider, !live.mState.mMount.isNull()
                || (rider == mWorld.getPlayerPtr() && MWWorld::Game::getPlayerSitting(mWorld)));
        if (live.mState.mMount.isNull())
            return false;

        const ESM::FormKey horseKey = live.mState.mMount;
        const MWWorld::Ptr horse = ptrFor(horseKey);
        const auto horseFound = mActors.find(horseKey);
        const bool realized = highProcess && !horse.isEmpty() && rider.isInCell() && horse.isInCell();
        const bool playerMounted = realized && rider == mWorld.getPlayerPtr();
        const ESM::FormKey horseCell = playerMounted || horseFound == mActors.end()
            ? cellKey(horse)
            : horseFound->second.mState.mCell;
        // The physics step can advance the horse into the next exterior cell
        // before the player has moved. Only carry the nearby player across
        // that continuous boundary. Doors and abstract NPC travel still
        // detach the rider.
        constexpr float saddleTransitionRange = 256.f;
        const bool followHorseCell = playerMounted && rider.getCell()->isExterior() && horse.getCell()->isExterior()
            && rider.getCell() != horse.getCell()
            && sameCoordinateSpace(mWorld.getStore(), live.mState.mCell, horseCell)
            && distanceSquared(rider.getRefData().getPosition().asVec3(), horse.getRefData().getPosition().asVec3())
                < saddleTransitionRange * saddleTransitionRange;
        if (!horseCell.isNull() && horseCell != live.mState.mCell && !followHorseCell)
        {
            // A mounted actor cannot cross a door independently.  The door
            // coordinator will reselect a normal follow/travel route after a
            // clean, explicit dismount at the boundary.
            dismountHorse(rider);
            logEvent("horse-boundary-dismount", live, "cell-changed");
            return true;
        }

        if (horse.isEmpty() && horseFound == mActors.end())
        {
            stopMovement(rider);
            return true;
        }

        osg::Vec3f horsePosition;
        if (highProcess && !horse.isEmpty())
            horsePosition = horse.getRefData().getPosition().asVec3();
        else if (horseFound != mActors.end())
            horsePosition = horseFound->second.mState.mLastValidPosition.asVec3();
        else
            horsePosition = horse.getRefData().getPosition().asVec3();

        float saddleHeight = 48.f;
        if (!horse.isEmpty())
            if (const auto* reference = horse.get<ESM4::Creature>(); reference != nullptr && reference->mBase != nullptr)
                saddleHeight = std::max(saddleHeight, reference->mBase->mBoundRadius * 0.35f);
        const osg::Vec3f attachedPosition = horsePosition + osg::Vec3f(0.f, 0.f, saddleHeight);

        MWWorld::Ptr attachedRider = rider;
        if (realized)
        {
            if (followHorseCell || distanceSquared(rider.getRefData().getPosition().asVec3(), attachedPosition) > 1.f)
                try
                {
                    attachedRider = mWorld.moveObject(
                        rider, followHorseCell ? horse.getCell() : rider.getCell(), attachedPosition, true, false);
                    if (followHorseCell)
                        synchronizeIdentity(live, attachedRider);
                }
                catch (const std::exception& error)
                {
                    Log(Debug::Warning) << "TES4 AI horse attachment failed for actor "
                                        << live.mState.mActor.serialize() << ": " << error.what();
                    dismountHorse(rider);
                    return true;
                }
            live.mState.mLastValidPosition = attachedRider.getRefData().getPosition();
            live.mState.mLastValidCell = live.mState.mCell;
            live.mAbstractPositionDirty = false;
        }
        else
        {
            live.mState.mLastValidPosition = rider.getRefData().getPosition();
            live.mState.mLastValidPosition.pos[0] = attachedPosition.x();
            live.mState.mLastValidPosition.pos[1] = attachedPosition.y();
            live.mState.mLastValidPosition.pos[2] = attachedPosition.z();
            live.mState.mLastValidCell = live.mState.mCell;
            live.mAbstractPositionDirty = true;
        }
        stopMovement(attachedRider);
        return true;
    }

    bool OblivionAiService::requestBlockingDoor(const MWWorld::Ptr& actor, LiveActor& live, const osg::Vec3f& target)
    {
        if (live.mState.mDoorCooldown > 0.f)
            return false;
        // The movement sweep already ignores this actor's opened leaf until
        // it clears the doorway. Its look-ahead ray must use the same pair.
        const auto traversed = live.mIgnoredPhysicalDoor.isNull()
            ? MWWorld::Ptr{} : loadedPtrFor(live.mIgnoredPhysicalDoor);
        const MWWorld::Ptr door = findBlockingOblivionDoor(actor, *MWWorld::Game::physics(mWorld), target, 192.f, traversed);
        if (door.isEmpty())
            return false;
        live.mState.mDoor = actorKey(door);
        live.mState.mDoorAnimationStarted = false;
        live.mPhysicalDoorOpened = false;
        bool locked = false;
        const bool usable = canUseDoor(actor, live, live.mState.mDoor, locked);
        stopMovement(actor);
        logEvent("door-approach", live, "door=" + live.mState.mDoor.serialize()
                + " same-cell=true usable=" + (usable ? "true" : "false")
                + " locked=" + (locked ? "true" : "false"));
        return true;
    }

    bool OblivionAiService::advanceMovement(const MWWorld::Ptr& actor, LiveActor& live, float duration,
        bool highProcess, bool& reached)
    {
        reached = false;
        if (!live.mDestination)
            return false;

        const ESM4::PathgridService& service = MWWorld::gamePathgrids(mWorld.getStore());
        osg::Vec3f destination = *live.mDestination;
        osg::Vec3f position = highProcess
            ? actor.getRefData().getPosition().asVec3()
            : live.mState.mLastValidPosition.asVec3();
        const ESM4::AIPackage* current = package(live.mState.mPackage);
        if (current == nullptr && live.mTransientPackage && live.mTransientPackage->mFormKey == live.mState.mPackage)
            current = &*live.mTransientPackage;
        const bool sneak = current != nullptr && current->mPackageFlags.has(ESM4::PackageFlag::AlwaysSneak);
        const bool run = shouldRunPackage(live, current, position);
        // Resident low-process movement uses the same native stats, inventory
        // and immobilization checks as high process. Set the requested gait
        // before querying speed; getMaxSpeed observes the movement flags.
        CreatureStats& stats = actor.getClass().getCreatureStats(actor);
        stats.setMovementFlag(CreatureStats::Flag_Run, run);
        stats.setMovementFlag(CreatureStats::Flag_Sneak, sneak);
        const float speed = std::max(0.f, actor.getClass().getMaxSpeed(actor));
        if (!highProcess)
            return advanceUnloadedMovement(live, duration, reached, speed);

        if (live.mRoute.empty() && live.mContinuousRoute.empty() && !live.mRouteDoor
            && !live.mDestinationCell.isNull() && live.mDestinationCell != live.mState.mCell)
        {
            // Interior coordinates are not a world-space fallback. A failed
            // cross-cell plan must stay blocked, just like low process.
            if (live.mLastRouteFailure.empty())
                live.mLastRouteFailure = "foreign-route-unavailable";
            return false;
        }

        const auto useBlockingDoor = [&](const osg::Vec3f& point) {
            if (!requestBlockingDoor(actor, live, point)) return false;
            reached = true;
            return true;
        };
        const bool usingActivator = current && current->mTargetData.hasReference()
            && (actor.getCell()->isExterior() ? findsReferenceWithoutFixedLocation(*current)
                                            : current->mPackageType == ESM4::AIPackageType::UseItemAt)
            && !loadedActivatorFor(current->mTargetData.mReferenceKey).isEmpty();
        const auto steer = [&](const osg::Vec3f& point, bool mesh = false) {
            faceAndMove(actor, point, run, sneak);
            const bool escort = live.mState.mPackageType == ESM4::AIPackageType::Escort;
            const bool approachingBed = live.mState.mPackageType == ESM4::AIPackageType::Sleep;
            const bool following = (live.mState.mPackageType == ESM4::AIPackageType::Follow
                || live.mState.mPackageType == ESM4::AIPackageType::Accompany)
                && live.mIgnoredPhysicalDoor.isNull();
            const bool followingMesh = mesh && following;
            const bool travellingMesh = mesh && live.mState.mPackageType == ESM4::AIPackageType::Travel;
            const bool interiorPathgrid = !mesh && !actor.getCell()->isExterior()
                && live.mRouteCursor < live.mRoute.size();
            const bool travellingPathgrid = interiorPathgrid && live.mState.mPackageType == ESM4::AIPackageType::Travel
                && (live.mDestinationCell.isNull() || live.mDestinationCell == live.mState.mCell);
            const bool wanderingPathgrid = interiorPathgrid && live.mState.mPackageType == ESM4::AIPackageType::Wander;
            const bool followingPathgrid = interiorPathgrid && following;
            const bool evadesOnPathgrid = travellingPathgrid || wanderingPathgrid || followingPathgrid
                || (!mesh && live.mState.mPackageType == ESM4::AIPackageType::FleeNotCombat);
            if ((!escort && !followingMesh && !approachingBed && !travellingMesh && !evadesOnPathgrid
                    && !usingActivator)
                || (!live.mState.mDoor.isNull() && (!escort || live.mRouteDoor != live.mState.mDoor)))
                return;
            // An escort can meet a crowd at a landing or the swung-open leaf
            // in its corridor. Followers need the same recovery when the
            // resident navmesh is unavailable and they approach a pathgrid node.
            const bool wasEvading = live.mFollowObstacle.isEvading();
            auto directions = MWWorld::MovementDirectionFlags(MWWorld::MovementDirectionFlag_Forward);
            if (travellingMesh || evadesOnPathgrid || usingActivator || (followingMesh && !actor.getCell()->isExterior()))
                directions |= MWWorld::MovementDirectionFlag_Right | MWWorld::MovementDirectionFlag_Left;
            if (travellingPathgrid || wanderingPathgrid || followingPathgrid || usingActivator)
                directions |= MWWorld::MovementDirectionFlag_Back;
            live.mFollowObstacle.update(actor, point, duration, directions);
            if (!wasEvading && live.mFollowObstacle.isEvading())
            {
                if (evadesOnPathgrid)
                    logEvent(travellingPathgrid ? "travel-obstacle-evade"
                             : wanderingPathgrid ? "wander-obstacle-evade"
                             : followingPathgrid ? "follow-obstacle-evade" : "flee-obstacle-evade",
                        live, "blocked-pathgrid-steering");
                else if (usingActivator)
                    logEvent("activator-obstacle-evade", live, "blocked-activator-approach");
                else if (followingMesh || travellingMesh)
                    logEvent(travellingMesh ? "travel-obstacle-evade" : "follow-obstacle-evade",
                        live, "blocked-mesh-steering");
            }
            if (live.mFollowObstacle.isEvading())
                live.mFollowObstacle.takeEvasiveAction(actor.getClass().getMovementSettings(actor));
            else if (wasEvading)
            {
                live.mRoute.clear();
                live.mRouteCursor = 0;
                live.mContinuousRoute.clear();
                live.mContinuousRouteCursor = 0;
            }
        };
        const float radius = travelArrivalRadius(live);
        if ((live.mState.mPackageType == ESM4::AIPackageType::Travel
                || live.mState.mPackageType == ESM4::AIPackageType::Sleep
                || live.mState.mPackageType == ESM4::AIPackageType::Follow
                || radius > 0.f)
            && oblivionDestinationReached(live.mState.mCell, position,
                live.mDestinationCell.isNull() ? live.mState.mCell : live.mDestinationCell,
                destination, sArrivalTolerance, live.mState.mPackageType, radius))
        {
            reached = true;
            return true;
        }

        const bool swimming = actor.getCell()->isExterior() && MWWorld::Game::physics(mWorld) && mWorld.isUnderwater(actor, .5f);
        if (!live.mContinuousRoute.empty())
        {
            while (live.mContinuousRouteCursor < live.mContinuousRoute.size())
            {
                const osg::Vec3f& point = live.mContinuousRoute[live.mContinuousRouteCursor];
                // A door link includes an approach and an exit. Skipping its
                // approach at the package arrival radius cuts across the jamb.
                const bool lastPoint = live.mContinuousRouteCursor + 1 == live.mContinuousRoute.size();
                if (lastPoint ? distanceSquared(position, point) <= sArrivalTolerance * sArrivalTolerance
                              : oblivionPathgridWaypointReached(position, point, swimming))
                {
                    ++live.mContinuousRouteCursor;
                    continue;
                }

                if (useBlockingDoor(point))
                    return true;
                steer(point, true);
                return true;
            }

            const bool continuesNativeRoute = live.mContinuousRouteEndCursor.has_value();
            if (!continuesNativeRoute && live.mRouteDoor)
            {
                // A partial approach reached a useful point short of the
                // pathgrid. Rebuild from there before following its edges.
                live.mRoute.clear();
                live.mContinuousRoute.clear();
                live.mRouteCursor = live.mContinuousRouteCursor = 0;
                return true;
            }
            if (continuesNativeRoute)
            {
                live.mRouteCursor = std::max(live.mRouteCursor, *live.mContinuousRouteEndCursor);
                live.mContinuousRouteEndCursor.reset();
                // A source-cell navmesh corridor can be consumed just as the
                // physical actor enters the next exterior cell. Its endpoint
                // is still a PGRI handoff, not the package destination. Retire
                // the segment so later ticks cannot reinterpret it as one.
                live.mContinuousRoute.clear();
                live.mContinuousRouteCursor = 0;
            }

            if (!continuesNativeRoute && !live.mRouteDoor
                && (live.mRoute.empty() || live.mDestinationCell.isNull() || live.mDestinationCell == live.mState.mCell))
            {
                // findSmoothPath normally ends within the requested tolerance.
                // Keep the final arrival check explicit so a partial output
                // cannot be interpreted as arrival.
                if (oblivionDestinationReached(live.mState.mCell, position,
                        live.mDestinationCell.isNull() ? live.mState.mCell : live.mDestinationCell,
                        destination, sArrivalTolerance, live.mState.mPackageType, radius))
                {
                    reached = true;
                    return true;
                }
                // Detour's coarse endpoint is not the final Travel standing
                // slot. Finish a bounded residual under ordinary collision
                // instead of interpreting a consumed corridor as route loss.
                if (oblivionRouteTailWithinDirectApproach(
                        position, destination, sRouteTailApproachDistance))
                {
                    if (useBlockingDoor(destination))
                        return true;
                    steer(destination);
                    return true;
                }
                return false;
            }
            // The continuous segment ends at a real native boundary. Resume
            // the PGRD/PGRL route below to cross it through its typed path.
        }

        // The player can occupy a Find route's entry node. Characters
        // can also occupy that node on the approach to a placed activator.
        // Steer past it to the next same-cell waypoint.
        // Collision and the normal destination check still govern arrival.
        if (live.mRouteCursor == 0 && live.mRoute.size() > 1 && !actor.getCell()->isExterior()
            && (usingActivator
                || (current && current->mPackageType == ESM4::AIPackageType::Find && current->mTargetData.hasReference())))
        {
            const auto node = live.mRoute.front();
            const auto next = live.mRoute[1];
            const auto* graph = service.graph(node.mPathgrid);
            if (graph && node.mPathgrid == next.mPathgrid && graph->cellKey() == live.mState.mCell)
            {
                const auto point = graph->worldPoint(node.mNode);
                const osg::Vec3f waypoint(point.mX, point.mY, point.mZ);
                std::vector<MWWorld::Ptr> occupants{ mWorld.getPlayerPtr() };
                if (usingActivator)
                    MWBase::Environment::get().getMechanicsManager()->getActorsInRange(
                        waypoint, sDoorLookAheadDistance, occupants);
                if (std::ranges::any_of(occupants, [&](const auto& occupant) {
                        if (occupant.isEmpty() || occupant == actor || !occupant.isInCell()
                            || occupant.getCell() != actor.getCell() || !occupant.getRefData().isEnabled()
                            || occupant.getClass().getCreatureStats(occupant).isDead())
                            return false;
                        const auto delta = occupant.getRefData().getPosition().asVec3() - waypoint;
                        const osg::Vec3f halfExtents = mWorld.getHalfExtents(occupant);
                        const float approach = halfExtents.x() + mWorld.getHalfExtents(actor).x() + sArrivalTolerance;
                        return distanceSquared(position, waypoint) <= approach * approach
                            && std::abs(delta.x()) <= halfExtents.x() && std::abs(delta.y()) <= halfExtents.y()
                            && std::abs(delta.z()) <= halfExtents.z();
                    }))
                {
                    ++live.mRouteCursor;
                    logEvent(usingActivator ? "activator-waypoint-occupied" : "find-waypoint-occupied",
                        live, "occupied-entry-node");
                }
            }
        }
        if (live.mRouteCursor < live.mRoute.size())
        {
            const ESM4::PathgridNodeKey node = live.mRoute[live.mRouteCursor];
            const ESM4::PathgridGraph* graph = service.graph(node.mPathgrid);
            if (graph == nullptr)
                return false;
            if (graph->cellKey() != live.mState.mCell)
            {
                const bool followingForeignEdge = live.mForeignRouteTarget && *live.mForeignRouteTarget == node;
                if (!followingForeignEdge)
                {
                    const ESM4::PathgridNodeKey source = live.mRouteCursor == 0
                        ? ESM4::PathgridNodeKey{ live.mState.mPathgrid, live.mState.mPathNode }
                        : live.mRoute[live.mRouteCursor - 1];
                    const ESM4::PathgridGraph* sourceGraph = service.graph(source.mPathgrid);
                    if (sourceGraph == nullptr || !sourceGraph->contains(source.mNode))
                        return false;
                    const ESM4::PathgridPoint sourcePoint = sourceGraph->worldPoint(source.mNode);
                    const osg::Vec3f sourcePosition(sourcePoint.mX, sourcePoint.mY, sourcePoint.mZ);
                    const float distanceToSource = (sourcePosition - position).length();
                    if (distanceToSource > sArrivalTolerance)
                    {
                        steer(sourcePosition);
                        return true;
                    }
                    const std::optional<ESM::FormKey> door = doorForEdge(source, node);
                    if (door)
                    {
                        live.mForeignRouteTarget.reset();
                        live.mState.mDoor = *door;
                        reached = true;
                        return true;
                    }

                    // PGRI is a walkable foreign connection.  PGRL object
                    // links are the only cross-cell edges that enter Door.
                    live.mForeignRouteTarget = node;
                }

                const ESM4::PathgridPoint foreignPoint = graph->worldPoint(node.mNode);
                const osg::Vec3f foreignPosition(foreignPoint.mX, foreignPoint.mY, foreignPoint.mZ);
                // A resident actor must cross the actual cell boundary.  The
                // scene/physics layer updates the identity; this controller
                // only keeps steering toward the resolved PGRI endpoint.
                steer(foreignPosition);
                return true;
            }
            const ESM4::PathgridPoint point = graph->worldPoint(node.mNode);
            destination = osg::Vec3f(point.mX, point.mY, point.mZ);
            live.mState.mPathgrid = node.mPathgrid;
            live.mState.mPathNode = node.mNode;
            if (live.mForeignRouteTarget && *live.mForeignRouteTarget == node)
                live.mForeignRouteTarget.reset();
        }

        if (live.mRouteDoor && live.mRouteCursor >= live.mRoute.size())
        {
            if (distanceSquared(position, live.mRouteDoorPosition) > sArrivalTolerance * sArrivalTolerance)
            {
                steer(live.mRouteDoorPosition);
                return true;
            }
            live.mState.mDoor = *live.mRouteDoor;
            live.mRouteDoor.reset();
            reached = true;
            return true;
        }

        if (live.mRouteCursor >= live.mRoute.size() && !live.mDestinationCell.isNull()
            && live.mDestinationCell != live.mState.mCell)
        {
            live.mLastRouteFailure = "foreign-route-ended-before-destination";
            return false;
        }

        osg::Vec3f doorTarget = destination;
        if (live.mRouteCursor + 1 < live.mRoute.size()
            && distanceSquared(position, destination) <= sDoorLookAheadDistance * sDoorLookAheadDistance)
        {
            const ESM4::PathgridNodeKey next = live.mRoute[live.mRouteCursor + 1];
            const ESM4::PathgridGraph* nextGraph = service.graph(next.mPathgrid);
            if (nextGraph != nullptr && nextGraph->cellKey() == live.mState.mCell)
            {
                const ESM4::PathgridPoint point = nextGraph->worldPoint(next.mNode);
                doorTarget = osg::Vec3f(point.mX, point.mY, point.mZ);
            }
        }
        if (useBlockingDoor(doorTarget))
            return true;

        if (live.mFollowObstacle.isEvading() && !actor.getCell()->isExterior()
            && (live.mState.mPackageType == ESM4::AIPackageType::Follow
                || live.mState.mPackageType == ESM4::AIPackageType::Accompany)
            && live.mRouteCursor + 1 < live.mRoute.size())
        {
            const auto next = live.mRoute[live.mRouteCursor + 1];
            const auto* graph = service.graph(next.mPathgrid);
            if (graph && graph->cellKey() == live.mState.mCell)
            {
                const auto point = graph->worldPoint(next.mNode);
                const osg::Vec3f waypoint(point.mX, point.mY, point.mZ);
                const osg::Vec3f bounds = mWorld.getHalfExtents(actor);
                const osg::Vec3f clearance(0.f, 0.f, 16.f);
                // Move past a blocked path point only when the actor fits along the next approach.
                if (std::abs(waypoint.z() - position.z()) <= sOblivionPathgridVerticalTolerance
                    && distanceSquared(position, waypoint) <= 320.f * 320.f
                    && bounds.z() >= std::max(bounds.x(), bounds.y()) && bounds.x() > 0.f && bounds.y() > 0.f
                    && MWWorld::Game::physics(mWorld)->isActorPlacementClear(actor, position + clearance,
                        waypoint + clearance, bounds))
                {
                    ++live.mRouteCursor;
                    live.mState.mPathgrid = next.mPathgrid;
                    live.mState.mPathNode = next.mNode;
                    live.mFollowObstacle.clear();
                    steer(waypoint);
                    logEvent("follow-waypoint-bypassed", live, "clear-next-approach");
                    return true;
                }
            }
        }

        // The last coarse waypoint of a door route is the door approach itself.
        // Use the same reach as the following door step so a crowded landing
        // does not require threading through the exact pathgrid point first.
        const bool atDoorApproach = live.mRouteDoor && live.mRouteCursor + 1 == live.mRoute.size()
            && distanceSquared(position, live.mRouteDoorPosition) <= sArrivalTolerance * sArrivalTolerance;
        if (atDoorApproach || (live.mRouteCursor < live.mRoute.size()
                ? oblivionPathgridWaypointReached(position, destination, swimming)
                : distanceSquared(position, destination) <= sArrivalTolerance * sArrivalTolerance))
        {
            if (live.mRouteCursor < live.mRoute.size())
                ++live.mRouteCursor;
            if (live.mRouteCursor >= live.mRoute.size())
            {
                reached = oblivionDestinationReached(live.mState.mCell, position,
                    live.mDestinationCell.isNull() ? live.mState.mCell : live.mDestinationCell,
                    *live.mDestination, sArrivalTolerance, live.mState.mPackageType, radius);
                if (!reached && (live.mDestinationCell.isNull() || live.mDestinationCell == live.mState.mCell))
                    steer(*live.mDestination);
            }
            else
            {
                const ESM4::PathgridNodeKey next = live.mRoute[live.mRouteCursor];
                const ESM4::PathgridGraph* nextGraph = service.graph(next.mPathgrid);
                if (nextGraph != nullptr && nextGraph->cellKey() != live.mState.mCell)
                {
                    const ESM4::PathgridNodeKey source = live.mRoute[live.mRouteCursor - 1];
                    const std::optional<ESM::FormKey> door = doorForEdge(source, next);
                    if (door)
                    {
                        live.mState.mDoor = *door;
                        reached = true;
                    }
                }
            }
            return true;
        }

        steer(destination);
        return true;
    }

    void OblivionAiService::stopMovement(const MWWorld::Ptr& actor) const
    {
        if (actor.isEmpty())
            return;
        Movement& movement = actor.getClass().getMovementSettings(actor);
        movement.mPosition[0] = 0.f;
        movement.mPosition[1] = 0.f;
        movement.mPosition[2] = 0.f;
    }

    void OblivionAiService::releasePhysicalDoorCollision(
        const MWWorld::Ptr& actor, LiveActor& live) const
    {
        if (live.mIgnoredPhysicalDoor.isNull())
            return;
        const MWWorld::Ptr door = loadedPtrFor(live.mIgnoredPhysicalDoor);
        if (!actor.isEmpty() && !door.isEmpty())
            MWWorld::Game::physics(mWorld)->setIgnoreCollision(actor, door, false);
        live.mIgnoredPhysicalDoor = {};
    }

    bool OblivionAiService::isEscortRecipient(const MWWorld::ConstPtr& actor) const
    {
        if (!handles(actor) || !actor.isInCell()) return false;
        const auto found = mActors.find(actorKey(actor));
        if (found == mActors.end() || found->second.mState.mPackageType != ESM4::AIPackageType::Travel)
            return false;
        const auto* current = package(found->second.mState.mPackage);
        if (!current || (current->mLocationData.mKind != ESM4::PackageLocationKind::CurrentLocation
                && found->second.mState.mPhase != ESM4::PackagePhase::Complete))
            return false;
        for (const auto& [leaderKey, leader] : mActors)
        {
            if (leaderKey == found->first || leader.mState.mPackageType != ESM4::AIPackageType::Escort
                || leader.mState.mTarget != found->first || leader.mState.mRestrained
                || leader.mState.mPhase == ESM4::PackagePhase::Complete)
                continue;
            const auto leaderPtr = loadedPtrFor(leaderKey);
            if (package(leader.mState.mPackage) && !leaderPtr.isEmpty() && cellKey(leaderPtr) == cellKey(actor)
                && !leaderPtr.getClass().getCreatureStats(leaderPtr).isDead())
                return true;
        }
        return false;
    }

    void OblivionAiService::clearCombatRoute(const MWWorld::Ptr& actor)
    {
        requireMutableRuntime();
        const auto found = mActors.find(actorKey(actor));
        if (found == mActors.end()) return;
        found->second.mCombatRoute = {};
    }

    void OblivionAiService::approachCombatTarget(
        const MWWorld::Ptr& actor, const MWWorld::Ptr& target, float duration)
    {
        approachResidentTarget(actor, target, duration, false);
    }

    void OblivionAiService::retreatFromCombatTarget(
        const MWWorld::Ptr& actor, const MWWorld::Ptr& target, float duration)
    {
        approachResidentTarget(actor, target, duration, false, true);
    }

    void OblivionAiService::approachResidentTarget(
        const MWWorld::Ptr& actor, const MWWorld::Ptr& target, float duration, bool escort, bool retreat)
    {
        requireMutableRuntime();
        if (!std::isfinite(duration) || duration < 0.f)
            throw std::invalid_argument("invalid native combat navigation interval");
        stopMovement(actor);
        if (!handles(actor) || target.isEmpty() || !actor.isInCell() || !target.isInCell()) return;
        auto& live = ensure(actor);
        const bool greeting = !escort && !retreat && live.mState.mPackageType == ESM4::AIPackageType::Ambush
            && live.mState.mPhase == ESM4::PackagePhase::ReadyForM15Combat
            && !MWWorld::Game::hasCombatController(mWorld, live.mState.mActor).value_or(false);
        const auto* combat = MWMechanics::combatService(mWorld);
        const bool assumeReachable = !greeting && !escort && !retreat && combat && combat->allReachable();
        auto& navigation = greeting ? live.mGreetingRoute : (escort ? live.mEscortRoute : live.mCombatRoute);
        const bool sameCell = actor.getCell() == target.getCell();
        if (!sameCell && (!actor.getCell()->isExterior()
                || !target.getCell()->isExterior()
                || actor.getCell()->getCell()->getWorldSpace() != target.getCell()->getCell()->getWorldSpace()))
        {
            navigation = TargetRoute{};
            return;
        }
        const auto position = actor.getRefData().getPosition().asVec3();
        auto destination = target.getRefData().getPosition().asVec3();
        if (retreat)
        {
            auto away = position - destination;
            away.z() = 0.f;
            if (away.normalize() == 0.f)
            {
                const float yaw = target.getRefData().getPosition().rot[2];
                away.set(std::sin(yaw), std::cos(yaw), 0.f);
            }
            destination = position + away * 512.f;
        }
        const auto* authoredPackage = package(live.mState.mPackage);
        const auto packageFlags = authoredPackage ? authoredPackage->mPackageFlags : ESM4::PackageFlags{};
        const bool visibleBelow = !retreat && destination.z() < position.z() - 64.f
            && packageFlags.has(ESM4::PackageFlag::AllowFalls) && mWorld.getLOS(actor, target);
        const bool continuingDescent = navigation.mCursor >= navigation.mPoints.size()
            && oblivionResidentTargetStep(navigation.mPoints, navigation.mCursor,
                position, destination, packageFlags, visibleBelow).has_value();
        navigation.mRepath = std::max(0.f, navigation.mRepath - duration);
        const bool repath = oblivionResidentTargetNeedsRepath(navigation.mTarget, actorKey(target),
            navigation.mCell, cellKey(actor), navigation.mDestination, destination,
            navigation.mRepath, continuingDescent);
        if (mEventStream && !escort && packageFlags.has(ESM4::PackageFlag::AllowFalls)
            && destination.z() < position.z() - 64.f)
            logEvent("combat-descent", live, "visible=" + std::to_string(visibleBelow)
                + " repath=" + std::to_string(repath) + " cursor=" + std::to_string(navigation.mCursor)
                + " points=" + std::to_string(navigation.mPoints.size()));
        if (repath)
        {
            std::vector<osg::Vec3f> route;
            auto* navigator = mWorld.getNavigator();
            DetourNavigator::Flags flags = DetourNavigator::Flag_none;
            if (actor.getClass().canWalk(actor) && actor.getClass().getWalkSpeed(actor) > 0.f)
                flags |= DetourNavigator::Flag_walk | DetourNavigator::Flag_usePathgrid;
            if (actor.getClass().canSwim(actor) && actor.getClass().getSwimSpeed(actor) > 0.f)
                flags |= DetourNavigator::Flag_swim;
            // Door areas remain part of a walking NPC's route even after
            // the physical door opens. This does not unlock or bypass it.
            if (actor.getType() == ESM::REC_NPC_4 && (flags & DetourNavigator::Flag_walk))
                flags |= DetourNavigator::Flag_openDoor;
            if (navigator && flags != DetourNavigator::Flag_none)
            {
                const auto status = DetourNavigator::findPath(*navigator, mWorld.getPathfindingAgentBounds(actor),
                    position, destination, flags, DetourNavigator::AreaCosts{}, 16.f, {},
                    std::back_inserter(route));
                // A valid prefix still brings the actor toward the target.
                // Replanning continues as navigation tiles/doors change.
                if (status != DetourNavigator::Status::Success && status != DetourNavigator::Status::PartialPath)
                    route.clear();
            }
            // The battle script suppresses reachability probes. Keep useful navmesh
            // paths, and let an actor approach directly when the mesh has no path.
            if (assumeReachable && route.empty())
                route.push_back(destination);
            const bool exteriorCombat = !escort && !greeting && !retreat && actor.getCell()->isExterior();
            // Recast can choose the wrong side of a ridge or end its route
            // against scenery there. Follow linked native exterior waypoints
            // when the mesh falls short or the approach crosses a steep slope.
            const bool useExteriorPathgrid = exteriorCombat && (route.empty()
                || (route.back() - destination).length2() > 64.f * 64.f
                || std::abs(position.z() - destination.z()) > sVerticalSeparation);
            bool linkedExterior = false;
            if (!assumeReachable && !escort && (!greeting || route.empty()) && (sameCell || useExteriorPathgrid))
            {
                // A mesh projection onto another floor can look shorter than the
                // authored route around a ledge, while leaving melee out of reach.
                const bool differentFloor = !route.empty() && std::abs(route.back().z() - destination.z()) >= 64.f;
                const auto comparison = differentFloor || useExteriorPathgrid
                    ? std::span<const osg::Vec3f>{} : std::span<const osg::Vec3f>{route};
                std::function<bool(const ESM::FormKey&)> inExteriorWorld;
                std::function<std::vector<ESM::FormKey>(const osg::Vec3f&, float)> nearbyExteriorCells;
                if (useExteriorPathgrid)
                {
                    const auto worldspace = actor.getCell()->getCell()->getWorldSpace();
                    inExteriorWorld = [this, worldspace](const ESM::FormKey& key) {
                        const auto* cell = mWorld.getStore().search<ESM4::Cell>(key);
                        return cell && cell->isExterior() && cell->mParent == worldspace;
                    };
                    nearbyExteriorCells = [this, worldspace](const osg::Vec3f& point, float radius) {
                        const auto first = ESM::positionToExteriorCellLocation(
                            point.x() - radius, point.y() - radius, worldspace);
                        const auto last = ESM::positionToExteriorCellLocation(
                            point.x() + radius, point.y() + radius, worldspace);
                        std::vector<ESM::FormKey> result;
                        const auto& cells = mWorld.getStore().get<ESM4::Cell>();
                        for (int x = first.mX; x <= last.mX; ++x)
                            for (int y = first.mY; y <= last.mY; ++y)
                                if (const auto* cell = cells.searchExterior({x, y, worldspace}))
                                    result.push_back(cell->mFormKey);
                        return result;
                    };
                }
                if (auto authored = shorterOblivionPathgridApproach(
                        MWWorld::gamePathgrids(mWorld.getStore()), cellKey(actor),
                        position, destination, comparison,
                        useExteriorPathgrid ? cellKey(target) : ESM::FormKey{}, inExteriorWorld, nearbyExteriorCells))
                {
                    route = std::move(*authored);
                    linkedExterior = useExteriorPathgrid;
                    logEvent("target-route", live, std::string(useExteriorPathgrid ? "combat authored-exterior nodes="
                            : differentFloor ? "combat authored-floor-route nodes=" : "combat authored-shorter nodes=")
                        + std::to_string(route.size()));
                }
            }
            const auto cursor = navigation.mTarget == actorKey(target)
                ? oblivionTargetRouteCursor(navigation.mPoints, navigation.mCursor, route,
                    navigation.mCell == cellKey(actor), linkedExterior)
                : 0;
            navigation.mPoints.swap(route);
            navigation.mCursor = cursor;
            navigation.mTarget = actorKey(target);
            navigation.mCell = cellKey(actor);
            navigation.mDestination = destination;
            navigation.mRepath = greeting && !navigation.mPoints.empty() ? 3.f : .25f;
        }
        // Use a smaller tolerance than escort travel: its 64-unit arrival
        // radius can leave an unarmed fighter outside actual contact reach.
        while (navigation.mCursor < navigation.mPoints.size())
        {
            const auto delta = position - navigation.mPoints[navigation.mCursor];
            if (delta.x() * delta.x() + delta.y() * delta.y() >= 16.f * 16.f || std::abs(delta.z()) >= 64.f)
                break;
            ++navigation.mCursor;
        }
        if (const auto next = oblivionResidentTargetStep(navigation.mPoints, navigation.mCursor,
                position, destination, packageFlags, visibleBelow))
        {
            faceAndMove(actor, *next, true);
            if (!escort && !greeting && actor.getType() == ESM::REC_NPC_4)
            {
                // Combat owns its route independently of the interrupted package.
                // A pursuer with passage rights can open a blocking leaf on this route.
                if (repath && MWWorld::Game::physics(mWorld))
                {
                    const osg::Vec3f& ahead
                        = distanceSquared(position, destination) < sDoorLookAheadDistance * sDoorLookAheadDistance
                        ? destination
                        : *next;
                    const auto door = findBlockingOblivionDoor(
                        actor, *MWWorld::Game::physics(mWorld), ahead, sDoorLookAheadDistance, {});
                    if (!door.isEmpty())
                    {
                        const auto pose = MWWorld::oblivionAnimatedDoorState(mWorld, door);
                        const bool closed = pose ? *pose == 3
                            : door.getRefData().getPosition().rot[2] == door.getCellRef().getPosition().rot[2];
                        bool locked = false;
                        if (closed && canUseDoor(actor, live, actorKey(door), locked))
                        {
                            mWorld.activateDoor(door, MWWorld::DoorState::Opening);
                            logEvent("combat-door", live, "door=" + actorKey(door).serialize());
                        }
                    }
                }
                if (combat && combat->noAvoidance())
                {
                    navigation.mObstacle.clear();
                    return;
                }
                navigation.mObstacle.update(actor, *next, duration, MWWorld::MovementDirectionFlag_Forward
                    | MWWorld::MovementDirectionFlag_Right | MWWorld::MovementDirectionFlag_Left
                    | MWWorld::MovementDirectionFlag_Back);
                if (navigation.mObstacle.isEvading())
                    navigation.mObstacle.takeEvasiveAction(actor.getClass().getMovementSettings(actor));
            }
        }
    }

    void OblivionAiService::faceAndMove(const MWWorld::Ptr& actor, const osg::Vec3f& destination, bool run, bool sneak) const
    {
        const osg::Vec3f position = actor.getRefData().getPosition().asVec3();
        const float desired = std::atan2(destination.x() - position.x(), destination.y() - position.y());
        // Steering must update orientation as well as local translation. In
        // particular, a point behind the actor has no forward component and
        // cannot be reached by strafing indefinitely at the authored yaw.
        static_cast<void>(zTurn(actor, desired));
        const float yaw = actor.getRefData().getPosition().rot[2];
        const float relative = wrapAngle(desired - yaw);
        Movement& movement = actor.getClass().getMovementSettings(actor);
        movement.mPosition[0] = std::sin(relative);
        movement.mPosition[1] = std::max(std::cos(relative), 0.f);
        movement.mPosition[2] = 0.f;
        CreatureStats& stats = actor.getClass().getCreatureStats(actor);
        stats.setMovementFlag(CreatureStats::Flag_Run, run);
        stats.setMovementFlag(CreatureStats::Flag_Sneak, sneak);
    }

    bool OblivionAiService::transitionPackage(const MWWorld::Ptr& actor, LiveActor& live,
        const ESM4::PackagePhaseInput& input)
    {
        const ESM4::PackagePhase oldPhase = live.mState.mPhase;
        ESM4::PackagePhaseState phase = toPhaseState(live.mState, package(live.mState.mPackage));
        const ESM4::PackagePhaseTransition transition = ESM4::advancePackagePhase(phase, input);
        if (oldPhase == ESM4::PackagePhase::Path && transition.mTo != oldPhase)
            live.mFollowObstacle.clear();
        fromPhaseState(live.mState, phase);
        if (transition.mFrom != ESM4::PackagePhase::Complete && transition.mTo == ESM4::PackagePhase::Complete)
            recordDailyCompletion(live);
        mPendingPackageDone.record(transition.mFrom, transition.mTo, live.mState.mActor, live.mState.mPackage);
        if (transition.mFrom == ESM4::PackagePhase::Arrive
            && (transition.mTo == ESM4::PackagePhase::Act || transition.mTo == ESM4::PackagePhase::Wait
                || transition.mTo == ESM4::PackagePhase::ReadyForM15Combat))
            applyPackageDoorPolicy(live, DoorPolicyEvent::Location);
        if (transition.mFrom != ESM4::PackagePhase::Complete && transition.mTo == ESM4::PackagePhase::Complete)
            applyPackageDoorPolicy(live, DoorPolicyEvent::End);
        if (oldPhase == ESM4::PackagePhase::Door && live.mState.mPhase != oldPhase)
            live.mState.mDoorAnimationStarted = false;
        if (transition.mFrom != transition.mTo)
            logTransition(live, oldPhase, transition.mReason);
        if (live.mState.mPhase == ESM4::PackagePhase::Interrupted)
        {
            stopMovement(actor);
            live.mRoute.clear();
            live.mContinuousRoute.clear();
            live.mRouteCursor = 0;
            live.mContinuousRouteCursor = 0;
            live.mForeignRouteTarget.reset();
            live.mRouteDoor.reset();
            live.mDestination.reset();
            // Reservations are intent, not side effects.  Releasing them on
            // every interruption prevents an obsolete Eat/UseItemAt item
            // from being committed after a package reevaluation.
            live.mState.mActionReserved = false;
            live.mState.mActionItem = {};
            live.mState.mActionTimer = 0.f;
        }
        return transition.mFrom != transition.mTo;
    }

    void OblivionAiService::logTransition(const LiveActor& live, ESM4::PackagePhase oldPhase,
        std::string_view reason) const
    {
        Log(Debug::Verbose) << "ai actor=" << live.mState.mActor.serialize() << " package="
                            << live.mState.mPackage.serialize() << " phase="
                            << static_cast<unsigned>(oldPhase) << "->" << static_cast<unsigned>(live.mState.mPhase)
                            << " reason=" << reason;
        if (mEventStream)
        {
            mEventStream << "{\"event\":\"phase\",\"actor\":"
                         << jsonQuote(live.mState.mActor.serialize()) << ",\"package\":"
                         << jsonQuote(live.mState.mPackage.serialize()) << ",\"from\":"
                         << static_cast<unsigned>(oldPhase) << ",\"to\":"
                         << static_cast<unsigned>(live.mState.mPhase) << ",\"tier\":"
                         << static_cast<unsigned>(live.mState.mTier) << ",\"reason\":" << jsonQuote(reason)
                         << ",\"game_hour\":" << std::setprecision(9) << now().mHour << "}\n";
            mEventStream.flush();
        }
    }

    void OblivionAiService::logEvent(std::string_view event, const LiveActor& live, std::string_view reason) const
    {
        if (!mEventStream)
            return;

        const bool diagnostic = event == "route-blocked" || event == "door-failure"
            || event == "action-commit-failed" || event == "low-process-reconcile-failed"
            || event == "fast-forward-bounded" || event == "combat-descent";
        std::uint64_t diagnosticCount = 0;
        if (diagnostic)
        {
            const std::string key = std::string(event) + "|actor=" + live.mState.mActor.serialize()
                + "|reason=" + std::string(reason);
            const std::uint64_t count = diagnosticCount = ++mDiagnosticCounters[key];
            // Preserve the first observations and exponentially spaced
            // repeats in the event stream. Resets and destruction emit the exact
            // aggregate count, so a persistent obstruction is observable
            // without flooding a long-running save.
            if (count > 1 && (count & (count - 1)) != 0 && count % 32 != 0)
                return;
        }
        mEventStream << "{\"event\":" << jsonQuote(event) << ",\"actor\":"
                     << jsonQuote(live.mState.mActor.serialize()) << ",\"package\":"
                     << jsonQuote(live.mState.mPackage.serialize()) << ",\"phase\":"
                     << static_cast<unsigned>(live.mState.mPhase) << ",\"tier\":"
                     << static_cast<unsigned>(live.mState.mTier) << ",\"reason\":" << jsonQuote(reason)
                     << ",\"game_hour\":" << std::setprecision(9) << now().mHour;
        if (diagnostic)
            mEventStream << ",\"diagnostic_count\":" << diagnosticCount;
        mEventStream << "}\n";
        mEventStream.flush();
    }

    void OblivionAiService::reportPhysicalDoorTransition(const LiveActor& initiator,
        const ESM::FormKey& door, const ESM::FormKey& cell, std::string_view reason) const
    {
        logEvent("door-transition", initiator, reason);
        for (const auto& [_, observer] : mActors)
        {
            if (!observesOblivionPhysicalDoorTransition(
                    observer.mState, initiator.mState.mActor, cell))
                continue;
            logEvent("door-transition", observer,
                "door=" + door.serialize() + " observed=true initiator="
                    + initiator.mState.mActor.serialize());
        }
    }

    bool OblivionAiService::updateNpcGreeting(const MWWorld::Ptr& actor, LiveActor& live, float duration)
    {
        const auto phase = live.mState.mPhase;
        const bool find = live.mState.mPackageType == ESM4::AIPackageType::Find;
        if (actor.getType() != ESM::REC_NPC_4
            || (!find && phase != ESM4::PackagePhase::ReadyForM15Combat
                && phase != ESM4::PackagePhase::Path && !live.mConversation)
            || ESM4::runtimeReferenceKey(live.mState.mTarget) == ESM::FormKey::dynamic("player", 1))
            return false;
        const auto target = loadedPtrFor(live.mState.mTarget);
        const auto* current = package(live.mState.mPackage);
        auto* scripts = MWWorld::scriptHost(mWorld);
        if (!scripts || !current || target.isEmpty() || target == actor || target.getType() != ESM::REC_NPC_4
            || !target.isInCell() || !target.getRefData().isEnabled() || target.getClass().getCreatureStats(target).isDead()
            || actor.getCell()->getCell()->getWorldSpace() != target.getCell()->getCell()->getWorldSpace()
            || MWWorld::Game::hasCombatController(mWorld, live.mState.mActor).value_or(false))
            return false;
        auto speaker = actor;
        auto listener = target;
        std::optional<ESM::FormKey> next;
        if (live.mConversation)
        {
            stopMovement(actor);
            live.mState.mActionTimer = std::max(0.f, live.mState.mActionTimer - duration);
            if (live.mState.mActionTimer > 0.f) return true;
            if (live.mConversation->mTargetSpeaking) std::swap(speaker, listener);
            if (live.mConversation->mTurns < 64)
                next = scripts->nextConversationInfo(live.mConversation->mInfo, speaker, listener);
        }
        else if (!find)
        {
            // An ambush watches an area, not just the last navmesh waypoint.
            // A target entering the watch area can be met during the approach to the post.
            if (phase == ESM4::PackagePhase::Path
                && (!live.mDestination || current->mLocationData.mRadius <= 0
                    || (actor.getRefData().getPosition().asVec3() - *live.mDestination).length() > current->mLocationData.mRadius))
                return false;
            const auto fight = oblivionFightScore(mWorld, actor, target);
            if (!fight || *fight > 0) return false;
            const auto targetPosition = target.getRefData().getPosition().asVec3();
            // The ambush location bounds the area in which the target is approached.
            if (!oblivionAmbushGreetingInRange(targetPosition, live.mDestination, current->mLocationData.mRadius))
                return false;
            const auto delta = targetPosition - actor.getRefData().getPosition().asVec3();
            if (phase == ESM4::PackagePhase::Path)
            {
                setPhase(live, ESM4::PackagePhase::ReadyForM15Combat);
                live.mState.mBoundary = ESM4::PhaseBoundary::ReadyForM15Combat;
            }
            const float range = std::max(1.f, static_cast<float>(current->mTargetData.mDistance));
            if (delta.length2() > range * range || !getLOS(actor, target))
            {
                if (!live.mState.mDoor.isNull() || requestBlockingDoor(actor, live, target.getRefData().getPosition().asVec3()))
                {
                    stopMovement(actor);
                    live.mPendingDoor = live.mState.mDoorCooldown <= 0.f;
                    return true;
                }
                approachCombatTarget(actor, target, duration);
                actor.getClass().getCreatureStats(actor).setMovementFlag(CreatureStats::Flag_Run,
                    shouldRunPackage(live, current, actor.getRefData().getPosition().asVec3()));
                return true;
            }
            clearCombatRoute(actor);
            stopMovement(actor);
            if (!zTurn(actor, std::atan2(delta.x(), delta.y()), osg::DegreesToRadians(5.f))) return true;
        }
        if (!live.mConversation)
            if (const auto hello = mWorld.getStore().findEsm4FormKey("HELLO"))
                next = scripts->selectNativeDialogueInfo(*hello, actor, target);
        if (!next)
        {
            if (find)
            {
                live.mConversation.reset();
                transitionPackage(actor, live,
                    {0.f, true, true, true, false, true, false, false, true, false, false, true});
                return true;
            }
            setPhase(live, ESM4::PackagePhase::Complete);
            live.mState.mBoundary = ESM4::PhaseBoundary::None;
            return true;
        }
        if (!find)
        {
            setPhase(live, ESM4::PackagePhase::ReadyForDialogue);
            live.mState.mBoundary = ESM4::PhaseBoundary::ReadyForDialogue;
        }
        const auto turns = live.mConversation ? live.mConversation->mTurns + 1 : 1;
        live.mConversation = LiveActor::Conversation{ *next, speaker == target, turns };
        const auto owner = live.mState.mActor;
        const auto seconds = scripts->playPackageDialogue(*next, speaker, listener);
        // A result can remove the actor or replace its package during playback.
        if (auto found = mActors.find(owner); found != mActors.end() && found->second.mConversation
            && found->second.mConversation->mInfo == *next && found->second.mConversation->mTurns == turns)
            found->second.mState.mActionTimer = static_cast<float>(seconds);
        return true;
    }

    bool OblivionAiService::updateDialogueApproach(const MWWorld::Ptr& actor, LiveActor& live)
    {
        const ESM::FormKey playerKey = ESM::FormKey::dynamic("player", 1);
        const MWWorld::Ptr player = mWorld.getPlayerPtr();
        const bool ready = live.mState.mPhase == ESM4::PackagePhase::ReadyForDialogue;
        // A dialogue result can make another package eligible. A Wander
        // greeting can keep the actor facing the player after the menu closes,
        // so it must check for that replacement before holding its position.
        const bool find = live.mState.mPackageType == ESM4::AIPackageType::Find;
        const bool reconsiderWander = ready && live.mState.mPackageType == ESM4::AIPackageType::Wander
            && live.mSelectionCheckTimer <= 0.f
            && canReevaluateAfterStage(live.mState, package(live.mState.mPackage));
        if (ready && (live.mState.mPackageType == ESM4::AIPackageType::Ambush || find || reconsiderWander)
            && ESM4::runtimeReferenceKey(live.mState.mTarget) == playerKey)
        {
            // Further fixed steps in the frame that opened dialogue can run
            // before the world pauses. Keep the package until the menu closes.
            const auto* windows = static_cast<MWBase::WindowManager*>(MWBase::Environment::get().getWindowManager());
            if (windows && windows->containsMode(MWGui::GM_Dialogue))
            {
                stopMovement(actor);
                return true;
            }
            const auto previous = live.mState.mPackage;
            if (find)
                transitionPackage(actor, live, { .mActionCompleted = true });
            select(actor, live, false);
            if (live.mState.mPackage != previous || find)
                return true;
        }
        const bool eligiblePackage = live.mState.mPackageType == ESM4::AIPackageType::Unknown
            || live.mState.mPackageType == ESM4::AIPackageType::Wander;
        if (!actor.getClass().isNpc() || player.isEmpty() || !eligiblePackage
            || live.mState.mActionReserved || live.mState.mBoundary == ESM4::PhaseBoundary::ReadyForM15Combat
            || live.mState.mBoundary == ESM4::PhaseBoundary::WaitingForM16Action)
        {
            if (ready)
            {
                setPhase(live, ESM4::PackagePhase::Wait);
                live.mState.mBoundary = ESM4::PhaseBoundary::None;
                if (live.mState.mTarget == playerKey)
                    live.mState.mTarget = {};
                logEvent("dialogue-resume", live, "ineligible");
            }
            return false;
        }

        // A newly selected wander package needs its destination before a greeting
        // can interrupt it. Otherwise releasing the greeting leaves no route to resume.
        if (live.mState.mPackageType == ESM4::AIPackageType::Wander && !live.mDestination)
            return false;

        const CreatureStats& actorStats = actor.getClass().getCreatureStats(actor);
        const CreatureStats& playerStats = player.getClass().getCreatureStats(player);
        const auto& settings = mWorld.getStore().get<ESM::GameSetting>();
        const int multiplier = settings.find("iGreetDistanceMultiplier")->mValue.getInteger();
        const float resetDistance = settings.find("fGreetDistanceReset")->mValue.getFloat();
        const float helloDistance
            = std::max(0.f, static_cast<float>(actorStats.getAiSetting(AiSetting::Hello).getModified() * multiplier));
        const osg::Vec3f delta = player.getRefData().getPosition().asVec3()
            - actor.getRefData().getPosition().asVec3();
        const float distance = delta.length();
        const bool inRange = distance <= helloDistance;
        const bool visible = inRange && !playerStats.isDead() && !actorStats.isDead() && !actorStats.isParalyzed()
            && !mWorld.isSwimming(actor) && (playerStats.getStance(CreatureStats::Stance_Sneak)
                ? detection(actor, player).mDetected : getLOS(actor, player));
        const bool hasWanderDestination = live.mState.mPackageType == ESM4::AIPackageType::Wander
            && live.mDestination && !live.mDestinationCell.isNull();
        if (ready && (!visible || distance >= resetDistance))
        {
            // A greeting can interrupt a guard on the way to a post in the same room.
            const bool resumeJourney = hasWanderDestination && !oblivionDestinationReached(live.mState.mCell,
                actor.getRefData().getPosition().asVec3(), live.mDestinationCell, *live.mDestination, sArrivalTolerance);
            setPhase(live, resumeJourney ? ESM4::PackagePhase::Path : ESM4::PackagePhase::Wait);
            live.mState.mBoundary = ESM4::PhaseBoundary::None;
            if (live.mState.mTarget == playerKey)
                live.mState.mTarget = {};
            logEvent("dialogue-resume", live, visible ? "distance-reset" : "visibility-lost");
            return false;
        }
        if (!visible)
        {
            if (hasWanderDestination && live.mDestinationCell != live.mState.mCell
                && live.mState.mPhase == ESM4::PackagePhase::Wait)
            {
                setPhase(live, ESM4::PackagePhase::Path);
                logEvent("dialogue-resume", live, "cross-cell-wander");
            }
            return ready;
        }

        if (!ready)
        {
            live.mState.mTarget = playerKey;
            live.mState.mTargetBase = {};
            setPhase(live, ESM4::PackagePhase::ReadyForDialogue);
            live.mState.mBoundary = ESM4::PhaseBoundary::ReadyForDialogue;
            logEvent("dialogue-ready", live, "target=" + playerKey.serialize());
        }
        stopMovement(actor);
        const float desired = std::atan2(delta.x(), delta.y());
        static_cast<void>(zTurn(actor, desired, osg::DegreesToRadians(5.f)));
        return true;
    }

    bool OblivionAiService::executeFixedStep(const MWWorld::Ptr& sourceActor, LiveActor& live, float duration,
        bool highProcess)
    {
        // A previous fixed step may have realized a low-process cell crossing.
        // Resolve the registered Ptr before reading its CellStore again.
        const MWWorld::Ptr registeredActor = loadedPtrFor(live.mState.mActor);
        const MWWorld::Ptr& actor = registeredActor.isEmpty() ? sourceActor : registeredActor;
        if (!highProcess && skipsLowProcess(mWorld.getStore(), live.mState.mBase))
        {
            stopMovement(actor);
            return false;
        }
        if (!live.mIgnoredPhysicalDoor.isNull())
        {
            const MWWorld::Ptr ignoredDoor = loadedPtrFor(live.mIgnoredPhysicalDoor);
            const bool traversingDoor
                = highProcess && (live.mState.mPhase == ESM4::PackagePhase::Path
                    || live.mState.mPhase == ESM4::PackagePhase::Door
                    || (live.mState.mPackageType == ESM4::AIPackageType::Ambush
                        && live.mState.mPhase == ESM4::PackagePhase::ReadyForM15Combat));
            if (!traversingDoor || ignoredDoor.isEmpty()
                || distanceSquared(actor.getRefData().getPosition().asVec3(),
                       ignoredDoor.getRefData().getPosition().asVec3())
                    > sPhysicalDoorReleaseDistance * sPhysicalDoorReleaseDistance)
                releasePhysicalDoorCollision(actor, live);
        }
        if (highProcess && (!live.mHasObservedPosition || live.mState.mTier != ESM4::ProcessTier::High)
            && actor.getType() == ESM::REC_NPC_4 && !actor.getClass().getCreatureStats(actor).isDead())
        {
            if (!live.mAbstractPositionDirty && cellKey(actor) == live.mState.mCell)
            {
                const auto feet = actor.getRefData().getPosition().asVec3();
                const auto clear = clearDiningPosition(actor, live, feet);
                if (clear != feet)
                    mWorld.moveObject(actor, clear);
            }
        }
        const osg::Vec3f observedPosition = actor.getRefData().getPosition().asVec3();
        const bool madeProgress = !live.mHasObservedPosition
            || (observedPosition - live.mLastObservedPosition).length2() > 0.25f;
        const bool observedCellChanged = live.mHasObservedPosition && live.mLastObservedCell != cellKey(actor);
        synchronizeIdentity(live, actor);
        live.mLastObservedPosition = observedPosition;
        live.mLastObservedCell = cellKey(actor);
        live.mHasObservedPosition = true;
        const ESM4::ProcessTier previousTier = live.mState.mTier;
        live.mState.mTier = highProcess ? ESM4::ProcessTier::High : ESM4::ProcessTier::Low;
        if (previousTier != live.mState.mTier)
        {
            std::ostringstream tier;
            tier << "from=" << static_cast<unsigned>(previousTier) << " to="
                 << static_cast<unsigned>(live.mState.mTier);
            logEvent("tier", live, tier.str());
        }
        live.mState.mDoorCooldown = std::max(0.f, live.mState.mDoorCooldown - std::max(0.f, duration));
        live.mSelectionCheckTimer = std::max(0.f, live.mSelectionCheckTimer - std::max(0.f, duration));
        const bool wasMounted = updateMountedAttachment(actor, live, highProcess);
        const bool remainsMounted = wasMounted && !live.mState.mMount.isNull();
        if (!highProcess && live.mAbstractPositionDirty && !remainsMounted
            && live.mState.mPhase != ESM4::PackagePhase::Door)
        {
            // Actors measures the resident transform when assigning its processing tier.
            // Hand back a low-process traveller when the simulated position enters range.
            const auto player = mWorld.getPlayerPtr();
            // Use the near edge of the actor fade band. A path bending back
            // across the outer edge must not alternate tiers every few steps.
            const float range = 0.9f * static_cast<float>(Settings::game().mActorsProcessingRange);
            if (!player.isEmpty() && player.isInCell()
                && distanceSquared(live.mState.mLastValidPosition.asVec3(), player.getRefData().getPosition().asVec3())
                    <= range * range)
            {
                const auto* cell = mWorld.getStore().search<ESM4::Cell>(live.mState.mLastValidCell);
                if (cell && (cell->mFormKey == cellKey(player) || (cell->isExterior() && player.getCell()->isExterior()
                        && cell->mParent == player.getCell()->getCell()->getWorldSpace())))
                    live.mPendingRealization = true;
            }
        }
        if (highProcess && live.mAbstractPositionDirty && !remainsMounted)
        {
            static_cast<void>(reconcileAbstractPosition(actor, live));
            // A cell-crossing realization can replace the Ptr registered by
            // the world. Resume on the next update with that registered Ptr.
            stopMovement(actor);
            return false;
        }
        if (highProcess && previousTier == ESM4::ProcessTier::Low
            && live.mState.mPhase == ESM4::PackagePhase::Path)
        {
            live.mRoute.clear();
            live.mContinuousRoute.clear();
            live.mRouteCursor = 0;
            live.mContinuousRouteCursor = 0;
            live.mContinuousRouteEndCursor.reset();
            live.mForeignRouteTarget.reset();
            live.mRouteDoor.reset();
        }
        if (live.mNeedsSelection)
            select(actor, live);
        if (const auto* scripts = MWWorld::scriptHost(mWorld); scripts
            && (scripts->isUnconscious(live.mState.mActor) || scripts->isActorAiDisabled(live.mState.mActor)))
        {
            stopMovement(actor);
            return false;
        }
        if (live.mState.mRestrained)
        {
            stopMovement(actor);
            ESM4::PackagePhaseState phase = toPhaseState(live.mState);
            phase.mActionTimer += std::max(0.f, duration);
            fromPhaseState(live.mState, phase);
            return false;
        }

        // Escort owns the leader's destination, but also supplies movement
        // for an otherwise stationary NPC recipient. Derive that relationship
        // from the saved package/target graph rather than replacing its package.
        if (highProcess && !remainsMounted && !actor.getClass().getCreatureStats(actor).isDead()
            && !oblivionParalyzed(mWorld, actor)
            && !MWWorld::Game::hasCombatController(mWorld, live.mState.mActor).value_or(false))
        {
            const auto* current = package(live.mState.mPackage);
            if (current && live.mState.mPackageType == ESM4::AIPackageType::Escort)
            {
                const auto recipient = loadedPtrFor(live.mState.mTarget);
                const float range = std::max(64.f, float(current->mTargetData.mDistance));
                if (!recipient.isEmpty() && recipient.getClass().isActor()
                    && !recipient.getClass().getCreatureStats(recipient).isDead()
                    && (recipient == mWorld.getPlayerPtr()
                        ? waitsForEscortedPlayer(live.mState, *current, observedPosition)
                        : cellKey(recipient) == cellKey(actor)
                            && distanceSquared(observedPosition, recipient.getRefData().getPosition().asVec3()) > range * range))
                {
                    stopMovement(actor);
                    return true; // Wait for the escorted actor before advancing or completing.
                }
            }
            if (current && actor.getType() == ESM::REC_NPC_4
                && live.mState.mPackageType == ESM4::AIPackageType::Travel
                && (current->mLocationData.mKind == ESM4::PackageLocationKind::CurrentLocation
                    || live.mState.mPhase == ESM4::PackagePhase::Complete))
            {
                for (const auto& [leaderKey, leader] : mActors)
                {
                    if (leaderKey == live.mState.mActor || leader.mState.mPackageType != ESM4::AIPackageType::Escort
                        || leader.mState.mTarget != live.mState.mActor || leader.mState.mRestrained
                        || leader.mState.mPhase == ESM4::PackagePhase::Complete)
                        continue;
                    const auto leaderPtr = loadedPtrFor(leaderKey);
                    const auto* escort = package(leader.mState.mPackage);
                    if (!escort || leaderPtr.isEmpty() || cellKey(leaderPtr) != cellKey(actor)
                        || leaderPtr.getClass().getCreatureStats(leaderPtr).isDead())
                        continue;
                    if (MWWorld::Game::hasCombatController(mWorld, leaderKey).value_or(false)
                        || leader.mState.mPhase == ESM4::PackagePhase::Stalled
                        || leader.mState.mPhase == ESM4::PackagePhase::Interrupted)
                    {
                        // The escort still owns this relationship while paused.
                        // Falling through would resume the recipient's old
                        // CurrentLocation destination and walk it away from the
                        // encounter. Preserve its package and follower cursor.
                        stopMovement(actor);
                        return true;
                    }
                    // A completed authored Travel can stop just beyond the
                    // leader's waiting radius (notably on the Sanctum stairs).
                    // Catch up without resetting its goal or replaying PackageDone.
                    const float range = std::max(64.f, float(escort->mTargetData.mDistance));
                    // A smaller receiver stop radius leaves room for the leader
                    // to resume without both actors stopping at the same boundary.
                    if (distanceSquared(observedPosition, leaderPtr.getRefData().getPosition().asVec3())
                            <= range * range * .5625f && getLOS(actor, leaderPtr))
                    {
                        stopMovement(actor);
                        live.mEscortRoute = {};
                    }
                    else
                    {
                        approachResidentTarget(actor, leaderPtr, duration, true);
                        actor.getClass().getCreatureStats(actor).setMovementFlag(CreatureStats::Flag_Run, false);
                    }
                    return true;
                }
            }
        }

        live.mEscortRoute = {};

        if (live.mSelectionCheckTimer <= 0.f
            && reevaluateWaitingAmbush(live.mState, package(live.mState.mPackage)))
            select(actor, live, false);

        // Ambush also supplies authored force-greetings (including the
        // Emperor in the prison and Baurus after the final fight). Reuse the
        // native Player fight score to admit friendly greetings, including
        // positive aggression. Hostile acquisition remains the controller's job.
        if (highProcess && live.mState.mPackageType == ESM4::AIPackageType::Ambush
            && live.mState.mPhase == ESM4::PackagePhase::ReadyForM15Combat
            && ESM4::runtimeReferenceKey(live.mState.mTarget) == ESM::FormKey::dynamic("player", 1)
            && actor.getType() == ESM::REC_NPC_4 && MWMechanics::combatService(mWorld)
            && !MWWorld::Game::hasCombatController(mWorld, live.mState.mActor).value_or(false))
        {
            const auto fight = oblivionPlayerFightScore(mWorld, actor);
            auto* windows = static_cast<MWBase::WindowManager*>(MWBase::Environment::get().getWindowManager());
            const auto player = mWorld.getPlayerPtr();
            const auto* current = package(live.mState.mPackage);
            auto& stats = actor.getClass().getCreatureStats(actor);
            if (fight && *fight <= 0 && windows && !windows->isGuiMode() && current && !player.isEmpty()
                && !stats.isDead() && !stats.getKnockedDown() && !stats.isParalyzed()
                && !player.getClass().getCreatureStats(player).isDead())
            {
                const auto playerPosition = player.getRefData().getPosition().asVec3();
                if (!oblivionAmbushGreetingInRange(playerPosition, live.mDestination, current->mLocationData.mRadius))
                {
                    stopMovement(actor);
                    live.mGreetingRoute = {};
                    return true;
                }
                const auto delta = playerPosition - actor.getRefData().getPosition().asVec3();
                // Allow for the space occupied by the two actors at the greeting boundary.
                const float range = std::max(1.f, static_cast<float>(current->mTargetData.mDistance))
                    + mWorld.getHalfExtents(actor).x() + mWorld.getHalfExtents(player).x();
                if (delta.length2() > range * range || !getLOS(actor, player))
                {
                    approachCombatTarget(actor, player, duration);
                    // Greeting movement follows the authored gait rather
                    // than inheriting a fighter's running approach.
                    stats.setMovementFlag(CreatureStats::Flag_Run,
                        shouldRunPackage(live, current, actor.getRefData().getPosition().asVec3()));
                    stats.setMovementFlag(CreatureStats::Flag_Sneak,
                        current->mPackageFlags.has(ESM4::PackageFlag::AlwaysSneak));
                }
                else
                {
                    stopMovement(actor);
                    clearCombatRoute(actor);
                    if (!zTurn(actor, std::atan2(delta.x(), delta.y()), osg::DegreesToRadians(5.f))) return true;
                    // The menu selects its greeting once, using the same
                    // native conditions/history as speech. Preselecting here
                    // would consume a second draw for a randomized greeting.
                    setPhase(live, ESM4::PackagePhase::ReadyForDialogue);
                    live.mState.mBoundary = ESM4::PhaseBoundary::ReadyForDialogue;
                    logEvent("dialogue-ready", live, "nonhostile-ambush");
                    windows->pushGuiMode(MWGui::GM_Dialogue, actor);
                }
                return true;
            }
        }

        if (highProcess && live.mState.mPackageType == ESM4::AIPackageType::Ambush
            && updateNpcGreeting(actor, live, duration))
            return true;
        // A nearby player's greeting otherwise consumes the tick before a
        // quest-stage change can replace the actor's ordinary wander package.
        if (live.mState.mPackageType == ESM4::AIPackageType::Wander && live.mCheckPackageAfterStage
            && live.mSelectionCheckTimer <= 0.f && canReevaluateAfterStage(live.mState, package(live.mState.mPackage)))
            select(actor, live, false);
        if (updateDialogueApproach(actor, live))
            return true;

        // A rider follows the horse's realized transform rather than running a
        // second path controller. Treat a local path as reached once the
        // attachment is valid, but force a clean dismount at a real cell/door
        // boundary so a mounted actor can never cross an unloaded edge by
        // changing only its saved position.
        if (remainsMounted)
        {
            bool foreignBoundary = !live.mDestinationCell.isNull() && live.mDestinationCell != live.mState.mCell;
            if (!foreignBoundary && live.mRouteCursor < live.mRoute.size())
            {
                const ESM4::PathgridGraph* nextGraph
                    = MWWorld::gamePathgrids(mWorld.getStore()).graph(live.mRoute[live.mRouteCursor].mPathgrid);
                foreignBoundary = nextGraph != nullptr && nextGraph->cellKey() != live.mState.mCell;
            }
            if (foreignBoundary || live.mState.mPhase == ESM4::PackagePhase::Door)
            {
                dismountHorse(actor);
            }
            else if (live.mState.mPhase == ESM4::PackagePhase::Path)
            {
                transitionPackage(actor, live,
                    { duration, true, true, true, false, true, false, false, false, false, false, true });
                return true;
            }
        }

        const bool stalledRouteChanged = live.mStalledRouteRetryPending || ((live.mState.mPhase == ESM4::PackagePhase::Stalled
                                             || live.mState.mPhase == ESM4::PackagePhase::Interrupted)
            && !live.mState.mPathgrid.isNull()
            && live.mState.mRouteGeneration
                != MWWorld::gamePathgrids(mWorld.getStore()).generation(live.mState.mPathgrid));
        const bool doorRestored = live.mSelectionCheckTimer <= 0.f && doorInterruptionResolved(live, &actor);
        if (doorRestored)
            logEvent("door-access-restored", live, "door=" + live.mState.mDoor.serialize());
        // Waiting wander is interruptible: a newly eligible authored package
        // (such as the tutorial rats pushing the wall) must not wait a day.
        const auto* waitingPackage = package(live.mState.mPackage);
        if (!doorRestored && live.mSelectionCheckTimer <= 0.f && waitingPackage && isOblivionDoorInterruption(live.mState)
            && live.mState.mPackageType == ESM4::AIPackageType::Follow)
            refreshMovingTargetRoute(live, *waitingPackage, highProcess ? actor : MWWorld::Ptr{});
        const auto* sourceGraph = MWWorld::gamePathgrids(mWorld.getStore()).graph(live.mState.mPathgrid);
        const bool sourceCellChanged = sourceGraph && sourceGraph->cellKey() != live.mState.mCell;
        const bool staleSource = live.mState.mPhase == ESM4::PackagePhase::Stalled && sourceCellChanged;
        // Exhausting the retry budget for one location does not make the
        // leader's next location unreachable. Keep retries bounded while the
        // target is stationary, including after restoring a stalled follower.
        const bool stalledLeaderMoved = !staleSource && highProcess && live.mSelectionCheckTimer <= 0.f && waitingPackage
            && live.mState.mPhase == ESM4::PackagePhase::Stalled
            && live.mState.mPackageType == ESM4::AIPackageType::Follow
            && refreshMovingTargetRoute(live, *waitingPackage, actor);
        const bool followContextChanged = reevaluateFollowContext(waitingPackage)
            && (observedCellChanged || sourceCellChanged);
        const auto* interruptedPackage = package(live.mState.mPackage);
        const auto interruptedFindTarget = highProcess && live.mSelectionCheckTimer <= 0.f
                && live.mState.mPhase == ESM4::PackagePhase::Interrupted
                && interruptedPackage && interruptedPackage->mPackageType == ESM4::AIPackageType::Find
                && interruptedPackage->mTargetData.mKind == ESM4::PackageTargetKind::SpecificReference
                && live.mState.mInterruptionReason == "interrupted"
            ? loadedActivatorFor(live.mState.mTarget) : MWWorld::Ptr{};
        const bool findActionRestored = !interruptedFindTarget.isEmpty()
            && canActivatePlacedObject(mWorld, actor, interruptedFindTarget,
                findTargetRange(*interruptedPackage, interruptedFindTarget));
        const bool useActionRestored = live.mSelectionCheckTimer <= 0.f
            && live.mState.mPhase == ESM4::PackagePhase::Interrupted
            // Older phase transitions replaced the specific action failure
            // with "interrupted". Retry only a now-usable placed target.
            && (live.mState.mInterruptionReason == "action-target-unresolved"
                || live.mState.mInterruptionReason == "interrupted")
            && interruptedPackage && interruptedPackage->mPackageType == ESM4::AIPackageType::UseItemAt
            && ((interruptedPackage->mTargetData.hasReference()
                    && canActivatePlacedObject(mWorld, actor, loadedPtrFor(interruptedPackage->mTargetData.mReferenceKey)))
                || (highProcess && packageSelfWeakness(mWorld.getStore(), *interruptedPackage))
                || canReadPlacedBook(live, *interruptedPackage)
                || (interruptedPackage->mTargetData.isObjectType() && reserveAction(actor, live, *interruptedPackage)));
        const bool mealRestored = highProcess && live.mSelectionCheckTimer <= 0.f
            && live.mState.mPhase == ESM4::PackagePhase::Interrupted && interruptedPackage
            && interruptedPackage->mPackageType == ESM4::AIPackageType::Eat
            && (live.mState.mInterruptionReason == "action-target-unresolved" || live.mState.mInterruptionReason == "interrupted")
            && (!mealItem(mWorld, actor, interruptedPackage->mTargetData.mReferenceKey).isNull()
                || !findMealContainer(actor, live, *interruptedPackage).isEmpty());
        if (followContextChanged || (live.mSelectionCheckTimer <= 0.f
            && (live.mState.mPhase == ESM4::PackagePhase::Interrupted || live.mState.mPhase == ESM4::PackagePhase::Complete
                || (live.mCheckPackageAfterStage && canReevaluateAfterStage(live.mState, waitingPackage))
                || reevaluateStalledPackage(live.mState, waitingPackage)
                || (live.mState.mPhase == ESM4::PackagePhase::Wait && live.mState.mPackage.isNull())
                || stalledRouteChanged || reevaluateWaitingPackage(live, waitingPackage))))
        {
            // A terminal package remains terminal while it is still the
            // selected winner. Retry after an explicit graph change or when
            // access to the interrupted target has returned;
            // schedule and condition reevaluation can still choose a new
            // package without restarting the old one.
            const bool idleWait = live.mState.mPhase == ESM4::PackagePhase::Wait && live.mState.mPackage.isNull();
            const bool restart = !idleWait
                && (stalledRouteChanged || doorRestored || findActionRestored || useActionRestored || mealRestored);
            select(actor, live, restart);
        }
        if ((staleSource || stalledLeaderMoved) && live.mState.mPhase == ESM4::PackagePhase::Stalled)
        {
            // Rebuild from the actor's actual cell to the leader's current
            // position without restarting a still-selected mandatory package.
            live.mRoute.clear();
            live.mContinuousRoute.clear();
            live.mRouteCursor = live.mContinuousRouteCursor = 0;
            live.mContinuousRouteEndCursor.reset();
            live.mForeignRouteTarget.reset();
            live.mRouteDoor.reset();
            live.mState.mPathgrid = {};
            live.mState.mPathNode = 0;
            live.mState.mRepathAttempts = 0;
            live.mState.mNoProgressSeconds = 0.f;
            live.mState.mInterruptionReason.clear();
            setPhase(live, ESM4::PackagePhase::Resolve);
        }

        const ESM4::AIPackage* current = package(live.mState.mPackage);
        if (current == nullptr && live.mScriptPackage)
            current = package(live.mScriptPackage->mKey);
        if (current == nullptr && live.mTransientPackage
            && live.mTransientPackage->mFormKey == live.mState.mPackage)
            current = &*live.mTransientPackage;
        if (current == nullptr)
        {
            stopMovement(actor);
            if (live.mState.mPhase == ESM4::PackagePhase::Wait)
                return false;
            return transitionPackage(actor, live, { duration, true, true, true, false, true, false, false, false,
                false, false, true });
        }

        if (highProcess && current->mPackageFlags.has(ESM4::PackageFlag::WeaponsUnequipped)
            && actor.getType() == ESM::REC_NPC_4)
        {
            auto& stats = actor.getClass().getCreatureStats(actor);
            if (stats.getDrawState() == DrawState::Weapon && !MWWorld::Game::getAlerted(mWorld, live.mState.mActor)
                && !MWWorld::Game::hasCombatController(mWorld, live.mState.mActor).value_or(false))
                stats.setDrawState(DrawState::Nothing);
        }
        if (isPackageWaiting(current->mFormKey))
        {
            stopMovement(actor);
            setPhase(live, ESM4::PackagePhase::Wait);
            live.mState.mInterruptionReason = "package-waiting";
            return true;
        }
        if (live.mState.mInterruptionReason == "package-waiting")
        {
            live.mState.mInterruptionReason.clear();
            setPhase(live, ESM4::PackagePhase::Resolve);
        }

        refreshCreatureGroupTarget(live, *current);

        if (live.mState.mPhase == ESM4::PackagePhase::Select)
        {
            if (current->mPackageType == ESM4::AIPackageType::Ambush)
                live.mPendingArmorEquip = true;
            transitionPackage(actor, live, { duration, true, true, false, false, true, false, false, false, false,
                false, true });
            return true;
        }

        if (live.mState.mPhase == ESM4::PackagePhase::Resolve)
        {
            ESM::FormKey targetKey;
            const std::optional<osg::Vec3f> destination = highProcess
                ? resolveDestination(actor, *current, live, targetKey)
                : resolveUnloadedDestination(*current, live);
            if (!highProcess)
                targetKey = live.mState.mTarget;
            live.mState.mTarget = targetKey;
            live.mDestination = destination;
            if (destination)
            {
                if (live.mDestinationCell.isNull())
                    live.mDestinationCell = live.mState.mCell;
                live.mState.mDestinationCell = live.mDestinationCell;
                live.mState.mDestinationPosition = actor.getRefData().getPosition();
                live.mState.mDestinationPosition.pos[0] = destination->x();
                live.mState.mDestinationPosition.pos[1] = destination->y();
                live.mState.mDestinationPosition.pos[2] = destination->z();
                live.mState.mHasDestination = true;
                const bool route = highProcess ? prepareRoute(actor, live, *destination, live.mDestinationCell)
                                               : prepareUnloadedRoute(live);
                transitionPackage(actor, live,
                    { duration, true, route, false, false, true, false, false, false, false, false, true });
            }
            else
                transitionPackage(actor, live,
                    { duration, false, false, false, false, false, false, false, false, false, false, true });
            return true;
        }

        if (reachedExteriorTravelRadius(mWorld.getStore(), live.mState,
                highProcess ? actor.getRefData().getPosition().asVec3() : live.mState.mLastValidPosition.asVec3(),
                static_cast<float>(current->mLocationData.mRadius)))
        {
            stopMovement(actor);
            live.mState.mInterruptionReason.clear();
            setPhase(live, ESM4::PackagePhase::Path);
            transitionPackage(actor, live,
                { .mElapsedSeconds = duration, .mResolved = true, .mRouteAvailable = true, .mDestinationReached = true });
            return true;
        }
        if (live.mState.mPhase == ESM4::PackagePhase::Path)
        {
            if (!highProcess && waitsForEscortedPlayer(live.mState, *current, live.mState.mLastValidPosition.asVec3()))
                return true;
            // Find's NPC conversation range is the approach endpoint. Walking
            // all the way to the target's feet can pin two moving actors
            // against one another before either package reaches its action.
            if (highProcess && live.mState.mPackageType == ESM4::AIPackageType::Find
                && current->mTargetData.hasReference())
            {
                const auto target = loadedPtrFor(live.mState.mTarget);
                const float range = findTargetRange(*current, target);
                const bool exteriorActivation = actor.getCell()->isExterior()
                    && findsReferenceWithoutFixedLocation(*current);
                const bool usableActivator = canActivatePlacedObject(mWorld, actor, target,
                    exteriorActivation ? range : 0.f, exteriorActivation);
                // A scripted search can reach the outside of a cupboard while its origin
                // remains inside the collision mesh. The package-end result owns the search.
                const bool reachedContainer = current->mTargetData.mDistance == 0 && MWWorld::Game::physics(mWorld)
                    && canReachFindContainer(actor, target, *MWWorld::Game::physics(mWorld), mWorld.getMaxActivationDistance());
                if (reachedContainer || (exteriorActivation && usableActivator) || (!target.isEmpty() && target != actor
                    && (usableActivator || ((target == mWorld.getPlayerPtr() || target.getType() == ESM::REC_NPC_4)
                        && getLOS(actor, target)))
                    && cellKey(actor) == cellKey(target)
                    && ((usableActivator && target.getType() == ESM::REC_DOOR4)
                        || distanceSquared(actor.getRefData().getPosition().asVec3(),
                               target.getRefData().getPosition().asVec3()) <= range * range)))
                {
                    stopMovement(actor);
                    transitionPackage(actor, live,
                        { duration, true, true, true, false, true, false, false, false, false, false, true });
                    return true;
                }
            }
            refreshMovingTargetRoute(live, *current, highProcess ? actor : MWWorld::Ptr{});
            // Retry a coarse path once the final same-cell corridor can be loaded.
            if (highProcess && current->mPackageType == ESM4::AIPackageType::Wander && live.mSelectionCheckTimer <= 0.f
                && live.mDestination && live.mDestinationCell == live.mState.mCell
                && !live.mRoute.empty() && live.mContinuousRoute.empty() && !live.mRouteDoor
                && distanceSquared(observedPosition, *live.mDestination)
                    <= sDoorLookAheadDistance * sDoorLookAheadDistance)
            {
                live.mSelectionCheckTimer = 1.f;
                logEvent("rendezvous-route-refresh", live, "final-approach");
                static_cast<void>(prepareRoute(actor, live, *live.mDestination, live.mDestinationCell));
            }
            if (live.mRoute.empty() && (!highProcess || live.mContinuousRoute.empty()) && live.mDestination)
            {
                // A save stores the stable destination intent, not ephemeral
                // route vectors. Rebuild the route after the cell stores and
                // pathgrid service have been restored.
                const bool prepared = highProcess
                    ? prepareRoute(actor, live, *live.mDestination, live.mDestinationCell)
                    : prepareUnloadedRoute(live);
                if (!prepared)
                {
                    const auto& grids = MWWorld::gamePathgrids(mWorld.getStore());
                    const auto* source = grids.graphForCell(live.mState.mCell);
                    const auto* target = grids.graphForCell(live.mDestinationCell);
                    logEvent("route-preparation-failed", live, live.mLastRouteFailure
                        + " source_cell=" + live.mState.mCell.serialize()
                        + " source_graph=" + (source ? source->pathgridKey().serialize() : "null")
                        + " destination_cell=" + live.mDestinationCell.serialize()
                        + " destination_graph=" + (target ? target->pathgridKey().serialize() : "null"));
                }
            }
            const osg::Vec3f previousLogicalPosition = live.mState.mLastValidPosition.asVec3();
            bool reached = false;
            const bool route = advanceMovement(actor, live, duration, highProcess, reached);
            const bool movementProgress = highProcess ? madeProgress
                : distanceSquared(previousLogicalPosition, live.mState.mLastValidPosition.asVec3()) > 0.01f;
            const bool foreignDestination = !live.mDestinationCell.isNull()
                && live.mDestinationCell != live.mState.mCell;
            const bool door = reached && !live.mState.mDoor.isNull();
            const bool validReached = reached && (!foreignDestination || door);
            const bool validRoute = route && (!foreignDestination || !reached || door);
            if (foreignDestination && !validRoute)
            {
                const std::string reason = door ? "foreign-edge"
                                                 : (live.mLastRouteFailure.empty()
                                                         ? "foreign-edge-without-door"
                                                         : live.mLastRouteFailure);
                logEvent("route-blocked", live, reason);
            }
            if (!validRoute)
                stopMovement(actor);
            transitionPackage(actor, live,
                { duration, true, validRoute, validReached, door, !door, false, false, false, false, false,
                    movementProgress || validReached, validRoute });
            return validRoute;
        }

        stopMovement(actor);
        if (live.mState.mPhase == ESM4::PackagePhase::Door)
        {
            if (live.mState.mDoorCooldown > 0.f)
                return false;
            bool locked = false;
            const bool available = canUseDoor(actor, live, live.mState.mDoor, locked);
            if (!available)
            {
                transitionPackage(actor, live,
                    { duration, true, true, true, true, false, locked, false, false, false, false, true });
                return false;
            }
            live.mPendingDoor = true;
            return true;
        }
        if (live.mState.mPhase == ESM4::PackagePhase::Arrive)
        {
            if (returnsToEditorLocation(*current) && actor.getCellRef().hasContentFile())
                faceHeading(mWorld, actor, actor.getCellRef().getPosition().rot[2]);
            else if (const auto heading = travelMarkerHeading(mWorld.getStore(), *current))
                faceHeading(mWorld, actor, *heading);
            transitionPackage(actor, live,
                { duration, true, true, true, false, true, false, false, false,
                    live.mState.mPackageType == ESM4::AIPackageType::CastMagic, false, true });
            return true;
        }
        if (live.mState.mPhase == ESM4::PackagePhase::Act)
        {
            if (hasDeadFindTarget(mWorld, *current, live.mState.mTarget))
            {
                stopMovement(actor);
                const bool changed = transitionPackage(actor, live, { .mInterrupted = true });
                live.mState.mInterruptionReason = "find-target-dead";
                return changed;
            }
            if (searchesForCreatureGroup(mWorld.getStore(), *current))
            {
                if (refreshMovingTargetRoute(live, *current, highProcess ? actor : MWWorld::Ptr{}))
                    setPhase(live, ESM4::PackagePhase::Path);
                return false;
            }
            if (useIdleAtLocation(*current))
            {
                if (!highProcess) return false;
                if (auto* scripts = MWWorld::scriptHost(mWorld))
                    scripts->playSelectedIdle(actor, std::max(1, current->mTargetData.mDistance));
                transitionPackage(actor, live, { duration, true, true, true, false, true, false,
                    false, true, false, false, true });
                return true;
            }
            if (findsPlayerInCurrentCell(*current))
            {
                // This package waits where it was selected until the player visits.
                // Its dialogue is committed after actor iteration once the player is in reach.
                const auto player = mWorld.getPlayerPtr();
                if (highProcess && !player.isEmpty() && player.isInCell() && cellKey(actor) == cellKey(player))
                {
                    const float range = findTargetRange(*current, player);
                    if (distanceSquared(actor.getRefData().getPosition().asVec3(),
                            player.getRefData().getPosition().asVec3()) > range * range
                        || !getLOS(actor, player))
                        approachCombatTarget(actor, player, duration);
                }
                return false;
            }
            // A Find package targeting a native NPC owns a conversation action.
            // Leave Act persisted until the callback-safe commit pass consumes it.
            if (live.mState.mPackageType == ESM4::AIPackageType::Find
                && current->mTargetData.hasReference())
            {
                const auto target = loadedPtrFor(live.mState.mTarget);
                if ((!target.isEmpty() && target == mWorld.getPlayerPtr()) || packageActivationTarget(target))
                    return false; // Commit after actor iteration, including after restore.
                const bool npcTarget = mWorld.getStore().search<ESM4::ActorCharacter>(live.mState.mTarget) != nullptr;
                if (!highProcess && npcTarget)
                {
                    if (!hasExpiredOffscreenVisit(live, *current))
                        return false;
                }
                else if (!target.isEmpty() && target.getType() == ESM::REC_NPC_4)
                {
                    const float range = findTargetRange(*current, target);
                    if (highProcess)
                    {
                        const auto delta = target.getRefData().getPosition().asVec3()
                            - actor.getRefData().getPosition().asVec3();
                        if (delta.length2() > range * range || !getLOS(actor, target))
                            approachCombatTarget(actor, target, duration);
                        else
                        {
                            stopMovement(actor);
                            zTurn(actor, std::atan2(delta.x(), delta.y()), osg::DegreesToRadians(3.f));
                            zTurn(target, std::atan2(-delta.x(), -delta.y()), osg::DegreesToRadians(3.f));
                        }
                        live.mState.mActionTimer = std::max(0.f, live.mState.mActionTimer - duration);
                    }
                    return false;
                }
            }
            const bool timed = live.mState.mPackageType == ESM4::AIPackageType::Eat
                || live.mState.mPackageType == ESM4::AIPackageType::Sleep
                || (live.mState.mPackageType == ESM4::AIPackageType::UseItemAt && !approachesDisabledActivator(*current));
            if (timed)
            {
                if (!reserveAction(actor, live, *current))
                {
                    live.mState.mInterruptionReason = "action-target-unresolved";
                    transitionPackage(actor, live,
                        { duration, true, true, true, false, true, false, false, false, false, true, false });
                    return false;
                }
                if (live.mState.mActionTimer == 0.f)
                {
                    live.mState.mActionTimer = live.mState.mPackageType == ESM4::AIPackageType::Sleep
                        ? std::max(1.f, live.mState.mDurationRemaining * static_cast<float>(ESM4::SecondsPerGameHour))
                        : 1.f;
                }
            }
            transitionPackage(actor, live,
                { duration, true, true, true, false, true, false, timed, !timed,
                    live.mState.mPackageType == ESM4::AIPackageType::CastMagic, false, true });
            return true;
        }
        if (live.mState.mPhase == ESM4::PackagePhase::Wait)
        {
            // Escort has a fixed authored endpoint; unlike Follow, arrival
            // completes it without waiting for the daily schedule to expire.
            const bool escortArrived = live.mState.mPackageType == ESM4::AIPackageType::Escort
                && live.mDestination && oblivionDestinationReached(live.mState.mCell,
                    highProcess ? actor.getRefData().getPosition().asVec3() : live.mState.mLastValidPosition.asVec3(),
                    live.mDestinationCell, *live.mDestination, sArrivalTolerance,
                    live.mState.mPackageType, travelArrivalRadius(live));
            if (!prepareEscortCompletion(live, *current, escortArrived))
                return true;
            if (escortArrived || followDestinationReached(actor, *current, live, highProcess))
            {
                transitionPackage(actor, live,
                    { duration, true, true, true, false, true, false, false, true, false, false, true });
                return true;
            }
            const bool movingTarget = live.mState.mPackageType == ESM4::AIPackageType::Follow
                || live.mState.mPackageType == ESM4::AIPackageType::Accompany
                || live.mState.mPackageType == ESM4::AIPackageType::Escort
                || live.mState.mPackageType == ESM4::AIPackageType::Pursue || wandersAtReference(*current);
            if (movingTarget
                && live.mState.mDurationRemaining
                    > std::max(0.f, duration) / static_cast<float>(ESM4::SecondsPerGameHour))
            {
                ESM::FormKey refreshedTarget;
                const std::optional<osg::Vec3f> refreshedDestination = highProcess
                    ? resolveDestination(actor, *current, live, refreshedTarget)
                    : resolveUnloadedDestination(*current, live);
                if (!highProcess)
                    refreshedTarget = live.mState.mTarget;
                if (!refreshedDestination)
                {
                    live.mState.mInterruptionReason = "moving-target-unresolved";
                    transitionPackage(actor, live,
                        { duration, true, true, true, false, true, false, false, false, false, true, false });
                    return false;
                }

                live.mState.mTarget = refreshedTarget;
                if (updateOblivionMovingDestination(live.mState, live.mDestinationCell, *refreshedDestination))
                {
                    live.mDestination = refreshedDestination;
                    const ESM4::PackagePhase oldPhase = live.mState.mPhase;
                    live.mRoute.clear();
                    live.mContinuousRoute.clear();
                    live.mRouteCursor = 0;
                    live.mContinuousRouteCursor = 0;
                    live.mForeignRouteTarget.reset();
                    live.mRouteDoor.reset();
                    live.mState.mPathgrid = {};
                    live.mState.mPathNode = 0;
                    live.mState.mDoor = {};
                    live.mState.mRepathAttempts = 0;
                    setPhase(live, ESM4::PackagePhase::Path);
                    if (highProcess)
                        static_cast<void>(prepareRoute(actor, live, *refreshedDestination, live.mDestinationCell));
                    else
                        static_cast<void>(prepareUnloadedRoute(live));
                    logTransition(live, oldPhase, "moving-target-repath");
                    live.mState.mDurationRemaining = std::max(0.f,
                        live.mState.mDurationRemaining
                            - std::max(0.f, duration) / static_cast<float>(ESM4::SecondsPerGameHour));
                    return true;
                }
            }
            bool actionCompleted = false;
            if (live.mState.mActionReserved && live.mState.mActionTimer <= std::max(0.f, duration))
            {
                const bool activation = live.mState.mPackageType == ESM4::AIPackageType::UseItemAt
                    && !loadedActivatorFor(live.mState.mActionItem).isEmpty();
                // Activation callbacks can replace the actor/package graph.
                // Retain the reservation for commitPendingTransitions.
                const bool deferred = activation || hasMealEvent(live);
                actionCompleted = !deferred && completeAction(actor, live);
                if (!deferred && !actionCompleted)
                {
                    live.mState.mInterruptionReason = "action-failed";
                    transitionPackage(actor, live,
                        { duration, true, true, true, false, true, false, false, false, false, true, true });
                    return false;
                }
            }
            transitionPackage(actor, live, { duration, true, true, true, false, true, false, false, actionCompleted,
                false, false, true });
            return true;
        }
        return false;
    }

    void OblivionAiService::update(const MWWorld::Ptr& actor, float duration, bool highProcess)
    {
        requireMutableRuntime();
        if (!handles(actor) || actor == mWorld.getPlayerPtr())
            return;
        if (!std::isfinite(duration))
        {
            Log(Debug::Warning) << "TES4 AI ignored a non-finite update interval for actor "
                                << actorKey(actor).serialize();
            return;
        }
        LiveActor& live = ensure(actor);
        if (actorIncapacitated(MWMechanics::combatService(mWorld), live.mState.mActor, actor))
            return;
        const float elapsed = std::clamp(duration, 0.f, sMaxElapsedSeconds);
        if (MWWorld::isPlayerMagicFollower(mWorld, actor))
        {
            const auto player = mWorld.getPlayerPtr();
            const auto target = MWWorld::Game::getCombatTarget(mWorld, live.mState.mActor);
            if (highProcess && (!target || target->isNull()) && player.isInCell()
                && actor.isInCell() && actor.getCell()->getCell()->getWorldSpace()
                    == player.getCell()->getCell()->getWorldSpace())
            {
                const auto offset = player.getRefData().getPosition().asVec3() - actor.getRefData().getPosition().asVec3();
                if (offset.length2() > 160.f * 160.f)
                    approachResidentTarget(actor, player, elapsed, false);
                else
                    stopMovement(actor);
            }
            return;
        }

        if (highProcess && actor.getType() == ESM::REC_NPC_4
            && (live.mPendingArmorEquip || live.mLastApparelPackage != live.mState.mPackage))
        {
            const auto* selected = package(live.mState.mPackage);
            if (selected && selected->mPackageFlags.has(ESM4::PackageFlag::ArmourUnequipped))
            {
                if (live.mLastApparelPackage != live.mState.mPackage)
                {
                    auto& inventory = actor.getClass().getInventoryStore(actor);
                    for (int slot = 0; slot < MWWorld::InventoryStore::Slots; ++slot)
                    {
                        const auto worn = inventory.getSlot(slot);
                        if (worn == inventory.end())
                            continue;
                        const auto id = MWWorld::OblivionProfileServices::nativeItemId(mWorld.getStore(), worn->getCellRef().getRefId());
                        if (mWorld.getStore().get<ESM4::Armor>().search(id))
                        {
                            inventory.unequipSlot(slot);
                            live.mPendingArmorEquip = true;
                        }
                    }
                    if (live.mPendingArmorEquip)
                        MWWorld::OblivionProfileServices::equipNativeApparel(inventory, mWorld.getStore(),
                            MWWorld::OblivionProfileServices::ApparelMode::ClothingOnly);
                }
            }
            else if (live.mPendingArmorEquip && selected && selected->mPackageType != ESM4::AIPackageType::Sleep)
            {
                MWWorld::OblivionProfileServices::equipNativeApparel(actor.getClass().getInventoryStore(actor),
                    mWorld.getStore(), MWWorld::OblivionProfileServices::ApparelMode::ArmorOnly);
                live.mPendingArmorEquip = false;
            }
            live.mLastApparelPackage = live.mState.mPackage;
        }
        if (!highProcess)
        {
            // Low process is an abstract, fixed 250 ms clock.  It advances
            // route/action timers without driving a render-frame controller;
            // promotion to high process resumes the same stable intent.
            if (live.mNeedsSelection)
                static_cast<void>(executeFixedStep(actor, live, 0.f, false));
            if (!std::isfinite(live.mState.mNextLowProcessTick)
                || live.mState.mNextLowProcessTick < 0.f)
            {
                Log(Debug::Warning) << "TES4 AI recovered an invalid low-process tick for actor "
                                    << live.mState.mActor.serialize();
                live.mState.mNextLowProcessTick = sLowProcessInterval;
            }
            else if (live.mState.mNextLowProcessTick == 0.f)
                live.mState.mNextLowProcessTick = sLowProcessInterval;
            live.mState.mNextLowProcessTick -= elapsed;
            unsigned steps = 0;
            while (live.mState.mNextLowProcessTick <= 0.f && steps < sMaxStepsPerUpdate)
            {
                static_cast<void>(executeFixedStep(actor, live, sLowProcessInterval, false));
                live.mState.mNextLowProcessTick += sLowProcessInterval;
                ++steps;
            }
            if (steps == sMaxStepsPerUpdate && live.mState.mNextLowProcessTick < 0.f)
                live.mState.mNextLowProcessTick = 0.f;
            if (!std::isfinite(live.mState.mNextLowProcessTick)
                || live.mState.mNextLowProcessTick < 0.f)
                live.mState.mNextLowProcessTick = 0.f;
            return;
        }

        live.mState.mNextLowProcessTick = sLowProcessInterval;
        live.mFixedRemainder += elapsed;
        if (elapsed == 0.f && live.mState.mPhase == ESM4::PackagePhase::Select)
            static_cast<void>(executeFixedStep(actor, live, 0.f, highProcess));
        float simulated = 0.f;
        unsigned steps = 0;
        while (live.mFixedRemainder >= sFixedStep && steps < sMaxStepsPerUpdate)
        {
            static_cast<void>(executeFixedStep(actor, live, sFixedStep, highProcess));
            live.mFixedRemainder -= sFixedStep;
            simulated += sFixedStep;
            ++steps;
        }
        if (live.mFixedRemainder > sMaximumFrameCatchup)
        {
            Log(Debug::Warning) << "TES4 AI dropped bounded catch-up time for actor "
                                << live.mState.mActor.serialize();
            live.mFixedRemainder = std::fmod(live.mFixedRemainder, sFixedStep);
        }
        // Scripted Look and voiced SayTo refer to actors across exterior grid seams.
        // Locomotion owns heading while walking. A stationary participant can turn to face the speaker.
        if (simulated > 0 && (live.mState.mPhase == ESM4::PackagePhase::Complete
                || live.mState.mPhase == ESM4::PackagePhase::Wait || live.mState.mPhase == ESM4::PackagePhase::ReadyForDialogue
                || live.mState.mPhase == ESM4::PackagePhase::ReadyForM15Combat)
            && !live.mState.mRestrained && !MWWorld::Game::hasCombatController(mWorld, live.mState.mActor).value_or(false))
            if (const auto* scripts = MWWorld::scriptHost(mWorld))
                if (const auto target = scripts->scriptedLookTarget(actor); target && !target->isEmpty())
                {
                    const auto delta = target->getRefData().getPosition().asVec3() - actor.getRefData().getPosition().asVec3();
                    static_cast<void>(zTurn(actor, std::atan2(delta.x(), delta.y()), osg::DegreesToRadians(3.f)));
                }
    }

    void OblivionAiService::commitPendingTransitions()
    {
        requireMutableRuntime();
        // mActors is ordered by stable key, which makes simultaneous door
        // requests deterministic and keeps this pass independent of the
        // order in which the scene enumerated actors.
        for (auto& [_, live] : mActors)
        {
            if (live.mPendingRealization)
            {
                live.mPendingRealization = false;
                try
                {
                    const MWWorld::Ptr actor = ptrFor(live.mState.mActor);
                    if (!actor.isEmpty() && !actor.mRef->isDeleted() && actor.getCellRef().getCount() > 0
                        && MWWorld::prepareOblivionActorVisibility(mWorld, actor)
                        && !actor.getClass().getCreatureStats(actor).isDead())
                        static_cast<void>(reconcileAbstractPosition(actor, live, true));
                }
                catch (const std::exception& error)
                {
                    Log(Debug::Error) << "TES4 AI realization commit failed for actor "
                                      << live.mState.mActor.serialize() << ": " << error.what();
                }
            }
            if (!live.mPendingDoor)
                continue;
            live.mPendingDoor = false;

            try
            {

                const MWWorld::Ptr actor = ptrFor(live.mState.mActor);
                bool locked = false;
                if (actor.isEmpty() || !canUseDoor(actor, live, live.mState.mDoor, locked))
                {
                    if (!actor.isEmpty())
                        transitionPackage(actor, live,
                            { 0.f, true, true, true, true, false, locked, false, false, false, false, true });
                    continue;
                }

                const ESM::FormKey doorKey = live.mState.mDoor;
                const bool crossingCell = !live.mDestinationCell.isNull()
                    && live.mDestinationCell != live.mState.mCell;
                bool physicalDoor = false;
                bool teleportDoor = false;
                try
                {
                    const MWWorld::Ptr door = ptrFor(doorKey);
                    // Authorization (key, door owner or connected-cell owner)
                    // was checked above. AI traversal preserves the lock; the
                    // ordinary activation path only admits keys, so it cannot
                    // perform an already-authorized owner traversal.
                    if (door.getCellRef().getTeleport())
                    {
                        MWWorld::ActionTeleport(door.getCellRef().getDestCell(),
                            door.getCellRef().getDoorDest(), false).execute(actor, true);
                        teleportDoor = true;
                        logEvent("door-transition", live, "door=" + doorKey.serialize());
                    }
                    else
                    {
                        physicalDoor = true;
                        MWBase::MechanicsManager* mechanics
                            = MWBase::Environment::get().getMechanicsManager();
                        if (live.mState.mDoorAnimationStarted)
                        {
                            if (mechanics->checkAnimationPlaying(door, "open"))
                            {
                                live.mState.mDoorCooldown = 0.1f;
                                continue;
                            }
                        }
                        else if (MWWorld::oblivionAnimatedDoorState(mWorld, door) != 1)
                        {
                            live.mState.mDoorAnimationStarted
                                = mechanics->playAnimationGroup(door, "open", 1, 1, true);
                            if (live.mState.mDoorAnimationStarted)
                            {
                                if (MWWorld::OblivionScriptManager* scripts
                                    = MWWorld::scriptHost(mWorld))
                                    scripts->persistAnimationState(doorKey, "open", 1, true, true);
                                const osg::Vec3f doorPosition = door.getRefData().getPosition().asVec3();
                                reportPhysicalDoorTransition(live, doorKey, cellKey(door),
                                    "door=" + doorKey.serialize() + " animated=true position="
                                        + std::to_string(doorPosition.x()) + ','
                                        + std::to_string(doorPosition.y()) + ','
                                        + std::to_string(doorPosition.z()));
                                live.mState.mDoorCooldown = 0.1f;
                                continue;
                            }

                            const MWWorld::DoorState state = door.getClass().getDoorState(door);
                            const float current = door.getRefData().getPosition().rot[2];
                            const float closed = door.getCellRef().getPosition().rot[2];
                            if (state != MWWorld::DoorState::Idle || current == closed)
                            {
                                if (state != MWWorld::DoorState::Opening)
                                {
                                    mWorld.activateDoor(door, MWWorld::DoorState::Opening);
                                    reportPhysicalDoorTransition(live, doorKey, cellKey(door),
                                        "door=" + doorKey.serialize() + " animated=false");
                                }
                                live.mState.mDoorCooldown = 0.1f;
                                continue;
                            }
                        }
                        if (!live.mPhysicalDoorOpened)
                        {
                            if (!live.mIgnoredPhysicalDoor.isNull()
                                && live.mIgnoredPhysicalDoor != doorKey)
                                releasePhysicalDoorCollision(actor, live);
                            // An animated collision shape already moves its leaf out of the
                            // passage. Keep its fixed sill available to the movement solver.
                            const auto* collision = MWWorld::Game::physics(mWorld)->getObject(door);
                            if (!collision || !collision->isAnimated()
                                || MWWorld::oblivionAnimatedDoorState(mWorld, door) != 1)
                                MWWorld::Game::physics(mWorld)->setIgnoreCollision(actor, door, true);
                            live.mIgnoredPhysicalDoor = doorKey;
                            live.mPhysicalDoorOpened = true;
                            live.mState.mDoorCooldown = 1.f;
                            continue;
                        }
                    }
                }
                catch (const std::exception& error)
                {
                    Log(Debug::Warning) << "TES4 AI door transition failed for actor "
                                        << live.mState.mActor.serialize() << ": " << error.what();
                    logEvent("door-failure", live, "door=" + doorKey.serialize());
                    transitionPackage(actor, live,
                        { 0.f, true, true, true, true, false, false, false, false, false, true, true });
                    continue;
                }

                const MWWorld::Ptr movedActor = ptrFor(live.mState.mActor);
                if (!movedActor.isEmpty())
                    synchronizeIdentity(live, movedActor);
                live.mState.mLastTransitionDoor = doorKey;
                live.mState.mDoorCooldown = 2.f;
                live.mState.mDoorAnimationStarted = false;
                live.mPhysicalDoorOpened = false;
                // A teleport door invalidates the source-cell route. Rebuild from
                // the realized destination cell on the next fixed step instead of
                // interpreting a consumed source route as arrival.
                const MWWorld::Ptr routeActor = movedActor.isEmpty() ? actor : movedActor;
                const bool destinationReached = live.mDestination
                    && oblivionDestinationReached(live.mState.mCell,
                        routeActor.getRefData().getPosition().asVec3(),
                        live.mDestinationCell.isNull() ? live.mState.mCell : live.mDestinationCell,
                        *live.mDestination, sArrivalTolerance, live.mState.mPackageType,
                        travelArrivalRadius(live));
                const bool continueRoute = crossingCell || teleportDoor || live.mRouteCursor < live.mRoute.size()
                    || live.mContinuousRouteCursor < live.mContinuousRoute.size()
                    || (physicalDoor && !destinationReached);
                // A closed gate may have forced a coarse path through the frame.
                // Replan against the open passage if there is no mesh corridor to retain.
                if (crossingCell || teleportDoor || (physicalDoor && live.mContinuousRoute.empty()))
                {
                    live.mRoute.clear();
                    live.mContinuousRoute.clear();
                    live.mRouteCursor = 0;
                    live.mContinuousRouteCursor = 0;
                    live.mContinuousRouteEndCursor.reset();
                    live.mForeignRouteTarget.reset();
                    live.mRouteDoor.reset();
                    live.mState.mPathgrid = {};
                    live.mState.mPathNode = 0;
                    live.mState.mDoor = {};
                }
                else if (physicalDoor)
                {
                    // The continuous route was built with door traversal
                    // enabled. Keep its corridor after the embedded Open
                    // sequence finishes; falling back to the coarse PGRD
                    // node can steer a full-sized actor into the door frame.
                    live.mState.mDoor = {};
                }
                transitionPackage(movedActor.isEmpty() ? actor : movedActor, live,
                    { 0.f, true, true, true, true, true, false, false, true, false, false, true, continueRoute });
            }
            catch (const std::exception& error)
            {
                Log(Debug::Error) << "TES4 AI transition commit failed for actor "
                                  << live.mState.mActor.serialize() << ": " << error.what();
            }
        }
        // Conversation results can change packages or remove actors. Snapshot
        // ready actions, consume each before callbacks, and retain no map reference.
        std::vector<ESM4::RuntimeActorAiState> conversations;
        for (const auto& [_, live] : mActors)
            if (live.mState.mPackageType == ESM4::AIPackageType::Find
                && live.mState.mPhase == ESM4::PackagePhase::Act
                && live.mState.mTier == ESM4::ProcessTier::High && live.mState.mActionTimer <= 0.f)
                conversations.push_back(live.mState);
        for (const auto& expected : conversations)
        {
            const auto found = mActors.find(expected.mActor);
            if (found == mActors.end() || found->second.mState != expected) continue;
            const auto actor = loadedPtrFor(expected.mActor);
            const auto target = loadedPtrFor(expected.mTarget);
            const auto* current = package(expected.mPackage);
            if (!current || !current->mTargetData.hasReference()
                || ESM4::runtimeReferenceKey(current->mTargetData.mReferenceKey) != expected.mTarget
                || actor.isEmpty() || target.isEmpty() || actor == target
                || actor.getType() != ESM::REC_NPC_4
                || (target != mWorld.getPlayerPtr() && target.getType() != ESM::REC_NPC_4)
                || !target.getRefData().isEnabled() || target.getCellRef().getCount() <= 0
                || actor.getClass().getCreatureStats(actor).isDead()
                || target.getClass().getCreatureStats(target).isDead()) continue;
            const float range = findTargetRange(*current, target);
            if (cellKey(actor) != cellKey(target)
                || distanceSquared(actor.getRefData().getPosition().asVec3(),
                       target.getRefData().getPosition().asVec3()) > range * range
                || !mWorld.getScriptsEnabled() || !MWWorld::scriptHost(mWorld)
                || MWWorld::Game::hasCombatController(mWorld, expected.mActor).value_or(false)
                || MWWorld::Game::hasCombatController(mWorld, expected.mTarget).value_or(false)
                || !getLOS(actor, target)) continue;
            if (target == mWorld.getPlayerPtr())
            {
                auto* windows = static_cast<MWBase::WindowManager*>(MWBase::Environment::get().getWindowManager());
                const auto& stats = actor.getClass().getCreatureStats(actor);
                if (!windows || windows->isGuiMode() || stats.getKnockedDown() || stats.isParalyzed()) continue;
                const auto fight = oblivionPlayerFightScore(mWorld, actor);
                if (!fight || *fight > 0) continue;
                auto& live = found->second;
                stopMovement(actor);
                clearCombatRoute(actor);
                const auto delta = target.getRefData().getPosition().asVec3()
                    - actor.getRefData().getPosition().asVec3();
                if (!zTurn(actor, std::atan2(delta.x(), delta.y()), osg::DegreesToRadians(5.f))) continue;
                setPhase(live, ESM4::PackagePhase::ReadyForDialogue);
                live.mState.mBoundary = ESM4::PhaseBoundary::ReadyForDialogue;
                logEvent("dialogue-ready", live, "nonhostile-find");
                windows->pushGuiMode(MWGui::GM_Dialogue, actor);
                continue;
            }
            updateNpcGreeting(actor, found->second, 0.f);
        }
        // Dispatch placed-object actions outside the actor-map iteration.
        // The persisted timed reservation is sufficient to resume before commit.
        std::vector<ESM4::RuntimeActorAiState> activations;
        for (const auto& [_, live] : mActors)
        {
            if (live.mState.mPhase == ESM4::PackagePhase::Wait && live.mState.mActionReserved
                && live.mState.mActionTimer <= 0.f && !live.mState.mActionItem.isNull()
                && (hasMealEvent(live) || (live.mState.mPackageType == ESM4::AIPackageType::UseItemAt
                    && !loadedActivatorFor(live.mState.mActionItem).isEmpty())))
                activations.push_back(live.mState);
            else if (live.mState.mPackageType == ESM4::AIPackageType::Find
                && live.mState.mPhase == ESM4::PackagePhase::Act
                && live.mState.mTier == ESM4::ProcessTier::High
                && !loadedActivatorFor(live.mState.mTarget).isEmpty())
                activations.push_back(live.mState);
        }
        for (const auto& expected : activations)
        {
            const auto found = mActors.find(expected.mActor);
            if (found == mActors.end() || found->second.mState != expected) continue;
            auto& live = found->second;
            const auto actor = loadedPtrFor(expected.mActor);
            if (expected.mPackageType == ESM4::AIPackageType::Eat)
            {
                if (actor.isEmpty())
                    continue;
                const bool consumed = completeAction(actor, live);
                transitionPackage(actor, live, {.mElapsedSeconds = 0.f, .mActionCompleted = consumed, .mInterrupted = !consumed});
                if (consumed)
                    MWWorld::scriptHost(mWorld)->dispatchObjectEvent(expected.mActor, "onactorequip", {}, expected.mActionItem);
                continue;
            }
            const auto actionTarget = expected.mPackageType == ESM4::AIPackageType::Find
                ? expected.mTarget : expected.mActionItem;
            const auto target = loadedPtrFor(actionTarget);
            const auto* current = package(expected.mPackage);
            // A Find can route to an authored stand marker and activate the target from there.
            const float reach = current && expected.mPackageType == ESM4::AIPackageType::Find
                ? findTargetRange(*current, target) : 0.f;
            if (!current || !current->mTargetData.hasReference()
                || current->mTargetData.mReferenceKey != actionTarget
                || !canActivatePlacedObject(mWorld, actor, target, reach,
                    expected.mPackageType == ESM4::AIPackageType::Find && findsReferenceWithoutFixedLocation(*current)))
            {
                live.mState.mInterruptionReason = "activation-target-unavailable";
                transitionPackage(actor, live,
                    {0.f, true, true, true, false, true, false, false, false, false, true, true});
                continue;
            }
            // Consume before dispatch: a callback save or re-entry cannot
            // execute the same reservation a second time.
            live.mState.mActionItem = {};
            transitionPackage(actor, live,
                {0.f, true, true, true, false, true, false, false, true, false, false, true});
            logEvent("action-commit", live, "activator=" + actionTarget.serialize());
            try
            {
                if (!MWWorld::Game::dispatchActivation(mWorld, target, actor))
                    MWWorld::Game::activateReferenceDefault(mWorld, target, actor);
            }
            catch (const std::exception& error)
            {
                Log(Debug::Error) << "TES4 AI activator dispatch failed: " << expected.mActor.serialize()
                    << " target=" << actionTarget.serialize() << ": " << error.what();
            }
            // No actor-map iterator/reference is used after dispatch.
        }
        dispatchPendingPackageDone();
    }

    void OblivionAiService::recordPackageChange(const LiveActor& live, const ESM::FormKey& next)
    {
        const auto& state = live.mState;
        const auto* scripts = MWWorld::scriptHost(mWorld);
        if (!scripts || next == state.mPackage) return;
        if (!state.mPackage.isNull() && scripts->hasActorPackageEvent(state.mActor, state.mBase, "onpackagechange"))
            mPendingPackageDone.mPending.push_back({ state.mActor, state.mPackage, ESM4::PackageEventKind::Change });
        if (!next.isNull() && scripts->hasActorPackageEvent(state.mActor, state.mBase, "onpackagestart"))
            mPendingPackageDone.mPending.push_back({ state.mActor, next, ESM4::PackageEventKind::Start });
    }

    void OblivionAiService::dispatchPendingPackageDone()
    {
        requireMutableRuntime();
        MWWorld::OblivionScriptManager* scripts = MWWorld::scriptHost(mWorld);
        if (scripts == nullptr || !mWorld.getScriptsEnabled())
            return;
        // Work only on the FIFO present on entry. Script callbacks can change
        // packages, move/delete actors or request saves. No actor-map iterator
        // or LiveActor reference may survive a callback. Remove its event
        // before invocation so a callback save retains only outstanding work.
        mPendingPackageDone.dispatch([&](const ESM4::RuntimePackageDoneEvent& event) {
            try
            {
                const auto name = event.mKind == ESM4::PackageEventKind::Done ? "onpackagedone"
                    : event.mKind == ESM4::PackageEventKind::Change ? "onpackagechange" : "onpackagestart";
                const bool handled = scripts->dispatchObjectEvent(event.mActor, name, event.mPackage);
                if (handled)
                    Log(Debug::Info) << "Native AI " << (event.mKind == ESM4::PackageEventKind::Done ? "package done" : name)
                        << ": actor=" << event.mActor.serialize()
                        << " package=" << event.mPackage.serialize();
            }
            catch (const std::exception& error)
            {
                Log(Debug::Error) << "TES4 AI package completion dispatch failed for actor "
                    << event.mActor.serialize() << ": " << error.what();
            }
        });
    }

    void OblivionAiService::fastForward(float gameHours)
    {
        requireMutableRuntime();
        if (!std::isfinite(gameHours) || gameHours < 0.f)
            return;
        const float seconds = gameHours * static_cast<float>(ESM4::SecondsPerGameHour);
        const ESM4::CalendarInstant end = now();
        // Reuse identity lookups only across state-only steps. Inventory
        // actions and resident reconciliation can mutate the saved world, so
        // no index is installed during them and the next step rebuilds it.
        std::optional<OblivionSavedReferenceIndex> references;
        const auto currentReferences = [&]() -> OblivionSavedReferenceIndex* {
            if (mWorld.runtimeStorage()->mSnapshots.mActive)
            {
                const auto& source = mWorld.runtimeStorage()->mSnapshots.mActive->mReferences;
                if (!references || !references->matches(source))
                    references.emplace(std::span<const ESM4::RuntimeReferenceState>(source));
            }
            else
                references.reset();
            return references ? &*references : nullptr;
        };
        const auto executeStep = [&](LiveActor& live, float duration) {
            struct ResetIndex
            {
                OblivionSavedReferenceIndex*& mSlot;
                OblivionSavedReferenceIndex* mPrevious;
                ~ResetIndex() { mSlot = mPrevious; }
            } reset{mLowProcessReferenceIndex, mLowProcessReferenceIndex};
            mLowProcessReferenceIndex = currentReferences();
            executeUnloadedFixedStep(live, duration);
        };
        for (auto& [_, live] : mActors)
        {
            if (skipsLowProcess(mWorld.getStore(), live.mState.mBase))
                continue;
            const MWWorld::Ptr actor = loadedPtrFor(live.mState.mActor);
            if (actorIncapacitated(MWMechanics::combatService(mWorld), live.mState.mActor, actor,
                    mWorld.getStore().search<ESM4::Npc>(live.mState.mBase))
                || !MWWorld::Game::getReferenceEnabled(mWorld, live.mState.mActor, currentReferences()).value_or(false))
                continue;
            if (!actor.isEmpty())
            {
                synchronizeIdentity(live, actor);
                // Compare the next rest hour against this physical placement. A
                // previous hour may have realized a new position while ordinary
                // frame updates were paused.
                live.mLastObservedPosition = actor.getRefData().getPosition().asVec3();
                live.mLastObservedCell = cellKey(actor);
                live.mHasObservedPosition = true;
            }

            // Rest/fast-forward advances native package time from the instant
            // before the jump to the current world clock.  The simulation
            // clock is local to this actor and is never written back to the
            // world's authoritative time manager.
            mSimulationNow = ESM4::calendarAddHours(end, -static_cast<double>(gameHours));
            live.mState.mTier = ESM4::ProcessTier::Low;

            float remaining = seconds;
            bool bootstrap = true;
            std::size_t iterations = 0;
            constexpr std::size_t packageTransitionAllowance = 512;
            const std::size_t iterationLimit
                = static_cast<std::size_t>(std::ceil(seconds / sFastForwardPathSeconds)) + packageTransitionAllowance;
            while (bootstrap || remaining > 0.f)
            {
                if (++iterations > iterationLimit)
                {
                    logEvent("fast-forward-bounded", live, "iteration-limit");
                    break;
                }

                // An unloaded actor can commit a validated paired XTEL edge
                // without waiting for promotion. Resolve a Door phase before
                // consuming the next large fast-forward slice so rest/clock
                // jumps can continue through a multi-cell route. Resident
                // actors still stop at the boundary and use the ordinary
                // activation path when they are promoted/updated.
                if (actor.isEmpty() && live.mState.mPhase == ESM4::PackagePhase::Door)
                {
                    executeStep(live, 0.f);
                    if (live.mState.mPhase == ESM4::PackagePhase::Door)
                    {
                        remaining = 0.f;
                        break;
                    }
                }

                const ESM4::PackagePhase previousPhase = live.mState.mPhase;
                const auto previousPackage = live.mState.mPackage;
                const std::size_t previousRouteCursor = live.mRouteCursor;
                const osg::Vec3f previousPosition = live.mState.mLastValidPosition.asVec3();
                const float previousActionTimer = live.mState.mActionTimer;
                const float previousDuration = live.mState.mDurationRemaining;
                // Choosing a package, resolving its target and acknowledging
                // arrival consume no game hours. Spend the skipped time on
                // travel and actions after these instantaneous transitions.
                const bool transitionOnly = previousPhase == ESM4::PackagePhase::Select
                    || previousPhase == ESM4::PackagePhase::Resolve || previousPhase == ESM4::PackagePhase::Arrive;
                const float step = transitionOnly
                    ? 0.f
                    : std::min(
                          remaining, previousPhase == ESM4::PackagePhase::Path ? sFastForwardPathSeconds : remaining);

                executeStep(live, step);

                // A low-process Eat/UseItemAt reservation becomes commit-ready
                // when its timer reaches zero.  A resident actor can use the
                // normal M13 InventoryStore authority even though movement was
                // simulated through the state-only executor.
                if (!actor.isEmpty() && live.mState.mActionReserved && live.mState.mActionTimer <= 0.f
                    && !live.mState.mActionItem.isNull() && !hasMealEvent(live))
                {
                    if (completeAction(actor, live))
                        live.mState.mActionReserved = false;
                    else
                        logEvent("action-commit-failed", live, "fast-forward-resident-inventory");
                    references.reset();
                }

                if (step > 0.f && previousPackage == live.mState.mPackage)
                {
                    remaining -= step;
                    mSimulationNow = ESM4::calendarAddHours(*mSimulationNow,
                        static_cast<double>(step) / ESM4::SecondsPerGameHour);
                }
                bootstrap = false;

                if (live.mState.mPhase == ESM4::PackagePhase::Door)
                {
                    if (actor.isEmpty())
                    {
                        // The state-only executor can commit this validated
                        // paired XTEL edge. Continue the same jump from the
                        // destination marker instead of leaving a route at
                        // every intermediate door.
                        executeStep(live, 0.f);
                        if (live.mState.mPhase != ESM4::PackagePhase::Door)
                            continue;
                    }
                    // Resident actors retain the door intent for the normal
                    // activation path after promotion. Consuming the rest of
                    // the jump avoids polling an unavailable CellStore action.
                    remaining = 0.f;
                    break;
                }

                const bool changed = previousPhase != live.mState.mPhase
                    || previousRouteCursor != live.mRouteCursor
                    || distanceSquared(previousPosition, live.mState.mLastValidPosition.asVec3()) > 0.01f
                    || previousActionTimer != live.mState.mActionTimer
                    || previousDuration != live.mState.mDurationRemaining;
                if (step == 0.f && !changed)
                    break;
            }

            if (!actor.isEmpty() && live.mAbstractPositionDirty && live.mState.mPhase != ESM4::PackagePhase::Door
                && (live.mDestinationCell.isNull() || live.mDestinationCell == live.mState.mCell))
            {
                static_cast<void>(reconcileAbstractPosition(actor, live));
                references.reset();
            }
            else if (!actor.isEmpty() && !live.mAbstractPositionDirty
                && live.mState.mPhase != ESM4::PackagePhase::Door && !actor.getClass().getCreatureStats(actor).isDead())
            {
                // Also recover saves where the followers are already stationary on the same node.
                const auto feet = actor.getRefData().getPosition().asVec3();
                const auto clear = clearFollowerPosition(actor, live, feet);
                if (clear != feet)
                {
                    synchronizeIdentity(live, mWorld.moveObject(actor, clear));
                    logEvent("follow-arrival-clearance", live, "resting-follower");
                    references.reset();
                }
            }
            mSimulationNow.reset();
        }
        dispatchPendingPackageDone();
    }

    void OblivionAiService::questStageChanged(const ESM::FormKey& quest)
    {
        const auto bases = mQuestPackageBases.find(quest);
        for (auto& [key, live] : mActors)
            if (live.mState.mPackageType == ESM4::AIPackageType::Travel
                || (stageSensitiveAction(live.mState) && bases != mQuestPackageBases.end()
                    && bases->second.contains(live.mState.mBase)))
                live.mCheckPackageAfterStage = true;
    }

    bool OblivionAiService::evaluatePackage(const MWWorld::Ptr& actor)
    {
        requireMutableRuntime();
        if (!handles(actor))
            return false;
        LiveActor& live = ensure(actor);
        if (actorIncapacitated(MWMechanics::combatService(mWorld), live.mState.mActor, actor))
            return true;
        static_cast<void>(select(actor, live, false));
        if (live.mState.mPhase == ESM4::PackagePhase::Stalled
            && live.mState.mInterruptionReason == "bounded-repath-exhausted")
        {
            const auto& service = MWWorld::gamePathgrids(mWorld.getStore());
            if (const auto* graph = service.graphForCell(live.mState.mCell); graph && travelDoorLink(*graph, live.mState))
                live.mStalledRouteRetryPending = true;
        }
        if (live.mState.mPhase == ESM4::PackagePhase::Select)
        {
            // MoveTo followed by EVP can address a citizen outside the active
            // scene. Such an actor can select a package without a physical process.
            const auto* combat = MWMechanics::combatService(mWorld);
            const auto* values = combat ? combat->findActorValues(live.mState.mActor) : nullptr;
            const bool highProcess = values && values->mProcess == ESM4::ActorValueProcess::Active;
            static_cast<void>(executeFixedStep(actor, live, 0.f, highProcess));
        }
        return !live.mState.mPackage.isNull();
    }

    bool OblivionAiService::addScriptPackage(const MWWorld::Ptr& actor, const ESM::FormKey& packageKey)
    {
        requireMutableRuntime();
        if (!handles(actor))
            return false;
        const auto candidate = packageCandidate(packageKey, ESM4::PackageSource::Script);
        if (!candidate)
            throw std::runtime_error("AddScriptPackage target is not a valid native PACK: " + packageKey.serialize());
        LiveActor& live = ensure(actor);
        live.mScriptPackage = *candidate;
        live.mTransientPackage.reset();
        live.mScriptPackage->mListIndex = std::numeric_limits<std::size_t>::max();
        live.mState.mScriptPackage = packageKey;
        setPhase(live, ESM4::PackagePhase::Select);
        live.mNeedsSelection = true;
        static_cast<void>(executeFixedStep(actor, live, 0.f, true));
        return true;
    }

    bool OblivionAiService::removeScriptPackage(const MWWorld::Ptr& actor)
    {
        requireMutableRuntime();
        if (!handles(actor))
            return false;
        LiveActor& live = ensure(actor);
        if (!live.mScriptPackage)
            return false;
        live.mScriptPackage.reset();
        live.mTransientPackage.reset();
        live.mState.mScriptPackage = {};
        // Explicit removal releases even a mandatory override. Keep the old
        // selection until select() runs its normal end/cleanup policy, then
        // resume the actor's authored list without retaining the override.
        static_cast<void>(select(actor, live, true));
        if (live.mState.mPhase == ESM4::PackagePhase::Select)
            static_cast<void>(executeFixedStep(actor, live, 0.f, true));
        return true;
    }

    bool OblivionAiService::isPackageWaiting(const ESM::FormKey& key) const
    {
        const auto* record = package(key);
        if (!record || (record->mPackageType != ESM4::AIPackageType::Follow
                && record->mPackageType != ESM4::AIPackageType::Escort
                && record->mPackageType != ESM4::AIPackageType::Accompany))
            return false;
        if (const auto found = mPackageWaiting.find(key); found != mPackageWaiting.end())
            return found->second;
        return record->mPackageFlags.has(ESM4::PackageFlag::Waiting);
    }

    bool OblivionAiService::setPackageWaiting(
        const MWWorld::Ptr& actor, const ESM::FormKey& key, bool waiting)
    {
        requireMutableRuntime();
        if (!handles(actor)) return false;
        const auto* record = package(key);
        if (!record || (record->mPackageType != ESM4::AIPackageType::Follow
                && record->mPackageType != ESM4::AIPackageType::Escort
                && record->mPackageType != ESM4::AIPackageType::Accompany))
            return false;
        const auto& live = ensure(actor);
        // Native Wait accepts the active base package or script package only.
        // The flag belongs to PACK, so all actors using it observe the change.
        if (live.mState.mPackage != key && live.mState.mScriptPackage != key)
            return false;
        mPackageWaiting.insert_or_assign(key, waiting);
        return true;
    }

    bool OblivionAiService::forceFlee(const MWWorld::Ptr& actor, const ESM::FormKey& threat, float durationHours)
    {
        requireMutableRuntime();
        if (!handles(actor) || threat.isNull() || !std::isfinite(durationHours) || durationHours < 0.f
            || durationHours > static_cast<float>(std::numeric_limits<std::int32_t>::max()))
            return false;
        const float effectiveDuration = std::max(1.f, durationHours);
        LiveActor& live = ensure(actor);
        ESM4::PackageCandidate candidate;
        candidate.mKey = ESM::FormKey::dynamic("force-flee", live.mState.mSelectionGeneration + 1);
        candidate.mType = ESM4::AIPackageType::FleeNotCombat;
        candidate.mSchedule.mStartHour = -1;
        candidate.mSchedule.mDuration = static_cast<std::int32_t>(effectiveDuration);
        ESM4::AIPackage transient;
        transient.mFormKey = candidate.mKey;
        transient.mPackageType = candidate.mType;
        transient.mScheduleData = candidate.mSchedule;
        transient.mTargetData.mKind = ESM4::PackageTargetKind::SpecificReference;
        transient.mTargetData.mReferenceKey = threat;
        live.mTransientPackage = std::move(transient);
        live.mScriptPackage = candidate;
        live.mState.mScriptPackage = candidate.mKey;
        live.mState.mTarget = threat;
        live.mState.mDurationRemaining = effectiveDuration;
        setPhase(live, ESM4::PackagePhase::Select);
        live.mNeedsSelection = true;
        static_cast<void>(executeFixedStep(actor, live, 0.f, true));
        return true;
    }

    bool OblivionAiService::setRestrained(const MWWorld::Ptr& actor, bool restrained)
    {
        requireMutableRuntime();
        if (!handles(actor))
            return false;
        LiveActor& live = ensure(actor);
        live.mState.mRestrained = restrained;
        if (restrained)
            stopMovement(actor);
        return true;
    }

    bool OblivionAiService::isHorse(const MWWorld::ConstPtr& actor) const
    {
        if (actor.isEmpty() || actor.getClass().getType() != ESM::REC_CREA4)
            return false;
        const auto* reference = actor.get<ESM4::Creature>();
        if (reference == nullptr || reference->mBase == nullptr)
            return false;
        return reference->mBase->mData.creatureType == static_cast<std::uint8_t>(MWWorld::OblivionRole::CreatureType::Horse);
    }

    bool OblivionAiService::mountHorse(const MWWorld::Ptr& rider, const MWWorld::Ptr& horse)
    {
        requireMutableRuntime();
        if (!handles(rider) || !handles(horse) || rider == horse || !isHorse(horse)
            || !rider.isInCell() || !horse.isInCell() || cellKey(rider) != cellKey(horse))
            return false;
        const osg::Vec3f separation = rider.getRefData().getPosition().asVec3()
            - horse.getRefData().getPosition().asVec3();
        if (separation.length2() > 256.f * 256.f)
            return false;

        LiveActor& riderState = ensure(rider);
        LiveActor& horseState = ensure(horse);
        if (riderState.mState.mMount == actorKey(horse))
            return true;
        if (!riderState.mState.mMount.isNull() || !riderState.mState.mRider.isNull()
            || !horseState.mState.mRider.isNull())
            return false;
        if (rider.getClass().getCreatureStats(rider).isDead() || horse.getClass().getCreatureStats(horse).isDead()
            || rider.getClass().getCreatureStats(rider).getKnockedDown()
            || horse.getClass().getCreatureStats(horse).getKnockedDown())
            return false;

        const ESM::FormKey riderKey = actorKey(rider);
        const ESM::FormKey horseKey = actorKey(horse);
        riderState.mState.mMount = horseKey;
        riderState.mState.mRider = {};
        riderState.mLastRiddenHorse = horseKey;
        horseState.mState.mRider = riderKey;
        horseState.mState.mMount = {};
        riderState.mRoute.clear();
        riderState.mContinuousRoute.clear();
        riderState.mRouteCursor = 0;
        riderState.mContinuousRouteCursor = 0;
        riderState.mForeignRouteTarget.reset();
        riderState.mRouteDoor.reset();
        riderState.mDestination.reset();
        riderState.mDestinationCell = {};
        riderState.mState.mPathgrid = {};
        riderState.mState.mPathNode = 0;
        riderState.mState.mDoor = {};
        riderState.mState.mLastTransitionDoor = {};
        riderState.mState.mRepathAttempts = 0;
        riderState.mState.mNoProgressSeconds = 0.f;
        riderState.mState.mBoundary = ESM4::PhaseBoundary::None;
        riderState.mState.mActionReserved = false;
        riderState.mState.mActionItem = {};
        riderState.mState.mActionTimer = 0.f;
        riderState.mPendingDoor = false;
        setPhase(riderState, riderState.mState.mPackage.isNull()
            ? ESM4::PackagePhase::Select
            : ESM4::PackagePhase::Resolve);
        riderState.mNeedsSelection = riderState.mState.mPackage.isNull();
        // The mounted view and forward input start along the horse's
        // heading, even when the player approached from the side.
        if (rider == mWorld.getPlayerPtr())
            mWorld.rotateObject(rider, osg::Vec3f(0.f, 0.f, horse.getRefData().getPosition().rot[2]));
        stopMovement(rider);
        logEvent("horse-mount", riderState, "horse=" + horseKey.serialize());
        logEvent("horse-rider", horseState, "rider=" + riderKey.serialize());
        return true;
    }

    bool OblivionAiService::updatePlayerMountedAttachment()
    {
        requireMutableRuntime();
        const auto player = mWorld.getPlayerPtr();
        if (player.isEmpty())
            return false;
        const auto found = mActors.find(actorKey(player));
        if (MWWorld::Game::physics(mWorld) && (found == mActors.end() || found->second.mState.mMount.isNull()))
            MWWorld::Game::physics(mWorld)->setActorMovementSuspended(player, false);
        if (found == mActors.end() || found->second.mState.mMount.isNull()
            || player.getClass().getCreatureStats(player).isDead())
            return false;
        // Check the current player cell before following any horse movement.
        synchronizeIdentity(found->second, player);
        return updateMountedAttachment(player, found->second, true);
    }

    bool OblivionAiService::dismountHorse(const MWWorld::Ptr& rider)
    {
        requireMutableRuntime();
        if (!handles(rider))
            return false;
        LiveActor& riderState = ensure(rider);
        const ESM::FormKey horseKey = riderState.mState.mMount;
        if (horseKey.isNull())
            return false;

        if (MWWorld::Game::physics(mWorld))
            MWWorld::Game::physics(mWorld)->setActorMovementSuspended(rider, false);

        const MWWorld::Ptr horse = ptrFor(horseKey);
        if (!horse.isEmpty() && horse.isInCell() && rider.isInCell() && cellKey(horse) == cellKey(rider))
        {
            const float yaw = horse.getRefData().getPosition().rot[2];
            const osg::Vec3f horsePosition = horse.getRefData().getPosition().asVec3();
            osg::Vec3f dismountPosition
                = horsePosition + osg::Vec3f(-std::sin(yaw) * 96.f, -std::cos(yaw) * 96.f, 0.f);
            try
            {
                // The mounted camera looks forward. Stepping off beside the
                // saddle keeps the horse clear of the reticle. In the stock
                // paddock the player's feet end up 69 units to the left.
                auto* physics = MWWorld::Game::physics(mWorld);
                if (rider == mWorld.getPlayerPtr() && physics)
                {
                    const auto bounds = mWorld.getHalfExtents(rider);
                    const osg::Vec3f padding(0.f, 0.f, 48.f);
                    const osg::Vec3f clearance(0.f, 0.f, 8.f);
                    const osg::Vec3f left(-std::cos(yaw), std::sin(yaw), 0.f);
                    for (const float offset : { 69.f, -69.f })
                    {
                        const auto side = horsePosition + left * offset;
                        const auto floor = physics->castRay(side + padding, side - padding,
                            MWPhysics::CollisionType_HeightMap | MWPhysics::CollisionType_World);
                        if (!floor.mHit || !MWPhysics::isWalkableSlope(floor.mHitNormal))
                            continue;
                        const auto feet = floor.mHitPos + clearance;
                        if (!physics->isActorPlacementClear(rider, horsePosition + clearance, feet, bounds))
                            continue;
                        dismountPosition = feet;
                        break;
                    }
                }
                mWorld.moveObject(rider, rider.getCell(), dismountPosition, true, false);
            }
            catch (const std::exception& error)
            {
                Log(Debug::Warning) << "TES4 AI dismount placement failed for actor " << riderState.mState.mActor
                                    << ": " << error.what();
            }
        }

        if (!horse.isEmpty() && handles(horse))
        {
            LiveActor& horseState = ensure(horse);
            if (horseState.mState.mRider == riderState.mState.mActor)
                horseState.mState.mRider = {};
        }
        else if (auto foundHorse = mActors.find(horseKey); foundHorse != mActors.end()
            && foundHorse->second.mState.mRider == riderState.mState.mActor)
            foundHorse->second.mState.mRider = {};
        riderState.mState.mMount = {};
        riderState.mLastRiddenHorse = horseKey;
        stopMovement(rider);
        logEvent("horse-dismount", riderState, "horse=" + horseKey.serialize());
        return true;
    }

    bool OblivionAiService::stalledBeforeCrossCellRoute(const ESM4::RuntimeActorAiState& state)
    {
        return state.mPhase == ESM4::PackagePhase::Stalled && state.mPathgrid.isNull()
            && state.mHasDestination && !state.mDestinationCell.isNull() && state.mDestinationCell != state.mCell;
    }

    void OblivionAiService::invalidateOverlayRoutes(const std::set<ESM::FormKey>& changedPathgrids)
    {
        mDoorRegionIndexValid = false;
        const auto& paths = MWWorld::gamePathgrids(mWorld.getStore());
        for (auto& [_, live] : mActors)
        {
            // A failed cross-cell search never assigned a route cursor. Use
            // the source cell to find the graph whose gate may have opened.
            if (stalledBeforeCrossCellRoute(live.mState))
                if (const auto* graph = paths.graphForCell(live.mState.mCell);
                    graph && changedPathgrids.contains(graph->pathgridKey()))
                    live.mStalledRouteRetryPending = true;
            if (!oblivionRouteAffectedByOverlay(
                    live.mState.mPhase, live.mState.mPathgrid, live.mRoute, changedPathgrids))
                continue;
            live.mRoute.clear();
            live.mContinuousRoute.clear();
            live.mRouteCursor = 0;
            live.mContinuousRouteCursor = 0;
            live.mContinuousRouteEndCursor.reset();
            live.mForeignRouteTarget.reset();
            live.mRouteDoor.reset();
            live.mState.mDoor = {};
            // Rebuild on the next Path tick without changing package/action
            // state or granting a fresh no-progress/retry budget.
            logEvent("route-invalidated", live, "pathgrid-overlay");
        }
    }

    bool OblivionAiService::setPathPoint(const ESM::FormKey& pathgrid, std::uint32_t node, bool enabled)
    {
        requireMutableRuntime();
        const bool changed = MWWorld::gamePathgrids(mWorld.getStore()).setNodeEnabled({ pathgrid, node }, enabled);
        if (changed)
        {
            invalidateOverlayRoutes({ pathgrid });
            if (MWWorld::Game::scene(mWorld))
                MWWorld::Game::scene(mWorld)->refreshPathgrid(pathgrid);
        }
        return changed;
    }

    bool OblivionAiService::hasLinkedPathPoints(const ESM::FormKey& object) const
    {
        if (object.isNull())
            return false;
        const ESM4::PathgridService& service = MWWorld::gamePathgrids(mWorld.getStore());
        for (const auto& [_, graph] : service.graphs())
            for (const ESM4::PathgridObjectLink& link : graph.objectLinks())
                if (link.mObject == object && !link.mNodes.empty())
                    return true;
        return false;
    }

    bool OblivionAiService::setLinkedPathPoints(const ESM::FormKey& object, bool enabled)
    {
        requireMutableRuntime();
        if (object.isNull())
            return false;
        ESM4::PathgridService& service = MWWorld::gamePathgrids(mWorld.getStore());
        bool changed = false;
        std::set<ESM::FormKey> changedPathgrids;
        for (const auto& [pathgrid, graph] : service.graphs())
        {
            for (const ESM4::PathgridObjectLink& link : graph.objectLinks())
            {
                if (link.mObject != object)
                    continue;
                for (const std::uint32_t node : link.mNodes)
                {
                    const bool nodeChanged = service.setNodeEnabled({ pathgrid, node }, enabled);
                    changed = nodeChanged || changed;
                    if (nodeChanged)
                        changedPathgrids.insert(pathgrid);
                }
            }
        }
        if (changed)
            invalidateOverlayRoutes(changedPathgrids);
        if (MWWorld::Game::scene(mWorld))
            for (const ESM::FormKey& pathgrid : changedPathgrids)
                MWWorld::Game::scene(mWorld)->refreshPathgrid(pathgrid);
        return changed;
    }

    const ESM4::RuntimeActorAiState* OblivionAiService::state(const MWWorld::ConstPtr& actor) const
    {
        return state(actorKey(actor));
    }

    const ESM4::RuntimeActorAiState* OblivionAiService::state(const ESM::FormKey& key) const
    {
        const auto found = mActors.find(key);
        return found == mActors.end() ? nullptr : &found->second.mState;
    }

    std::optional<ESM::FormKey> OblivionAiService::currentPackage(const MWWorld::ConstPtr& actor) const
    {
        if (MWWorld::Game::hasBaseCombatPackage(mWorld, actorKey(actor)).value_or(false)) return std::nullopt;
        const ESM4::RuntimeActorAiState* current = state(actor);
        if (current == nullptr || current->mPackage.isNull())
            return std::nullopt;
        return current->mPackage;
    }

    bool OblivionAiService::offersServicesNow(const ESM::FormKey& actor) const
    {
        // A meal or sleep can take precedence even inside another
        // package's service window. Use the selected package, including
        // script overrides, without reevaluating its schedule from a menu.
        const auto* current = state(actor);
        const auto* selected = current ? package(current->mPackage) : nullptr;
        return selected && selected->mPackageFlags.has(ESM4::PackageFlag::OffersServices)
            && !MWWorld::Game::hasBaseCombatPackage(mWorld, actor).value_or(false);
    }

    ESM4::PackageProcedure OblivionAiService::currentProcedure(const MWWorld::ConstPtr& actor) const
    {
        const ESM4::RuntimeActorAiState* current = state(actor);
        return current == nullptr ? ESM4::PackageProcedure::None : current->mProcedure;
    }

    bool OblivionAiService::isCurrentPackage(const MWWorld::ConstPtr& actor, const ESM::FormKey& packageKey) const
    {
        if (MWWorld::Game::hasBaseCombatPackage(mWorld, actorKey(actor)).value_or(false)) return false;
        const ESM4::RuntimeActorAiState* current = state(actor);
        return current != nullptr && current->mPackage == packageKey;
    }

    bool OblivionAiService::isRestrained(const MWWorld::ConstPtr& actor) const
    {
        const ESM4::RuntimeActorAiState* current = state(actor);
        return current != nullptr && current->mRestrained;
    }

    bool OblivionAiService::isRidingHorse(const MWWorld::ConstPtr& actor) const
    {
        const ESM4::RuntimeActorAiState* current = state(actor);
        return current != nullptr && !current->mMount.isNull();
    }

    bool OblivionAiService::isPlayersLastRiddenHorse(const ESM::FormKey& horse) const
    {
        return !horse.isNull() && playersLastRiddenHorse() == horse;
    }

    ESM::FormKey OblivionAiService::playersLastRiddenHorse() const
    {
        const auto player = mWorld.getPlayerConstPtr();
        if (player.isEmpty())
            return {};
        if (const auto found = mActors.find(actorKey(player));
            found != mActors.end() && !found->second.mLastRiddenHorse.isNull())
            return found->second.mLastRiddenHorse;
        const auto playerRef = player.getCellRef().getRefNum();
        if (const auto* reference = mWorld.getStore().get<ESM4::ActorCharacter>().search(playerRef);
            reference && !reference->mHorseKey.isNull())
            return reference->mHorseKey;
        if (const auto* reference = mWorld.getStore().get<ESM4::ActorCreature>().search(playerRef))
            return reference->mHorseKey;
        return {};
    }

    bool OblivionAiService::getLOS(const MWWorld::ConstPtr& observer, const MWWorld::ConstPtr& target) const
    {
        return !observer.isEmpty() && !target.isEmpty() && mWorld.getLOS(observer, target);
    }

    bool oblivionScriptLineOfSight(MWWorld::World& world, const MWWorld::ConstPtr& observer,
        const MWWorld::ConstPtr& target)
    {
        if (observer.isEmpty() || target.isEmpty() || !observer.getClass().isActor()
            || !observer.getRefData().isEnabled() || !target.getRefData().isEnabled()
            || !observer.getRefData().getBaseNode() || !target.getRefData().getBaseNode())
            return false;
        if (observer == target)
            return true;

        const auto targetPosition = target.getRefData().getPosition().asVec3();
        if (observer == world.getPlayerConstPtr())
        {
            // The original Player GetLOS branch tests from the camera. The
            // visible actor bound also accounts for third-person framing.
            auto* rendering = world.getRenderingManager();
            if (!target.getClass().isActor())
            {
                // Player.GetLOS can see placed scenery outside the camera frustum.
                // The first blocking surface may be the target itself.
                const auto& bound = target.getRefData().getBaseNode()->getBound();
                if (!rendering || !bound.valid())
                    return false;
                const auto hit = rendering->castRay(rendering->getCamera()->getPosition(), bound.center(), true, true);
                return !hit.mHit || hit.mHitObject == target
                    || (hit.mHitRefnum.isSet() && hit.mHitRefnum == target.getCellRef().getRefNum());
            }
            const auto* animation = rendering ? std::as_const(world).getAnimation(target) : nullptr;
            if (!animation)
                return world.getLOS(observer, target);
            if (!rendering->nativeReactionIntersectsFrustum(*animation))
                return false;
            const auto endpoint = targetPosition + osg::Vec3f(0, 0, 1.8f * world.getHalfExtents(target).z());
            return !rendering->castRay(rendering->getCamera()->getPosition(), endpoint, true, true).mHit;
        }

        // The stock NPC result comes from its directed visibility calculation.
        // Use the original 95-degree horizontal half-angle before testing occlusion.
        const auto& pose = observer.getRefData().getPosition();
        const auto offset = targetPosition - pose.asVec3();
        if (offset.x() != 0.f || offset.y() != 0.f)
        {
            const float yaw = std::atan2(offset.x(), offset.y());
            if (std::abs(wrapAngle(yaw - pose.rot[2])) > osg::DegreesToRadians(95.f))
                return false;
        }
        return world.getLOS(observer, target);
    }

    ESM4::DetectionResult OblivionAiService::detection(
        const MWWorld::ConstPtr& observer, const MWWorld::ConstPtr& target) const
    {
        requireMutableRuntime();
        if (observer.isEmpty() || target.isEmpty() || !observer.isInCell() || !target.isInCell()
            || !observer.getRefData().isEnabled() || !target.getRefData().isEnabled())
            return { 0.0, false, false };
        // Interior cells have independent coordinates. Hearing a target through
        // a wall still requires both actors to inhabit the same world space.
        if (observer.getCell() != target.getCell()
            && (!observer.getCell()->isExterior() || !target.getCell()->isExterior()
                || observer.getCell()->getCell()->getWorldSpace() != target.getCell()->getCell()->getWorldSpace()))
            return { 0.0, false, false };
        const osg::Vec3f observerPosition = observer.getRefData().getPosition().asVec3();
        const osg::Vec3f targetPosition = target.getRefData().getPosition().asVec3();
        const osg::Vec3f delta = targetPosition - observerPosition;
        const float distance = delta.length();
        const float yaw = observer.getRefData().getPosition().rot[2];
        const float angle = wrapAngle(std::atan2(delta.x(), delta.y()) - yaw);
        const MWWorld::Ptr mutableObserver(
            const_cast<MWWorld::LiveCellRefBase*>(observer.mRef), const_cast<MWWorld::CellStore*>(observer.mCell));
        const MWWorld::Ptr mutableTarget(
            const_cast<MWWorld::LiveCellRefBase*>(target.mRef), const_cast<MWWorld::CellStore*>(target.mCell));
        const ESM::FormKey observerKey = actorKey(observer);
        const ESM::FormKey targetKey = actorKey(target);
        if (!observer.getClass().isActor() || !target.getClass().isActor()
            || actorIncapacitated(MWMechanics::combatService(mWorld), observerKey, mutableObserver))
            return {0.0, false, false};
        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seen;
        for (const auto& setting : mWorld.getStore().get<ESM4::GameSetting>())
            if (seen.insert(setting.mId).second)
                settings.push_back(mWorld.getStore().get<ESM4::GameSetting>().search(setting.mId));
        const auto physical = ESM4::buildPhysicalCombatSettings(settings);
        const auto value = [&](const ESM::FormKey& key, std::uint8_t index, bool base = false) {
            return static_cast<std::int32_t>(std::clamp(
                MWWorld::Game::getScriptActorValue(mWorld, key, index, base).value_or(0.0),
                double(std::numeric_limits<std::int32_t>::min()),
                double(std::numeric_limits<std::int32_t>::max())));
        };
        ESM4::NativeDetectionInput input{};
        input.mDistance = distance;
        input.mLineOfSight = getLOS(observer, target);
        input.mObserverSneak = ESM4::effectiveCombatSkill(
            value(observerKey, ESM4::AV::Sneak), value(observerKey, ESM4::AV::Luck), physical);
        input.mTargetSneak
            = ESM4::effectiveCombatSkill(value(targetKey, ESM4::AV::Sneak), value(targetKey, ESM4::AV::Luck), physical);
        const auto& observerStats = mutableObserver.getClass().getCreatureStats(mutableObserver);
        const auto& targetStats = mutableTarget.getClass().getCreatureStats(mutableTarget);
        const auto& movement = mutableTarget.getClass().getMovementSettings(mutableTarget);
        input.mTargetSneaking = targetStats.getStance(CreatureStats::Stance_Sneak) && !(MWWorld::Game::physics(mWorld) && mWorld.isSwimming(target));
        // CharacterController consumes and clears mPosition before this query
        // in ordinary actor processing. Keep its completed movement observable.
        input.mTargetMoving = movement.mIsMoving
            || std::hypot(movement.mPosition[0], movement.mPosition[1]) > 0.f;
        input.mTargetRunning = input.mTargetMoving && targetStats.getStance(CreatureStats::Stance_Run);
        input.mTargetAttacking = targetStats.getAttackingOrSpell();
        input.mTargetInCombat = MWWorld::Game::isInCombat(mWorld, targetKey).value_or(false);
        input.mObserverUnderwater = MWWorld::Game::physics(mWorld) && observer.isInCell() && mWorld.isUnderwater(observer, .75f);
        if (const auto* current = state(observerKey))
            input.mObserverSleeping = current->mPackageType == ESM4::AIPackageType::Sleep
                && (current->mPhase == ESM4::PackagePhase::Act || current->mPhase == ESM4::PackagePhase::Wait);
        input.mExterior = target.isInCell() && target.getCell()->isExterior();
        const auto magnitude = [](const CreatureStats& stats, ESM::RefId effect) {
            return std::clamp(
                stats.getMagicEffects().getOrDefault(effect).getMagnitude(), 0.f, float(ESM4::FullPercent));
        };
        input.mObserverBlindness
            = static_cast<std::int32_t>(std::clamp(static_cast<double>(value(observerKey, ESM4::AV::Blindness))
                    + magnitude(observerStats, ESM::MagicEffect::Blind),
                0.0, double(ESM4::FullPercent)));
        input.mTargetChameleon = std::clamp(value(targetKey, ESM4::AV::Chameleon), 0, ESM4::FullPercent);
        if (input.mTargetChameleon > 0)
            Log(Debug::Verbose) << "M16 Chameleon detection: observer=" << observerKey.serialize()
                << " target=" << targetKey.serialize() << " magnitude=" << input.mTargetChameleon;
        if (target.getClass().hasInventoryStore(target))
        {
            auto& inventory = mutableTarget.getClass().getInventoryStore(mutableTarget);
            const auto boots = inventory.getSlot(MWWorld::InventoryStore::Slot_Boots);
            if (boots != inventory.end())
                input.mBootWeight = std::max(0.f, boots->getClass().getWeight(*boots));
        }
        const auto noise = ESM4::sneakDetectionNoise(value(targetKey, ESM4::AV::Sneak, true), input.mTargetSneaking,
            input.mBootWeight, input.mTargetMoving, input.mTargetRunning, ESM4::buildCombatMasterySettings(settings));
        input.mBootWeight = noise.mBootWeight;
        input.mTargetMoving = noise.mMoving;
        input.mTargetRunning = noise.mRunning;

        // Approximate illumination on a 0..100 scale from ambient and nearby
        // unoccluded point lights. This is not the original renderer's light
        // probe: flicker, spot cones, cast shadows and night-eye remain separate gaps.
        const auto luminance = [](std::uint32_t colour) {
            // Rec. 709 weights applied to the authored RGB bytes for the AI estimate.
            constexpr double red = 0.2126, green = 0.7152, blue = 0.0722;
            constexpr unsigned channelMax = 255;
            return (red * (colour & channelMax) + green * ((colour >> 8) & channelMax)
                + blue * ((colour >> 16) & channelMax)) / channelMax;
        };
        double illumination = 0;
        if (target.isInCell())
        {
            // Exterior cells have no interior lighting record. Use the same
            // time-of-day and weather blend as the outdoor renderer.
            if (input.mExterior && MWWorld::Game::weather(mWorld))
                illumination = MWWorld::oblivionExteriorIllumination(MWWorld::Game::weather(mWorld)->result());
            else
                illumination = luminance(target.getCell()->getCell()->getMood().mAmbiantColor);
            const auto sample = targetPosition + osg::Vec3f(0, 0, 32);
            target.getCell()->forEachConst([&](const MWWorld::ConstPtr& light) {
                if (light.getType() != ESM::REC_LIGH4 || !light.getRefData().isEnabled()
                    || light.getCellRef().getCount() <= 0)
                    return true;
                const auto& data = light.get<ESM4::Light>()->mBase->mData;
                if (data.radius == 0 || (data.flags & ESM4::Light::OffDefault))
                    return true;
                const auto position = light.getRefData().getPosition().asVec3();
                const double attenuation = std::max(0.0, 1.0 - (position - sample).length() / double(data.radius));
                if (attenuation <= 0 || (MWWorld::Game::physics(mWorld) && MWWorld::Game::physics(mWorld)->castRay(sample, position,
                        {mutableTarget}, {}, MWPhysics::CollisionType_World | MWPhysics::CollisionType_Door).mHit))
                    return true;
                illumination += (data.flags & ESM4::Light::Negative ? -1 : 1)
                    * luminance(data.colour) * attenuation;
                return true;
            });
        }
        input.mTargetLight = std::clamp(illumination, 0.0, 1.0) * ESM4::FullPercent;
        const bool concealed = value(targetKey, ESM4::AV::Invisibility) > 0
            || magnitude(targetStats, ESM::MagicEffect::Invisibility) > 0
            || input.mTargetChameleon >= ESM4::FullPercent;
        const auto awareness = concealed
            ? ESM4::ConcealedAwareness
            : ESM4::nativeDetectionAwareness(input, ESM4::buildNativeDetectionSettings(settings));
        // Preserve the existing saved/public normalized vector contract. The
        // native signed history and hearing-only detection need a schema/API
        // migration; visible combat acquisition uses positive awareness now.
        const ESM4::DetectionResult result{ std::clamp(
                                                ESM4::NeutralDetectionScore + awareness, 0.0, ESM4::MaxDetectionScore),
            awareness > 0 && input.mLineOfSight && std::abs(angle) <= osg::PI_2, true, awareness };
        const std::uint64_t evaluationGeneration = mNextEvaluationGeneration++;
        if (mNextEvaluationGeneration == 0)
            mNextEvaluationGeneration = 1;
        if (!observerKey.isNull() && !targetKey.isNull() && observerKey != targetKey && result.mValid)
            mDetectionVectors[{ observerKey, targetKey }] = {
                observerKey, targetKey, result.mLevel, result.mDetected, input.mLineOfSight };
        if (mEventStream)
        {
            mEventStream << "{\"event\":\"detection\",\"observer\":"
                         << jsonQuote(observerKey.serialize()) << ",\"target\":"
                         << jsonQuote(targetKey.serialize()) << ",\"score\":"
                         << std::setprecision(9) << result.mLevel << ",\"detected\":"
                         << (result.mDetected ? "true" : "false") << ",\"line_of_sight\":"
                         << (input.mLineOfSight ? "true" : "false") << ",\"awareness\":"
                         << awareness << ",\"moving\":" << (input.mTargetMoving ? "true" : "false")
                         << ",\"target_light\":" << input.mTargetLight << ",\"generation\":" << evaluationGeneration << "}\n";
            mEventStream.flush();
        }
        return result;
    }

    MWWorld::Ptr OblivionAiService::resolveReference(const ESM::FormKey& key) const
    {
        return ptrFor(key);
    }

    float OblivionAiService::referenceDistance(const MWWorld::Ptr& left, const MWWorld::Ptr& right) const
    {
        if (left.isEmpty() || right.isEmpty() || !left.isInCell() || !right.isInCell())
            return std::numeric_limits<float>::max();

        const auto location = [this](const MWWorld::Ptr& reference) {
            const auto actor = mActors.find(actorKey(reference));
            if (actor != mActors.end() && actor->second.mAbstractPositionDirty
                && !actorIncapacitated(MWMechanics::combatService(mWorld), actor->first, reference))
            {
                const auto& state = actor->second.mState;
                const auto* cell = mWorld.getStore().search<ESM4::Cell>(state.mLastValidCell);
                if (cell)
                    return std::pair{ cell->isExterior() ? cell->mParent : cell->mId, state.mLastValidPosition.asVec3() };
            }
            return std::pair{ reference.getCell()->getCell()->getWorldSpace(),
                reference.getRefData().getPosition().asVec3() };
        };
        const auto [leftSpace, leftPosition] = location(left);
        const auto [rightSpace, rightPosition] = location(right);
        if (leftSpace != rightSpace)
            return std::numeric_limits<float>::max();
        return (leftPosition - rightPosition).length();
    }

    std::uint64_t OblivionAiService::stableChoice(const ESM::FormKey& actor, std::uint64_t generation) const
    {
        std::uint64_t value = generation ^ (actor.mValue + 0x9e3779b97f4a7c15ULL);
        for (const unsigned char character : actor.mNamespace)
        {
            value ^= character;
            value *= 1099511628211ULL;
        }
        value ^= static_cast<std::uint64_t>(actor.mKind) << 56;
        value ^= value >> 30;
        value *= 0xbf58476d1ce4e5b9ULL;
        value ^= value >> 27;
        value *= 0x94d049bb133111ebULL;
        return value ^ (value >> 31);
    }

    std::optional<ESM4::PathgridNodeKey> OblivionAiService::chooseWanderNode(
        const MWWorld::Ptr& actor, const ESM4::AIPackage& record, const LiveActor& live) const
    {
        ESM::FormKey centreCell = live.mState.mCell;
        osg::Vec3f origin = actor.getRefData().getPosition().asVec3();
        const ESM4::PackageLocation& location = record.mLocationData;
        if (location.mKind == ESM4::PackageLocationKind::InCell)
            centreCell = location.mReferenceKey;
        else if (location.mKind == ESM4::PackageLocationKind::NearReference
            || (location.mKind == ESM4::PackageLocationKind::EditorLocation
                && !location.mReferenceKey.isNull())
            || location.mKind == ESM4::PackageLocationKind::ObjectId
            || location.mKind == ESM4::PackageLocationKind::ObjectType)
        {
            std::optional<MWWorld::Ptr> reference;
            if (location.mKind == ESM4::PackageLocationKind::ObjectType)
                reference = findReference(actor, {}, location.mObjectType);
            else
                reference = findReference(actor, location.mReferenceKey, std::nullopt);
            if (!reference && location.mKind != ESM4::PackageLocationKind::EditorLocation)
                return std::nullopt;
            if (reference)
            {
                origin = reference->getRefData().getPosition().asVec3();
                centreCell = cellKey(*reference);
            }
        }
        const ESM4::PathgridGraph* graph
            = MWWorld::gamePathgrids(mWorld.getStore()).graphForCell(centreCell);
        if (graph == nullptr || graph->nodeCount() == 0)
            return std::nullopt;
        std::vector<std::uint32_t> candidates;
        const float radius = static_cast<float>(std::max(0, record.mLocationData.mRadius));
        for (std::uint32_t node = 0; node < graph->nodeCount(); ++node)
        {
            if (!graph->isEnabled(node))
                continue;
            const ESM4::PathgridPoint point = graph->worldPoint(node);
            const osg::Vec3f position(point.mX, point.mY, point.mZ);
            if (radius <= 0.f || distanceSquared(origin, position) <= radius * radius)
                candidates.push_back(node);
        }
        // A remote wander location uses the package's cross-cell route.
        if (centreCell == live.mState.mCell && !candidates.empty())
        {
            const auto& service = MWWorld::gamePathgrids(mWorld.getStore());
            const auto position = actor.getRefData().getPosition().asVec3();
            if (const auto start = service.nearestEnabledNode(graph->pathgridKey(),
                    {position.x(), position.y(), position.z()}, sLocalNodeSearchRadius))
                service.retainReachableNodes(*start, candidates);
        }
        restrictWanderToReferenceRoom(mWorld.getStore(), location, *graph, origin, candidates);
        if (candidates.empty())
            return std::nullopt;
        const std::size_t index = stableChoice(actorKey(actor), live.mState.mSelectionGeneration)
            % candidates.size();
        return ESM4::PathgridNodeKey{ graph->pathgridKey(), candidates[index] };
    }

    void OblivionAiService::capture(ESM4::RuntimeState& state) const
    {
        state.mPackageWaiting = mPackageWaiting;
        state.mPendingPackageDone = mPendingPackageDone.capture();
        state.mAiRngState = mNextEvaluationGeneration == 0 ? 1 : mNextEvaluationGeneration;
        state.mActorAi.clear();
        state.mDailyPackageCompletions.clear();
        state.mActorAi.reserve(mActors.size());
        state.mCompanions.clear();
        state.mMounts.clear();
        state.mDetectionVectors.clear();
        state.mDetectionVectors.reserve(mDetectionVectors.size());
        for (const auto& [_, vector] : mDetectionVectors)
            state.mDetectionVectors.push_back(vector);
        std::set<std::pair<ESM::FormKey, ESM::FormKey>> companionPairs;
        std::set<std::pair<ESM::FormKey, ESM::FormKey>> mountPairs;

        std::map<ESM::FormKey, std::vector<ESM::FormKey>> companionMembers;
        const auto isCompanionPackage = [](ESM4::AIPackageType type) {
            return type == ESM4::AIPackageType::Follow || type == ESM4::AIPackageType::Escort
                || type == ESM4::AIPackageType::Accompany;
        };
        for (const auto& [member, live] : mActors)
            if (isCompanionPackage(live.mState.mPackageType) && !live.mState.mTarget.isNull())
                companionMembers[live.mState.mTarget].push_back(member);
        std::map<ESM::FormKey, std::int32_t> derivedFormation;
        for (auto& [leader, members] : companionMembers)
        {
            std::sort(members.begin(), members.end());
            for (std::size_t index = 0; index < members.size(); ++index)
                derivedFormation[members[index]] = static_cast<std::int32_t>(index);
        }
        for (const auto& [actorKeyValue, live] : mActors)
        {
            ESM4::RuntimeActorAiState saved = live.mState;
            if (!std::isfinite(saved.mNextLowProcessTick) || saved.mNextLowProcessTick < 0.f)
            {
                Log(Debug::Warning) << "TES4 AI normalized an invalid low-process tick while saving actor "
                                    << saved.mActor.serialize();
                saved.mNextLowProcessTick = 0.f;
            }
            if (isCompanionPackage(saved.mPackageType) && !saved.mTarget.isNull())
            {
                if (saved.mCompanionGroup.isNull())
                    saved.mCompanionGroup = saved.mTarget;
                if (saved.mFormationIndex < 0)
                    saved.mFormationIndex = derivedFormation[actorKeyValue];
            }
            for (const auto& [package, day] : live.mCompletedDailyPackages)
                state.mDailyPackageCompletions.emplace(std::make_pair(actorKeyValue, package), day);
            state.mActorAi.push_back(std::move(saved));
        }
        for (const auto& [actorKeyValue, live] : mActors)
        {
            const auto type = live.mState.mPackageType;
            // Escort targets name the escorted actor. The escort's own destination and target
            // are stored in its actor state. The escorted actor can follow the escort in return.
            if (!live.mState.mTarget.isNull()
                && (type == ESM4::AIPackageType::Follow || type == ESM4::AIPackageType::Accompany)
                && companionPairs.emplace(live.mState.mTarget, actorKeyValue).second)
            {
                const ESM::FormKey group = live.mState.mCompanionGroup.isNull()
                    ? live.mState.mTarget
                    : live.mState.mCompanionGroup;
                const std::int32_t formation = live.mState.mFormationIndex < 0
                    ? derivedFormation[actorKeyValue]
                    : live.mState.mFormationIndex;
                const ESM::FormKey sideWith = live.mState.mCompanionSideWith == live.mState.mTarget
                    ? ESM::FormKey{}
                    : live.mState.mCompanionSideWith;
                state.mCompanions.push_back({ live.mState.mTarget, actorKeyValue, group, sideWith, formation });
            }
            ESM::FormKey owner;
            ESM::FormId ownerId;
            if (const ESM4::ActorCharacter* characterReference
                = mWorld.getStore().get<ESM4::ActorCharacter>().search(actorKeyValue))
            {
                ownerId = characterReference->mOwner;
            }
            else if (const ESM4::ActorCreature* creatureReference
                = mWorld.getStore().get<ESM4::ActorCreature>().search(actorKeyValue))
                ownerId = creatureReference->mOwner;
            if (!ownerId.isZeroOrUnset())
                owner = ESM::FormKeyResolver(mWorld.getContentFiles()).toFormKey(ownerId);
            if (!live.mState.mMount.isNull() && mountPairs.emplace(live.mState.mMount, actorKeyValue).second)
                state.mMounts.push_back({ live.mState.mMount, actorKeyValue, owner,
                    live.mLastRiddenHorse, true });
            else if (!live.mLastRiddenHorse.isNull()
                && mountPairs.emplace(live.mLastRiddenHorse, actorKeyValue).second)
                state.mMounts.push_back({ live.mLastRiddenHorse, actorKeyValue, owner,
                    live.mLastRiddenHorse, false });
        }
        // Reference extension fields preserve in-flight speech in older save formats.
        for (auto& ref : state.mReferences)
        {
            const auto actor = mActors.find(ref.mKey);
            if (actor == mActors.end()) continue;
            // Physics can settle a placement after the last AI update.
            // Actors without low-level processing have no independent
            // offscreen motion. Save the same position restore will use.
            if (hasAbstractPlacement(actor->second.mState)
                && skipsLowProcess(mWorld.getStore(), actor->second.mState.mBase))
            {
                // The capture above emits actors in mActors key order.
                const auto saved = std::ranges::lower_bound(
                    state.mActorAi, ref.mKey, std::less{}, &ESM4::RuntimeActorAiState::mActor);
                if (saved != state.mActorAi.end() && saved->mActor == ref.mKey)
                    useResidentPlacement(*saved, ref);
            }
            auto& custom = ref.mCustomState;
            if (actor->second.mPendingArmorEquip) custom["native.package.pending_armor_equip"] = true;
            else custom.erase("native.package.pending_armor_equip");
            if (const auto& cursor = actor->second.mConversation)
            {
                custom["native.package.dialogue_info"] = cursor->mInfo.serialize();
                custom["native.package.dialogue_target_speaking"] = cursor->mTargetSpeaking;
                custom["native.package.dialogue_turns"] = static_cast<std::int64_t>(cursor->mTurns);
            }
            else if (custom.erase("native.package.dialogue_info"))
            {
                custom.erase("native.package.dialogue_target_speaking");
                custom.erase("native.package.dialogue_turns");
            }
        }
        state.mPathPoints.clear();
        for (const ESM4::PathgridNodeKey& node : MWWorld::gamePathgrids(mWorld.getStore()).disabledNodes())
            state.mPathPoints.push_back({ node.mPathgrid, node.mNode, false });
    }

    struct OblivionAiService::PreparedRestore::Impl
    {
        OblivionAiService* mTarget;
        std::map<ESM::FormKey, LiveActor> mActors;
        std::map<ESM::FormKey, bool> mPackageWaiting;
        std::map<std::pair<ESM::FormKey, ESM::FormKey>, ESM4::RuntimeDetectionVector> mDetection;
        std::deque<ESM4::RuntimePackageDoneEvent> mEvents;
        std::optional<ESM4::PathgridService::PreparedOverlayRestore> mPathgrids;
        std::vector<std::pair<MWWorld::Ptr, MWWorld::Ptr>> mCollisionExceptions;
        std::uint64_t mNextGeneration = 1;
    };

    OblivionAiService::PreparedRestore::PreparedRestore(std::unique_ptr<Impl> impl)
        : mImpl(std::move(impl)) {}
    OblivionAiService::PreparedRestore::~PreparedRestore() = default;
    OblivionAiService::PreparedRestore::PreparedRestore(PreparedRestore&&) noexcept = default;
    OblivionAiService::PreparedRestore&
    OblivionAiService::PreparedRestore::operator=(PreparedRestore&&) noexcept = default;

    bool OblivionAiService::PreparedRestore::commit() noexcept
    {
        if (!mImpl || !mImpl->mTarget)
            return false;
        auto& target = *mImpl->mTarget;
        if (target.mRetainedRuntime && !target.mRetainedRuntime->mDetached)
            return false;
        // Removing an existing ignored pair uses erase and Bullet removal,
        // neither insertion nor allocation. Registrations are borrowed until commit.
        for (const auto& [actor, door] : mImpl->mCollisionExceptions)
            MWWorld::Game::physics(target.mWorld)->setIgnoreCollision(actor, door, false);
        mImpl->mPathgrids->commit();
        target.mDoorRegionIndexValid = false;
        target.mActors.swap(mImpl->mActors);
        target.mPackageWaiting.swap(mImpl->mPackageWaiting);
        target.mDetectionVectors.swap(mImpl->mDetection);
        target.mPendingPackageDone.installPrepared(mImpl->mEvents);
        target.mNextEvaluationGeneration = mImpl->mNextGeneration;
        mImpl->mTarget = nullptr;
        try { target.flushDiagnosticCounters(); }
        catch (...) { target.mDiagnosticCounters.clear(); }
        return true;
    }

    OblivionAiService::PreparedRestore OblivionAiService::prepareRestore(const ESM4::RuntimeState& state, bool afterWorldClear)
    {
        state.validate();
        for (const auto& reference : state.mReferences)
        {
            const auto pending = reference.mCustomState.find("native.package.lock_projection_pending");
            const auto access = reference.mCustomState.find(DoorAccessKey);
            if (pending == reference.mCustomState.end() && access == reference.mCustomState.end())
                continue;
            if (pending != reference.mCustomState.end() && !std::holds_alternative<bool>(pending->second))
                throw std::invalid_argument("native package door projection flag must be boolean");
            if (access != reference.mCustomState.end())
            {
                const auto* value = std::get_if<bool>(&access->second);
                if (!value || !*value)
                    throw std::invalid_argument("native door visitor access requires a true flag");
            }
            else if (!std::get<bool>(pending->second))
                continue;
            const auto locked = reference.mCustomState.find("locked");
            const auto* placed = mWorld.getStore().search<ESM4::Reference>(reference.mKey);
            if (locked == reference.mCustomState.end() || !std::holds_alternative<bool>(locked->second)
                || !placed || placed->mDoor.destDoor.isZeroOrUnset()
                || mWorld.getStore().find(placed->mBaseObj) != ESM::REC_DOOR4)
                throw std::invalid_argument("native package door projection requires a teleport lock binding");
        }
        auto plan = std::make_unique<PreparedRestore::Impl>();
        plan->mTarget = this;
        for (const auto& [key, waiting] : state.mPackageWaiting)
        {
            const auto* record = package(key);
            if (!record || (record->mPackageType != ESM4::AIPackageType::Follow
                    && record->mPackageType != ESM4::AIPackageType::Escort
                    && record->mPackageType != ESM4::AIPackageType::Accompany))
                throw std::invalid_argument("TES4 package waiting override has no companion PACK binding");
        }
        plan->mPackageWaiting = state.mPackageWaiting;
        plan->mEvents.assign(state.mPendingPackageDone.begin(), state.mPendingPackageDone.end());
        const ESM4::CalendarInstant restoredNow{
            state.mClock.mYear, state.mClock.mMonth, state.mClock.mDay, state.mClock.mHour};
        std::map<ESM::FormKey, const ESM4::RuntimeReferenceState*> references;
        std::map<ESM::FormKey, LiveActor::Conversation> conversations;
        std::set<ESM::FormKey> dressing;
        for (const auto& reference : state.mReferences)
        {
            references.emplace(reference.mKey, &reference);
            const auto& custom = reference.mCustomState;
            if (auto entry = custom.find("native.package.pending_armor_equip"); entry != custom.end() && std::get<bool>(entry->second))
                dressing.insert(reference.mKey);
            if (auto entry = custom.find("native.package.dialogue_info"); entry != custom.end())
            {
                const auto info = ESM::FormKey::deserialize(std::get<std::string>(entry->second));
                const auto turns = std::get<std::int64_t>(custom.at("native.package.dialogue_turns"));
                if (turns < 1 || turns > 64 || !mWorld.getStore().search<ESM4::DialogInfo>(info))
                    throw std::invalid_argument("Invalid TES4 package dialogue cursor");
                conversations.emplace(reference.mKey, LiveActor::Conversation{ info,
                    std::get<bool>(custom.at("native.package.dialogue_target_speaking")), static_cast<unsigned>(turns) });
            }
        }
        const auto restoredBase = [&](const ESM::FormKey& key) {
            if (key == state.mPlayer.mReference)
                return ESM::FormKey::dynamic("player-base", 1);
            if (const auto found = references.find(key); found != references.end())
                return found->second->mBase;
            if (const auto* reference = mWorld.getStore().search<ESM4::ActorCharacter>(key))
                return reference->mBaseKey;
            if (const auto* reference = mWorld.getStore().search<ESM4::ActorCreature>(key))
                return reference->mBaseKey;
            if (const auto* reference = mWorld.getStore().search<ESM4::Reference>(key))
                return reference->mBaseKey;
            return ESM::FormKey{};
        };
        const auto actorBase = [&](const ESM::FormKey& key) {
            const auto* npc = mWorld.getStore().search<ESM4::Npc>(key);
            const auto* creature = mWorld.getStore().search<ESM4::Creature>(key);
            return (npc && npc->mIsTES4) || (creature && creature->mAttackReach);
        };
        const auto validatePackage = [&](const ESM::FormKey& key) {
            if (key.isNull()) return;
            if (key.isContent() && package(key)) return;
            if (key.isDynamic() && key.mNamespace == "force-flee") return;
            throw std::invalid_argument("TES4 restored AI package has no winning or supported transient binding");
        };
        for (const auto& event : state.mPendingPackageDone)
        {
            if (event.mActor != state.mPlayer.mReference && !actorBase(restoredBase(event.mActor)))
                throw std::invalid_argument("TES4 restored package completion has no actor binding");
            validatePackage(event.mPackage);
        }
        for (const ESM4::RuntimeDetectionVector& vector : state.mDetectionVectors)
        {
            if (restoredBase(vector.mObserver).isNull() || restoredBase(vector.mTarget).isNull())
                throw std::invalid_argument("TES4 restored detection vector has a missing reference binding");
            plan->mDetection.emplace(std::make_pair(vector.mObserver, vector.mTarget), vector);
        }
        plan->mNextGeneration = std::max<std::uint64_t>(1, state.mAiRngState);
        for (const ESM4::RuntimeActorAiState& saved : state.mActorAi)
        {
            if (saved.mActor != state.mPlayer.mReference && !actorBase(saved.mBase))
                throw std::invalid_argument("TES4 restored AI actor requires a winning NPC/CREA base");
            if (restoredBase(saved.mActor) != saved.mBase)
                throw std::invalid_argument("TES4 restored AI actor/base binding disagrees with saved reference");
            const auto* savedCell = mWorld.getStore().search<ESM4::Cell>(saved.mCell);
            if (!savedCell)
                throw std::invalid_argument("TES4 restored AI actor cell is not a winning CELL");
            validatePackage(saved.mPackage);
            validatePackage(saved.mScriptPackage);
            if (const auto* selected = package(saved.mPackage); selected && selected->mPackageType != saved.mPackageType)
                throw std::invalid_argument("TES4 restored AI package type disagrees with winning PACK");
            LiveActor live;
            live.mState = saved;
            live.mPendingArmorEquip = dressing.contains(saved.mActor);
            live.mCheckPackageAfterStage = saved.mPackageType == ESM4::AIPackageType::Travel
                || (stageSensitiveAction(saved) && std::ranges::any_of(state.mQuests,
                    [&](const auto& quest) {
                        const auto bases = mQuestPackageBases.find(quest.mQuest);
                        return bases != mQuestPackageBases.end() && bases->second.contains(saved.mBase);
                    }));
            if (const auto cursor = conversations.find(saved.mActor); cursor != conversations.end()
                && ((saved.mPhase == ESM4::PackagePhase::ReadyForDialogue && saved.mPackageType == ESM4::AIPackageType::Ambush)
                    || (saved.mPhase == ESM4::PackagePhase::Act && saved.mPackageType == ESM4::AIPackageType::Find)))
                live.mConversation = cursor->second;
            // Actors saved before their first update still owe an initial
            // selection. The transient flag is not serialized; recover it
            // from the untouched selection identity, including older saves
            // where an empty package was incorrectly advanced into Act.
            live.mNeedsSelection = saved.mSelectionGeneration == 0
                && saved.mSource == ESM4::PackageSource::None
                && saved.mPackage.isNull() && saved.mScriptPackage.isNull();
            // Retry once against restored gate state when there is no
            // saved route cursor to compare with the restored topology.
            live.mStalledRouteRetryPending = stalledBeforeCrossCellRoute(saved);
            if (const auto* selected = package(saved.mPackage);
                saved.mPhase == ESM4::PackagePhase::Stalled && saved.mInterruptionReason == "bounded-repath-exhausted"
                && selected && selected->mPackageType == ESM4::AIPackageType::Travel
                && saved.mHasDestination
                && (saved.mDestinationCell.isNull() || saved.mDestinationCell == saved.mCell)
                && saved.mLastValidCell == saved.mCell && !savedCell->isExterior())
            {
                const auto& service = MWWorld::gamePathgrids(mWorld.getStore());
                // The old route may have stalled at a different floor or
                // chosen the unreachable side of a scripted door.
                if (const auto* graph = service.graphForCell(saved.mCell))
                    live.mStalledRouteRetryPending
                        = travelDoorLink(*graph, saved)
                        || (graph->pathgridKey() == saved.mPathgrid
                            && interiorTravelEntry(*graph, saved.mPathNode, saved.mLastValidPosition).has_value());
            }
            if (const auto* selected = package(saved.mPackage);
                saved.mPhase == ESM4::PackagePhase::Stalled && saved.mInterruptionReason == "bounded-repath-exhausted"
                && selected && selected->mPackageType == ESM4::AIPackageType::UseItemAt
                && selected->mTargetData.hasReference())
            {
                // Let previously stalled approaches to an activator use the
                // resident obstacle steering when the scene is restored.
                if (const auto target = mUnloadedLocationByReference.find(selected->mTargetData.mReferenceKey);
                    target != mUnloadedLocationByReference.end())
                {
                    const auto& location = mUnloadedLocations[target->second];
                    if (location.mType == ESM::REC_ACTI4
                        || (location.mType == ESM::REC_DOOR4 && location.mTeleportDoor.isNull()))
                        live.mStalledRouteRetryPending = true;
                }
            }
            if (saved.mPackageType == ESM4::AIPackageType::Wander && !saved.mHasDestination
                && (saved.mPhase == ESM4::PackagePhase::ReadyForDialogue || saved.mPhase == ESM4::PackagePhase::Wait))
            {
                // Recover a greeting that interrupted selection before location resolution.
                live.mState.mPhase = ESM4::PackagePhase::Resolve;
                live.mState.mBoundary = ESM4::PhaseBoundary::None;
                if (saved.mPhase == ESM4::PackagePhase::ReadyForDialogue)
                    live.mState.mTarget = {};
            }
            if (const auto* current = package(saved.mPackage); current && wandersAtEditorLocation(*current)
                && saved.mPhase == ESM4::PackagePhase::Wait && saved.mDestinationCell == saved.mCell)
            {
                const auto home = mUnloadedLocationByReference.find(saved.mActor);
                if (home != mUnloadedLocationByReference.end() && mUnloadedLocations[home->second].mCell != saved.mCell)
                    live.mNeedsSelection = true;
            }
            if (!saved.mScriptPackage.isNull())
                live.mScriptPackage = packageCandidate(saved.mScriptPackage, ESM4::PackageSource::Script);
            live.mSelectedWindow = saved.mScheduleWindow;
            if (!saved.mPackage.isNull())
                if (const ESM4::AIPackage* selected = package(saved.mPackage))
                    if (!live.mSelectedWindow)
                        live.mSelectedWindow = selected->mScheduleData.activeWindow(restoredNow);
            const auto* selected = package(saved.mPackage);
            const bool reanchorWander = saved.mHasDestination && selected && wandersAtCurrentLocation(*selected)
                && (saved.mDestinationCell != saved.mCell
                    || (selected->mLocationData.mRadius == 0
                        && distanceSquared(saved.mDestinationPosition.asVec3(), saved.mLastValidPosition.asVec3())
                            > sArrivalTolerance * sArrivalTolerance));
            if (reanchorWander)
            {
                live.mState.mPhase = ESM4::PackagePhase::Resolve;
                live.mState.mBoundary = ESM4::PhaseBoundary::None;
                live.mState.mTarget = {};
                live.mState.mTargetBase = {};
                live.mState.mDoor = {};
                live.mState.mPathgrid = {};
                live.mState.mPathNode = 0;
                live.mState.mRouteGeneration = 0;
                live.mState.mDestinationCell = {};
                live.mState.mDestinationPosition = {};
                live.mState.mHasDestination = false;
            }
            else if (saved.mHasDestination)
            {
                live.mDestination = osg::Vec3f(saved.mDestinationPosition.pos[0],
                    saved.mDestinationPosition.pos[1], saved.mDestinationPosition.pos[2]);
                live.mDestinationCell = saved.mDestinationCell;
                if (selected && saved.mPackageType == ESM4::AIPackageType::Escort)
                    if (const auto landing = escortDoorLanding(mWorld.getStore(),
                            ESM::FormKeyResolver(mWorld.getContentFiles()), *selected, saved.mDestinationCell);
                        landing && *landing != *live.mDestination)
                    {
                        live.mDestination = landing;
                        std::copy_n(landing->ptr(), 3, live.mState.mDestinationPosition.pos);
                    }
            }
            // A low-process save contains an abstract position that may be
            // ahead of the resident reference's static position. Keep it
            // authoritative until promotion validates and reconciles it.
            live.mAbstractPositionDirty = hasAbstractPlacement(saved);
            if (live.mAbstractPositionDirty && skipsLowProcess(mWorld.getStore(), saved.mBase))
            {
                if (const auto ref = references.find(saved.mActor); ref != references.end())
                {
                    useResidentPlacement(live.mState, *ref->second);
                    live.mAbstractPositionDirty = false;
                }
            }
            if (!live.mScriptPackage && saved.mScriptPackage.isDynamic()
                && saved.mScriptPackage.mNamespace == "force-flee")
            {
                const double duration = std::max(1.0, static_cast<double>(saved.mDurationRemaining));
                if (duration > std::numeric_limits<std::int32_t>::max())
                    throw std::invalid_argument("TES4 restored force-flee duration exceeds the integer domain");
                ESM4::PackageCandidate candidate;
                candidate.mKey = saved.mScriptPackage;
                candidate.mType = ESM4::AIPackageType::FleeNotCombat;
                candidate.mSchedule.mStartHour = -1;
                candidate.mSchedule.mDuration = static_cast<std::int32_t>(duration);
                live.mScriptPackage = std::move(candidate);
                ESM4::AIPackage transient;
                transient.mFormKey = saved.mScriptPackage;
                transient.mPackageType = ESM4::AIPackageType::FleeNotCombat;
                transient.mScheduleData.mStartHour = -1;
                transient.mScheduleData.mDuration = static_cast<std::int32_t>(duration);
                transient.mTargetData.mKind = ESM4::PackageTargetKind::SpecificReference;
                transient.mTargetData.mReferenceKey = saved.mTarget;
                live.mTransientPackage = std::move(transient);
            }
            plan->mActors.emplace(saved.mActor, std::move(live));
            // Unsigned wrap is deliberate, matching the existing evaluation
            // stream: a saved maximum does not advance a nonzero next value.
            plan->mNextGeneration = std::max(plan->mNextGeneration, saved.mSelectionGeneration + 1);
        }
        for (const auto& [pair, day] : state.mDailyPackageCompletions)
        {
            validatePackage(pair.second);
            const auto actor = plan->mActors.find(pair.first);
            if (actor == plan->mActors.end())
                throw std::invalid_argument("TES4 daily package completion has no actor binding");
            actor->second.mCompletedDailyPackages.emplace(pair.second, day);
        }
        for (const ESM4::RuntimeCompanionRelation& relation : state.mCompanions)
        {
            const auto member = plan->mActors.find(relation.mMember);
            if (member == plan->mActors.end())
                continue;
            member->second.mState.mTarget = relation.mLeader;
            member->second.mState.mTargetBase = {};
            member->second.mState.mCompanionGroup = relation.mGroup;
            member->second.mState.mCompanionSideWith = relation.mSideWith;
            member->second.mState.mFormationIndex = relation.mFormationIndex;
            if (const auto leaderActor = plan->mActors.find(relation.mLeader); leaderActor != plan->mActors.end())
            {
                member->second.mState.mTargetBase = leaderActor->second.mState.mBase;
            }
            else
                member->second.mState.mTargetBase = restoredBase(relation.mLeader);
        }
        // Mount relations are authoritative for current attachment state;
        // non-mounted relations retain only the last-ridden horse identity.
        // Applying them after actor records also restores the reciprocal
        // rider/horse view without relying on load-order enumeration.
        for (const ESM4::RuntimeMountRelation& relation : state.mMounts)
        {
            auto found = plan->mActors.find(relation.mRider);
            if (found == plan->mActors.end())
                continue;
            found->second.mLastRiddenHorse = relation.mLastRidden;
            if (relation.mMounted)
            {
                found->second.mState.mMount = relation.mHorse;
                found->second.mState.mRider = {};
                if (auto horse = plan->mActors.find(relation.mHorse); horse != plan->mActors.end())
                    horse->second.mState.mRider = relation.mRider;
            }
            else
                found->second.mState.mMount = {};
        }
        std::vector<std::pair<ESM4::PathgridNodeKey, bool>> overlays;
        overlays.reserve(state.mPathPoints.size());
        for (const auto& point : state.mPathPoints)
            overlays.push_back({{point.mPathgrid, point.mNode}, point.mEnabled});
        plan->mPathgrids.emplace(MWWorld::gamePathgrids(mWorld.getStore()).prepareOverlayRestore(overlays, afterWorldClear));
        // World::clear() retires outgoing exceptions and destroys their cells.
        // A plan retained across that clear must not borrow their Ptrs.
        if (!afterWorldClear && MWWorld::Game::physics(mWorld))
            for (const auto& [_, live] : mActors)
                if (!live.mIgnoredPhysicalDoor.isNull())
                {
                    auto actor = loadedPtrFor(live.mState.mActor);
                    auto door = loadedPtrFor(live.mIgnoredPhysicalDoor);
                    if (!actor.isEmpty() && !door.isEmpty())
                        plan->mCollisionExceptions.emplace_back(actor, door);
                }
        // Older saves and saves written before an actor was promoted to high
        // process contain no per-actor native state. Seed the remaining
        // winning ACHR/ACRE records after applying saved state so those actors
        // still receive low-process ticks without overwriting restored intent.
        seedActors(plan->mActors);
        return PreparedRestore(std::move(plan));
    }

    void OblivionAiService::restore(const ESM4::RuntimeState& state)
    {
        requireMutableRuntime();
        auto plan = prepareRestore(state);
        plan.commit();
    }
}

MWMechanics::OblivionAiService* MWMechanics::packageService(MWWorld::World& world)
{
    const auto* storage = world.runtimeStorage();
    return storage ? storage->mActorPackages.get() : nullptr;
}

const MWMechanics::OblivionAiService* MWMechanics::packageService(const MWWorld::World& world)
{
    const auto* storage = world.runtimeStorage();
    return storage ? storage->mActorPackages.get() : nullptr;
}
