#pragma once

#include <apps/openmw/mwphysics/collisiontype.hpp>

namespace Oblivion
{
    // Preserve the original eight ray categories. Loose objects also have World membership.
    inline constexpr int ProjectileRayMask = MWPhysics::CollisionType_World | MWPhysics::CollisionType_Door
        | MWPhysics::CollisionType_Actor | MWPhysics::CollisionType_HeightMap | MWPhysics::CollisionType_Projectile
        | MWPhysics::CollisionType_Water | MWPhysics::CollisionType_CameraOnly | MWPhysics::CollisionType_VisualOnly;
}
