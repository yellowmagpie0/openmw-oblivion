#pragma once

#include <apps/openmw/mwworld/scenerules.hpp>

#include <algorithm>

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

    constexpr float dialoguePortraitDistance(float headHeight, float verticalProjection)
    {
        // Frame a little under two head lengths vertically. Sitting lowers
        // the head bone without scaling the face. Keep a safe minimum for
        // chairs and wide fields of view, and avoid crossing distant scenery
        // when using a very narrow field of view.
        const float halfFrame = std::clamp(headHeight * 0.19f, 20.f, 23.f);
        return std::clamp(halfFrame * verticalProjection, 22.f, 62.f);
    }

    void configureCamera(MWRender::Camera& camera);
    void updateRecoveryView(MWWorld::World& world);
    MWWorld::Ptr refineFocus(MWWorld::World&, MWPhysics::PhysicsSystem*, const MWWorld::FocusQuery&,
        MWWorld::Ptr, float& distance);
    osg::Quat makeActorNodeRotation(const MWWorld::ConstPtr& actor);
}
