#ifndef OPENMW_MWWORLD_OBLIVIONHEALTHABILITY_H
#define OPENMW_MWWORLD_OBLIVIONHEALTHABILITY_H

#include <components/esm/formkey.hpp>

#include <optional>
#include <span>
#include <string_view>

namespace ESM4
{
    struct Creature;
    struct Spell;
}

namespace MWWorld
{
    class ESMStore;

    inline constexpr std::string_view OblivionHealthAbilityPrefix = "obscript.ability.restore_health.";
    inline constexpr std::string_view OblivionMagicWeaknessAbilityPrefix = "obscript.ability.damage_health_weakness.";

    struct OblivionHealthAbility
    {
        float mRestorePerSecond = 0.f;
        float mFortify = 0.f;
        bool mHasParalysisResistance = false;
    };

    std::optional<OblivionHealthAbility> resolveOblivionHealthAbility(const ESM4::Spell& spell);
    std::span<const ESM::FormId> oblivionActorBaseSpells(const ESMStore& store, const ESM::FormKey& base);
    std::optional<ESM::FormKey> resolveOblivionWaterHealingScript(const ESMStore& store, const ESM4::Spell& spell);

    bool hasOblivionBaliwogWaterHealing(const ESMStore& store, const ESM4::Creature& creature);

    struct OblivionMagicWeaknessAbility
    {
        float mDamagePerSecond = 0.f;
        float mWeakness = 0.f;
    };

    std::optional<OblivionMagicWeaknessAbility> resolveOblivionMagicWeaknessAbility(const ESM4::Spell& spell);
}

#endif
