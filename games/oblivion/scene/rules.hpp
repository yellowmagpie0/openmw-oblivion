#pragma once

#include <apps/openmw/mwworld/scenerules.hpp>

namespace Oblivion
{
    const MWWorld::SceneRules& sceneRules();
    void configurePlayerRig(MWRender::Objects& objects);
    void configureObjects(MWRender::Objects& objects);
    void configureCamera(MWRender::Camera& camera);
    void updateRecoveryView(MWWorld::World& world);
    MWWorld::Ptr refineFocus(MWWorld::World&, MWPhysics::PhysicsSystem*, const MWWorld::FocusQuery&,
        MWWorld::Ptr, float& distance);
    osg::Quat makeActorNodeRotation(const MWWorld::ConstPtr& actor);
}
