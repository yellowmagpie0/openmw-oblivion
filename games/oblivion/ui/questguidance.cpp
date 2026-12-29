#include <games/oblivion/world/pathgrids.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/runtimestorage.hpp>
#include <games/oblivion/mechanics/oblivionquestguidance.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>

#include <algorithm>
#include <deque>
#include <map>
#include <queue>
#include <set>
#include <sstream>
#include <tuple>

#include <components/esm4/aiconditions.hpp>
#include <games/oblivion/rules/cellcondition.hpp>
#include <games/oblivion/rules/crimerules.hpp>
#include <components/esm4/loadacti.hpp>
#include <components/esm4/loadglob.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadqust.hpp>
#include <components/esm/util.hpp>
#include <components/esm4/loadscpt.hpp>
#include <components/esm4/loadwrld.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <games/oblivion/mechanics/oblivionai.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>

#include <apps/openmw/mwworld/class.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <games/oblivion/world/obliviontrespass.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <apps/openmw/mwworld/worldspaceutils.hpp>

#include "questguidance.hpp"

namespace
{
    ESM::RefId mapSpace(const ESM4::Cell& cell)
    {
        return cell.isExterior() ? cell.mParent : ESM::RefId(cell.mId);
    }
}

namespace MWMechanics
{
    std::optional<osg::Vec3f> OblivionAiService::interiorMapPosition(
        const ESM::FormKey& cell, const ESM::RefId& atlas) const
    {
        // A new game or an interior save may have no previous exterior.
        // Follow the shortest chain of placed teleport doors without
        // instantiating the rooms. A lock does not move the building.
        const auto& store = mWorld.getStore();
        std::set<ESM::FormKey> visited{ cell };
        std::vector<ESM::FormKey> pending{ cell };
        DoorStateCache states;
        for (std::size_t i = 0; i < pending.size(); ++i)
        {
            const auto doors = mUnloadedDoorsByCell.find(pending[i]);
            if (doors == mUnloadedDoorsByCell.end())
                continue;
            for (const auto index : doors->second)
            {
                const auto& door = mUnloadedLocations[index];
                const auto target = mUnloadedLocationByReference.find(door.mTeleportDoor);
                if (target == mUnloadedLocationByReference.end())
                    continue;
                const auto& next = mUnloadedLocations[target->second].mCell;
                if (visited.contains(next) || !currentDoorState(door, &states).mAvailable)
                    continue;
                visited.insert(next);
                const auto* destination = store.search<ESM4::Cell>(next);
                if (!destination)
                    continue;
                if (!destination->isExterior())
                    pending.push_back(next);
                else if (MWWorld::resolveWorldspaceInheritance(store.get<ESM4::World>(), destination->mParent,
                             ESM4::World::UseFlag_Map) == atlas)
                    return door.mTeleportPosition;
            }
        }
        return {};
    }

