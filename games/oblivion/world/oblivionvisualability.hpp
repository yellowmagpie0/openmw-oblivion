#ifndef OPENMW_MWWORLD_OBLIVIONVISUALABILITY_H
#define OPENMW_MWWORLD_OBLIVIONVISUALABILITY_H

#include <optional>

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

    struct VisualAbilityRules
    {
        bool (*mVisualOnly)(const ESMStore&, const ESM4::Spell&);
        std::optional<OblivionVisualAbility> (*mReference)(const ESMStore&, const ESM4::RuntimeReferenceState&);
        std::optional<OblivionVisualAbility> (*mNpc)(const ESMStore&, const ESM4::Npc&);
    };
}

#endif
