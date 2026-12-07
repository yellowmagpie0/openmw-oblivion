#ifndef OPENMW_MWWORLD_OBLIVIONHEALTHABILITY_H
#define OPENMW_MWWORLD_OBLIVIONHEALTHABILITY_H

#include <optional>
#include <string_view>

namespace ESM4
{
    struct Spell;
}

namespace MWWorld
{
    inline constexpr std::string_view OblivionHealthAbilityPrefix = "obscript.ability.restore_health.";

    struct OblivionHealthAbility
    {
        float mRestorePerSecond = 0.f;
        float mFortify = 0.f;
    };

    std::optional<OblivionHealthAbility> resolveOblivionHealthAbility(const ESM4::Spell& spell);
}

#endif
