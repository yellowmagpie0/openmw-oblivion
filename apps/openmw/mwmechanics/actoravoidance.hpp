#pragma once

#include "actors.hpp"
#include "actorutil.hpp"
#include "aiwander.hpp"
#include "creaturestats.hpp"
#include "movement.hpp"
#include "steering.hpp"

#include "../mwbase/environment.hpp"
#include "../mwbase/mechanicsmanager.hpp"
#include "../mwbase/world.hpp"
#include "../mwworld/class.hpp"

#include <components/misc/mathutil.hpp>
#include <components/settings/values.hpp>

namespace MWMechanics
{
    namespace ActorFrame
    {
        inline float getTimeToDestination(const AiPackage& package, const osg::Vec3f& position, float speed, float duration,
            const osg::Vec3f& halfExtents)
        {
            const auto distanceToNextPathPoint
                = (package.getNextPathPoint(package.getDestination()) - position).length();
            return (distanceToNextPathPoint - package.getNextPathPointTolerance(speed, duration, halfExtents)) / speed;
        }

        struct DefaultAvoidance
        {
            DefaultAvoidance(const auto&, const MWWorld::Ptr&) {}
            void configure(const MWWorld::Ptr&, bool, MWWorld::Ptr&, bool&, bool&) const {}
            bool follows(const MWWorld::Ptr&, const MWWorld::Ptr&) const { return false; }
            void consider(const MWWorld::Ptr&, const Movement&, float, const osg::Vec3f&) {}
            bool yield(const osg::Vec3f&, Movement&) const { return false; }

            static bool detects(const MWWorld::Ptr& other, const MWWorld::Ptr& actor)
            {
                return MWBase::Environment::get().getWorld()->getLOS(other, actor)
                    && MWBase::Environment::get().getMechanicsManager()->awarenessCheck(other, actor);
            }
        };
    }

