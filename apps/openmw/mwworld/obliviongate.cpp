#include "obliviongate.hpp"
#include "esmstore.hpp"
#include "oblivionscriptmanager.hpp"
#include "worldimp.hpp"

#include <components/esm/util.hpp>
#include <components/esm4/loadcell.hpp>
#include <components/esm4/loaddoor.hpp>
#include <components/esm4/loadrefr.hpp>
#include <components/esm4/loadwrld.hpp>
#include <components/esm4/runtimestate.hpp>
#include <components/misc/rng.hpp>
#include <components/misc/strings/algorithm.hpp>

#include <algorithm>
#include <map>
#include <set>
#include <vector>

namespace MWWorld
{
    namespace
    {
        bool inPlane(const ESMStore& store, const ESM4::Cell& cell)
        {
            const auto* world = store.search<ESM4::World>(cell.mParentKey);
            return cell.isExterior() && world && (world->mWorldFlags & ESM4::World::WLD_Oblivion);
        }

        ESM::RefId space(const ESM4::Cell& cell)
        {
            return cell.isExterior() ? cell.mParent : ESM::RefId(cell.mId);
        }

        constexpr char partnerKey[] = "native.oblivion_gate.partner";

        constexpr std::string_view dungeonDoorPrefix = "native.oblivion_gate.door.";

        struct DungeonDoors
        {
            std::map<ESM::FormKey, const ESM4::Reference*> partners;
            std::map<ESM::FormKey, ESM::FormKey> cellOwners;
        };

        DungeonDoors savedDungeonDoors(const ESMStore& store, const ESM4::RuntimeState* runtime)
        {
            DungeonDoors result;
            if (!runtime) return result;
            for (const auto& state : runtime->mReferences)
            {
                if (!state.mCustomState.contains(partnerKey) || isDestroyedOblivionGate(state)) continue;
                for (const auto& [field, value] : state.mCustomState)
                {
                    if (!field.starts_with(dungeonDoorPrefix)) continue;
                    const auto* partner = std::get_if<std::string>(&value);
                    if (!partner) continue;
                    const auto* first = store.search<ESM4::Reference>(
                        ESM::FormKey::deserialize(field.substr(dungeonDoorPrefix.size())));
                    const auto* second = store.search<ESM4::Reference>(ESM::FormKey::deserialize(*partner));
                    if (!first || !second) continue;
                    result.partners.emplace(first->mFormKey, second);
                    result.partners.emplace(second->mFormKey, first);
                    result.cellOwners.emplace(first->mParentKey, state.mKey);
                    result.cellOwners.emplace(second->mParentKey, state.mKey);
                }
            }
            return result;
        }

        // Random entrances can lead into a suite of rooms linked by fixed doors.
        std::set<ESM::FormKey> interiorSuite(const ESMStore& store, const ESM::FormKey& start)
        {
            std::set<ESM::FormKey> rooms;
            std::vector<ESM::FormKey> pending{ start };
            const auto& references = store.get<ESM4::Reference>();
            while (!pending.empty())
            {
                const auto key = pending.back();
                pending.pop_back();
                const auto* cell = store.search<ESM4::Cell>(key);
                if (!cell || cell->isExterior() || !rooms.insert(key).second)
                    continue;
                for (const auto* ref : references.getByCell(cell->mId))
                    if (!ref->mDoor.destDoor.isZeroOrUnset())
                        if (const auto* other = references.search(ref->mDoor.destDoor))
                            pending.push_back(other->mParentKey);
            }
            return rooms;
        }

        bool usedSuite(const ESMStore& store, const ESM4::RuntimeReferenceState& gate,
            const std::set<ESM::FormKey>& rooms)
        {
            for (const auto& [field, value] : gate.mCustomState)
            {
                if (!field.starts_with(dungeonDoorPrefix))
                    continue;
                const auto* partner = std::get_if<std::string>(&value);
                if (!partner)
                    continue;
                for (const auto& id : { field.substr(dungeonDoorPrefix.size()), *partner })
                    if (const auto* door = store.search<ESM4::Reference>(ESM::FormKey::deserialize(id)))
                        if (rooms.contains(door->mParentKey))
                            return true;
            }
            return false;
        }

        using GateLinks = std::map<ESM::FormKey, const ESM4::Reference*>;

        GateLinks savedGateLinks(const ESMStore& store, const ESM4::RuntimeState* runtime)
        {
            GateLinks links;
            if (!runtime) return links;
            for (const auto& state : runtime->mReferences)
            {
                const auto it = state.mCustomState.find(partnerKey);
                if (it == state.mCustomState.end() || isDestroyedOblivionGate(state)) continue;
                const auto* id = std::get_if<std::string>(&it->second);
                const auto* outside = store.search<ESM4::Reference>(state.mKey);
                const auto* inside = id ? store.search<ESM4::Reference>(ESM::FormKey::deserialize(*id)) : nullptr;
                if (outside && inside)
                {
                    links.emplace(outside->mFormKey, inside);
                    links.emplace(inside->mFormKey, outside);
                }
            }
            return links;
        }