    MWWorld::QuestDestination OblivionAiService::questDestination(
        const ESM::FormKey& reference, const MWWorld::Ptr& player) const
    {
        MWWorld::QuestDestination result;
        const auto entry = mUnloadedLocationByReference.find(reference);
        if (entry == mUnloadedLocationByReference.end()
            || !MWWorld::Game::getReferenceEnabled(mWorld, reference).value_or(false))
            return result;

        const auto& location = mUnloadedLocations[entry->second];
        const auto& store = mWorld.getStore();
        ESM::FormKey cellKey = location.mCell;
        osg::Vec3f position = location.mPosition;
        const auto ptr = loadedPtrFor(reference);
        if (!ptr.isEmpty() && ptr.getBase()->isDeleted())
            return result;
        // An actor can finish a scheduled trip while its old cell still retains a Ptr.
        // Use the same logical position as package targeting until promotion reconciles it.
        if (const auto logical = mActors.find(reference); logical != mActors.end() && logical->second.mAbstractPositionDirty
            && !logical->second.mState.mLastValidCell.isNull())
        {
            cellKey = logical->second.mState.mLastValidCell;
            position = logical->second.mState.mLastValidPosition.asVec3();
        }
        else if (!ptr.isEmpty() && ptr.isInCell())
        {
            const auto* cell = store.get<ESM4::Cell>().search(ptr.getCell()->getCell()->getId());
            if (!cell)
                return result;
            cellKey = cell->mFormKey;
            position = ptr.getRefData().getPosition().asVec3();
            result.mLabel = ptr.getClass().getName(ptr);
        }
        else if (const auto* actor = state(reference); actor && !actor->mLastValidCell.isNull())
        {
            cellKey = actor->mLastValidCell;
            position = actor->mLastValidPosition.asVec3();
        }
        else if (const auto* saved = savedReferenceState(reference))
        {
            if (saved->mDeleted)
                return result;
            cellKey = saved->mCell;
            position = saved->mPosition.asVec3();
        }

        const auto* targetCell = store.search<ESM4::Cell>(cellKey);
        if (!targetCell)
            return result;
        if (result.mLabel.empty())
        {
            if (const auto* npc = store.search<ESM4::Npc>(location.mBase))
                result.mLabel = MWWorld::oblivionActorName(location.mBase, npc->mFullName);
            else if (const auto* placed = store.search<ESM4::Reference>(reference))
                result.mLabel = placed->mFullName;
        }
        if (result.mLabel.empty())
            if (const auto* activator = store.search<ESM4::Activator>(location.mBase))
                result.mLabel = activator->mFullName;
        if (result.mLabel.empty())
            result.mLabel = targetCell->mFullName;
        // A quest can target an unnamed XMarker in the persistent exterior
        // cell. Give that point its nearby named landmark on the compass.
        if (result.mLabel.empty() && targetCell->isExterior())
        {
            const float radius = static_cast<float>(ESM::getCellSize(targetCell->mParent));
            float nearest = radius * radius;
            for (const auto index : mNamedMapMarkers)
            {
                const auto& landmark = mUnloadedLocations[index];
                const auto delta = landmark.mPosition - position;
                const float distance = delta.x() * delta.x() + delta.y() * delta.y();
                if (distance >= nearest)
                    continue;
                const auto* cell = store.search<ESM4::Cell>(landmark.mCell);
                if (!cell || !cell->isExterior() || cell->mParent != targetCell->mParent
                    || !MWWorld::Game::getReferenceEnabled(mWorld, landmark.mReference).value_or(false))
                    continue;
                if (const auto* marker = store.search<ESM4::Reference>(landmark.mReference))
                {
                    nearest = distance;
                    result.mLabel = marker->mFullName;
                }
            }
        }

        const auto* playerCell = player.getCell()->getCell();
        const ESM::RefId playerSpace = playerCell->getWorldSpace();
        const ESM::RefId targetSpace = mapSpace(*targetCell);
        ESM::RefId preferredExterior = playerCell->isExterior() ? playerSpace : ESM::RefId{};
        const auto setExterior = [&](const MWWorld::QuestMarker& marker) {
            if (preferredExterior.empty())
                preferredExterior = MWWorld::resolveWorldspaceInheritance(
                    store.get<ESM4::World>(), marker.mSpace, ESM4::World::UseFlag_Map);
            if (!result.mWorldMap
                || (marker.mSpace == preferredExterior && result.mWorldMap->mSpace != preferredExterior))
                result.mWorldMap = marker;
        };
        const auto doorMarker = [&](const UnloadedLocation& door, ESM::RefId space) {
            auto doorPosition = door.mPosition;
            if (const auto resident = loadedPtrFor(door.mReference); !resident.isEmpty())
                doorPosition = resident.getRefData().getPosition().asVec3();
            return MWWorld::QuestMarker{ space, doorPosition, true };
        };
        // Most exterior objectives use one entrance. Start with the world's cached
        // lookup and index the snapshot only if the search expands to other doors.
        std::optional<OblivionSavedReferenceIndex> references;
        const UnloadedLocation* firstDoor = nullptr;
        const auto canUseDoor = [&](const UnloadedLocation& door, const ESM4::Cell& source, const ESM4::Cell& destination) {
            if (!firstDoor)
                firstDoor = &door;
            else if (firstDoor != &door && !references && mWorld.runtimeStorage()->mSnapshots.mActive)
                references.emplace(mWorld.runtimeStorage()->mSnapshots.mActive->mReferences);
            const auto state = currentDoorState(door, nullptr, references ? &*references : nullptr);
            if (!state.mAvailable)
                return false;
            if (!state.mLocked || MWWorld::Game::playerHasItem(mWorld, state.mKey))
                return true;
            // Evaluate exit rights in the room the route would enter. An NPC's
            // locked front door can still be used to leave their house.
            const auto destinationFlags = MWWorld::Game::getCellFlags(mWorld, destination);
            if (source.isExterior() || source.mOwner.isZeroOrUnset()
                || (!destination.isExterior() && !(destinationFlags & ESM4::CELL_Public)))
                return false;
            const auto* placed = store.search<ESM4::Reference>(door.mReference);
            if (!placed)
                return false;
            int level = placed->mLockLevel;
            if (const auto resident = loadedPtrFor(door.mReference); !resident.isEmpty())
                level = resident.getCellRef().getLockLevel();
            else if (const auto* saved = references ? references->find(door.mReference) : savedReferenceState(door.mReference))
                level = saved->mLockLevel;
            const auto trespass = MWWorld::oblivionActorTrespassing(mWorld, player, {}, source.mFormKey);
            return ESM4::playerHasTrespassExitExemption({ trespass.value_or(false), true, true,
                static_cast<std::uint8_t>(level), true, static_cast<std::uint8_t>(destinationFlags) });
        };
        // A single interior may contain several disconnected sewer passages. Track
        // which side of each teleport we can walk to, including its XTEL landing.
        using Stop = std::pair<ESM::FormKey, std::optional<std::uint32_t>>;
        const auto stopAt = [&](const ESM4::Cell& cell, const osg::Vec3f& point) {
            Stop stop{ cell.mFormKey, std::nullopt };
            if (!cell.isExterior())
                if (const auto* grid = MWWorld::gamePathgrids(store).graphForCell(cell.mFormKey))
                    stop.second = grid->nearestEnabledNode({ point.x(), point.y(), point.z() });
            return stop;
        };
        const auto canWalk = [&](const Stop& from, const Stop& to) {
            if (!from.second || !to.second || from.second == to.second)
                return true;
            const auto* grid = MWWorld::gamePathgrids(store).graphForCell(from.first);
            return static_cast<bool>(grid->route(*from.second, *to.second));
        };
        const auto* origin = store.get<ESM4::Cell>().search(playerCell->getId());
        const Stop start = origin ? stopAt(*origin, player.getRefData().getPosition().asVec3()) : Stop{};
        const Stop goal = stopAt(*targetCell, position);
        if (playerSpace == targetSpace && canWalk(start, goal))
        {
            result.mNearby = MWWorld::QuestMarker{ targetSpace, position };
            result.mInCurrentInterior = !playerCell->isExterior();
        }
        if (targetCell->isExterior())
            setExterior({ targetSpace, position });

        // Walk the existing incoming XTEL index back from the target. This
        // preserves one-way links, and does not materialize other cells.
        using MapStep = std::pair<Stop, bool>;
        const MapStep initial{ goal, !playerCell->isExterior() && targetCell->isExterior() };
        std::deque<MapStep> pending{ initial };
        std::set<MapStep> visitedSteps{ initial };
        while (!pending.empty() && !(result.mNearby && result.mWorldMap && result.mWorldMap->mSpace == preferredExterior))
        {
            const auto [current, crossedExterior] = pending.front();
            pending.pop_front();
            if (crossedExterior && result.mWorldMap && result.mWorldMap->mSpace == preferredExterior)
                continue;
            const auto incoming = mUnloadedDoorsByDestinationCell.find(current.first);
            if (incoming == mUnloadedDoorsByDestinationCell.end())
                continue;
            const auto& currentCell = *store.search<ESM4::Cell>(current.first);
            for (const auto index : incoming->second)
            {
                const auto& door = mUnloadedLocations[index];
                const auto* source = store.search<ESM4::Cell>(door.mCell);
                if (!source)
                    continue;
                const Stop departure = stopAt(*source, door.mPosition);
                const MapStep next{ departure, crossedExterior || (!playerCell->isExterior() && source->isExterior()) };
                if (visitedSteps.contains(next) || !canUseDoor(door, *source, currentCell)
                    || (current.second && !canWalk(stopAt(currentCell, door.mTeleportPosition), current)))
                    continue;

                const auto space = mapSpace(*source);
                const auto marker = doorMarker(door, space);
                if (!crossedExterior && !result.mNearby && space == playerSpace && canWalk(start, departure))
                    result.mNearby = marker;
                if (source->isExterior())
                    setExterior(marker);
                // An exterior gate can project the target onto the parent map.
                // Beyond this point an indoor player needs a separate route
                // from their own room to the outdoors.
                if (!source->isExterior() || space != playerSpace)
                {
                    visitedSteps.insert(next);
                    pending.push_back(next);
                }
            }
        }

        // The world map can guide the player to a dungeon entrance even
        // when an interior's AI pathgrid does not cover the player's route.
        // Work back through usable load doors and keep detailed indoor
        // directions on the connected route above.
        if (!result.mWorldMap && !targetCell->isExterior())
        {
            std::deque<ESM::FormKey> cells{ targetCell->mFormKey };
            std::set<ESM::FormKey> visited{ targetCell->mFormKey };
            while (!cells.empty() && !(result.mWorldMap && result.mWorldMap->mSpace == preferredExterior))
            {
                const auto key = cells.front();
                cells.pop_front();
                const auto incoming = mUnloadedDoorsByDestinationCell.find(key);
                if (incoming == mUnloadedDoorsByDestinationCell.end())
                    continue;
                const auto& current = *store.search<ESM4::Cell>(key);
                for (const auto index : incoming->second)
                {
                    const auto& door = mUnloadedLocations[index];
                    const auto* source = store.search<ESM4::Cell>(door.mCell);
                    if (!source || visited.contains(door.mCell) || !canUseDoor(door, *source, current))
                        continue;
                    if (source->isExterior())
                        setExterior(doorMarker(door, mapSpace(*source)));
                    visited.insert(door.mCell);
                    if (!source->isExterior() || mapSpace(*source) != preferredExterior)
                        cells.push_back(door.mCell);
                }
            }
            if (!playerCell->isExterior())
                return result;
            if (!result.mNearby && result.mWorldMap && result.mWorldMap->mSpace == playerSpace)
                result.mNearby = result.mWorldMap;
        }

        // Walled cities and their districts are separate exterior worldspaces.
        // Their gates can land many grid cells from the quest's map marker.
        if (playerCell->isExterior() && !result.mNearby && result.mWorldMap && result.mWorldMap->mSpace != playerSpace)
        {
            std::vector<ESM::RefId> frontier{ result.mWorldMap->mSpace };
            std::set<ESM::RefId> seen{ frontier.front() };
            const auto playerPosition = player.getRefData().getPosition().asVec3();
            while (!frontier.empty() && !result.mNearby)
            {
                std::vector<ESM::RefId> next;
                std::optional<std::pair<float, ESM::FormKey>> best;
                for (const auto& space : frontier)
                {
                    const auto gates = mExteriorGatesByDestination.find(space);
                    if (gates == mExteriorGatesByDestination.end())
                        continue;
                    for (const auto index : gates->second)
                    {
                        const auto& door = mUnloadedLocations[index];
                        const auto& landing = mUnloadedLocations[mUnloadedLocationByReference.at(door.mTeleportDoor)];
                        const auto& from = *store.search<ESM4::Cell>(door.mCell);
                        if (seen.contains(from.mParent) || !canUseDoor(door, from, *store.search<ESM4::Cell>(landing.mCell)))
                            continue;
                        if (from.mParent == playerSpace)
                        {
                            const auto marker = doorMarker(door, playerSpace);
                            const auto cost = std::pair{ (marker.mPosition - playerPosition).length2(), door.mReference };
                            if (!best || cost < *best)
                            {
                                best = cost;
                                result.mNearby = marker;
                            }
                        }
                        else if (seen.insert(from.mParent).second)
                            next.push_back(from.mParent);
                    }
                }
                frontier = std::move(next);
            }
        }

        // An interior on the far side of the map is a separate walk to the
        // exterior. Find the first usable door on that leg.
        if (playerCell->isExterior() || result.mNearby || !result.mWorldMap)
            return result;
        if (!origin)
            return result;
        // Compare equal-door routes by walking distance. A short ladder exit
        // and a trip across several long sewer corridors can have the same
        // number of load doors.
        struct ExitPath
        {
            unsigned mDoors;
            float mDistance;
            Stop mStop;
            osg::Vec3f mArrival;
            std::optional<MWWorld::QuestMarker> mFirst;
        };
        const auto longer = [](const ExitPath& left, const ExitPath& right) {
            return std::tie(left.mDoors, left.mDistance, left.mStop)
                > std::tie(right.mDoors, right.mDistance, right.mStop);
        };
        std::priority_queue<ExitPath, std::vector<ExitPath>, decltype(longer)> exits(longer);
        exits.push({ 0, 0.f, start, player.getRefData().getPosition().asVec3(), std::nullopt });
        std::set<Stop> visited;
        const auto& worlds = store.get<ESM4::World>();
        const auto targetMap = MWWorld::resolveWorldspaceInheritance(worlds, result.mWorldMap->mSpace, ESM4::World::UseFlag_Map);
        while (!exits.empty())
        {
            const auto path = exits.top();
            exits.pop();
            if (!visited.insert(path.mStop).second)
                continue;
            const auto& currentCell = *store.search<ESM4::Cell>(path.mStop.first);
            if (currentCell.isExterior())
            {
                result.mNearby = path.mFirst;
                return result;
            }
            const auto outgoing = mUnloadedDoorsByCell.find(path.mStop.first);
            if (outgoing == mUnloadedDoorsByCell.end())
                continue;
            for (const auto index : outgoing->second)
            {
                const auto& door = mUnloadedLocations[index];
                const auto landing = mUnloadedLocationByReference.find(door.mTeleportDoor);
                if (landing == mUnloadedLocationByReference.end())
                    continue;
                const auto* destination = store.search<ESM4::Cell>(mUnloadedLocations[landing->second].mCell);
                if (!destination || (destination->isExterior()
                    && MWWorld::resolveWorldspaceInheritance(worlds, mapSpace(*destination), ESM4::World::UseFlag_Map) != targetMap))
                    continue;
                const Stop next = stopAt(*destination, door.mTeleportPosition);
                if (visited.contains(next) || !canUseDoor(door, currentCell, *destination)
                    || !canWalk(path.mStop, stopAt(currentCell, door.mPosition)))
                    continue;
                const auto first = path.mFirst ? *path.mFirst : doorMarker(door, playerSpace);
                const float distance = path.mDistance + (door.mPosition - path.mArrival).length();
                exits.push({ path.mDoors + 1, distance, next, door.mTeleportPosition, first });
            }
        }
        return result;
    }
}

