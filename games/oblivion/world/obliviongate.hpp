#ifndef OPENMW_MWWORLD_OBLIVIONGATE_HPP
#define OPENMW_MWWORLD_OBLIVIONGATE_HPP

#include <components/esm/refid.hpp>

namespace ESM4 { struct Cell; struct Reference; struct RuntimeReferenceState; struct RuntimeState; }

namespace MWWorld
{
    class ESMStore;
    class World;
    ESM::RefId oblivionGateLandingCell(World& world, const ESM4::Reference& marker);

    bool isDestroyedOblivionGate(const ESM4::RuntimeReferenceState& gate);
    // Only a successful departure from a linked plane counts for the player.
    void finishPlayerGateClosure(ESM4::RuntimeReferenceState& gate, ESM4::RuntimeState* runtime);
    bool needsOblivionGateCollapse(const ESM4::RuntimeReferenceState& gate);

    // Inside door of the unique gate reachable from this plane, including a pairing saved on entry.
    const ESM4::Reference* findOblivionGateExit(const ESMStore& store, const ESM4::Cell& origin,
        const ESM4::RuntimeState* runtime = nullptr);
    const ESM4::Reference* pairedOblivionGate(const ESMStore& store, const ESM4::RuntimeState* runtime,
        const ESM4::Reference& door);
}

#endif
