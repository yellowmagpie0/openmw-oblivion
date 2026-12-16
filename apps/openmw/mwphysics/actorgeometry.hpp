#pragma once

#include <components/misc/constants.hpp>
#include <osg/Vec3f>

namespace Resource { struct BulletShape; }

namespace MWPhysics
{
    struct ActorHull
    {
        osg::Vec3f mHalfExtents;
        osg::Vec3f mCenter;
        osg::Vec3f mFallbackHalfExtents;
        bool mCapsule = false;
    };

    struct ActorGeometry
    {
        float mMaxSlope = Constants::sMaxSlope;
        float mFallbackNpcRadius = 0.f;
        // Consulted only when importing an actor. Movement uses the resulting shape.
        ActorHull (*mSelectHull)(const Resource::BulletShape&, bool, osg::Vec3f, float) = nullptr;
    };
}