namespace MWWorld
{
    using namespace QuestProjection;

    namespace
    {
        std::string conditionParameter(const ESM4::ConditionParameter& parameter)
        {
            return parameter.mIsFormId ? parameter.mReferenceKey.serialize() : std::to_string(parameter.mNumber);
        }

        void describeConditions(std::ostringstream& out, std::span<const ESM4::PackageCondition> conditions,
            const ESM4::NativeConditionEvaluationContext& context)
        {
            for (const auto& condition : conditions)
            {
                out << "    " << ESM4::conditionFunctionName(condition.mFunction) << '('
                    << conditionParameter(condition.mParameter1) << ", " << conditionParameter(condition.mParameter2)
                    << ") " << ESM4::conditionOperatorName(condition.mOperator) << ' ';
                if (condition.mUseGlobal)
                    out << condition.mComparisonGlobalKey.serialize();
                else
                    out << condition.mComparisonValue;
                if (condition.mRunOnTarget)
                    out << " [target]";
                switch (condition.mFunction)
                {
                    case ESM4::FUN_GetScriptVariable:
                    case ESM4::FUN_GetQuestRunning:
                    case ESM4::FUN_GetStage:
                    case ESM4::FUN_GetStageDone:
                    case ESM4::FUN_GetGlobalValue:
                    case ESM4::FUN_GetQuestVariable:
                    case ESM4::FUN_GetDeadCount:
                    case ESM4::FUN_GetInCellParam:
                    {
                        auto standalone = condition;
                        standalone.mOr = false;
                        const auto result = ESM4::evaluateNativeConditions({ &standalone, 1 }, context);
                        if (result == ESM4::ConditionResult::True)
                            out << " [met now]";
                        else if (result == ESM4::ConditionResult::False)
                            out << " [unmet now]";
                        break;
                    }
                }
                out << (condition.mOr ? " OR\n" : "\n");
            }
        }

