#ifndef OPENMW_MWWORLD_OBLIVIONSPELLOVERRIDES_H
#define OPENMW_MWWORLD_OBLIVIONSPELLOVERRIDES_H

#include <components/esm/formkey.hpp>

namespace MWWorld
{
    inline std::string oblivionRemovedSpellKey(const ESM::FormKey& spell)
    {
        return "obscript.removed_spell." + spell.serialize();
    }
}

#endif
