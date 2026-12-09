#ifndef OPENMW_MWWORLD_OBLIVIONVISUALABILITY_H
#define OPENMW_MWWORLD_OBLIVIONVISUALABILITY_H

#include <optional>
#include <string_view>

namespace ESM4
{
    struct EffectShader;
    struct Npc;
    struct RuntimeReferenceState;
    struct Spell;
}

namespace MWWorld
{
    class ESMStore;

    struct OblivionVisualAbility
    {
        const ESM4::EffectShader* mShader;
        float mActorAlpha;
    };

    std::optional<OblivionVisualAbility> resolveOblivionVisualAbility(const ESMStore& store, const ESM4::Npc& npc);
    std::optional<OblivionVisualAbility> resolveOblivionLoopingVisualAbility(
        const ESMStore& store, const ESM4::Spell& spell);
    std::optional<OblivionVisualAbility> resolveOblivionReferenceVisualAbility(
        const ESMStore& store, const ESM4::RuntimeReferenceState& reference);
    inline constexpr std::string_view OblivionActorVisualAbilityKey = "obscript.actor-visual-ability";
}

#endif
