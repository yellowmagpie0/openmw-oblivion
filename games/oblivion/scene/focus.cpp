#include "rules.hpp"

#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwphysics/collisiontype.hpp>
#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <apps/openmw/mwrender/camera.hpp>
#include <apps/openmw/mwrender/renderingmanager.hpp>
#include <apps/openmw/mwworld/cellstore.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <components/esm4/loadacti.hpp>
#include <components/esm4/loaddoor.hpp>

#include <algorithm>
#include <cmath>

namespace Oblivion
{
    using namespace MWWorld;

    Ptr refineFocus(World& world, MWPhysics::PhysicsSystem* physics, const FocusQuery& query,
        Ptr focusObject, float& distanceToFocus)
    {
        const auto& [maxDistance, camDist, inGui, ignorePlayer, ignoreTerrain, hitSurface, useDefaultReach] = query;
        auto* rendering = world.getRenderingManager();
        // Multipart fixtures may expose an unnamed surface in front of their
        // usable part. Only accept a unique coincident sibling in the hit cell.
        const auto fixtureTarget = [&](const Ptr& surface) -> Ptr {
            if (!surface.isInCell() || surface.getClass().hasToolTip(surface)
                || (surface.getType() != ESM::REC_STAT4 && surface.getType() != ESM::REC_ACTI4))
                return {};
            Ptr target;
            bool ambiguous = false;
            const auto consider = [&](const Ptr& sibling) {
                if (sibling.mRef->isDeleted() || !sibling.getRefData().isEnabled()
                    || sibling.getRefData().getPosition().asVec3() != surface.getRefData().getPosition().asVec3()
                    || !sibling.getClass().hasToolTip(sibling))
                    return true;
                if (!target.isEmpty())
                {
                    ambiguous = true;
                    return false;
                }
                target = sibling;
                return true;
            };
            if (surface.getType() == ESM::REC_STAT4)
                surface.getCell()->forEachType<ESM4::Door>(consider);
            surface.getCell()->forEachType<ESM4::Activator>(consider);
            if (ambiguous || target.isEmpty()) return {};
            if (target.getCell()->isExterior() && target.getType() == ESM::REC_ACTI4)
            {
                // The animated lid and flames can rise almost to eye level. Only pick
                // through them when the crosshair reaches the pool at the player's feet.
                const osg::Vec3f eye = rendering->getCamera()->getPosition();
                const osg::Vec3f direction = rendering->getCamera()->getOrient() * osg::Vec3f(0, 1, 0);
                const float height = eye.z() - target.getRefData().getPosition().asVec3().z();
                if (height <= 0 || direction.z() >= 0)
                    return {};
                const auto point = eye - direction * (height / direction.z());
                if ((point - world.getPlayerConstPtr().getRefData().getPosition().asVec3()).length() > maxDistance - camDist)
                    return {};
            }
            return target;
        };
        if (!inGui && !focusObject.isEmpty())
        {
            if (const Ptr target = fixtureTarget(focusObject); !target.isEmpty())
                focusObject = target;
        }
        if (focusObject.isEmpty() || !focusObject.getClass().hasToolTip(focusObject))
        {
            const osg::Vec3f cameraPosition = rendering->getCamera()->getPosition();
            if (!inGui && useDefaultReach)
            {
                // Reuse the actor pick for the open Cistern. Once the lid retracts the
                // exposed surface is within reach of the player's feet, but beyond
                // the normal eye ray from the rim. Keep the actor allowance unchanged.
                constexpr float pickRadius = 16.f;
                const float actorReach = maxDistance + pickRadius;
                const auto player = world.getPlayerConstPtr();
                const auto feet = player.getRefData().getPosition().asVec3();
                const float reach = maxDistance - camDist;
                const bool checkPool = !hitSurface && ignorePlayer && player.isInCell()
                    && player.getCell()->isExterior()
                    && (rendering->getCamera()->getOrient() * osg::Vec3f(0, 1, 0)).z() < 0;
                const float rayLength = checkPool
                    ? std::max(actorReach, std::hypot(reach, cameraPosition.z() - feet.z()) + camDist)
                    : actorReach;
                const auto hit = rendering->castCameraToViewportRay(
                    0.5f, 0.5f, rayLength, ignorePlayer, false, ignoreTerrain);
                const auto object = hit.mHitObject.isEmpty() && hit.mHitRefnum.isSet()
                    ? world.getWorldModel().getPtr(hit.mHitRefnum)
                    : hit.mHitObject;
                if (!object.isEmpty() && object.getClass().isActor() && object.getClass().hasToolTip(object))
                {
                    const float distance = (hit.mHitPointWorld - cameraPosition).length();
                    if (distance <= actorReach)
                    {
                        distanceToFocus = std::max(0.f, distance - camDist - pickRadius);
                        return object;
                    }
                }
                if (checkPool && !object.isEmpty()
                    && (hit.mHitPointWorld - feet).length() <= reach)
                {
                    if (const Ptr target = fixtureTarget(object); !target.isEmpty() && target.getType() == ESM::REC_ACTI4)
                    {
                        distanceToFocus = (hit.mHitPointWorld - feet).length();
                        return target;
                    }
                }
            }
            const osg::Vec3f cameraForward
                = rendering->getCamera()->getOrient() * osg::Vec3f(0.f, 1.f, 0.f);
            if (!inGui && ignorePlayer && physics)
            {
                const int mask = ignoreTerrain ? MWPhysics::CollisionType_Default & ~MWPhysics::CollisionType_HeightMap
                                               : MWPhysics::CollisionType_Default;
                // Oblivion can pick load doors and activators through their collision surfaces.
                // The Essence of Breath uses a hull around its effect, and ladders have gaps between rungs.
                const auto surfaceHit = physics->castRay(cameraPosition, cameraPosition + cameraForward * maxDistance,
                    {world.getPlayerConstPtr()}, {}, mask);
                const auto& object = surfaceHit.mHitObject;
                if (!object.isEmpty()
                    && (object.getCellRef().getTeleport() || object.getClass().getType() == ESM::REC_ACTI4)
                    && !object.mRef->isDeleted() && object.getRefData().isEnabled()
                    && object.getClass().hasToolTip(object))
                {
                    distanceToFocus = (surfaceHit.mHitPos - cameraPosition).length() - camDist;
                    return object;
                }

                const auto ragdolls = physics->actorRagdollOwners();
                if (!ragdolls.empty())
                {
                    // The render pick can miss a deformed corpse. Test its
                    // current bodies with world occlusion and skip the actor
                    // capsules, which can still be at the original positions.
                    std::vector<ConstPtr> ignoredCapsules(ragdolls.begin(), ragdolls.end());
                    ignoredCapsules.push_back(world.getPlayerConstPtr());
                    const auto hit = physics->castRay(cameraPosition, cameraPosition + cameraForward * maxDistance,
                        ignoredCapsules, {}, mask);
                    const auto& corpse = hit.mHitObject;
                    if (!corpse.isEmpty() && corpse != world.getPlayerPtr() && std::ranges::find(ragdolls, corpse) != ragdolls.end()
                        && !corpse.mRef->isDeleted() && corpse.getRefData().isEnabled()
                        && corpse.getClass().getCreatureStats(corpse).isDead() && corpse.getClass().hasToolTip(corpse))
                    {
                        distanceToFocus = (hit.mHitPos - cameraPosition).length() - camDist;
                        return corpse;
                    }
                }
            }
            if (maxDistance <= 0.f) return focusObject;
            float bestScore = 0.9f;
            const float reachSquared = maxDistance * maxDistance;
            for (CellStore* cell : world.getWorldScene().getActiveCells())
            {
                cell->forEach(
                    [&](const Ptr& candidate) {
                        // Deleted content references remain script-accessible,
                        // but must not regain a world interaction label.
                        if (candidate.mRef->isDeleted() || !candidate.getRefData().isEnabled())
                            return true;
                        const osg::Vec3f delta
                            = candidate.getRefData().getPosition().asVec3() - cameraPosition;
                        const float distanceSquared = delta.length2();
                        if (distanceSquared <= 0.f || distanceSquared > reachSquared)
                            return true;
                        const float distance = std::sqrt(distanceSquared);
                        const float score = (delta / distance) * cameraForward;
                        if (score > bestScore && candidate.getClass().hasToolTip(candidate))
                        {
                            bestScore = score;
                            distanceToFocus = distance - camDist;
                            focusObject = candidate;
                        }
                        return true;
                    },
                    false);
            }
        }
        return focusObject;
    }
}
