#pragma once

#include <apps/openmw/mwworld/scenerules.hpp>

namespace Oblivion
{
    const MWWorld::SceneRules& sceneRules();
    osg::Quat makeActorNodeRotation(const MWWorld::ConstPtr& actor);
}