        const ESM4::ScriptDefinition* findResult(
            std::span<const ESM4::ScriptDefinition> definitions, std::uint32_t ordinal)
        {
            for (const auto& definition : definitions)
                if (definition.hasPayload() && ordinal-- == 0)
                    return &definition;
            return nullptr;
        }

        void describeScriptGuards(
            std::ostringstream& out, const ESM4::ScriptDefinition* definition, std::span<const std::uint32_t> guards)
        {
            if (!definition || guards.empty())
                return;
            std::istringstream source(definition->scriptSource);
            std::string line;
            std::uint32_t number = 0;
            for (const auto guard : guards)
            {
                while (number < guard && std::getline(source, line))
                    ++number;
                if (number != guard)
                    break;
                const auto first = line.find_first_not_of(" \t");
                const auto last = line.find_last_not_of(" \t\r");
                if (first != std::string::npos && last != std::string::npos && first <= last)
                    out << "    Script guard: " << line.substr(first, last - first + 1) << '\n';
            }
        }
    }

    std::vector<OblivionJournalQuest> getOblivionJournal(const MWBase::World& world)
    {
        std::vector<OblivionJournalQuest> result;
        const auto* native = getNativeWorld(world);
        const auto* scripts = native ? MWWorld::scriptHost(*native) : nullptr;
        if (!scripts)
            return result;

        const auto context = questConditionContext(world, *scripts);
        for (const auto& quest : world.getStore().get<ESM4::Quest>())
        {
            const auto* state = scripts->findQuestState(quest.mFormKey);
            if (!state || quest.mQuestName.empty() || state->mCompletedStages.empty())
                continue;

            auto row = projectQuest(quest, *state, context);
            // A quest can set up topics or actors well before its first
            // journal entry (NDPilgrim stage 5). Targets on the record
            // describe later stages too. They do not announce the quest.
            if (row.mSteps.empty() && !row.mIncompleteHistory && !row.mFinished)
                continue;
            result.push_back(std::move(row));
        }
        std::ranges::sort(result,
            [](const auto& a, const auto& b) { return std::tie(a.mTitle, a.mQuest) < std::tie(b.mTitle, b.mQuest); });
        return result;
    }

