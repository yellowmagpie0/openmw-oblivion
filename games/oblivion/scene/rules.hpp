#pragma once

#include <apps/openmw/mwworld/scenerules.hpp>

namespace Oblivion
{
    const MWWorld::SceneRules& sceneRules();
    MWWorld::Ptr refineFocus(MWWorld::World&, MWPhysics::PhysicsSystem*, const MWWorld::FocusQuery&,
        MWWorld::Ptr, float& distance);
    osg::Quat makeActorNodeRotation(const MWWorld::ConstPtr& actor);
}