        bool leadsToSpace(const ESM4::Door& gate, const ESM::RefId& world)
        {
            return std::ranges::any_of(gate.mRandomTeleportDestinations,
                [&](const auto& destination) { return ESM::RefId(destination) == world; });
        }
    }

    ESM::RefId oblivionGateLandingCell(World& world, const ESM4::Reference& marker)
    {
        const auto& cell = *world.getStore().get<ESM4::Cell>().find(marker.mParent);
        if (!cell.isExterior())
            return cell.mId;
        const auto location = ESM::positionToExteriorCellLocation(marker.mPos.pos[0], marker.mPos.pos[1], cell.mParent);
        return world.getWorldModel().getExterior(location).getCell()->getId();
    }

    const ESM4::Reference* OblivionScriptManager::resolveRandomOblivionGate(const ESM4::Reference& entrance)
    {
        // The Tamriel gate owns the pairing. A return trip after loading a save must use the same gate.
        const auto& references = mStore.get<ESM4::Reference>();
        const auto* origin = mStore.search<ESM4::Cell>(entrance.mParentKey);
        const auto* base = mStore.search<ESM4::Door>(entrance.mBaseKey);
        if (!origin || !base || base->mRandomTeleportDestinations.empty()
            || !references.search(entrance.mTeleportMarker)) return nullptr;

        const auto* runtime = mWorld.mOblivionRuntimeState.get();
        const bool gate = base->mDoorFlags & ESM4::Door::Flag_OblivionGate;
        const auto links = savedGateLinks(mStore, runtime);
        const auto dungeon = gate ? DungeonDoors{} : savedDungeonDoors(mStore, runtime);
        const auto& partners = gate ? links : dungeon.partners;
        if (const auto it = partners.find(entrance.mFormKey); it != partners.end())
            return references.search(it->second->mTeleportMarker);

        ESM::FormKey ownerKey = entrance.mFormKey;
        ESM::RefId plane;
        if (gate)
        {
            if (!origin->isExterior() || inPlane(mStore, *origin)) return nullptr;
        }
        else
        {
            // The active city gate owns the cave and citadel choices for this visit.
            // An exit from the upper cave must return to the plane the player entered.
            const auto* exit = findOblivionGateExit(mStore, *origin, runtime);
            if (!exit) return nullptr;
            const auto city = links.find(exit->mFormKey);
            const auto* exterior = mStore.search<ESM4::Cell>(exit->mParentKey);
            if (city == links.end() || !exterior) return nullptr;
            ownerKey = city->second->mFormKey;
            plane = exterior->mParent;
        }

        std::vector<const ESM4::Reference*> candidates;
        for (const auto& other : references)
        {
            if (other.mTeleportMarker.isZeroOrUnset() || !other.mDoor.destDoor.isZeroOrUnset()
                || (other.mFlags & ESM4::Rec_Deleted)) continue;
            const auto* cell = mStore.search<ESM4::Cell>(other.mParentKey);
            if (!cell || !leadsToSpace(*base, space(*cell))) continue;
            if (gate && !inPlane(mStore, *cell)) continue;
            if (!gate && cell->isExterior() && cell->mParent != plane) continue;
            const auto claimed = dungeon.cellOwners.find(cell->mFormKey);
            if (claimed != dungeon.cellOwners.end() && claimed->second != ownerKey) continue;
            const auto* door = mStore.search<ESM4::Door>(other.mBaseKey);
            if (!door || bool(door->mDoorFlags & ESM4::Door::Flag_OblivionGate) != gate
                || !leadsToSpace(*door, space(*origin)) || other.mFormKey == entrance.mFormKey
                || partners.contains(other.mFormKey) || !references.search(other.mTeleportMarker)
                || !mWorld.getOblivionReferenceEnabled(other.mFormKey).value_or(false)) continue;
            if (!gate && !cell->isExterior() && !dungeon.cellOwners.empty()
                && std::ranges::any_of(interiorSuite(mStore, cell->mFormKey), [&](const auto& room) {
                    const auto claim = dungeon.cellOwners.find(room);
                    return claim != dungeon.cellOwners.end() && claim->second != ownerKey;
                }))
                continue;
            candidates.push_back(&other);
        }
        if (candidates.empty()) return nullptr;
        const auto* partner = candidates.size() == 1 ? candidates.front()
            : candidates[Misc::Rng::rollDice(candidates.size(), mWorld.getPrng())];
        auto* owner = referenceState(ownerKey);
        if (!owner || isDestroyedOblivionGate(*owner)) return nullptr;
        const std::string field = gate ? partnerKey : std::string(dungeonDoorPrefix) + entrance.mFormKey.serialize();
        const auto rooms = gate ? std::set<ESM::FormKey>{} : interiorSuite(mStore, partner->mParentKey);
        const bool reused = !rooms.empty() && !usedSuite(mStore, *owner, rooms)
            && std::ranges::any_of(runtime->mReferences, [&](const auto& previous) {
                return isDestroyedOblivionGate(previous) && usedSuite(mStore, previous, rooms);
            });
        owner->mCustomState[field] = partner->mFormKey.serialize();
        if (reused)
        {
            // Reset before the first trigger or GameMode in this visit. Only previously
            // instantiated objects with authored OnReset handlers participate.
            std::set<ESM::FormKey> objects;
            for (const auto& [instance, locals] : mInstances)
                if (const auto* ref = mStore.search<ESM4::Reference>(instance.mContext))
                    if (rooms.contains(ref->mParentKey))
                        objects.insert(instance.mContext);
            for (const auto& key : objects)
            {
                const auto program = scriptFor(key);
                if (!program || !std::ranges::any_of(program->mEntryPoints,
                        [](const auto& entry) { return Misc::StringUtils::ciEqual(entry.mEvent, "onreset"); }))
                    continue;
                if (auto* state = referenceState(key))
                    std::erase_if(state->mCustomState, [](const auto& entry) {
                        return entry.first == "obscript.destroyed" || entry.first.starts_with("obscript.animation_");
                    });
                if (const Ptr ptr = ptrFor(key); !ptr.isEmpty())
                    ptr.getRefData().getAnimationState().mScriptedAnims.clear();
                dispatchObjectEvent(key, "onreset");
            }
        }
        return references.search(partner->mTeleportMarker);
    }

