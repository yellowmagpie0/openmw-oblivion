#pragma once

#include <components/esm4/weapontype.hpp>
#include <games/oblivion/rules/physicalcombat.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <optional>
#include <string>

namespace MWBase
{
    class World;
}

namespace Oblivion::Ui
{
    inline std::string itemWeight(float value)
    {
        const float rounded = std::round(value * 10.f) / 10.f;
        return std::format("{:.{}f}", rounded, rounded == std::trunc(rounded) ? 0 : 1);
    }

    // Snapshot the player's abilities once for each list. A merchant's stock
    // and an item on the ground use the same prospective rating as a carried
    // item. No equip, attack or temporary inventory change is involved.
    struct ItemRatings
    {
        ESM4::PhysicalCombatSettings mPhysical;
        ESM4::ArmorRatingSettings mArmor;
        int mStrength;
        int mAgility;
        int mLuck;
        int mBlade;
        int mBlunt;
        int mMarksman;
        int mHeavy;
        int mLight;

        std::optional<int> damage(std::uint32_t type, std::uint16_t base, float condition) const
        {
            const bool bow = type == ESM4::WeaponType::Bow;
            if (!bow && !ESM4::WeaponType::melee(type))
                return std::nullopt; // Staves cast their enchantment.
            const int skill = bow ? mMarksman
                : ESM4::WeaponType::meleeSkill(type) == ESM4::AV::Blade ? mBlade : mBlunt;
            // The column rates a normal strike at full fatigue, without
            // bonuses applied to a particular hit. Bows and arrows are
            // displayed separately, before combining them for a shot.
            const float amount = ESM4::weaponDamage(
                { skill, mLuck, std::max(0, bow ? mAgility : mStrength), base, condition, 1.f, 1.f, true }, mPhysical);
            return static_cast<int>(std::lround(amount));
        }

        int armor(bool heavy, std::uint16_t hundredths, float condition) const
        {
            return static_cast<int>(ESM4::nativeEquippedArmorRating(
                { hundredths, heavy ? mHeavy : mLight, mLuck, condition }, mArmor, mPhysical));
        }
    };

    std::optional<ItemRatings> playerItemRatings(const MWBase::World& world);
}
