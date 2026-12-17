#pragma once

#include "actorvalueids.hpp"

namespace ESM4::WeaponType
{
    // TES4 WEAP DATA. Bare hands are a process sentinel, never a record type.
    enum Type : int { BareHands = -1, BladeOneHand, BladeTwoHand, BluntOneHand, BluntTwoHand, Staff, Bow, Count };

    constexpr bool melee(std::uint32_t type) { return type <= BluntTwoHand; }
    constexpr bool oneHanded(std::uint32_t type) { return type == BladeOneHand || type == BluntOneHand; }

    constexpr bool isMeleeSkill(int skill)
    {
        return skill == AV::Blade || skill == AV::Blunt || skill == AV::HandToHand;
    }

    // Callers validate the weapon as melee before selecting its skill.
    constexpr AV::Id meleeSkill(std::uint32_t type) { return type < BluntOneHand ? AV::Blade : AV::Blunt; }
}
