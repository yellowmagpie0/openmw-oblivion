#include <games/oblivion/world/game.hpp>
#include "rules.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwphysics/raycasting.hpp>
#include <apps/openmw/mwrender/camera.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>

#include <algorithm>
#include <cmath>

namespace Oblivion
{
    void configureCamera(MWRender::Camera& camera)
    {
        camera.setTrackingNodes("Camera01", [](const MWWorld::Ptr& actor) -> const char* {
            const auto* world = dynamic_cast<const MWWorld::World*>(
                static_cast<MWBase::World*>(MWBase::Environment::get().getWorld()));
            if (world && actor == world->getPlayerConstPtr() && MWWorld::Game::getPlayerSitting(*world))
                return "Bip01 Head";
            return nullptr;
        });
    }

    void updateRecoveryView(MWWorld::World& world)
    {
        auto& camera = *world.getCamera();
        const auto actor = camera.getTrackingPtr();
        bool active = false;
        if (!actor.isEmpty() && actor == world.getPlayerPtr())
        {
            const auto& stats = actor.getClass().getCreatureStats(actor);
            active = !stats.isDead() && stats.getKnockedDown();
        }
        camera.setNativeRecoveryView(active);
    }
}

namespace MWRender
{
    void Camera::frameDialogueSpeaker(const MWWorld::Ptr& speaker, const osg::Vec3f& head, bool seated)
    {
        clearDialogueView();
        const auto& position = speaker.getRefData().getPosition();
        const float yaw = position.rot[2];
        osg::Vec3f front(std::sin(yaw), std::cos(yaw), 0.f);
        osg::Vec3f toPlayer = mPosition - head;
        const float eyeHeightDifference = std::abs(toPlayer.z());
        toPlayer.z() = 0.f;
        const float horizontalDistance = toPlayer.normalize();
        // Retain the Player's line of sight for ordinary conversations.
        // Near, obstructed or seated speakers may need a frontal correction.
        if (!Oblivion::needsDialoguePortrait(horizontalDistance, seated, front * toPlayer, eyeHeightDifference))
            front = toPlayer;

        // Find room in front of the face without moving either participant.
        const auto* physics = MWBase::Environment::get().getWorld()->getRayCasting();
        const float distance = std::clamp((head.z() - position.pos[2]) * 0.36f, 27.f, 44.f);
        const osg::Vec3f side(front.y(), -front.x(), 0.f);
        const float nearSide = side * toPlayer >= 0.f ? 1.f : -1.f;
        for (const float angle : { 0.f, nearSide * 0.65f, -nearSide * 0.65f })
        {
            const osg::Vec3f direction = front * std::cos(angle) + side * std::sin(angle);
            osg::Vec3f eye = head + direction * distance + osg::Vec3f(0.f, 0.f, 2.f);
            const auto obstacle = physics->castSphere(head, eye, 5.f, mCollisionType);
            if (obstacle.mHit)
                eye = obstacle.mHitPos + obstacle.mHitNormal * 5.f;
            if ((eye - head) * direction < distance * 0.6f
                || physics->castRay(head, eye, { speaker, mTrackingPtr }, {}, MWPhysics::CollisionType_Actor).mHit)
                continue;
            // Leave the lower half of the frame for the response pane.
            const osg::Vec3f focus = head - osg::Vec3f(0.f, 0.f, (eye - head).length() * 0.14f);
            mDialogueView = osg::Matrixf::lookAt(eye, focus, osg::Vec3f(0.f, 0.f, 1.f));
            return;
        }
    }
}