    std::string getOblivionJournalDebug(const MWBase::World& world, const ESM::FormKey& key)
    {
        const auto* native = getNativeWorld(world);
        const auto* scripts = native ? MWWorld::scriptHost(*native) : nullptr;
        const auto& store = world.getStore();
        const auto* quest = scripts ? store.search<ESM4::Quest>(key) : nullptr;
        const auto* state = quest ? scripts->findQuestState(key) : nullptr;
        if (!state)
            return {};

        const auto context = questConditionContext(world, *scripts);
        std::ostringstream out;
        out << "DEBUG — quest spoilers\n"
            << quest->mEditorId << " (" << key.serialize() << ")\nCurrent stage " << state->mStage << " | Quest script "
            << (state->mRunning ? "running" : "stopped") << "\nReached stages";
        for (const int stage : state->mCompletedStages)
            out << ' ' << stage;
        out << "\n\nPossible progression sources\n"
               "Static calls can be conditional. Indirect calls may be unresolved.\n";
        bool foundSource = false;
        for (const auto& source : scripts->findQuestStageSources(key))
        {
            if (source.mStage && reached(*state, *source.mStage))
                continue;
            foundSource = true;
            if (source.mStage)
                out << "Stage " << *source.mStage;
            else
                out << "Dynamic stage";
            out << " — " << ObScript::toString(source.mUnit.mContext) << ' ' << source.mUnit.mOwner.serialize();
            if (source.mUnit.mStage)
                out << " stage " << *source.mUnit.mStage;
            if (source.mUnit.mStageEntry)
                out << " entry " << *source.mUnit.mStageEntry;
            out << " / " << source.mEvent << " / line " << source.mLine << '\n';
            const ESM4::ScriptDefinition* definition = nullptr;
            if (source.mUnit.mContext == ObScript::ExecutionContext::DialogueResult)
            {
                if (const auto* info = store.search<ESM4::DialogInfo>(source.mUnit.mOwner))
                {
                    if (!info->mResponses.empty())
                        out << "    “" << info->mResponses.front().mText << "”\n";
                    describeConditions(out, info->mCanonicalConditions, context);
                    definition = findResult(info->mResultScripts, source.mUnit.mOrdinal);
                }
            }
            else if (source.mUnit.mContext == ObScript::ExecutionContext::QuestResult)
            {
                if (const auto* owner = store.search<ESM4::Quest>(source.mUnit.mOwner))
                    definition = findResult(owner->mResultScripts, source.mUnit.mOrdinal);
            }
            else if (const auto* script = store.search<ESM4::Script>(source.mUnit.mOwner))
                definition = &script->mScript;
            describeScriptGuards(out, definition, source.mGuardLines);
        }
        if (!foundSource)
            out << "Progression source unresolved.\n";
        out << "\nUnreached authored stages\n";
        bool foundStage = false;
        for (const auto& entry : quest->mJournalEntries)
        {
            if (reached(*state, entry.mStage))
                continue;
            foundStage = true;
            out << "Stage " << entry.mStage;
            if (entry.mFlags & ESM4::Quest::JournalEntry::CompleteQuest)
                out << " [completion]";
            if (!entry.mText.empty())
                out << " — " << entry.mText;
            out << '\n';
            describeConditions(out, entry.mConditions, context);
        }
        if (!foundStage)
            out << "None.\n";
        return out.str();
    }

