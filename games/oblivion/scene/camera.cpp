#include <games/oblivion/world/game.hpp>
#include "rules.hpp"
#include "oblivionnpcanimation.hpp"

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
            active = !stats.isDead()
                && (stats.getKnockedDown() || MWRender::OblivionNpcAnimation::vampireFeedProgress(world).has_value());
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
        MWBase::World* world = MWBase::Environment::get().getWorld();
        const auto* physics = world->getRayCasting();
        const osg::Vec3f up(0.f, 0.f, 1.f);
        const auto portrait = [&](osg::Vec3f direction, float distance, float focusHeight) {
            direction.normalize();
            osg::Vec3f eye = head + direction * distance;
            const auto obstacle = physics->castSphere(head, eye, 5.f, mCollisionType);
            if (obstacle.mHit)
                eye = obstacle.mHitPos + obstacle.mHitNormal * 5.f;
            if ((eye - head) * direction < distance * 0.6f
                || physics->castRay(head, eye, { speaker, mTrackingPtr }, {}, MWPhysics::CollisionType_Actor).mHit)
                return false;
            const osg::Vec3f focus = head + up * focusHeight;
            mDialogueView = osg::Matrixf::lookAt(eye, focus, up);
            return true;
        };
        if (const auto* native = dynamic_cast<const MWWorld::World*>(world);
            native && MWWorld::Game::getSleeping(*native, speaker.getCellRef().getFormKey(), speaker) == 3)
        {
            // Bed markers describe the direction of the bed. A sleeper may
            // face across it, so use the animated head's forward axis and
            // look down from above the pillow without disturbing the pose.
            auto face = world->getActorHeadTransform(speaker).getRotate() * osg::Vec3f(0.f, 1.f, 0.f);
            face.z() = 0.f;
            if (face.normalize() > 0.15f)
                for (const float height : { 0.4f, 0.85f, 1.5f })
                    if (portrait(face + up * height, 42.f, -6.f))
                        return;
        }
        // The head bone is near the jaw. Aim just above it to leave
        // room for hair and helmets while keeping subtitles off the face.
        const float distance = Oblivion::dialoguePortraitDistance(head.z() - position.pos[2], mProjectionMatrix(1, 1));
        const osg::Vec3f side(front.y(), -front.x(), 0.f);
        const float nearSide = side * toPlayer >= 0.f ? 1.f : -1.f;
        for (const float angle : { 0.f, nearSide * 0.65f, -nearSide * 0.65f })
            if (portrait(front * std::cos(angle) + side * std::sin(angle) + up * (2.f / distance), distance, 1.5f))
                return;
    }
}
