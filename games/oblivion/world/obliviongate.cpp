#include "obliviongate.hpp"
#include <apps/openmw/mwworld/esmstore.hpp>
#include "gatelinks.hpp"
#include <apps/openmw/mwworld/worldimp.hpp>

#include <components/esm/util.hpp>
#include <components/esm4/loadcell.hpp>
#include <components/esm4/loaddoor.hpp>
#include <components/esm4/loadrefr.hpp>
#include <components/esm4/loadwrld.hpp>
#include <games/oblivion/state/miscstats.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <components/misc/strings/algorithm.hpp>

#include <algorithm>
#include <map>
#include <set>
#include <vector>

namespace MWWorld
{
    namespace GateLinks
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

        Partners savedGateLinks(const ESMStore& store, const ESM4::RuntimeState* runtime)
        {
            Partners links;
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
    }

    using namespace GateLinks;

    ESM::RefId oblivionGateLandingCell(World& world, const ESM4::Reference& marker)
    {
        const auto& cell = *world.getStore().get<ESM4::Cell>().find(marker.mParent);
        if (!cell.isExterior())
            return cell.mId;
        const auto location = ESM::positionToExteriorCellLocation(marker.mPos.pos[0], marker.mPos.pos[1], cell.mParent);
        return world.getWorldModel().getExterior(location).getCell()->getId();
    }

    bool isDestroyedOblivionGate(const ESM4::RuntimeReferenceState& gate)
    {
        const auto destroyed = gate.mCustomState.find("obscript.destroyed");
        return destroyed != gate.mCustomState.end() && destroyed->second == ESM4::RuntimeValue(true);
    }

    void finishPlayerGateClosure(ESM4::RuntimeReferenceState& gate, ESM4::RuntimeState* runtime)
    {
        if (isDestroyedOblivionGate(gate))
            return;
        gate.mCustomState["obscript.destroyed"] = true;
        ESM4::incrementPlayerStat(runtime, ESM4::MiscStat::GatesShut);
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