    template <class Frame>
    void Actors::predictAndAvoidCollisions(float duration, const Frame& frame) const
    {
        if (!MWBase::Environment::get().getMechanicsManager()->isAIActive())
            return;

        const float minGap = 10.f;
        const float maxDistForPartialAvoiding = 200.f;
        const float maxDistForStrictAvoiding = 100.f;
        const float maxTimeToCheck = 2.0f;
        const MWWorld::Ptr player = getPlayer();
        const MWBase::World* const world = MWBase::Environment::get().getWorld();
        const bool giveWayWhenIdle = Settings::game().mNPCsGiveWay || Frame::sAlwaysAvoidCollisions;

        struct CacheEntry
        {
            MWWorld::Ptr mPtr;
            float mMaxSpeed;
            osg::Vec3f mHalfExtents;
            Movement& mMovement;
        };

        std::vector<CacheEntry> cache;
        cache.reserve(mActors.size());
        for (const Actor& actor : mActors)
        {
            if (actor.isInvalid())
                continue;
            const MWWorld::Ptr& ptr = actor.getPtr();
            const MWWorld::Class& cls = ptr.getClass();
            cache.push_back({ ptr, cls.getMaxSpeed(ptr), world->getHalfExtents(ptr), cls.getMovementSettings(ptr) });
        }

        for (const CacheEntry& cached : cache)
        {
            const MWWorld::Ptr& ptr = cached.mPtr;
            if (ptr == player)
                continue; // Don't interfere with player controls.

            const float maxSpeed = cached.mMaxSpeed;
            if (maxSpeed == 0.0)
                continue; // Can't move, so there is no sense to predict collisions.

            Movement& movement = cached.mMovement;
            const osg::Vec2f origMovement(movement.mPosition[0], movement.mPosition[1]);
            const bool isMoving = origMovement.length2() > 0.01;
            if (movement.mPosition[1] < 0)
                continue; // Actors can not see others when move backward.

            // Moving NPCs always should avoid collisions.
            // Standing NPCs give way to moving ones if they are not in combat (or pursue) mode and either
            // follow player or have a AIWander package with non-empty wander area.
            bool shouldAvoidCollision = isMoving;
            bool shouldGiveWay = false;
            bool shouldTurnToApproachingActor = !isMoving;
            MWWorld::Ptr currentTarget; // Combat or pursue target (NPCs should not avoid collision with their targets).
            typename Frame::Avoidance avoidance(frame, ptr);
            const auto& aiSequence = ptr.getClass().getCreatureStats(ptr).getAiSequence();
            if (!aiSequence.isEmpty())
            {
                const auto& package = aiSequence.getActivePackage();
                if (package.getTypeId() == AiPackageTypeId::Follow)
                {
                    shouldAvoidCollision = true;
                }
                else if (package.getTypeId() == AiPackageTypeId::Wander && giveWayWhenIdle)
                {
                    if (!static_cast<const AiWander&>(package).isStationary())
                        shouldGiveWay = true;
                }
                else if (package.getTypeId() == AiPackageTypeId::Combat
                    || package.getTypeId() == AiPackageTypeId::Pursue)
                {
                    currentTarget = package.getTarget();
                    shouldAvoidCollision = isMoving;
                    shouldTurnToApproachingActor = false;
                }
            }
            avoidance.configure(player, isMoving, currentTarget, shouldGiveWay, shouldTurnToApproachingActor);

            if (!shouldAvoidCollision && !shouldGiveWay)
                continue;

            const osg::Vec2f baseSpeed = origMovement * maxSpeed;
            const osg::Vec3f basePos = ptr.getRefData().getPosition().asVec3();
            const float baseRotZ = ptr.getRefData().getPosition().rot[2];
            const osg::Vec3f& halfExtents = cached.mHalfExtents;
            const float maxDistToCheck = isMoving ? maxDistForPartialAvoiding : maxDistForStrictAvoiding;

            float timeToCheck = maxTimeToCheck;
            if (!shouldGiveWay && !aiSequence.isEmpty())
                timeToCheck = std::min(
                    timeToCheck, ActorFrame::getTimeToDestination(**aiSequence.begin(), basePos, maxSpeed, duration, halfExtents));

            float timeToCollision = timeToCheck;
            osg::Vec2f movementCorrection(0, 0);
            float angleToApproachingActor = 0;

            // Iterate through all other actors and predict collisions.
            for (const CacheEntry& otherCached : cache)
            {
                const MWWorld::Ptr& otherPtr = otherCached.mPtr;
                if (otherPtr == ptr || otherPtr == currentTarget)
                    continue;
                // Moving followers must be able to approach their target.
                // A waiting follower giving way must also consider that
                // target, otherwise it can permanently block the player.
                if (!shouldGiveWay && avoidance.follows(otherPtr, player))
                    continue;

                const osg::Vec3f& otherHalfExtents = otherCached.mHalfExtents;
                const osg::Vec3f deltaPos = otherPtr.getRefData().getPosition().asVec3() - basePos;
                const osg::Vec2f relPos = Misc::rotateVec2f(osg::Vec2f(deltaPos.x(), deltaPos.y()), baseRotZ);
                const float dist = deltaPos.length();

                // Ignore actors which are not close enough or come from behind.
                if (dist > maxDistToCheck || (relPos.y() < 0 && !shouldGiveWay))
                    continue;

                // Don't check for a collision if vertical distance is greater then the actor's height.
                if (deltaPos.z() > halfExtents.z() * 2 || deltaPos.z() < -otherHalfExtents.z() * 2)
                    continue;

                if (shouldGiveWay && dist <= maxDistForStrictAvoiding)
                    avoidance.consider(otherPtr, otherCached.mMovement, dist, deltaPos);

                const osg::Vec3f speed = otherCached.mMovement.asVec3() * otherCached.mMaxSpeed;
                const float rotZ = otherPtr.getRefData().getPosition().rot[2];
                const osg::Vec2f relSpeed
                    = Misc::rotateVec2f(osg::Vec2f(speed.x(), speed.y()), baseRotZ - rotZ) - baseSpeed;

                float collisionDist = minGap + halfExtents.x() + otherHalfExtents.x();
                collisionDist = std::min(collisionDist, relPos.length());

                // Find the earliest `t` when |relPos + relSpeed * t| == collisionDist.
                const float vr = relPos.x() * relSpeed.x() + relPos.y() * relSpeed.y();
                const float v2 = relSpeed.length2();
                const float dh = vr * vr - v2 * (relPos.length2() - collisionDist * collisionDist);
                if (dh <= 0 || v2 == 0)
                    continue; // No solution; distance is always >= collisionDist.
                const float t = (-vr - std::sqrt(dh)) / v2;

                if (t < 0 || t > timeToCollision)
                    continue;

                // Check visibility and awareness last as it's expensive.
                if (!avoidance.detects(otherPtr, ptr))
                    continue;

                timeToCollision = t;
                angleToApproachingActor = std::atan2(deltaPos.x(), deltaPos.y());
                const osg::Vec2f posAtT = relPos + relSpeed * t;
                const float coef = (posAtT.x() * relSpeed.x() + posAtT.y() * relSpeed.y())
                    / (collisionDist * collisionDist * maxSpeed)
                    * std::clamp(
                        (maxDistForPartialAvoiding - dist) / (maxDistForPartialAvoiding - maxDistForStrictAvoiding),
                        0.f, 1.f);
                movementCorrection = posAtT * coef;
                if (otherPtr.getClass().getCreatureStats(otherPtr).isDead())
                    // In case of dead body still try to go around (it looks natural), but reduce the correction twice.
                    movementCorrection.y() *= 0.5f;
            }

            if (avoidance.yield(basePos, movement))
                continue;

            if (timeToCollision < timeToCheck)
            {
                // Try to evade the nearest collision.
                osg::Vec2f newMovement = origMovement + movementCorrection;
                // Step to the side rather than backward. Otherwise player will be able to push the NPC far away from
                // it's original location.
                newMovement.y() = std::max(newMovement.y(), 0.f);
                newMovement.normalize();
                if (isMoving)
                    newMovement *= origMovement.length(); // Keep the original speed.
                movement.mPosition[0] = newMovement.x();
                movement.mPosition[1] = newMovement.y();
                if (shouldTurnToApproachingActor)
                    zTurn(ptr, angleToApproachingActor);
            }
        }
    }
}
