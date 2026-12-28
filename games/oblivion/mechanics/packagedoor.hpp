#ifndef OPENMW_GAMES_OBLIVION_MECHANICS_PACKAGEDOOR_H
#define OPENMW_GAMES_OBLIVION_MECHANICS_PACKAGEDOOR_H

#include <cstdint>
#include <utility>

#include <components/esm/defs.hpp>
#include <components/esm/formkey.hpp>
#include <components/esm4/loadrefr.hpp>
#include <games/oblivion/state/runtimestate.hpp>

namespace MWMechanics
{
    // A package can change the lock on a teleport door in a cell that
    // has never been loaded. Only the lock differs from this placement.
    inline ESM4::RuntimeReferenceState packageDoorPlacement(const ESM4::Reference& door, const ESM::FormKey& cell,
        const ESM::FormKeyResolver& resolver)
    {
        ESM4::RuntimeReferenceState reference;
        reference.mKey = door.mFormKey;
        reference.mBase = resolver.toFormKey(door.mBaseObj);
        reference.mCell = cell;
        reference.mPosition = door.mPos;
        if (auto owner = resolver.toFormKey(door.mOwner); !owner.isNull())
            reference.mOwner = std::move(owner);
        reference.mOwnershipRank = door.mFactionRank;
        reference.mOwnershipGlobal = resolver.toFormKey(door.mGlobal);
        reference.mCustomState["record_type"] = std::int64_t(ESM::REC_DOOR4);
        reference.mCustomState["count"] = std::int64_t(door.mCount);
        reference.mCustomState["scale"] = double(door.mScale);
        return reference;
    }
}

#endif
