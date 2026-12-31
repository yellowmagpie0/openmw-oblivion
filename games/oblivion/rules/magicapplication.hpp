#pragma once

#include "timedmagic.hpp"

#include <components/esm4/loadspel.hpp>
#include <functional>
#include <optional>
#include <span>
#include <vector>

namespace ESM4
{
    struct RuntimeActorValues;

    // Operate on staged actor values. The combat service owns publication,
    // resource recomputation, death and attribution of damage to the player.
    bool supportsTimedMagic(const SpellEffect& effect);
    bool isAbsorbMagic(std::uint32_t code);
    bool matchesAppliedEffect(const TimedMagic& saved, const SpellEffect& effect);
    bool matchesScrollEffect(const TimedMagic& saved, const SpellEffect& effect);
    bool matchesIngredientEffect(const TimedMagic& saved, const SpellEffect& dose);
    bool isInstantEquipmentDamage(const SpellEffect& effect);
    void addApparelModifiers(std::span<float> modifiers, std::span<const SpellEffect> effects);
    bool harmfulMagic(std::uint32_t code);
    bool hasSoulTrap(const RuntimeActorValues& recipient);
    bool soulTrapStrike(std::span<const SpellEffect> effects);
    std::optional<std::vector<SpellEffect>> prepareTimedWeaponMagic(
        std::span<const SpellEffect> effects, float resistMagic, float resistParalysis);
    bool retreatsFromPlayerMagic(const RuntimeActorValues& recipient, bool undead, int level);
    bool commandedByPlayerMagic(const RuntimeActorValues& recipient, bool humanoid, int level);
    bool applyTimedMagic(RuntimeActorValues& recipient, const ESM::FormKey& source, MagicOrigin origin,
        std::span<const SpellEffect> effects, float strength = 1.f,
        const std::function<bool(const ESM::FormKey&)>& canDispel = {});
    float advanceTimedMagic(RuntimeActorValues& recipient, float seconds, bool dead);
    // Rest and travel bypass the actor life update. Leave potentially fatal
    // health debits for the next such update with its normal attribution.
    void advanceRestingMagic(RuntimeActorValues& recipient, float seconds);
    void curePoisons(RuntimeActorValues& recipient);
    void removeTimedInvisibility(RuntimeActorValues& recipient);
    void removeTimedMagic(RuntimeActorValues& recipient, const ESM::FormKey& source, MagicOrigin origin);
    struct PotionActivity
    {
        std::span<const ESM::FormKey> mPending;
        std::span<const ESM::FormKey> mOtherEffects;
        std::function<std::size_t(const ESM::FormKey&)> mEffectCount;
    };

    unsigned activePotionCount(const RuntimeActorValues& recipient, const PotionActivity& activity = {});
}
