#pragma once

#include <components/esm4/loadarmo.hpp>

#include <array>
#include <bit>

namespace ESM4
{
    // Coverage and wear share an order. Biped slots also include jewelry, weapons and tail.
    enum class ArmorWearSlot { Head, Hair, UpperBody, LowerBody, Hands, Feet, Shield };
    inline constexpr std::array ArmorWearFlags{ Armor::TES4_Head, Armor::TES4_Hair, Armor::TES4_UpperBody,
        Armor::TES4_LowerBody, Armor::TES4_Hands, Armor::TES4_Feet, Armor::TES4_Shield };
    inline constexpr auto ArmorWearCount = ArmorWearFlags.size();
    inline constexpr unsigned ShieldSlot = std::countr_zero(unsigned(Armor::TES4_Shield));
    inline constexpr unsigned BipedSlotCount = std::bit_width(unsigned(Armor::TES4_Tail));
    inline constexpr unsigned BipedMask = (1u << BipedSlotCount) - 1;
    static_assert(ArmorWearFlags[static_cast<unsigned>(ArmorWearSlot::Shield)] == Armor::TES4_Shield);
}
