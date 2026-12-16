#ifndef OPENMW_MWWORLD_GATELINKS_H
#define OPENMW_MWWORLD_GATELINKS_H

#include "obliviongate.hpp"

#include <components/esm/formkey.hpp>

#include <map>
#include <string_view>

namespace MWWorld::GateLinks
{
    bool inPlane(const ESMStore& store, const ESM4::Cell& cell);
    ESM::RefId space(const ESM4::Cell& cell);

    inline constexpr char partnerKey[] = "native.oblivion_gate.partner";

    inline constexpr std::string_view dungeonDoorPrefix = "native.oblivion_gate.door.";

    struct DungeonDoors
    {
        std::map<ESM::FormKey, const ESM4::Reference*> partners;
        std::map<ESM::FormKey, ESM::FormKey> cellOwners;
    };

    using Partners = std::map<ESM::FormKey, const ESM4::Reference*>;
    DungeonDoors savedDungeonDoors(const ESMStore& store, const ESM4::RuntimeState* runtime);
    Partners savedGateLinks(const ESMStore& store, const ESM4::RuntimeState* runtime);
}

#endif
