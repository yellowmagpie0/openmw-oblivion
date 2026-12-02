#ifndef OPENMW_MWWORLD_OBLIVIONVISUALABILITY_H
#define OPENMW_MWWORLD_OBLIVIONVISUALABILITY_H

#include <optional>

namespace ESM4
{
    struct EffectShader;
    struct Npc;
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
}

#endif
