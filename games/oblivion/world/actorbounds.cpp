#include "actorbounds.hpp"

#include <components/resource/bulletshape.hpp>

#include <algorithm>

namespace Oblivion
{
    MWPhysics::ActorHull actorHull(const Resource::BulletShape& shape, bool npc, osg::Vec3f fallback, float radius)
    {
        if (npc && radius > 0.f)
        {
            fallback.x() = std::min(fallback.x(), radius);
            fallback.y() = std::min(fallback.y(), radius);
        }
        if (fallback.length2() == 0.f)
            return {};

        // A multipart NPC's animated envelope includes outstretched limbs.
        // Rounded ends let the movement hull clear rubble under low openings.
        if (npc)
            return { fallback, { 0.f, 0.f, fallback.z() }, {}, true };

        // Prefer the creature skeleton's bounds to a small Havok proxy when
        // the artist did not provide an explicit collision box.
        if (shape.mCollisionBox.mExtents.length2() == 0.f && shape.mActorBounds.mExtents.length2() > 0.f)
            return { shape.mActorBounds.mExtents, shape.mActorBounds.mCenter, {}, false };
        return { {}, {}, fallback, false };
    }
}
