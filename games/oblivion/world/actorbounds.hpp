#pragma once

#include <apps/openmw/mwphysics/actorgeometry.hpp>

namespace Oblivion
{
    MWPhysics::ActorHull actorHull(const Resource::BulletShape& shape, bool npc, osg::Vec3f fallback, float radius);
}
