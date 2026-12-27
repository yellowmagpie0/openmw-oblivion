#pragma once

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

        void notify(World& world) const;
    };
}
