#pragma once

#include <components/esm3/refnum.hpp>

#include <osg/Vec3f>

namespace MWWorld
{
    class World;
}

namespace Oblivion
{
    // A hand holds a world reference, never an inventory copy. The reference's
    // position is persistent. The button and cursor state are session-local.
    struct HeldObject
    {
        ESM::RefNum mReference;
        osg::Vec3f mOffset;
        float mDistance = 0;
        bool mTelekinesis = false;
    };

    void updateGrab(MWWorld::World& world, float duration);
    bool holdingWithTelekinesis(MWWorld::World& world);
}