    bool isDestroyedOblivionGate(const ESM4::RuntimeReferenceState& gate)
    {
        const auto destroyed = gate.mCustomState.find("obscript.destroyed");
        return destroyed != gate.mCustomState.end() && destroyed->second == ESM4::RuntimeValue(true);
    }

    bool needsOblivionGateCollapse(const ESM4::RuntimeReferenceState& gate)
    {
        if (!isDestroyedOblivionGate(gate)) return false;
        const auto group = gate.mCustomState.find("obscript.animation_group");
        return group == gate.mCustomState.end()
            || group->second != ESM4::RuntimeValue(std::string("unequip"));
    }

    const ESM4::Reference* pairedOblivionGate(const ESMStore& store, const ESM4::RuntimeState* runtime,
        const ESM4::Reference& door)
    {
        const auto links = savedGateLinks(store, runtime);
        const auto it = links.find(door.mFormKey);
        return it == links.end() ? nullptr : it->second;
    }

    const ESM4::Reference* findOblivionGateExit(const ESMStore& store, const ESM4::Cell& origin,
        const ESM4::RuntimeState* runtime)
    {
        if (origin.isExterior() && !inPlane(store, origin)) return nullptr;
        std::map<ESM::RefId, std::vector<ESM::RefId>> links;
        std::map<ESM::RefId, std::vector<const ESM4::Reference*>> gates;
        for (const auto& [key, other] : savedGateLinks(store, runtime))
        {
            const auto* door = store.search<ESM4::Reference>(key);
            const auto* from = store.search<ESM4::Cell>(door->mParentKey);
            if (from && inPlane(store, *from))
                gates[space(*from)].push_back(door);
        }
        for (const auto& [key, other] : savedDungeonDoors(store, runtime).partners)
        {
            const auto* door = store.search<ESM4::Reference>(key);
            const auto* from = store.search<ESM4::Cell>(door->mParentKey);
            const auto* to = store.search<ESM4::Cell>(other->mParentKey);
            if (from && to) links[space(*from)].push_back(space(*to));
        }
        for (const auto& door : store.get<ESM4::Reference>())
        {
            if (door.mDoor.destDoor.isZeroOrUnset()) continue;
            const auto* other = store.get<ESM4::Reference>().search(door.mDoor.destDoor);
            const auto* from = store.search<ESM4::Cell>(door.mParentKey);
            const auto* to = other ? store.search<ESM4::Cell>(other->mParentKey) : nullptr;
            if (!from || !to || (from->isExterior() && !inPlane(store, *from))) continue;
            if (to->isExterior() && !inPlane(store, *to))
            {
                const auto* inside = store.search<ESM4::Door>(door.mBaseKey);
                const auto* outside = store.search<ESM4::Door>(other->mBaseKey);
                // The Great Gate has an ordinary return door on the Oblivion side.
                if (inPlane(store, *from) && other->mDoor.destDoor == door.mId && inside && outside
                    && (outside->mDoorFlags & ESM4::Door::Flag_OblivionGate))
                    gates[space(*from)].push_back(&door);
            }
            else
                links[space(*from)].push_back(space(*to));
        }
        const ESM4::Reference* exit = nullptr;
        std::set<ESM::RefId> visited;
        std::vector<ESM::RefId> pending{space(origin)};
        while (!pending.empty())
        {
            const auto current = pending.back();
            pending.pop_back();
            if (!visited.insert(current).second) continue;
            if (const auto it = gates.find(current); it != gates.end())
                for (const auto* candidate : it->second)
                {
                    if (exit) return nullptr;
                    exit = candidate;
                }
            if (const auto it = links.find(current); it != links.end())
                pending.insert(pending.end(), it->second.begin(), it->second.end());
        }
        return exit;
    }
}
