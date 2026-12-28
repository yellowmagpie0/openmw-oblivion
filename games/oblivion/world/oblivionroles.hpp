#ifndef OPENMW_MWWORLD_OBLIVIONROLES_H
#define OPENMW_MWWORLD_OBLIVIONROLES_H

#include <components/esm4/common.hpp>
#include <components/esm/formkey.hpp>
#include <components/esm4/loadmisc.hpp>
#include <components/esm4/loadstat.hpp>
#include <components/misc/strings/algorithm.hpp>

namespace MWWorld::OblivionRole
{
    // The profile supplies these built-in identities. Neither a presentation
    // override nor a second plugin using the same local ID changes the role.
    inline const auto PlayerBase = ESM::FormKey::content("Oblivion.esm", 7);
    inline const auto WelkyndStone = ESM::FormKey::content("Oblivion.esm", 0x191);
    inline const auto VarlaStone = ESM::FormKey::content("Oblivion.esm", 0x194);
    inline const auto DefaultParalysis = ESM::FormKey::content("Oblivion.esm", 0x137);
    inline const auto GenericOwner = ESM::FormKey::content("Oblivion.esm", 0x534f2);

    enum class MiscRole { Other, Currency, Lockpick, RepairHammer };

    inline MiscRole classify(const ESM4::MiscItem& item)
    {
        if (!(item.mFlags & ESM4::Rec_Deleted))
        {
            if (Misc::StringUtils::ciEqual(item.mEditorId, "Gold001")) return MiscRole::Currency;
            if (Misc::StringUtils::ciEqual(item.mEditorId, "Lockpick")) return MiscRole::Lockpick;
            if (Misc::StringUtils::ciEqual(item.mEditorId, "RepairHammer")) return MiscRole::RepairHammer;
        }
        return MiscRole::Other;
    }

    enum class CreatureType : std::uint8_t { Undead = 2, Horse = 4 };

    enum class Marker { Other, Position, Heading };

    inline Marker classify(const ESM4::Static* base)
    {
        if (base && !(base->mFlags & ESM4::Rec_Deleted))
        {
            if (Misc::StringUtils::ciEqual(base->mEditorId, "XMarker")) return Marker::Position;
            if (Misc::StringUtils::ciEqual(base->mEditorId, "XMarkerHeading")) return Marker::Heading;
        }
        return Marker::Other;
    }
}
#endif
