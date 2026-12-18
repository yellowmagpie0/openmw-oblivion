#pragma once

#include <apps/openmw/mwworld/scenerules.hpp>

namespace Oblivion
{
    const MWWorld::SceneRules& sceneRules();
    void configurePlayerRig(MWRender::Objects& objects);
    void configureObjects(MWRender::Objects& objects);
    // Scripted greetings can place the speaker at the player's feet. Allow at least
    // the minimum portrait distance even when the actor is already facing us.
    constexpr float MinPortraitDistance = 38.f;
    constexpr bool needsDialoguePortrait(float distance, bool seated, float facing, float heightDifference)
    {
        return distance < MinPortraitDistance || (seated && (facing <= 0.65f || heightDifference >= distance * 0.55f));
    }

    void configureCamera(MWRender::Camera& camera);
    void updateRecoveryView(MWWorld::World& world);
    MWWorld::Ptr refineFocus(MWWorld::World&, MWPhysics::PhysicsSystem*, const MWWorld::FocusQuery&,
        MWWorld::Ptr, float& distance);
    osg::Quat makeActorNodeRotation(const MWWorld::ConstPtr& actor);
}
