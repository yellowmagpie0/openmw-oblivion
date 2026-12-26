#pragma once

#include "timedmagic.hpp"

#include <components/esm4/loadspel.hpp>
#include <span>

namespace ESM4
{
    struct RuntimeActorValues;

    // Operate on staged actor values. The combat service owns publication,
    // resource recomputation, death and attribution of damage to the player.
    bool supportsTimedMagic(const SpellEffect& effect);
    bool harmfulMagic(std::uint32_t code);
    bool applyTimedMagic(RuntimeActorValues& recipient, const ESM::FormKey& source, MagicOrigin origin,
        std::span<const SpellEffect> effects, float strength = 1.f);
    float advanceTimedMagic(RuntimeActorValues& recipient, float seconds, bool dead);
    void removeTimedMagic(RuntimeActorValues& recipient, const ESM::FormKey& source, MagicOrigin origin);
    unsigned activePotionCount(const RuntimeActorValues& recipient);
}
