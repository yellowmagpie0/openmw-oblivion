#pragma once

#include <cstdint>

#include <apps/openmw/mwworld/ptr.hpp>

namespace MWWorld
{
    class World;

    // Keep the original endpoints. A reflection changes who took damage,
    // without turning the reflector into an aggressor.
    struct OblivionMagicHit
    {
        Ptr mCaster;
        Ptr mTarget;
        bool mReflected = false;
        // Direct object contacts carry the effect code for OnMagicEffectHit.
        // They share the post-release queue but never trigger actor hostility.
        std::uint32_t mObjectEffect = 0;

        void notify(World& world) const;
    };
}
