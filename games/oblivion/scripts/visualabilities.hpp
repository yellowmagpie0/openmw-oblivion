#pragma once

#include <games/oblivion/world/oblivionvisualability.hpp>
#include <string_view>

namespace MWWorld
{
    const VisualAbilityRules& scriptedVisualAbilities();
    std::optional<OblivionVisualAbility> resolveOblivionVisualAbility(const ESMStore& store, const ESM4::Npc& npc);
    std::optional<OblivionVisualAbility> resolveOblivionLoopingVisualAbility(
        const ESMStore& store, const ESM4::Spell& spell);
    std::optional<OblivionVisualAbility> resolveOblivionReferenceVisualAbility(
        const ESMStore& store, const ESM4::RuntimeReferenceState& reference);
    inline constexpr std::string_view OblivionActorVisualAbilityKey = "obscript.actor-visual-ability";
}
