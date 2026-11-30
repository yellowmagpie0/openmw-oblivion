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

        bool leadsToWorld(const ESM4::Door& gate, const ESM::RefId& world)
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
        if (!origin || !base || !origin->isExterior() || !(base->mDoorFlags & ESM4::Door::Flag_OblivionGate)
            || base->mRandomTeleportDestinations.empty() || !references.search(entrance.mTeleportMarker))
            return nullptr;

        const auto links = savedGateLinks(mStore, mWorld.mOblivionRuntimeState.get());
        if (const auto it = links.find(entrance.mFormKey); it != links.end())
            return references.search(it->second->mTeleportMarker);
        if (inPlane(mStore, *origin)) return nullptr;

        std::vector<const ESM4::Reference*> candidates;
        for (const auto& other : references)
        {
            if (other.mTeleportMarker.isZeroOrUnset() || !other.mDoor.destDoor.isZeroOrUnset()
                || (other.mFlags & ESM4::Rec_Deleted)) continue;
            const auto* cell = mStore.search<ESM4::Cell>(other.mParentKey);
            if (!cell || !inPlane(mStore, *cell)
                || !leadsToWorld(*base, cell->mParent)) continue;
            const auto* door = mStore.search<ESM4::Door>(other.mBaseKey);
            if (!door || !(door->mDoorFlags & ESM4::Door::Flag_OblivionGate)
                || !leadsToWorld(*door, origin->mParent)
                || links.contains(other.mFormKey) || !references.search(other.mTeleportMarker)
                || !mWorld.getOblivionReferenceEnabled(other.mFormKey).value_or(false)) continue;
            candidates.push_back(&other);
        }
        if (candidates.empty()) return nullptr;
        const auto* partner = candidates.size() == 1 ? candidates.front()
            : candidates[Misc::Rng::rollDice(candidates.size(), mWorld.getPrng())];
        auto* owner = referenceState(entrance.mFormKey);
        if (!owner || isDestroyedOblivionGate(*owner)) return nullptr;
        owner->mCustomState[partnerKey] = partner->mFormKey.serialize();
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
