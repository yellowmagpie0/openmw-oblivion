#pragma once

#include "magicapplication.hpp"

#include <stdexcept>

namespace ESM4
{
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