    bool shouldTrackOblivionQuestUpdate(
        const MWBase::World& world, const ESM::FormKey& tracked, const ESM::FormKey& updated)
    {
        if (updated == tracked)
            return true;
        // A visible update fills an empty Active Quest. Older saves without
        // a selected form can already have an open journal.
        return std::ranges::none_of(getOblivionJournal(world), [&](const auto& other) {
            if (other.mFinished)
                return false;
            return tracked.isNull() ? other.mQuest != updated && !other.mSteps.empty() : other.mQuest == tracked;
        });
    }

    std::optional<QuestObjective> getOblivionQuestObjective(MWBase::World& world, const ESM::FormKey& tracked)
    {
        auto* native = world.getGameProfile() == ESM::GameProfile::Oblivion ? dynamic_cast<World*>(&world) : nullptr;
        const auto* scripts = native ? MWWorld::scriptHost(*native) : nullptr;
        const auto* ai = native ? MWMechanics::packageService(*native) : nullptr;
        if (!scripts || !ai)
            return std::nullopt;
        const auto player = world.getPlayerPtr();
        if (player.isEmpty() || !player.isInCell())
            return std::nullopt;

        const auto& store = world.getStore();
        const auto journalContext = questConditionContext(world, *scripts);
        auto context = journalContext;
        const ESM::FormKey* reference = nullptr;
        // A target can switch as soon as the player acquires or hands in
        // an item, without any change to the last earned journal entry.
        context.mResolve = [&](const auto& condition, auto subject, bool opposite) {
            // Seeking Your Roots checks the individual contact, including
            // when the player and that contact are in different cells.
            if (reference && condition.mFunction == ESM4::FUN_GetDead && subject == ESM4::ConditionSubject::Self)
                return ESM4::ConditionValue::value(scripts->isDead(*reference));
            if (condition.mFunction == ESM4::FUN_GetItemCount && subject == ESM4::ConditionSubject::Self)
            {
                const auto& item = condition.mParameter1.mReferenceKey;
                return item.isNull() ? ESM4::ConditionValue::missing()
                                     : ESM4::ConditionValue::value(Game::playerItemCount(*native, item));
            }
            return journalContext.mResolve(condition, subject, opposite);
        };
        const auto* interior = player.getCell()->isExterior() ? nullptr
            : store.get<ESM4::Cell>().search(player.getCell()->getCell()->getId());
        const auto inPlayerCell = [&](const ESM4::PackageCondition& condition) {
            if (condition.mFunction != ESM4::FUN_GetInCell && (condition.mFunction != ESM4::FUN_GetInCellParam
                    || ESM4::runtimeReferenceKey(condition.mParameter2.mReferenceKey) != ESM::FormKey::dynamic("player", 1)))
                return false;
            const auto* cell = store.search<ESM4::Cell>(condition.mParameter1.mReferenceKey);
            return ESM4::cellConditionMatches(store.get<ESM4::Cell>().search(player.getCell()->getCell()->getId()), cell);
        };
        auto outside = context;
        outside.mResolve = [&](const auto& condition, auto subject, bool opposite) {
            if (subject == ESM4::ConditionSubject::Self && inPlayerCell(condition))
                return ESM4::ConditionValue::value(0);
            return context.mResolve(condition, subject, opposite);
        };

        struct Candidate
        {
            const ESM4::Quest* mQuest;
            const ESM4::RuntimeQuestState* mState;
        };
        std::vector<Candidate> quests;
        for (const auto& quest : store.get<ESM4::Quest>())
        {
            const auto* state = scripts->findQuestState(quest.mFormKey);
            const bool manual = tracked == quest.mFormKey && !tracked.isNull();
            if (!state || quest.mQuestName.empty()
                || (!manual && (!state->mRunning || state->mCompletedStages.empty())))
                continue;
            quests.emplace_back(&quest, state);
        }
        // Resolve doors in selection order. A lower-priority quest may need an
        // entire cross-world route that the compass will never display.
        std::sort(quests.begin(), quests.end(), [&](const auto& a, const auto& b) {
            const auto& left = *a.mQuest;
            const auto& right = *b.mQuest;
            if ((left.mFormKey == tracked) != (right.mFormKey == tracked))
                return left.mFormKey == tracked;
            if (left.mData.priority != right.mData.priority)
                return left.mData.priority > right.mData.priority;
            return left.mFormKey < right.mFormKey;
        });

        std::optional<QuestObjective> textOnly;
        for (const auto& [record, state] : quests)
        {
            const auto& quest = *record;
            auto journal = projectQuest(quest, *state, journalContext);
            if (journal.mFinished)
            {
                // Completion clears guidance until the next note or an
                // explicit selection, even if another quest has a target.
                if (quest.mFormKey == tracked)
                    return std::nullopt;
                continue;
            }
            QuestObjective candidate{ quest.mFormKey, std::move(journal.mTitle), {}, {} };
            if (!journal.mSteps.empty())
                candidate.mText = std::move(journal.mSteps.back().mText);
            bool arrived = false;
            const auto stage = std::lower_bound(state->mCompletedStages.begin(), state->mCompletedStages.end(), state->mStage);
            for (const auto& target : quest.mTargets)
            {
                reference = &target.mReference;
                if (ESM4::evaluateNativeConditions(target.mConditions, context) != ESM4::ConditionResult::True)
                {
                    // Some objectives hide their marker when the player enters the room.
                    // Keep the current lead instead of switching to another quest at the door.
                    if (!arrived && !candidate.mText.empty() && std::ranges::any_of(target.mConditions, inPlayerCell))
                        arrived = ESM4::evaluateNativeConditions(target.mConditions, outside) == ESM4::ConditionResult::True;
                    // Entering a targeted door can advance the journal to an
                    // exploration stage with no marker until the next conversation.
                    if (!arrived && !candidate.mText.empty() && interior
                        && stage != state->mCompletedStages.begin())
                    {
                        const auto* door = store.search<ESM4::Reference>(target.mReference);
                        const auto* landing = door && !door->mDoor.destDoor.isZeroOrUnset()
                            ? store.get<ESM4::Reference>().search(door->mDoor.destDoor) : nullptr;
                        const auto* actor = ai->state(target.mReference);
                        const bool joinedActor = actor && actor->mCell == interior->mFormKey;
                        if ((landing && landing->mParent == interior->mId) || joinedActor)
                        {
                            // A scene can advance several silent stages while the
                            // actor named by the last journal entry is still here.
                            const int previousStage = joinedActor && journal.mSteps.back().mStage < state->mStage
                                ? journal.mSteps.back().mStage : *std::prev(stage);
                            auto beforeEntry = context;
                            beforeEntry.mResolve = [&](const auto& condition, auto subject, bool opposite) {
                                if (condition.mFunction == ESM4::FUN_GetStage && condition.mParameter1.mReferenceKey == quest.mFormKey)
                                    return ESM4::ConditionValue::value(previousStage);
                                return context.mResolve(condition, subject, opposite);
                            };
                            arrived = ESM4::evaluateNativeConditions(target.mConditions, beforeEntry) == ESM4::ConditionResult::True;
                        }
                    }
                    continue;
                }
                auto destination = ai->questDestination(target.mReference, player);
                // Keep a known target while its NPC is behind a locked door. The
                // label and quest stay active even when there is no usable route.
                if (!destination.mLabel.empty() || destination.mNearby || destination.mWorldMap)
                    candidate.mDestinations.push_back(std::move(destination));
            }
            if (quest.mFormKey == tracked || arrived || !candidate.mDestinations.empty())
                return candidate;
            if (!textOnly && !candidate.mText.empty())
                textOnly = std::move(candidate);
        }
        return textOnly;
    }
}
