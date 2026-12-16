#pragma once

#include <components/misc/constants.hpp>

namespace MWPhysics
{
    struct ActorGeometry
    {
        float mMaxSlope = Constants::sMaxSlope;
        // A positive radius enables skeleton bounds and pathfinding extents
        // for models without a usable movement hull.
        float mFallbackNpcRadius = 0.f;
    };
}
