#pragma once

#include <games/oblivion/rules/magicapplication.hpp>

#include <optional>

namespace ESM4
{
    struct Ingredient;
}

namespace MWWorld
{
    class World;
    class ESMStore;
    class Ptr;

    std::optional<ESM4::SpellEffect> foodEffect(const ESMStore& store, const ESM4::Ingredient& ingredient);
    std::optional<ESM4::SpellEffect> rawIngredientEffect(
        const ESMStore& store, const ESM4::Ingredient& ingredient, float alchemy, float luck);
    std::vector<ESM4::SpellEffect> mixtureEffects(
        const ESMStore& store, const ESM::FormKey& source, bool poison, const ESMStore* incoming = nullptr);
    bool drinkMixture(World& world, const Ptr& item, const Ptr& actor, const ESM::FormKey& key);
    bool isPlayerMagicFollower(const World& world, const Ptr& actor);
    bool applyActorMagic(const ESMStore& store, ESM4::RuntimeActorValues& values, const ESM::FormKey& source,
        ESM4::MagicOrigin origin, std::span<const ESM4::SpellEffect> effects, float strength);
    bool applyPlayerMagic(World& world, const Ptr& actor, const ESM::FormKey& source, ESM4::MagicOrigin origin,
        std::span<const ESM4::SpellEffect> effects, float strength = 1.f);
    bool isScriptedPowerBuff(const ESM4::Spell& spell);
    void validatePlayerMagic(const ESMStore& store, const ESM4::TimedMagic& effect, const ESMStore* incoming,
        std::span<const std::uint32_t> scriptedPowerDurations = {});
}
