#ifndef OPENMW_MWPHYSICS_SCHEDULEDBODY_H
#define OPENMW_MWPHYSICS_SCHEDULEDBODY_H

#include "actor.hpp"
#include "mtphysics.hpp"
#include "../mwmechanics/creaturestats.hpp"
#include "../mwworld/class.hpp"

#include <components/nifbullet/actorragdollphysics.hpp>
#include <BulletDynamics/Dynamics/btRigidBody.h>

namespace MWPhysics
{
    struct NativeRagdollRestoreLifetime {};

    class PhysicsTaskScheduler::ActorRagdoll : public PtrHolder
    {
    public:
        ActorRagdoll(const MWWorld::Ptr& ptr, const NifBullet::ActorRagdollDefinition& definition,
            btDynamicsWorld& world, float lengthScale, std::span<const btTransform> poses, int group, int mask,
            const NifBullet::RagdollInternalCollisionFilter* internalFilter,
            NifBullet::ActorRagdollPhysics::Publication publication = NifBullet::ActorRagdollPhysics::Publication::Immediate)
            : PtrHolder(ptr, {})
            , mLifetime(std::make_shared<const NativeRagdollRestoreLifetime>())
            , mDefinition(definition)
            , mPhysics(mDefinition, world, lengthScale, poses, group, mask, static_cast<PtrHolder*>(this), internalFilter,
                publication)
            , mLinearDeltas(mDefinition.mBodies.size())
        {
            setBlocksActorMovement(!ptr.getClass().isActor() || !ptr.getClass().getCreatureStats(ptr).isDead());
            for (auto* object : mPhysics.collisionObjects())
            {
                auto* body = btRigidBody::upcast(object);
                // Native gravity is supplied before damping. Bullet's later
                // force integration must not apply world gravity a second time.
                body->setFlags(body->getFlags() | BT_DISABLE_WORLD_GRAVITY);
                body->setGravity(btVector3(0, 0, 0));
            }
        }

        // Retaining the movement proxy preserves world queries and movement,
        // while its own ragdoll must not be driven out of that kinematic hull.
        std::weak_ptr<Actor> mRetainedCapsule;
        bool mHasRetainedCapsule = false;
        btCollisionObject* mIgnoredCapsule = nullptr;
        void ignoreRetainedCapsule(const std::shared_ptr<Actor>& capsule)
        {
            if (!capsule) return;
            mIgnoredCapsule = capsule->getCollisionObject();
            for (auto* body : mPhysics.collisionObjects())
            {
                body->setIgnoreCollisionCheck(mIgnoredCapsule, true);
                mIgnoredCapsule->setIgnoreCollisionCheck(body, true);
            }
        }
        void clearRetainedCapsuleIgnore() noexcept
        {
            if (!mIgnoredCapsule) return;
            const auto capsule = mRetainedCapsule.lock();
            for (auto* body : mPhysics.collisionObjects())
            {
                body->setIgnoreCollisionCheck(mIgnoredCapsule, false);
                if (capsule && capsule->getCollisionObject() == mIgnoredCapsule)
                    mIgnoredCapsule->setIgnoreCollisionCheck(body, false);
            }
            mIgnoredCapsule = nullptr;
        }
        ~ActorRagdoll() override { clearRetainedCapsuleIgnore(); }

        const std::shared_ptr<const NativeRagdollRestoreLifetime> mLifetime;
        const NifBullet::ActorRagdollDefinition mDefinition;
        NifBullet::ActorRagdollPhysics mPhysics;
        std::vector<osg::Vec3f> mLinearDeltas;
    };
}

#endif
