#pragma once

#include "magicapplication.hpp"

#include <components/esm4/randomdraw.hpp>

#include <algorithm>
#include <stdexcept>

namespace ESM4
{
    // Reflect Damage redirects part of a physical melee hit. Contact
    // enchantments and poison have their own defenses and damage owners.
    inline float reflectedMeleeDamage(float physical, float percent)
    {
        if (physical <= 0 || percent <= 0)
            return 0;
        return physical * (std::min(percent, float(FullPercent)) / FullPercent);
    }

    // The wielder and the struck actor have separate effect owners. The
    // contact resolver still has to admit the other effect and its MGEF.
    inline const SpellEffect* strikeLight(std::span<const SpellEffect> effects)
    {
        if (effects.size() != 2)
            return nullptr;
        const auto& light = effects[0].mRange == SpellEffect::Self ? effects[0] : effects[1];
        if (light.mId != ESM::fourCC("LGHT") || light.mRange != SpellEffect::Self || light.mArea
            || !light.mMagnitude || !light.mDuration || !supportsTimedMagic(light))
            return nullptr;
        return &light;
    }

    inline void refreshStrikeLight(RuntimeActorValues& wielder, const ESM::FormKey& source, const SpellEffect& light)
    {
        // Repeated charged contacts renew the same light, leaving other
        // enchantments, potions and spells on the wielder alone.
        removeTimedMagic(wielder, source, MagicOrigin::Strike);
        if (!applyTimedMagic(wielder, source, MagicOrigin::Strike, { &light, 1 }))
            throw std::invalid_argument("Invalid melee weapon light");
    }
}
