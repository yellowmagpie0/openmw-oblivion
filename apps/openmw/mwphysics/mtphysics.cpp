#include "mtphysics.hpp"
#include "knockbackview.hpp"
#include "../mwworld/worldimp.hpp"

#include <components/nifbullet/nativecompoundcollision.hpp>

#include <cassert>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <limits>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <stdexcept>
#include <variant>

#include <BulletCollision/BroadphaseCollision/btDbvtBroadphase.h>
#include <BulletCollision/CollisionShapes/btCollisionShape.h>
#include <BulletCollision/CollisionShapes/btCompoundShape.h>
#include <BulletCollision/NarrowPhaseCollision/btPersistentManifold.h>
#include <BulletDynamics/Dynamics/btDynamicsWorld.h>
#include <BulletDynamics/Dynamics/btRigidBody.h>
#include <LinearMath/btThreads.h>

#include <osg/Stats>

#include "components/debug/debuglog.hpp"
#include "components/misc/convert.hpp"
#include <components/misc/barrier.hpp>
#include <components/nifbullet/actorragdollphysics.hpp>
#include <components/nifbullet/ragdollvelocity.hpp>
#include <components/nifbullet/ragdollbonepose.hpp>
#include <components/nifbullet/nativedynamicsworld.hpp>
#include <components/settings/values.hpp>
#include <components/resource/bulletshape.hpp>
#include <components/esm4/physicalframe.hpp>

#include "../mwmechanics/actorutil.hpp"
#include "../mwmechanics/creaturestats.hpp"

#include "../mwrender/bulletdebugdraw.hpp"
#include "../mwrender/looseobjectscenebinding.hpp"

#include "../mwworld/class.hpp"

#include "../mwbase/environment.hpp"
#include "../mwbase/world.hpp"

#include "actor.hpp"
#include "contacttestwrapper.h"
#include "movementsolver.hpp"
#include "object.hpp"
#include "oblivionragdoll.hpp"
#include "physicssystem.hpp"
#include "projectile.hpp"

namespace MWPhysics
{
    namespace
    {
        template <class Mutex>
        std::optional<std::unique_lock<Mutex>> makeExclusiveLock(Mutex& mutex, LockingPolicy lockingPolicy)
        {
            if (lockingPolicy == LockingPolicy::NoLocks)
                return {};
            return std::unique_lock(mutex);
        }

        /// @brief A scoped lock that is either exclusive or inexistent depending on configuration
        template <class Mutex>
        class MaybeExclusiveLock
        {
        public:
            /// @param mutex a mutex
            /// @param threadCount decide wether the excluse lock will be taken
            explicit MaybeExclusiveLock(Mutex& mutex, LockingPolicy lockingPolicy)
                : mImpl(makeExclusiveLock(mutex, lockingPolicy))
            {
            }

        private:
            std::optional<std::unique_lock<Mutex>> mImpl;
        };

        template <class Mutex>
        std::optional<std::shared_lock<Mutex>> makeSharedLock(Mutex& mutex, LockingPolicy lockingPolicy)
        {
            if (lockingPolicy == LockingPolicy::NoLocks)
                return {};
            return std::shared_lock(mutex);
        }

        /// @brief A scoped lock that is either shared or inexistent depending on configuration
        template <class Mutex>
        class MaybeSharedLock
        {
        public:
            /// @param mutex a shared mutex
            /// @param threadCount decide wether the shared lock will be taken
            explicit MaybeSharedLock(Mutex& mutex, LockingPolicy lockingPolicy)
                : mImpl(makeSharedLock(mutex, lockingPolicy))
            {
            }

        private:
            std::optional<std::shared_lock<Mutex>> mImpl;
        };

        template <class Mutex>
        std::variant<std::monostate, std::unique_lock<Mutex>, std::shared_lock<Mutex>> makeLock(
            Mutex& mutex, LockingPolicy lockingPolicy)
        {
            switch (lockingPolicy)
            {
                case LockingPolicy::NoLocks:
                    return std::monostate{};
                case LockingPolicy::ExclusiveLocksOnly:
                    return std::unique_lock(mutex);
                case LockingPolicy::AllowSharedLocks:
                    return std::shared_lock(mutex);
            };

            throw std::runtime_error("Unsupported LockingPolicy: "
                + std::to_string(static_cast<std::underlying_type_t<LockingPolicy>>(lockingPolicy)));
        }

        /// @brief A scoped lock that is either shared, exclusive or inexistent depending on configuration
        template <class Mutex>
        class MaybeLock
        {
        public:
            /// @param mutex a shared mutex
            /// @param threadCount decide wether the lock will be shared, exclusive or inexistent
            explicit MaybeLock(Mutex& mutex, LockingPolicy lockingPolicy)
                : mImpl(makeLock(mutex, lockingPolicy))
            {
            }

        private:
            std::variant<std::monostate, std::unique_lock<Mutex>, std::shared_lock<Mutex>> mImpl;
        };
    }
}

namespace
{
    bool isUnderWater(const MWPhysics::ActorFrameData& actorData)
    {
        return actorData.mPosition.z() < actorData.mSwimLevel;
    }

    osg::Vec3f interpolateMovements(const MWPhysics::PtrHolder& ptr, float timeAccum, float physicsDt)
    {
        const float interpolationFactor = std::clamp(timeAccum / physicsDt, 0.0f, 1.0f);
        return ptr.getPosition() * interpolationFactor + ptr.getPreviousPosition() * (1.f - interpolationFactor);
    }

    using LockedActorSimulation
        = std::pair<std::shared_ptr<MWPhysics::Actor>, std::reference_wrapper<MWPhysics::ActorFrameData>>;
    using LockedProjectileSimulation
        = std::pair<std::shared_ptr<MWPhysics::Projectile>, std::reference_wrapper<MWPhysics::ProjectileFrameData>>;

    namespace Visitors
    {
        template <class Impl, template <class> class Lock>
        struct WithLockedPtr
        {
            const Impl& mImpl;
            std::shared_mutex& mCollisionWorldMutex;
            const MWPhysics::LockingPolicy mLockingPolicy;

            template <class Ptr, class FrameData>
            void operator()(MWPhysics::SimulationImpl<Ptr, FrameData>& sim) const
            {
                auto locked = sim.lock();
                if (!locked.has_value())
                    return;
                auto&& [ptr, frameData] = *std::move(locked);
                // Locked shared_ptr has to be destructed after releasing mCollisionWorldMutex to avoid
                // possible deadlock. Ptr destructor also acquires mCollisionWorldMutex.
                const std::pair arg(std::move(ptr), frameData);
                const Lock<std::shared_mutex> lock(mCollisionWorldMutex, mLockingPolicy);
                mImpl(arg);
            }
        };

        // Projectile-only and empty batches can run without an Environment.
        // Resolve the view on the first live actor in each main-thread pass.
        struct KnockbackBatch
        {
            mutable std::optional<MWPhysics::KnockbackView> mView;

            const MWPhysics::KnockbackView& get() const
            {
                if (!mView)
                {
                    auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorldOrNull());
                    mView.emplace(world ? world->knockbackView() : MWPhysics::KnockbackView{});
                }
                return *mView;
            }
        };

        struct InitPosition
        {
            const btCollisionWorld* mCollisionWorld;
            KnockbackBatch mKnockback{};
            void operator()(MWPhysics::ActorSimulation& sim) const
            {
                auto locked = sim.lock();
                if (!locked.has_value())
                    return;
                auto& [actor, frameDataRef] = *locked;
                auto& frameData = frameDataRef.get();
                frameData.mPosition = actor->applyOffsetChange();
                if (frameData.mWaterCollision && frameData.mPosition.z() < frameData.mWaterlevel
                    && actor->canMoveToWaterSurface(frameData.mWaterlevel, mCollisionWorld))
                {
                    const auto offset = osg::Vec3f(0, 0, frameData.mWaterlevel - frameData.mPosition.z());
                    MWBase::Environment::get().getWorld()->moveObjectBy(actor->getPtr(), offset, false);
                    frameData.mPosition = actor->applyOffsetChange();
                }
                actor->updateCollisionObjectPosition();
                frameData.mOldHeight = frameData.mPosition.z();
                const auto rotation = actor->getPtr().getRefData().getPosition().asRotationVec3();
                frameData.mRotation = osg::Vec2f(rotation.x(), rotation.z());
                frameData.mInertia = actor->getInertialForce();
                frameData.mNativeKnockback = mKnockback.get().read(actor->getPtr());
                frameData.mInitialNativeKnockback = frameData.mNativeKnockback;
                frameData.mStuckFrames = actor->getStuckFrames();
                frameData.mLastStuckPosition = actor->getLastStuckPosition();
            }
            void operator()(MWPhysics::ProjectileSimulation& /*sim*/) const {}
        };

        struct PreStep
        {
            btCollisionWorld* mCollisionWorld;
            void operator()(const LockedActorSimulation& sim) const
            {
                MWPhysics::MovementSolver::unstuck(sim.second, mCollisionWorld);
            }
            void operator()(const LockedProjectileSimulation& /*sim*/) const {}
        };

        struct UpdatePosition
        {
            btCollisionWorld* mCollisionWorld;
            void operator()(const LockedActorSimulation& sim) const
            {
                auto& [actor, frameDataRef] = sim;
                auto& frameData = frameDataRef.get();
                if (actor->setPosition(frameData.mPosition))
                {
                    frameData.mPosition = actor->getPosition(); // account for potential position change made by script
                    actor->updateCollisionObjectPosition();
                    mCollisionWorld->updateSingleAabb(actor->getCollisionObject());
                }
            }
            void operator()(const LockedProjectileSimulation& sim) const
            {
                auto& [proj, frameDataRef] = sim;
                auto& frameData = frameDataRef.get();
                proj->setPosition(frameData.mPosition);
                proj->updateCollisionObjectPosition();
                mCollisionWorld->updateSingleAabb(proj->getCollisionObject());
            }
        };

        struct Move
        {
            const float mPhysicsDt;
            const btCollisionWorld* mCollisionWorld;
            const MWPhysics::WorldFrameData& mWorldFrameData;
            void operator()(const LockedActorSimulation& sim) const
            {
                MWPhysics::MovementSolver::move(sim.second, mPhysicsDt, mCollisionWorld, mWorldFrameData);
            }
            void operator()(const LockedProjectileSimulation& sim) const
            {
                if (sim.first->isActive())
                    MWPhysics::MovementSolver::move(sim.second, mPhysicsDt, mCollisionWorld);
            }
        };

        struct Sync
        {
            const bool mAdvanceSimulation;
            const float mTimeAccum;
            const float mPhysicsDt;
            const MWPhysics::PhysicsTaskScheduler* scheduler;
            KnockbackBatch mKnockback{};
            void operator()(MWPhysics::ActorSimulation& sim) const
            {
                auto locked = sim.lock();
                if (!locked.has_value())
                    return;
                auto& [actor, frameDataRef] = *locked;
                auto& frameData = frameDataRef.get();
                auto ptr = actor->getPtr();

                MWMechanics::CreatureStats& stats = ptr.getClass().getCreatureStats(ptr);
                const float heightDiff = frameData.mPosition.z() - frameData.mOldHeight;
                const bool isStillOnGround = (mAdvanceSimulation && frameData.mWasOnGround && frameData.mIsOnGround);

                if (isStillOnGround || frameData.mFlying || isUnderWater(frameData) || frameData.mSlowFall < 1)
                    stats.land(ptr == MWMechanics::getPlayer() && (frameData.mFlying || isUnderWater(frameData)));
                else if (heightDiff < 0)
                    stats.addToFallHeight(-heightDiff);

                actor->setSimulationPosition(::interpolateMovements(*actor, mTimeAccum, mPhysicsDt));
                actor->setLastStuckPosition(frameData.mLastStuckPosition);
                actor->setStuckFrames(frameData.mStuckFrames);
                if (mAdvanceSimulation)
                {
                    MWWorld::Ptr standingOn;
                    if (frameData.mStandingOn != nullptr)
                    {
                        auto* const ptrHolder
                            = static_cast<MWPhysics::PtrHolder*>(scheduler->getUserPointer(frameData.mStandingOn));
                        if (ptrHolder != nullptr)
                            standingOn = ptrHolder->getPtr();
                    }
                    actor->setStandingOnPtr(standingOn);
                    // the "on ground" state of an actor might have been updated by a traceDown, don't overwrite the
                    // change
                    if (actor->getOnGround() == frameData.mWasOnGround)
                        actor->setOnGround(frameData.mIsOnGround);
                    actor->setOnSlope(frameData.mIsOnSlope);
                    actor->setWalkingOnWater(frameData.mWalkingOnWater);
                    actor->setInertialForce(frameData.mInertia);
                    if (frameData.mInitialNativeKnockback && frameData.mNativeKnockback)
                        mKnockback.get().publish(ptr,
                            *frameData.mInitialNativeKnockback, *frameData.mNativeKnockback);
                }
            }
            void operator()(MWPhysics::ProjectileSimulation& sim) const
            {
                auto locked = sim.lock();
                if (!locked.has_value())
                    return;
                auto& [proj, frameData] = *locked;
                proj->setSimulationPosition(::interpolateMovements(*proj, mTimeAccum, mPhysicsDt));
            }
        };
    }
}

namespace MWPhysics
{
    namespace
    {
        unsigned getMaxBulletSupportedThreads()
        {
            auto broad = std::make_unique<btDbvtBroadphase>();
            assert(BT_MAX_THREAD_COUNT > 0);
            return std::min<unsigned>(broad->m_rayTestStacks.size(), BT_MAX_THREAD_COUNT - 1);
        }

        LockingPolicy detectLockingPolicy()
        {
            if (Settings::physics().mAsyncNumThreads < 1)
                return LockingPolicy::NoLocks;
            if (getMaxBulletSupportedThreads() > 1)
                return LockingPolicy::AllowSharedLocks;
            Log(Debug::Warning) << "Bullet was not compiled with multithreading support, 1 async thread will be used";
            return LockingPolicy::ExclusiveLocksOnly;
        }

        unsigned getNumThreads(LockingPolicy lockingPolicy)
        {
            switch (lockingPolicy)
            {
                case LockingPolicy::NoLocks:
                    return 0;
                case LockingPolicy::ExclusiveLocksOnly:
                    return 1;
                case LockingPolicy::AllowSharedLocks:
                    return static_cast<unsigned>(std::clamp<int>(
                        Settings::physics().mAsyncNumThreads, 0, static_cast<int>(getMaxBulletSupportedThreads())));
            }

            throw std::runtime_error("Unsupported LockingPolicy: "
                + std::to_string(static_cast<std::underlying_type_t<LockingPolicy>>(lockingPolicy)));
        }
    }

    class PhysicsTaskScheduler::WorkersSync
    {
    public:
        void waitForWorkers()
        {
            std::unique_lock lock(mWorkersDoneMutex);
            if (mFrameCounter != mWorkersFrameCounter)
                mWorkersDone.wait(lock);
        }

        void wakeUpWorkers()
        {
            const std::lock_guard lock(mHasJobMutex);
            ++mFrameCounter;
            mHasJob.notify_all();
        }

        void stopWorkers()
        {
            const std::lock_guard lock(mHasJobMutex);
            mShouldStop = true;
            mHasJob.notify_all();
        }

        void workIsDone()
        {
            const std::lock_guard lock(mWorkersDoneMutex);
            ++mWorkersFrameCounter;
            mWorkersDone.notify_all();
        }

        template <class F>
        void runWorker(F&& f) noexcept
        {
            std::size_t lastFrame = 0;
            std::unique_lock lock(mHasJobMutex);
            while (!mShouldStop)
            {
                mHasJob.wait(lock, [&] { return mShouldStop || mFrameCounter != lastFrame; });
                if (mShouldStop)
                    break;
                lastFrame = mFrameCounter;
                lock.unlock();
                f();
                lock.lock();
            }
        }

    private:
        std::size_t mWorkersFrameCounter = 0;
        std::condition_variable mWorkersDone;
        std::mutex mWorkersDoneMutex;
        std::condition_variable mHasJob;
        bool mShouldStop = false;
        std::size_t mFrameCounter = 0;
        std::mutex mHasJobMutex;
    };

    struct NativeRagdollRestoreLifetime {};
    struct PreparedNativeRagdollSnapshotRestore::Data
    {
        struct Pending
        {
            MWWorld::Ptr mPtr;
            std::weak_ptr<const NativeRagdollRestoreLifetime> mLifetime;
            std::unique_ptr<NifBullet::ActorRagdollPhysics::PreparedRestore> mRestore;
        };
        std::weak_ptr<const NativeRagdollRestoreLifetime> mSchedulerLifetime;
        std::optional<ESM4::PhysicalBlendTimeCache> mTimeCache;
        std::vector<Pending> mPending;
    };
    PreparedNativeRagdollSnapshotRestore::PreparedNativeRagdollSnapshotRestore(std::unique_ptr<Data> data)
        : mData(std::move(data))
    {
    }
    PreparedNativeRagdollSnapshotRestore::~PreparedNativeRagdollSnapshotRestore() = default;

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

    void PhysicsTaskScheduler::addAnimatedReferenceBodies(const MWWorld::Ptr& ptr,
        const NifBullet::ActorRagdollDefinition& definition, float lengthScale,
        std::span<const btTransform> poses, int collisionGroup, int collisionMask,
        std::span<const NifBullet::RagdollNativeMotionRequest> motions, btCollisionObject* replacedCollision,
        const ESM4::RuntimeActorRagdoll* saved, const ESM::FormKey& base, std::string_view model)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        auto* world = dynamic_cast<NifBullet::NativeDynamicsWorld*>(mCollisionWorld);
        if (!world || ptr.isEmpty() || ptr.getClass().isActor() || ptr.getContainerStore()
            || ptr.getCellRef().getCount() <= 0 || mActorRagdolls.contains(ptr.mRef) || mLooseObjects.contains(ptr.mRef)
            || mAnimatedReferenceBodies.contains(ptr.mRef))
            throw std::invalid_argument("invalid or duplicate animated reference body owner");
        if (replacedCollision && (!mCollisionObjects.contains(replacedCollision)
                || !replacedCollision->getBroadphaseHandle()))
            throw std::invalid_argument("animated reference replacement collision is not registered");
        ActorRagdollMap staged;
        staged.emplace(ptr.mRef, std::make_unique<ActorRagdoll>(ptr, definition, *world, lengthScale,
            poses, collisionGroup, collisionMask, nullptr, NifBullet::ActorRagdollPhysics::Publication::Deferred));
        auto node = staged.extract(staged.begin());
        auto& physical = node.mapped()->mPhysics;
        physical.setNativeMotionModes(motions);
        if (saved) restoreNativeActorRagdollSnapshot(physical, *saved, base, model, definition);
        const auto objects = physical.collisionObjects();
        std::vector<const btCollisionObject*> inserted;
        inserted.reserve(objects.size());
        try
        {
            for (auto* object : objects)
            {
                mCollisionObjects.insert(object);
                inserted.push_back(object);
            }
            if (!physical.publish(*world))
                throw std::runtime_error("animated reference physical publication failed");
        }
        catch (...)
        {
            for (auto* object : inserted) mCollisionObjects.erase(object);
            throw;
        }
        // Both owners change under one world lock, after all fallible staging.
        if (replacedCollision)
        {
            mCollisionWorld->removeCollisionObject(replacedCollision);
            mCollisionObjects.erase(replacedCollision);
        }
        mAnimatedReferenceBodies.insert(std::move(node));
        mActorPreparationSlots.erase(ptr.mRef);
        mLoosePreparationIdentity.reset();
    }

    bool PhysicsTaskScheduler::hasAnimatedReferenceBodies(const MWWorld::Ptr& ptr)
    {
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        return mAnimatedReferenceBodies.contains(ptr.mRef);
    }

    void PhysicsTaskScheduler::removeAnimatedReferenceBodies(const MWWorld::Ptr& ptr)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        discardAnimatedReferenceContacts(ptr);
        const auto found = mAnimatedReferenceBodies.find(ptr.mRef);
        if (found == mAnimatedReferenceBodies.end()) return;
        for (auto* object : found->second->mPhysics.collisionObjects()) mCollisionObjects.erase(object);
        mAnimatedReferenceBodies.erase(found);
    }

    void PhysicsTaskScheduler::updateAnimatedReferencePtr(const MWWorld::Ptr& old, const MWWorld::Ptr& updated)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        auto found = mAnimatedReferenceBodies.find(old.mRef);
        if (found == mAnimatedReferenceBodies.end()) return;
        if (updated.isEmpty() || updated.getClass().isActor() || updated.getContainerStore()
            || updated.getCellRef().getCount() <= 0 || mActorRagdolls.contains(updated.mRef)
            || mLooseObjects.contains(updated.mRef))
            throw std::invalid_argument("invalid updated animated reference owner");
        if (old.mRef != updated.mRef)
        {
            auto [destination, inserted] = mAnimatedReferenceBodies.try_emplace(updated.mRef);
            if (!inserted) throw std::invalid_argument("duplicate updated animated reference owner");
            found = mAnimatedReferenceBodies.find(old.mRef);
            destination->second = std::move(found->second);
            mAnimatedReferenceBodies.erase(found);
            found = destination;
        }
        found->second->updatePtr(updated);
        mActorPreparationSlots.erase(updated.mRef);
        mLoosePreparationIdentity.reset();
    }

    void PhysicsTaskScheduler::clearAnimatedReferenceBodies()
    {
        mAnimatedReferenceContacts.clear();
        for (auto& [_, reference] : mAnimatedReferenceBodies)
            for (auto* object : reference->mPhysics.collisionObjects()) mCollisionObjects.erase(object);
        mAnimatedReferenceBodies.clear();
    }

    std::vector<MWWorld::Ptr> PhysicsTaskScheduler::animatedReferenceOwners()
    {
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        std::vector<MWWorld::Ptr> result;
        for (const auto& [_, reference] : mAnimatedReferenceBodies) result.push_back(reference->getPtr());
        return result;
    }

    void PhysicsTaskScheduler::observeAnimatedReferenceContacts(float duration)
    {
        // Called under the simulation's collision-world barrier, after narrow
        // phase and before impulses change the incoming body velocity. Keep a
        // separate overlap set for each substep, including empty sets.
        AnimatedReferenceContactStep step{duration, {}};
        auto* dispatcher = mCollisionWorld->getDispatcher();
        for (const auto& [_, owner] : mAnimatedReferenceBodies)
        {
            const auto bodies = owner->mPhysics.collisionObjects();
            for (std::size_t index = 0; index < bodies.size(); ++index)
            {
                const auto& definition = owner->mDefinition.mBodies.at(index);
                const auto layer = definition.mInfoFilter.mLayer & 0x3f;
                if (definition.mFixed || (layer != 14 && layer != 16)) continue;
                const auto* body = btRigidBody::upcast(bodies[index]);
                for (int i = 0; i < dispatcher->getNumManifolds(); ++i)
                {
                    const auto* manifold = dispatcher->getManifoldByIndexInternal(i);
                    const bool first = manifold->getBody0() == body;
                    if (!first && manifold->getBody1() != body) continue;
                    const auto* other = first ? manifold->getBody1() : manifold->getBody0();
                    const auto* holder = static_cast<const PtrHolder*>(other->getUserPointer());
                    if (!holder) continue;
                    const auto actor = holder->getPtr();
                    if (actor.isEmpty() || !actor.getClass().isActor()) continue;
                    for (int j = 0; j < manifold->getNumContacts(); ++j)
                    {
                        const auto& point = manifold->getContactPoint(j);
                        if (point.getDistance() > manifold->getContactBreakingThreshold()) continue;
                        const auto duplicate = std::find_if(step.mContacts.begin(), step.mContacts.end(),
                            [&](const auto& contact) {
                                return contact.mReference == owner->getPtr() && contact.mActor == actor
                                    && contact.mBodyRecord == definition.mRecord;
                            });
                        if (duplicate == step.mContacts.end())
                            step.mContacts.push_back({owner->getPtr(), actor, definition.mRecord,
                                static_cast<std::uint8_t>(layer),
                                point.getDistance() <= 0,
                                Misc::Convert::toOsg(first ? point.getPositionWorldOnA() : point.getPositionWorldOnB()),
                                Misc::Convert::toOsg(body->getLinearVelocity())});
                        else if (point.getDistance() <= 0 && !duplicate->mTouching)
                        {
                            duplicate->mTouching = true;
                            duplicate->mPoint = Misc::Convert::toOsg(
                                first ? point.getPositionWorldOnA() : point.getPositionWorldOnB());
                        }
                        if (point.getDistance() <= 0) break;
                    }
                }
            }
        }
        // Query non-solid trap volumes under this same
        // substep barrier so contacts share the existing ownership/latch path.
        struct PhantomContacts final : btCollisionWorld::ContactResultCallback
        {
            const Object& mOwner;
            const Resource::BulletShape::TriggerBody& mBody;
            const btCollisionObject& mVolume;
            AnimatedReferenceContactStep& mStep;

            PhantomContacts(const Object& owner, const Resource::BulletShape::TriggerBody& body,
                const btCollisionObject& volume, AnimatedReferenceContactStep& step)
                : mOwner(owner), mBody(body), mVolume(volume), mStep(step)
            {
                m_collisionFilterGroup = CollisionType_World;
                m_collisionFilterMask = CollisionType_Actor;
                m_closestDistanceThreshold = gContactBreakingThreshold;
            }

            btScalar addSingleResult(btManifoldPoint& point, const btCollisionObjectWrapper* a, int, int,
                const btCollisionObjectWrapper* b, int, int) override
            {
                if (point.getDistance() > m_closestDistanceThreshold) return 0;
                const bool first = a->getCollisionObject() == &mVolume;
                const auto* other = first ? b->getCollisionObject() : a->getCollisionObject();
                const auto* holder = static_cast<const PtrHolder*>(other->getUserPointer());
                if (!holder) return 0;
                const auto actor = holder->getPtr();
                if (actor.isEmpty() || !actor.getClass().isActor()) return 0;
                const bool touching = point.getDistance() <= 0;
                const auto position = first ? point.getPositionWorldOnA() : point.getPositionWorldOnB();
                const auto direction = other->getWorldTransform().getOrigin() - position;
                const auto found = std::find_if(mStep.mContacts.begin(), mStep.mContacts.end(), [&](const auto& c) {
                    return c.mReference == mOwner.getPtr() && c.mActor == actor && c.mBodyRecord == mBody.mRecord;
                });
                if (found == mStep.mContacts.end())
                    mStep.mContacts.push_back({mOwner.getPtr(), actor, mBody.mRecord, mBody.mLayer, touching,
                        Misc::Convert::toOsg(position), Misc::Convert::toOsg(direction), true});
                else if (touching && !found->mTouching)
                {
                    found->mTouching = true;
                    found->mPoint = Misc::Convert::toOsg(position);
                    found->mIncomingVelocity = Misc::Convert::toOsg(direction);
                }
                return 0;
            }
        };
        for (const auto* owner : mTrapPhantoms)
        {
            const auto* instance = owner->getShapeInstance();
            const auto* shape = instance->mCollisionShape.get();
            if (!shape || !shape->isCompound())
                throw std::logic_error("native trap phantom has no compound shape");
            const auto& compound = static_cast<const btCompoundShape&>(*shape);
            for (const auto& [child, body] : instance->mTriggerBodies)
            {
                if (!body.isTrapVolume()) continue;
                if (child < 0 || child >= compound.getNumChildShapes())
                    throw std::logic_error("native trap phantom child disappeared");
                btCollisionObject volume;
                volume.setCollisionShape(const_cast<btCollisionShape*>(compound.getChildShape(child)));
                volume.setWorldTransform(owner->getCollisionObject()->getWorldTransform() * compound.getChildTransform(child));
                PhantomContacts callback(*owner, body, volume, step);
                ContactTestWrapper::contactTest(mCollisionWorld, &volume, callback);
            }
        }
        mAnimatedReferenceContacts.push_back(std::move(step));
    }

    std::vector<AnimatedReferenceContactStep> PhysicsTaskScheduler::takeAnimatedReferenceContacts()
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        return std::exchange(mAnimatedReferenceContacts, {});
    }

    void PhysicsTaskScheduler::discardAnimatedReferenceContacts(const MWWorld::Ptr& ptr)
    {
        for (auto& step : mAnimatedReferenceContacts)
            std::erase_if(step.mContacts, [&](const auto& contact) {
                return contact.mReference == ptr || contact.mActor == ptr;
            });
    }

    std::vector<NifBullet::RagdollBodyState> PhysicsTaskScheduler::captureAnimatedReferenceBodies(const MWWorld::Ptr& ptr)
    {
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        const auto found = mAnimatedReferenceBodies.find(ptr.mRef);
        if (found == mAnimatedReferenceBodies.end()) throw std::invalid_argument("reference has no animated bodies");
        return found->second->mPhysics.capture();
    }

    ESM4::RuntimeActorRagdoll PhysicsTaskScheduler::captureAnimatedReferenceSnapshot(
        const MWWorld::Ptr& ptr, const ESM::FormKey& base, std::string_view model)
    {
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        const auto found = mAnimatedReferenceBodies.find(ptr.mRef);
        if (found == mAnimatedReferenceBodies.end()) throw std::invalid_argument("reference has no animated bodies");
        const auto& owned = *found->second;
        return captureNativeActorRagdollSnapshot(owned.mPhysics, base, model, owned.mDefinition);
    }

    void PhysicsTaskScheduler::restoreAnimatedReferenceSnapshot(const MWWorld::Ptr& ptr,
        const ESM4::RuntimeActorRagdoll& snapshot, const ESM::FormKey& base, std::string_view model)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        const auto found = mAnimatedReferenceBodies.find(ptr.mRef);
        if (found == mAnimatedReferenceBodies.end()) throw std::invalid_argument("reference has no animated bodies");
        auto& owned = *found->second;
        restoreNativeActorRagdollSnapshot(owned.mPhysics, snapshot, base, model, owned.mDefinition);
    }

    class PhysicsTaskScheduler::LooseObject : public PtrHolder
    {
    public:
        LooseObject(const MWWorld::Ptr& ptr, const NifBullet::ActorRagdollDefinition& definition,
            btDynamicsWorld& world, float lengthScale, std::span<const btTransform> poses, int group, int mask,
            float physicalScale)
            : PtrHolder(ptr, {})
            , mDefinition(definition)
            , mLengthScale(lengthScale)
            , mReferenceScale(physicalScale)
            , mSceneCollisionFlags(definition.mBodies.front().mCollisionFlags)
            , mPhysics(mDefinition, world, lengthScale, poses, group, mask, static_cast<PtrHolder*>(this),
                nullptr, NifBullet::ActorRagdollPhysics::Publication::Deferred)
            , mLinearDeltas(definition.mBodies.size())
        {
            if (!std::isfinite(mReferenceScale) || mReferenceScale <= 0)
                throw std::invalid_argument("invalid loose reference scale");
            for (auto* object : mPhysics.collisionObjects())
            {
                auto* body = btRigidBody::upcast(object);
                // Bullet's built-in CCD skips compound roots. Opt loose items
                // into child predictions and a contained mass-center sweep.
                body->setCcdMotionThreshold(std::numeric_limits<float>::epsilon());
                body->setCcdSweptSphereRadius(NifBullet::centeredCompoundSweepRadius(*body->getCollisionShape()));
                body->setFlags(body->getFlags() | BT_DISABLE_WORLD_GRAVITY);
                body->setGravity(btVector3(0, 0, 0));
            }
        }
        const NifBullet::ActorRagdollDefinition mDefinition;
        const float mLengthScale;
        const float mReferenceScale;
        std::uint16_t mSceneCollisionFlags;
        NifBullet::ActorRagdollPhysics mPhysics;
        std::vector<osg::Vec3f> mLinearDeltas;
        const std::shared_ptr<const char> mSceneTargetIdentity = std::make_shared<const char>(0);
        bool mHasSceneBinding = false;
        std::weak_ptr<const MWRender::LooseObjectSceneBinding> mSceneBinding;

        bool validSceneBinding(bool published) const
        {
            if (!mHasSceneBinding) return true;
            const auto binding = mSceneBinding.lock();
            return binding && binding->matches(mDefinition) && binding->isValidFor(getPtr(), published);
        }

        osg::Matrixf sceneBind(float visibleScale) const
        {
            if (mLengthScale != NifBullet::RagdollNativeLengthScale)
                throw std::invalid_argument("loose native scene pose requires the native length scale");
            if (!std::isfinite(visibleScale) || visibleScale <= 0)
                throw std::invalid_argument("invalid loose visible reference scale");
            const auto& body = mDefinition.mBodies.front();
            // Registered dynamic root targets keep their admitted bodyT offset,
            // shape and mass when SetScale changes the visible reference. Child
            // targets still need per-node local/callback projection before they
            // can support a different visible scale through this root adapter.
            if (visibleScale != mReferenceScale && mDefinition.mReferenceRoot != body.mNodeRecord)
                throw std::invalid_argument("loose child scene pose requires its admitted reference scale");
            (void)NifBullet::ragdollNativeSceneTargetPose(body.mBoneBind);
            auto bind = body.mBoneBind;
            bind.setTrans(bind.getTrans() * mReferenceScale);
            return bind;
        }

        std::optional<Nif::NiTransform> mRootLocal;

        static Nif::NiTransform rootTransform(const osg::Matrixf& matrix, float scale)
        {
            (void)NifBullet::ragdollNativeSceneTargetPose(matrix);
            auto result = Nif::NiTransform::getIdentity();
            for (unsigned row = 0; row < 3; ++row)
                for (unsigned column = 0; column < 3; ++column)
                    result.mRotation.mValues[row][column] = matrix(column, row);
            result.mTranslation = matrix.getTrans();
            result.mScale = scale;
            return result;
        }

        Nif::NiTransform targetPose(std::size_t index = 0) const
        {
            if (mLengthScale != NifBullet::RagdollNativeLengthScale)
                throw std::invalid_argument("loose native scene target requires the native length scale");
            const auto& body = mDefinition.mBodies.at(index);
            const auto pose = mPhysics.capture().at(index).mPose;
            const auto& origin = pose.getOrigin();
            const auto rotation = pose.getRotation();
            NifBullet::RagdollNativeTargetPose physical{
                NifBullet::ragdollWorldToNativePosition(
                    osg::Vec3f(float(origin.x()), float(origin.y()), float(origin.z()))),
                {float(rotation.x()), float(rotation.y()), float(rotation.z()), float(rotation.w())}};
            const auto target = NifBullet::ragdollNativeSceneTargetFromBodyPose(
                physical, body, Nif::NativeTransformPrecision::Single);
            return rootTransform(NifBullet::ragdollBoneWorldFromNativePose(
                target, Nif::NativeTransformPrecision::Single), 1.f);
        }

        osg::Matrixf rootPose(float visibleScale) const
        {
            const auto bind = sceneBind(visibleScale);
            osg::Matrixf inverse;
            if (!inverse.invert(bind))
                throw std::invalid_argument("loose native model bind is not invertible");
            const auto root = inverse * targetPose().toMatrix();
            (void)NifBullet::ragdollNativeSceneTargetPose(root);
            return root;
        }
    };

    struct PhysicsTaskScheduler::PreparedLooseObject::Impl
    {
        PhysicsTaskScheduler* mOwner = nullptr;
        std::weak_ptr<const char> mIdentity;
        LooseObjectMap::node_type mNode;
        int mExpectedCount = 0;
        float mExpectedScale = 1;
    };
    PhysicsTaskScheduler::PreparedLooseObject::PreparedLooseObject(std::unique_ptr<Impl> impl)
        : mImpl(std::move(impl)) {}
    PhysicsTaskScheduler::PreparedLooseObject::~PreparedLooseObject() = default;
    PhysicsTaskScheduler::PreparedLooseObject::PreparedLooseObject(PreparedLooseObject&&) noexcept = default;
    PhysicsTaskScheduler::PreparedLooseObject&
    PhysicsTaskScheduler::PreparedLooseObject::operator=(PreparedLooseObject&&) noexcept = default;

    std::unique_ptr<PhysicsTaskScheduler::PreparedLooseObject> PhysicsTaskScheduler::prepareLooseObject(
        const MWWorld::Ptr& ptr, const NifBullet::ActorRagdollDefinition& definition,
        float lengthScale, std::span<const btTransform> poses, int group, int mask,
        std::shared_ptr<const MWRender::LooseObjectSceneBinding> sceneBinding,
        LooseObjectSceneInitialization sceneInitialization)
    {
        if (ptr.isEmpty()) throw std::invalid_argument("loose physics requires a live reference");
        return prepareLooseObjectImpl(ptr, definition, lengthScale, poses, group, mask,
            std::move(sceneBinding), sceneInitialization, ptr.getCellRef().getScale());
    }

    std::unique_ptr<PhysicsTaskScheduler::PreparedLooseObject> PhysicsTaskScheduler::prepareLooseObjectImpl(
        const MWWorld::Ptr& ptr, const NifBullet::ActorRagdollDefinition& definition,
        float lengthScale, std::span<const btTransform> poses, int group, int mask,
        std::shared_ptr<const MWRender::LooseObjectSceneBinding> sceneBinding,
        LooseObjectSceneInitialization sceneInitialization, float physicalScale)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        auto* world = dynamic_cast<NifBullet::NativeDynamicsWorld*>(mCollisionWorld);
        if (!world || ptr.isEmpty() || ptr.getClass().isActor() || ptr.getContainerStore()
            || ptr.getCellRef().getCount() <= 0 || definition.mBodies.empty()
            || std::any_of(definition.mBodies.begin(), definition.mBodies.end(), [](const auto& body) {
                return body.mBlend || body.mBlendController || body.mFixed;
            })
            || mLooseObjects.contains(ptr.mRef) || mActorRagdolls.contains(ptr.mRef) || mAnimatedReferenceBodies.contains(ptr.mRef))
            throw std::invalid_argument("loose physics requires a live dynamic non-actor graph in a native World");
        if (sceneInitialization != LooseObjectSceneInitialization::SuppliedPhysicalPose
            && sceneInitialization != LooseObjectSceneInitialization::PendingReference)
            throw std::invalid_argument("unknown loose scene initialization");
        if (sceneInitialization == LooseObjectSceneInitialization::PendingReference
            && (lengthScale != NifBullet::RagdollNativeLengthScale || !definition.mReferenceRoot))
            throw std::invalid_argument("pending loose scene initialization requires a native reference root");
        auto object = std::make_unique<LooseObject>(ptr, definition, *world, lengthScale, poses, group, mask, physicalScale);
        if (sceneInitialization == LooseObjectSceneInitialization::PendingReference)
        {
            object->mSceneCollisionFlags |= 0x40;
            if (definition.mReferenceRoot == definition.mBodies.front().mNodeRecord)
                object->mSceneCollisionFlags |= 0xc;
        }
        if (sceneBinding)
        {
            object->mHasSceneBinding = true;
            object->mSceneBinding = sceneBinding;
            if (!object->validSceneBinding(false))
                throw std::invalid_argument("loose physics scene binding does not match its prepared model");
        }
        LooseObjectMap staged;
        staged.emplace(ptr.mRef, std::move(object));
        auto impl = std::make_unique<PreparedLooseObject::Impl>();
        if (!mLoosePreparationIdentity) mLoosePreparationIdentity = std::make_shared<const char>();
        impl->mOwner = this;
        impl->mIdentity = mLoosePreparationIdentity;
        impl->mExpectedCount = ptr.getCellRef().getCount();
        impl->mExpectedScale = ptr.getCellRef().getScale();
        impl->mNode = staged.extract(staged.begin());
        return std::unique_ptr<PreparedLooseObject>(new PreparedLooseObject(std::move(impl)));
    }

    namespace
    {
        // Reuse only the asset/body conversion adapter. This transient DTO is
        // never inserted into actor authority or serialized as an actor owner.
        ESM4::RuntimeActorRagdoll looseWeaponPhysicalSnapshot(const ESM4::RuntimeLooseWeapon& snapshot)
        {
            ESM4::RuntimeActorRagdoll result;
            result.mBase = snapshot.mBase;
            result.mModel = snapshot.mModel;
            result.mAssetHash = snapshot.mAssetHash;
            result.mBodies = {snapshot.mBody};
            result.mBodies.insert(result.mBodies.end(), snapshot.mAdditionalBodies.begin(), snapshot.mAdditionalBodies.end());
            return result;
        }
    }

    std::unique_ptr<PhysicsTaskScheduler::PreparedLooseObject> PhysicsTaskScheduler::prepareLooseObjectSnapshot(
        const MWWorld::Ptr& ptr, const NifBullet::ActorRagdollDefinition& definition,
        const ESM4::RuntimeLooseWeapon& snapshot, const ESM::FormKey& base, std::string_view model,
        int group, int mask, std::shared_ptr<const MWRender::LooseObjectSceneBinding> sceneBinding)
    {
        snapshot.validate();
        if (definition.mBodies.size() != 1 + snapshot.mAdditionalBodies.size()
            || (snapshot.mRootLocal && definition.mReferenceRoot != definition.mBodies.front().mNodeRecord)
            || ((snapshot.mSceneCollisionFlags ^ definition.mBodies.front().mCollisionFlags) & ~0x4cu))
            throw std::invalid_argument("loose snapshot scene flags do not match the native asset");
        const auto physical = looseWeaponPhysicalSnapshot(snapshot);
        const auto scaled = NifBullet::ragdollDefinitionWithNativeScaledProperties(definition, snapshot.mPhysicalScale);
        // Resolve model/hash/body identities and every value before allocating
        // a candidate. Saved poses already use world units, including bodyT.
        const auto poses = restoreNativeActorRagdoll(physical, base, model, scaled);
        std::vector<btTransform> transforms;
        transforms.reserve(poses.size());
        for (const auto& body : poses) transforms.push_back(body.mPose);
        auto prepared = prepareLooseObjectImpl(ptr, scaled, NifBullet::RagdollNativeLengthScale,
            transforms, group, mask, std::move(sceneBinding), LooseObjectSceneInitialization::SuppliedPhysicalPose,
            snapshot.mPhysicalScale);
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        if (!validatePreparedLooseObjectLocked(*prepared))
            throw std::invalid_argument("loose snapshot candidate changed before restoration");
        auto& object = *prepared->mImpl->mNode.mapped();
        restoreNativeActorRagdollSnapshot(object.mPhysics, physical, base, model, object.mDefinition);
        object.mSceneCollisionFlags = snapshot.mSceneCollisionFlags;
        if (snapshot.mRootLocal)
        {
            auto root = Nif::NiTransform::getIdentity();
            for (unsigned row = 0; row < 3; ++row)
            {
                for (unsigned column = 0; column < 3; ++column)
                    root.mRotation.mValues[row][column] = snapshot.mRootLocal->mRotation[row*3+column];
                root.mTranslation[row] = snapshot.mRootLocal->mPosition[row];
            }
            root.mScale = snapshot.mRootLocal->mScale;
            object.mRootLocal = root;
        }
        return prepared;
    }

    ESM4::RuntimeLooseWeapon PhysicsTaskScheduler::captureLooseObjectSnapshot(
        const MWWorld::Ptr& ptr, const ESM::FormKey& base, std::string_view model)
    {
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        const auto found = mLooseObjects.find(ptr.mRef);
        if (found == mLooseObjects.end()) throw std::invalid_argument("reference has no loose physics");
        const auto& object = *found->second;
        if (object.mLengthScale != NifBullet::RagdollNativeLengthScale || !object.validSceneBinding(true))
            throw std::invalid_argument("loose snapshot requires its native units and current scene binding");
        const auto physical = captureNativeActorRagdollSnapshot(object.mPhysics, base, model, object.mDefinition);
        ESM4::RuntimeLooseWeapon result;
        result.mBase = physical.mBase;
        result.mModel = physical.mModel;
        result.mAssetHash = physical.mAssetHash;
        result.mBody = physical.mBodies.front();
        result.mAdditionalBodies.assign(physical.mBodies.begin() + 1, physical.mBodies.end());
        result.mPhysicalScale = object.mReferenceScale;
        result.mSceneCollisionFlags = object.mSceneCollisionFlags;
        if (object.mRootLocal)
        {
            result.mRootLocal.emplace();
            for (unsigned row = 0; row < 3; ++row)
            {
                for (unsigned column = 0; column < 3; ++column)
                    result.mRootLocal->mRotation[row*3+column] = object.mRootLocal->mRotation.mValues[row][column];
                result.mRootLocal->mPosition[row] = object.mRootLocal->mTranslation[row];
            }
            result.mRootLocal->mScale = object.mRootLocal->mScale;
        }
        result.validate();
        return result;
    }

    bool PhysicsTaskScheduler::validatePreparedLooseObjectLocked(const PreparedLooseObject& object) const
    {
        const auto* impl = object.mImpl.get();
        if (!impl || impl->mOwner != this || impl->mNode.empty()) return false;
        const auto identity = impl->mIdentity.lock();
        if (!identity || identity != mLoosePreparationIdentity) return false;
        return !mLooseObjects.contains(impl->mNode.key()) && !mActorRagdolls.contains(impl->mNode.key())
            && !mAnimatedReferenceBodies.contains(impl->mNode.key())
            && impl->mNode.mapped()->getPtr().getCellRef().getCount() == impl->mExpectedCount
            && impl->mNode.mapped()->getPtr().getCellRef().getScale() == impl->mExpectedScale
            && impl->mNode.mapped()->validSceneBinding(false);
    }

    bool PhysicsTaskScheduler::validatePreparedLooseObject(const PreparedLooseObject& object)
    {
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        return validatePreparedLooseObjectLocked(object);
    }

    bool PhysicsTaskScheduler::commitLooseObject(PreparedLooseObject& object)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        if (!validatePreparedLooseObjectLocked(object)) return false;
        auto& node = object.mImpl->mNode;
        auto& owned = *node.mapped();
        // Preparation may precede its scene dependency. Physical publication
        // requires that exact model to have been published successfully.
        if (!owned.validSceneBinding(true)) return false;
        // Register every child for collision routing before publishing any of
        // the graph. Allocation or World admission failure retires the prefix.
        std::vector<btCollisionObject*> inserted;
        inserted.reserve(owned.mPhysics.collisionObjects().size());
        try
        {
            for (auto* body : owned.mPhysics.collisionObjects())
            {
                if (!mCollisionObjects.insert(body).second)
                    throw std::invalid_argument("loose physics collision identity already registered");
                inserted.push_back(body);
            }
            auto* world = dynamic_cast<NifBullet::NativeDynamicsWorld*>(mCollisionWorld);
            if (!world || !owned.mPhysics.publish(*world))
                throw std::invalid_argument("loose physics graph publication rejected");
        }
        catch (...)
        {
            for (auto* body : inserted) mCollisionObjects.erase(body);
            throw;
        }
        // Prepared map node insertion allocates nothing; all duplicate/owner
        // guards preceded registration under this same worker/World barrier.
        mLooseObjects.insert(std::move(node));
        return true;
    }

    bool PhysicsTaskScheduler::hasLooseObject(const MWWorld::Ptr& ptr)
    {
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        return mLooseObjects.contains(ptr.mRef);
    }

    std::shared_ptr<const MWRender::LooseObjectSceneBinding>
    PhysicsTaskScheduler::captureLooseObjectSceneBinding(const MWWorld::Ptr& ptr)
    {
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        const auto found = mLooseObjects.find(ptr.mRef);
        if (found == mLooseObjects.end())
            throw std::invalid_argument("reference has no loose physics");
        const auto& object = *found->second;
        if (!object.validSceneBinding(true))
            throw std::invalid_argument("loose physics scene binding is retired or replaced");
        return object.mSceneBinding.lock();
    }

    LooseObjectSceneTarget PhysicsTaskScheduler::captureLooseObjectSceneTarget(const MWWorld::Ptr& ptr)
    {
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        const auto found = mLooseObjects.find(ptr.mRef);
        if (found == mLooseObjects.end())
            throw std::invalid_argument("reference has no loose physics");
        const auto& object = *found->second;
        if (!object.validSceneBinding(true))
            throw std::invalid_argument("loose physics scene binding is retired or replaced");
        const auto& body = object.mDefinition.mBodies.front();
        LooseObjectSceneTarget target;
        target.mBodyRecord = body.mRecord;
        target.mNodeRecord = body.mNodeRecord;
        target.mReferenceRoot = object.mDefinition.mReferenceRoot;
        target.mCollisionFlags = object.mSceneCollisionFlags;
        target.mIdentity = object.mSceneTargetIdentity;
        return target;
    }

    std::optional<Nif::NiTransform> PhysicsTaskScheduler::captureLooseObjectTargetPose(
        const MWWorld::Ptr& ptr, const LooseObjectSceneTarget& target)
    {
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        const auto found = mLooseObjects.find(ptr.mRef);
        if (found == mLooseObjects.end())
            throw std::invalid_argument("reference has no loose physics");
        const auto& object = *found->second;
        const auto& body = object.mDefinition.mBodies.front();
        if (target.mIdentity.lock() != object.mSceneTargetIdentity || target.mBodyRecord != body.mRecord
            || target.mNodeRecord != body.mNodeRecord || target.mReferenceRoot != object.mDefinition.mReferenceRoot
            || target.mCollisionFlags != object.mSceneCollisionFlags || !object.validSceneBinding(true))
            throw std::invalid_argument("loose scene target identity changed");
        if (target.mCollisionFlags & 0x40)
            throw std::invalid_argument("loose scene target requires first synchronization");
        if (!(target.mCollisionFlags & 1)) return {};
        return object.targetPose();
    }

    LooseObjectSceneTarget PhysicsTaskScheduler::synchronizeLooseObjectFirstScenePose(
        const MWWorld::Ptr& ptr, const LooseObjectSceneTarget& target, const Nif::NiTransform& world)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        const auto found = mLooseObjects.find(ptr.mRef);
        if (found == mLooseObjects.end()) throw std::invalid_argument("reference has no loose physics");
        auto& object = *found->second;
        const auto& body = object.mDefinition.mBodies.front();
        if (target.mIdentity.lock() != object.mSceneTargetIdentity || target.mBodyRecord != body.mRecord
            || target.mNodeRecord != body.mNodeRecord || target.mReferenceRoot != object.mDefinition.mReferenceRoot
            || target.mCollisionFlags != object.mSceneCollisionFlags || !object.validSceneBinding(true))
            throw std::invalid_argument("loose scene target identity changed");
        if (!(object.mSceneCollisionFlags & 0x40) || object.mLengthScale != NifBullet::RagdollNativeLengthScale)
            throw std::invalid_argument("loose first synchronization requires pending flags and native units");
        // Original89EAE0 consumes R/T independently of the separate Ni scale.
        auto rigid = Nif::NiTransform::getIdentity();
        rigid.mRotation = world.mRotation;
        rigid.mTranslation = world.mTranslation;
        const std::array<NifBullet::RagdollNativeScenePoseRequest, 1> requests{{{body.mRecord, rigid.toMatrix()}}};
        // The full sparse operation validates pose/velocities before any write.
        // Only after successful motion publication may pending40 be cleared.
        object.mPhysics.synchronizeNativeForcedPoses(requests, Nif::NativeTransformPrecision::Single);
        object.mSceneCollisionFlags &= ~0x40;
        auto settled = target;
        settled.mCollisionFlags = object.mSceneCollisionFlags;
        return settled;
    }

    std::vector<MWWorld::Ptr> PhysicsTaskScheduler::looseObjectOwners()
    {
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        std::vector<MWWorld::Ptr> owners;
        owners.reserve(mLooseObjects.size());
        for (const auto& [_, object] : mLooseObjects) owners.push_back(object->getPtr());
        return owners;
    }

    std::vector<NifBullet::RagdollBodyState> PhysicsTaskScheduler::captureLooseObject(const MWWorld::Ptr& ptr)
    {
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        const auto found = mLooseObjects.find(ptr.mRef);
        if (found == mLooseObjects.end()) throw std::invalid_argument("reference has no loose physics");
        return found->second->mPhysics.capture();
    }

    osg::Matrixf PhysicsTaskScheduler::captureLooseObjectRootPose(const MWWorld::Ptr& ptr)
    {
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        const auto found = mLooseObjects.find(ptr.mRef);
        if (found == mLooseObjects.end())
            throw std::invalid_argument("reference has no loose physics");
        return found->second->rootPose(ptr.getCellRef().getScale());
    }

    std::vector<NifBullet::RagdollBoneWorldPose> PhysicsTaskScheduler::captureLooseObjectWorldBones(
        const MWWorld::Ptr& ptr)
    {
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        const auto found = mLooseObjects.find(ptr.mRef);
        if (found == mLooseObjects.end()) throw std::invalid_argument("reference has no loose physics");
        const auto& object = *found->second;
        if (!object.validSceneBinding(true))
            throw std::invalid_argument("loose physics scene binding is retired or replaced");
        std::vector<NifBullet::RagdollBoneWorldPose> result;
        // Single-body references retain their existing root publication path.
        if (object.mDefinition.mBodies.size() == 1) return result;
        result.reserve(object.mDefinition.mBodies.size());
        for (std::size_t i = 0; i < object.mDefinition.mBodies.size(); ++i)
            result.push_back({object.mDefinition.mBodies[i].mNodeRecord, object.targetPose(i).toMatrix()});
        return result;
    }

    NifBullet::RagdollBonePoseWriteback PhysicsTaskScheduler::captureLooseObjectRootFrame(
        const MWWorld::Ptr& ptr, const osg::Matrixf& initialRoot)
    {
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        const auto found = mLooseObjects.find(ptr.mRef);
        if (found == mLooseObjects.end()) throw std::invalid_argument("reference has no loose physics");
        const auto& object = *found->second;
        const float scale = ptr.getCellRef().getScale();
        if (object.mDefinition.mReferenceRoot != object.mDefinition.mBodies.front().mNodeRecord)
        {
            // Retain the existing authored-bind adapter until non-root cached
            // world projection is integrated. It has no native root profile.
            const auto desired = LooseObject::rootTransform(object.rootPose(scale), scale);
            return {desired, desired, 3};
        }
        (void)object.sceneBind(scale);
        auto local = object.mRootLocal ? *object.mRootLocal : LooseObject::rootTransform(initialRoot, scale);
        local.mScale = scale;
        const auto flags = object.mSceneCollisionFlags;
        if (!(flags & 1))
            return NifBullet::ragdollReferenceRootFrame(local, local, flags);
        const auto desired = LooseObject::rootTransform(object.rootPose(scale), scale);
        // Full707370 composes the root world from its previous local before
        // collision writeback. The world threshold does not prevent the next
        // local write, and callbacks select independent reference fields.
        return NifBullet::ragdollReferenceRootFrame(local, desired, flags);
    }

    void PhysicsTaskScheduler::commitLooseObjectRootFrame(const MWWorld::Ptr& ptr,
        const NifBullet::RagdollBonePoseWriteback& frame)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        const auto found = mLooseObjects.find(ptr.mRef);
        if (found == mLooseObjects.end()) throw std::invalid_argument("reference has no loose physics");
        auto& object = *found->second;
        if (frame.mWorldChangeMask & ~3)
            throw std::invalid_argument("invalid loose root publication mask");
        (void)NifBullet::composeRagdollBonePose(Nif::NiTransform::getIdentity(), frame.mLocal);
        if (object.mDefinition.mReferenceRoot == object.mDefinition.mBodies.front().mNodeRecord)
            object.mRootLocal = frame.mLocal;
    }

    std::vector<NifBullet::RagdollNativePackedVelocityState>
    PhysicsTaskScheduler::captureLooseObjectPackedVelocities(const MWWorld::Ptr& ptr)
    {
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        const auto found = mLooseObjects.find(ptr.mRef);
        if (found == mLooseObjects.end()) throw std::invalid_argument("reference has no loose physics");
        return found->second->mPhysics.captureNativePackedVelocities();
    }

    void PhysicsTaskScheduler::updateLooseObjectRootPose(const MWWorld::Ptr& ptr, const osg::Matrixf& root)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        const auto found = mLooseObjects.find(ptr.mRef);
        if (found == mLooseObjects.end()) throw std::invalid_argument("reference has no loose physics");
        auto& object = *found->second;
        const auto bind = object.sceneBind(ptr.getCellRef().getScale());
        (void)NifBullet::ragdollNativeSceneTargetPose(root);
        const auto& body = object.mDefinition.mBodies.front();
        const std::array<NifBullet::RagdollNativeScenePoseRequest,1> request{{{body.mRecord,bind * root}}};
        object.mPhysics.synchronizeNativeForcedPoses(request);
        // A forced scene transform changes the native local before the next
        // physics-to-scene traversal; do not compare against a pre-command pose.
        if (object.mDefinition.mReferenceRoot == body.mNodeRecord)
            object.mRootLocal = LooseObject::rootTransform(root, ptr.getCellRef().getScale());
    }

    void PhysicsTaskScheduler::restoreLooseObject(const MWWorld::Ptr& ptr,
        std::span<const NifBullet::RagdollBodyState> states,
        std::span<const NifBullet::RagdollNativePackedVelocityState> velocities)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        const auto found = mLooseObjects.find(ptr.mRef);
        if (found == mLooseObjects.end()) throw std::invalid_argument("reference has no loose physics");
        found->second->mPhysics.restore(states, velocities);
    }

    struct PhysicsTaskScheduler::PreparedObjectRemoval::Data
    {
        PhysicsTaskScheduler& mOwner;
        MaybeExclusiveLock<std::shared_mutex> mLock;
        MWWorld::Ptr mPtr;
        btCollisionObject* mStatic = nullptr;
        LooseObject* mLoose = nullptr;
        std::vector<btCollisionObject*> mObjects;
        bool mCommitted = false;

        Data(PhysicsTaskScheduler& owner, const MWWorld::Ptr& ptr)
            : mOwner(owner), mLock(owner.mCollisionWorldMutex, owner.mLockingPolicy), mPtr(ptr) {}
    };

    PhysicsTaskScheduler::PreparedObjectRemoval::PreparedObjectRemoval(std::unique_ptr<Data> data)
        : mData(std::move(data)) {}
    PhysicsTaskScheduler::PreparedObjectRemoval::~PreparedObjectRemoval() = default;

    std::span<btCollisionObject* const> PhysicsTaskScheduler::PreparedObjectRemoval::collisionObjects() const
    {
        return mData->mObjects;
    }

    bool PhysicsTaskScheduler::PreparedObjectRemoval::isValid() const
    {
        const auto& data = *mData;
        if (data.mCommitted || data.mOwner.mActorRagdolls.contains(data.mPtr.mRef)
            || data.mOwner.mAnimatedReferenceBodies.contains(data.mPtr.mRef))
            return false;
        const auto loose = data.mOwner.mLooseObjects.find(data.mPtr.mRef);
        if (data.mLoose ? loose == data.mOwner.mLooseObjects.end() || loose->second.get() != data.mLoose
                        : loose != data.mOwner.mLooseObjects.end())
            return false;
        for (auto* object : data.mObjects)
            if (!data.mOwner.mCollisionObjects.contains(object))
                return false;
        return true;
    }

    bool PhysicsTaskScheduler::PreparedObjectRemoval::commit()
    {
        if (!isValid())
            return false;
        auto& data = *mData;
        for (auto* object : data.mObjects)
            data.mOwner.mCollisionObjects.erase(object);
        if (data.mStatic)
            data.mOwner.mCollisionWorld->removeCollisionObject(data.mStatic);
        if (data.mLoose)
            data.mOwner.mLooseObjects.erase(data.mPtr.mRef);
        data.mObjects.clear();
        data.mStatic = nullptr;
        data.mLoose = nullptr;
        data.mCommitted = true;
        return true;
    }

    std::unique_ptr<PhysicsTaskScheduler::PreparedObjectRemoval> PhysicsTaskScheduler::prepareObjectRemoval(
        const MWWorld::Ptr& ptr, btCollisionObject* staticObject)
    {
        waitForWorkers();
        auto data = std::make_unique<PreparedObjectRemoval::Data>(*this, ptr);
        if (mActorRagdolls.contains(ptr.mRef) || mAnimatedReferenceBodies.contains(ptr.mRef))
            throw std::invalid_argument("item removal has an actor ragdoll binding");
        const auto loose = mLooseObjects.find(ptr.mRef);
        if (staticObject && loose != mLooseObjects.end())
            throw std::invalid_argument("item has both static and loose collision");
        data->mStatic = staticObject;
        if (staticObject)
            data->mObjects.push_back(staticObject);
        if (loose != mLooseObjects.end())
        {
            data->mLoose = loose->second.get();
            const auto objects = data->mLoose->mPhysics.collisionObjects();
            data->mObjects.assign(objects.begin(), objects.end());
        }
        auto plan = std::unique_ptr<PreparedObjectRemoval>(new PreparedObjectRemoval(std::move(data)));
        if (!plan->isValid())
            throw std::invalid_argument("item collision registration is inconsistent");
        return plan;
    }

    void PhysicsTaskScheduler::removeLooseObject(const MWWorld::Ptr& ptr)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        const auto found = mLooseObjects.find(ptr.mRef);
        if (found == mLooseObjects.end()) return;
        for (auto* body : found->second->mPhysics.collisionObjects()) mCollisionObjects.erase(body);
        mLooseObjects.erase(found);
    }

    void PhysicsTaskScheduler::updateLooseObjectPtr(const MWWorld::Ptr& old, const MWWorld::Ptr& updated)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        const auto found = mLooseObjects.find(old.mRef);
        if (found == mLooseObjects.end()) return;
        if (updated.isEmpty() || updated.getClass().isActor() || updated.getContainerStore()
            || updated.getCellRef().getCount() <= 0 || mActorRagdolls.contains(updated.mRef) || mAnimatedReferenceBodies.contains(updated.mRef)
            || (old.mRef != updated.mRef && mLooseObjects.contains(updated.mRef)))
            throw std::invalid_argument("invalid or conflicting updated loose physics owner");
        if (old.mRef != updated.mRef)
        {
            auto node = mLooseObjects.extract(found);
            node.key() = updated.mRef;
            node.mapped()->updatePtr(updated);
            mLooseObjects.insert(std::move(node)); // Existing node, no allocation.
        }
        else found->second->updatePtr(updated);
        // Pending private bodies must not admit the old reference after its
        // registered physical owner has moved to another live cell node.
        mLoosePreparationIdentity.reset();
    }

    btCollisionObject* PhysicsTaskScheduler::looseObjectCollisionObject(const MWWorld::ConstPtr& ptr)
    {
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        const auto found = mLooseObjects.find(ptr.mRef);
        return found == mLooseObjects.end() ? nullptr : found->second->mPhysics.collisionObjects()[0];
    }

    void PhysicsTaskScheduler::clearLooseObjects()
    {
        for (const auto& [_, object] : mLooseObjects)
            for (auto* body : object->mPhysics.collisionObjects()) mCollisionObjects.erase(body);
        mLooseObjects.clear();
        mLoosePreparationIdentity.reset();
    }

    class PhysicsTaskScheduler::NativeSceneBinding
    {
        NifBullet::NativeDynamicsWorld* mWorld;
        const void* mIdentity;
    public:
        NativeSceneBinding(btCollisionWorld* world, const void* identity, std::function<void(float)> beforeSolve)
            : mWorld(dynamic_cast<NifBullet::NativeDynamicsWorld*>(world)), mIdentity(identity)
        {
            if (mWorld)
                mWorld->bindNativeSceneOwner(mIdentity, std::move(beforeSolve));
        }
        ~NativeSceneBinding()
        {
            if (mWorld)
                mWorld->unbindNativeSceneOwner(mIdentity);
        }
    };

    PhysicsTaskScheduler::PhysicsTaskScheduler(
        float physicsDt, btCollisionWorld* collisionWorld, MWRender::DebugDrawer* debugDrawer)
        : mNativeRagdollRestoreLifetime(std::make_shared<const NativeRagdollRestoreLifetime>())
        , mNativeBlendTimeCache(std::make_unique<ESM4::PhysicalBlendTimeCache>())
        , mDefaultPhysicsDt(physicsDt)
        , mPhysicsDt(physicsDt)
        , mTimeAccum(0.f)
        , mCollisionWorld(collisionWorld)
        , mDebugDrawer(debugDrawer)
        , mLockingPolicy(detectLockingPolicy())
        , mNumThreads(getNumThreads(mLockingPolicy))
        , mNumJobs(0)
        , mRemainingSteps(0)
        , mLOSCacheExpiry(Settings::physics().mLineofsightKeepInactiveCache)
        , mAdvanceSimulation(false)
        , mNextJob(0)
        , mNextLOS(0)
        , mFrameNumber(0)
        , mTimer(osg::Timer::instance())
        , mPrevStepCount(1)
        , mBudget(physicsDt)
        , mAsyncBudget(0.0f)
        , mBudgetCursor(0)
        , mAsyncStartTime(0)
        , mTimeBegin(0)
        , mTimeEnd(0)
        , mFrameStart(0)
        , mWorkersSync(mNumThreads >= 1 ? std::make_unique<WorkersSync>() : nullptr)
    {
        mNativeSceneBinding = std::make_unique<NativeSceneBinding>(mCollisionWorld, this,
            [this](float duration) { observeAnimatedReferenceContacts(duration); });
        if (mNumThreads >= 1)
        {
            Log(Debug::Info) << "Using " << mNumThreads << " async physics threads";
            for (unsigned i = 0; i < mNumThreads; ++i)
                mThreads.emplace_back([&] { worker(); });
        }
        else
        {
            mLOSCacheExpiry = 0;
        }

        mPreStepBarrier = std::make_unique<Misc::Barrier>(mNumThreads);

        mPostStepBarrier = std::make_unique<Misc::Barrier>(mNumThreads);

        mPostSimBarrier = std::make_unique<Misc::Barrier>(mNumThreads);
    }

    PhysicsTaskScheduler::~PhysicsTaskScheduler()
    {
        waitForWorkers();
        {
            MaybeExclusiveLock lock(mSimulationMutex, mLockingPolicy);
            mNumJobs = 0;
            mRemainingSteps = 0;
        }
        if (mWorkersSync != nullptr)
            mWorkersSync->stopWorkers();
        for (auto& thread : mThreads)
            thread.join();
        clearActorRagdolls();
        clearLooseObjects();
        clearAnimatedReferenceBodies();
    }

    std::tuple<unsigned, float> PhysicsTaskScheduler::calculateStepConfig(float timeAccum) const
    {
        unsigned maxAllowedSteps = 2;
        unsigned numSteps = static_cast<unsigned>(timeAccum / mDefaultPhysicsDt);

        // adjust maximum step count based on whether we're likely physics bottlenecked or not
        // if maxAllowedSteps ends up higher than numSteps, we will not invoke delta time
        // if it ends up lower than numSteps, but greater than 1, we will run a number of true delta time physics steps
        // that we expect to be within budget if it ends up lower than numSteps and also 1, we will run a single delta
        // time physics step if we did not do this, and had a fixed step count limit, we would have an unnecessarily low
        // render framerate if we were only physics bottlenecked, and we would be unnecessarily invoking true delta time
        // if we were only render bottlenecked

        // get physics timing stats
        float budgetMeasurement = std::max(mBudget.get(), mAsyncBudget.get());
        // time spent per step in terms of the intended physics framerate
        budgetMeasurement /= mDefaultPhysicsDt;
        // ensure sane minimum value
        budgetMeasurement = std::max(0.00001f, budgetMeasurement);
        // we're spending almost or more than realtime per physics frame; limit to a single step
        if (budgetMeasurement > 0.95f)
            maxAllowedSteps = 1;
        // physics is fairly cheap; limit based on expense
        if (budgetMeasurement < 0.5f)
            maxAllowedSteps = static_cast<unsigned>(std::ceil(1.f / budgetMeasurement));
        // limit to a reasonable amount
        maxAllowedSteps = std::min(10u, maxAllowedSteps);

        // fall back to delta time for this frame if fixed timestep physics would fall behind
        float actualDelta = mDefaultPhysicsDt;
        if (numSteps > maxAllowedSteps)
        {
            numSteps = maxAllowedSteps;
            // ensure that we do not simulate a frame ahead when doing delta time; this reduces stutter and latency
            // this causes interpolation to 100% use the most recent physics result when true delta time is happening
            // and we deliberately simulate up to exactly the timestamp that we want to render
            actualDelta = timeAccum / float(numSteps + 1);
            // actually: if this results in a per-step delta less than the target physics steptime, clamp it
            // this might reintroduce some stutter, but only comes into play in obscure cases
            // (because numSteps is originally based on mDefaultPhysicsDt, this won't cause us to overrun)
            actualDelta = std::max(actualDelta, mDefaultPhysicsDt);
        }

        return std::make_tuple(numSteps, actualDelta);
    }

    void PhysicsTaskScheduler::applyQueuedMovements(float& timeAccum, std::vector<Simulation>& simulations,
        osg::Timer_t frameStart, unsigned int frameNumber, osg::Stats& stats, const WorldFrameData& worldData)
    {
        assert(mSimulations != &simulations);

        waitForWorkers();
        prepareWork(timeAccum, simulations, frameStart, frameNumber, stats, worldData);
        if (mWorkersSync != nullptr)
            mWorkersSync->wakeUpWorkers();
    }

    void PhysicsTaskScheduler::validatePreparedNativeFrame(const ESM4::PhysicalFrameResult& frame, float remaining)
    {
        // Validate before waiting, consuming queued jobs or publishing state.
        // Native nonpositive frames retain signed carry and execute no steps.
        if (!std::isfinite(remaining) || !std::isfinite(frame.mInputDelta) || frame.mInputDelta < 0.f
            || !std::isfinite(frame.mFrameSeconds) || !std::isfinite(frame.mSubstepSeconds)
            || frame.mSubstepCount > 3
            || (frame.mSubstepCount == 0
                ? frame.mFrameSeconds > 0.f || frame.mSubstepSeconds != 0.f
                : frame.mFrameSeconds <= 0.f || frame.mSubstepSeconds <= 0.f))
            throw std::invalid_argument("invalid prepared native physics frame");
        if (frame.mSubstepCount != 0)
            (void)NifBullet::ragdollNativeGravityDelta(
                {0, 0, NifBullet::RagdollNativeDefaultGravityZ}, frame.mSubstepSeconds);
    }

    void PhysicsTaskScheduler::applyPreparedNativeFrame(const ESM4::PhysicalFrameResult& frame, float remaining,
        std::vector<Simulation>& simulations, osg::Timer_t frameStart, unsigned int frameNumber,
        osg::Stats& stats, const WorldFrameData& worldData)
    {
        validatePreparedNativeFrame(frame, remaining);
        assert(mSimulations != &simulations);
        waitForWorkers();
        prepareWork(remaining, simulations, frameStart, frameNumber, stats, worldData, &frame);
        if (mWorkersSync != nullptr)
            mWorkersSync->wakeUpWorkers();
    }

    void PhysicsTaskScheduler::prepareWork(float& timeAccum, std::vector<Simulation>& simulations,
        osg::Timer_t frameStart, unsigned int frameNumber, osg::Stats& stats, const WorldFrameData& worldData,
        const ESM4::PhysicalFrameResult* nativeFrame)
    {
        // This function run in the main thread.
        // While the mSimulationMutex is held, background physics threads can't run.

        MaybeExclusiveLock lock(mSimulationMutex, mLockingPolicy);

        auto timeStart = mTimer->tick();
        mAnimatedReferenceContacts.clear();

        // start by finishing previous background computation
        if (mNumThreads != 0)
        {
            syncWithMainThread();

            if (mAdvanceSimulation)
                mAsyncBudget.update(mTimer->delta_s(mAsyncStartTime, mTimeEnd), mPrevStepCount, mBudgetCursor);
            updateStats(frameStart, frameNumber, stats);
        }

        auto [numSteps, newDelta] = nativeFrame
            ? std::tuple<unsigned, float>{nativeFrame->mSubstepCount,
                nativeFrame->mSubstepCount ? nativeFrame->mSubstepSeconds : mDefaultPhysicsDt}
            : calculateStepConfig(timeAccum);
        if (!nativeFrame)
            timeAccum -= numSteps * newDelta;

        // init
        const Visitors::InitPosition vis{ mCollisionWorld };
        for (auto& sim : simulations)
        {
            std::visit(vis, sim);
        }
        mPrevStepCount = numSteps;
        mRemainingSteps = numSteps;
        mTimeAccum = timeAccum;
        mPhysicsDt = newDelta;
        mSimulations = &simulations;
        mAdvanceSimulation = (mRemainingSteps != 0);
        mNumJobs = static_cast<int>(mSimulations->size());
        mNextLOS.store(0, std::memory_order_relaxed);
        mNextJob.store(0, std::memory_order_release);

        if (mAdvanceSimulation)
            mWorldFrameData = std::make_unique<WorldFrameData>(worldData);

        if (mAdvanceSimulation)
            mBudgetCursor += 1;

        if (mNumThreads == 0)
        {
            doSimulation();
            syncWithMainThread();
            if (mAdvanceSimulation)
                mBudget.update(mTimer->delta_s(timeStart, mTimer->tick()), numSteps, mBudgetCursor);
            return;
        }

        mAsyncStartTime = mTimer->tick();
        if (mAdvanceSimulation)
            mBudget.update(mTimer->delta_s(timeStart, mTimer->tick()), 1, mBudgetCursor);
    }

    void PhysicsTaskScheduler::synchronizeCompletedMovements()
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mSimulationMutex, mLockingPolicy);
        syncWithMainThread();
    }

    std::vector<ActorMovementSnapshot> PhysicsTaskScheduler::captureActorMovements(const ActorMap& actors)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mSimulationMutex, mLockingPolicy);
        std::vector<ActorMovementSnapshot> result;
        result.reserve(actors.size());
        for (const auto& [_, actor] : actors)
            if (!actor->isCollisionSuspended())
                result.push_back(actor->captureMovement());
        return result;
    }

    void PhysicsTaskScheduler::restoreActorMovements(
        const ActorMap& actors, std::span<const ActorMovementSnapshot> snapshots)
    {
        // Validate and resolve the entire batch before changing any actor.
        std::vector<Actor*> bound;
        bound.reserve(snapshots.size());
        std::set<const MWWorld::LiveCellRefBase*> seen;
        for (const auto& snapshot : snapshots)
        {
            snapshot.mState.validate();
            const auto found = actors.find(snapshot.mActor.mRef);
            if (snapshot.mActor.isEmpty() || found == actors.end() || !seen.insert(snapshot.mActor.mRef).second
                || found->second->mTaskScheduler != this || found->second->isCollisionSuspended()
                || snapshot.mState.mStandingOn.isNull() != snapshot.mStandingOn.isEmpty()
                || snapshot.mStandingOn == snapshot.mActor)
                throw std::invalid_argument("invalid actor movement restore binding");
            bound.push_back(found->second.get());
        }
        waitForWorkers();
        MaybeExclusiveLock simulationLock(mSimulationMutex, mLockingPolicy);
        if (mSimulations != nullptr)
            throw std::logic_error("actor movement restore requires no pending simulation");
        MaybeExclusiveLock collisionLock(mCollisionWorldMutex, mLockingPolicy);
        for (const auto* actor : bound)
            if (!actor->getCollisionObject()->getBroadphaseHandle())
                throw std::invalid_argument("actor movement restore lost its collision registration");
        for (std::size_t i = 0; i < bound.size(); ++i)
        {
            auto& actor = *bound[i];
            actor.restoreMovement(snapshots[i]);
            actor.getCollisionObject()->getBroadphaseHandle()->m_collisionFilterMask = actor.getCollisionMask();
            mCollisionWorld->updateSingleAabb(actor.getCollisionObject());
        }
    }

    void PhysicsTaskScheduler::resetSimulation(const ActorMap& actors)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mSimulationMutex, mLockingPolicy);
        mBudget.reset(mDefaultPhysicsDt);
        mAsyncBudget.reset(0.0f);
        if (mSimulations != nullptr)
        {
            mSimulations->clear();
            mSimulations = nullptr;
        }
        for (const auto& [_, actor] : actors)
        {
            actor->updatePosition();
            actor->updateCollisionObjectPosition();
        }
    }

    void PhysicsTaskScheduler::suspendActorCollision(Actor& actor, bool suspended)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        if (actor.mTaskScheduler != this)
            throw std::invalid_argument("foreign actor collision owner");
        if (actor.mCollisionSuspended == suspended)
            return;
        auto* object = actor.getCollisionObject();
        if (suspended)
        {
            mCollisionObjects.erase(object);
            mCollisionWorld->removeCollisionObject(object);
            actor.setVelocity({});
            actor.setInertialForce({});
            actor.setOnGround(false);
            actor.setStandingOnPtr({});
        }
        else
        {
            actor.updatePosition();
            actor.updateCollisionObjectPosition();
            mCollisionObjects.insert(object);
            mCollisionWorld->addCollisionObject(object, CollisionType_Actor, actor.getCollisionMask());
        }
        actor.mCollisionSuspended = suspended;
    }

    PhysicsTaskScheduler::ActorRagdoll& PhysicsTaskScheduler::actorRagdoll(const MWWorld::Ptr& ptr)
    {
        const auto found = mActorRagdolls.find(ptr.mRef);
        if (found == mActorRagdolls.end())
            throw std::invalid_argument("actor has no physical ragdoll");
        return *found->second;
    }

    struct PhysicsTaskScheduler::PreparedActorRagdoll::Impl
    {
        PhysicsTaskScheduler* mOwner = nullptr;
        std::weak_ptr<const char> mIdentity;
        std::shared_ptr<const char> mSlotIdentity;
        ActorRagdollMap::node_type mNode;
        int mExpectedCount = 0;
        float mExpectedScale = 1;
    };

    PhysicsTaskScheduler::PreparedActorRagdoll::PreparedActorRagdoll(std::unique_ptr<Impl> impl)
        : mImpl(std::move(impl)) {}
    PhysicsTaskScheduler::PreparedActorRagdoll::~PreparedActorRagdoll() = default;

    NifBullet::ActorRagdollPhysics& PhysicsTaskScheduler::PreparedActorRagdoll::physics()
    {
        if (!mImpl || mImpl->mIdentity.expired() || !mImpl->mOwner->validatePreparedActorRagdoll(*this))
            throw std::invalid_argument("consumed or expired detached actor graph");
        return mImpl->mNode.mapped()->mPhysics;
    }

    std::unique_ptr<PhysicsTaskScheduler::PreparedActorRagdoll> PhysicsTaskScheduler::prepareActorRagdoll(
        const MWWorld::Ptr& ptr, const NifBullet::ActorRagdollDefinition& definition, float lengthScale,
        std::span<const btTransform> poses, int collisionGroup, int collisionMask,
        const NifBullet::RagdollInternalCollisionFilter* internalFilter,
        const std::shared_ptr<Actor>& retainedCapsule)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        auto* world = dynamic_cast<NifBullet::NativeDynamicsWorld*>(mCollisionWorld);
        if (!world || ptr.isEmpty() || mActorRagdolls.contains(ptr.mRef)
            || mAnimatedReferenceBodies.contains(ptr.mRef) || mLooseObjects.contains(ptr.mRef))
            throw std::invalid_argument("invalid or duplicate detached actor owner/world");
        if (retainedCapsule && (retainedCapsule->getPtr() != ptr || retainedCapsule->getPtr().mCell != ptr.mCell
                || retainedCapsule->isCollisionSuspended()
                || !mCollisionObjects.contains(retainedCapsule->getCollisionObject())))
            throw std::invalid_argument("retained ragdoll capsule requires its current movement owner");
        ActorRagdollMap staged;
        staged.emplace(ptr.mRef, std::make_unique<ActorRagdoll>(ptr, definition, *world, lengthScale,
            poses, collisionGroup, collisionMask, internalFilter, NifBullet::ActorRagdollPhysics::Publication::Deferred));
        staged.begin()->second->mRetainedCapsule = retainedCapsule;
        staged.begin()->second->mHasRetainedCapsule = bool(retainedCapsule);
        auto impl = std::make_unique<PreparedActorRagdoll::Impl>();
        if (!mActorPreparationIdentity) mActorPreparationIdentity = std::make_shared<const char>();
        impl->mOwner = this;
        impl->mIdentity = mActorPreparationIdentity;
        auto& slot = mActorPreparationSlots[ptr.mRef];
        impl->mSlotIdentity = slot.lock();
        if (!impl->mSlotIdentity)
        {
            impl->mSlotIdentity = std::make_shared<const char>();
            slot = impl->mSlotIdentity;
        }
        impl->mExpectedCount = ptr.getCellRef().getCount();
        impl->mExpectedScale = ptr.getCellRef().getScale();
        impl->mNode = staged.extract(staged.begin());
        return std::unique_ptr<PreparedActorRagdoll>(new PreparedActorRagdoll(std::move(impl)));
    }

    bool PhysicsTaskScheduler::validatePreparedActorRagdollLocked(const PreparedActorRagdoll& prepared) const
    {
        const auto* data = prepared.mImpl.get();
        if (!data || data->mOwner != this || data->mIdentity.expired()
            || data->mIdentity.lock() != mActorPreparationIdentity
            || data->mNode.empty() || data->mNode.mapped()->mPhysics.isPublished())
            return false;
        const auto& owned = *data->mNode.mapped();
        const auto ptr = owned.getPtr();
        if (owned.mHasRetainedCapsule)
        {
            const auto capsule = owned.mRetainedCapsule.lock();
            if (!capsule || capsule->getPtr() != ptr || capsule->getPtr().mCell != ptr.mCell
                || capsule->isCollisionSuspended() || !mCollisionObjects.contains(capsule->getCollisionObject()))
                return false;
        }
        const auto slot = mActorPreparationSlots.find(data->mNode.key());
        return slot != mActorPreparationSlots.end() && slot->second.lock() == data->mSlotIdentity
            && !mActorRagdolls.contains(data->mNode.key())
            && !mAnimatedReferenceBodies.contains(data->mNode.key()) && !mLooseObjects.contains(data->mNode.key())
            && ptr.getCellRef().getCount() == data->mExpectedCount
            && ptr.getCellRef().getScale() == data->mExpectedScale;
    }

    bool PhysicsTaskScheduler::validatePreparedActorRagdoll(const PreparedActorRagdoll& prepared)
    {
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        return validatePreparedActorRagdollLocked(prepared);
    }

    bool PhysicsTaskScheduler::commitActorRagdoll(PreparedActorRagdoll& prepared)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        if (!validatePreparedActorRagdollLocked(prepared)) return false;
        auto* world = dynamic_cast<NifBullet::NativeDynamicsWorld*>(mCollisionWorld);
        if (!world) return false;
        auto& node = prepared.mImpl->mNode;
        auto& owned = *node.mapped();
        const auto capsule = owned.mRetainedCapsule.lock();
        std::vector<btCollisionObject*> inserted;
        const auto objects = owned.mPhysics.collisionObjects();
        inserted.reserve(objects.size());
        try
        {
            // Routing allocations precede the fallible World registration.
            for (auto* object : objects)
            {
                if (!mCollisionObjects.insert(object).second)
                {
                    for (auto* added : inserted) mCollisionObjects.erase(added);
                    return false;
                }
                inserted.push_back(object);
            }
            owned.ignoreRetainedCapsule(capsule);
            if (!owned.mPhysics.publish(*world))
                throw std::invalid_argument("detached actor graph publication rejected");
        }
        catch (...)
        {
            owned.clearRetainedCapsuleIgnore();
            for (auto* object : inserted) mCollisionObjects.erase(object);
            throw;
        }
        const auto key = node.key();
        mActorRagdolls.insert(std::move(node)); // Existing node; no allocation after publication.
        // Competing preparations cannot revive when this new owner is removed.
        mActorPreparationSlots.erase(key);
        return true;
    }

    void PhysicsTaskScheduler::addActorRagdoll(const MWWorld::Ptr& ptr,
        const NifBullet::ActorRagdollDefinition& definition, float lengthScale,
        std::span<const btTransform> poses, int collisionGroup, int collisionMask,
        const NifBullet::RagdollInternalCollisionFilter* internalFilter)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        auto* world = dynamic_cast<btDynamicsWorld*>(mCollisionWorld);
        if (!world || ptr.isEmpty() || mActorRagdolls.contains(ptr.mRef)
            || mAnimatedReferenceBodies.contains(ptr.mRef) || mLooseObjects.contains(ptr.mRef))
            throw std::invalid_argument("invalid or duplicate ragdoll owner/world");
        auto ragdoll = std::make_unique<ActorRagdoll>(ptr, definition, *world, lengthScale,
            poses, collisionGroup, collisionMask, internalFilter);
        const auto identities = ragdoll->mPhysics.collisionObjects();
        const std::vector<btCollisionObject*> objects(identities.begin(), identities.end());
        try
        {
            for (auto* object : objects)
                mCollisionObjects.insert(object);
            mActorRagdolls.emplace(ptr.mRef, std::move(ragdoll));
        }
        catch (...)
        {
            for (auto* object : objects)
                mCollisionObjects.erase(object);
            throw;
        }
    }

    bool PhysicsTaskScheduler::hasActorRagdoll(const MWWorld::Ptr& ptr)
    {
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        return mActorRagdolls.contains(ptr.mRef);
    }

    void PhysicsTaskScheduler::updateActorRagdollMovementCollision()
    {
        // Called on the main thread before submitting movement. Only this
        // atomic projection is read by sweep callbacks on physics workers.
        for (const auto& [_, ragdoll] : mActorRagdolls)
        {
            const auto ptr = ragdoll->getPtr();
            ragdoll->setBlocksActorMovement(!ptr.getClass().isActor()
                || !ptr.getClass().getCreatureStats(ptr).isDead());
        }
    }

    std::vector<MWWorld::Ptr> PhysicsTaskScheduler::actorRagdollOwners()
    {
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        std::vector<MWWorld::Ptr> result;
        result.reserve(mActorRagdolls.size());
        for (const auto& [reference, ragdoll] : mActorRagdolls)
            result.push_back(ragdoll->getPtr());
        return result;
    }

    NifBullet::RagdollWorldRegistration PhysicsTaskScheduler::captureActorRagdollWorldRegistrationSelection(
        const MWWorld::Ptr& ptr)
    {
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        return actorRagdoll(ptr).mPhysics.captureWorldRegistrationSelection();
    }

    void PhysicsTaskScheduler::setActorRagdollWorldRegistrationSelection(
        const MWWorld::Ptr& ptr, const NifBullet::RagdollWorldRegistration& selection)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        actorRagdoll(ptr).mPhysics.setWorldRegistrationSelection(selection);
    }

    NifBullet::ActorRagdollDefinition PhysicsTaskScheduler::actorRagdollDefinition(const MWWorld::Ptr& ptr)
    {
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        return actorRagdoll(ptr).mDefinition;
    }

    ESM4::RuntimeActorRagdoll PhysicsTaskScheduler::captureActorRagdollSnapshot(
        const MWWorld::Ptr& ptr, const ESM::FormKey& base, std::string_view model)
    {
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        const auto& owned = actorRagdoll(ptr);
        return captureNativeActorRagdollSnapshot(owned.mPhysics, base, model, owned.mDefinition);
    }

    void PhysicsTaskScheduler::validateActorRagdollBindings(
        std::span<const NativeRagdollSnapshotBinding> bindings) const
    {
        if (bindings.size() != mActorRagdolls.size())
            throw std::invalid_argument("native physical snapshot requires every owned actor binding");
        std::set<ESM::FormKey> actors;
        std::unordered_set<const MWWorld::LiveCellRefBase*> references;
        for (const auto& binding : bindings)
        {
            if (binding.mPtr.isEmpty() || !mActorRagdolls.contains(binding.mPtr.mRef)
                || binding.mActor.isNull() || binding.mBase.isNull() || binding.mModel.empty()
                || ESM::FormKey::deserialize(binding.mActor.serialize()) != binding.mActor
                || ESM::FormKey::deserialize(binding.mBase.serialize()) != binding.mBase
                || !actors.insert(binding.mActor).second || !references.insert(binding.mPtr.mRef).second)
                throw std::invalid_argument("invalid, duplicate or unowned native physical snapshot binding");
        }
    }

    NativeRagdollSnapshotGroup PhysicsTaskScheduler::captureActorRagdollSnapshots(
        std::span<const NativeRagdollSnapshotBinding> bindings)
    {
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        validateActorRagdollBindings(bindings);
        NativeRagdollSnapshotGroup result;
        for (const auto& binding : bindings)
        {
            const auto& owned = actorRagdoll(binding.mPtr);
            result.mActors.emplace(binding.mActor, captureNativeActorRagdollSnapshot(
                owned.mPhysics, binding.mBase, binding.mModel, owned.mDefinition));
        }
        result.mTimeCache = *mNativeBlendTimeCache;
        return result;
    }

    std::unique_ptr<PreparedNativeRagdollSnapshotRestore> PhysicsTaskScheduler::prepareActorRagdollSnapshots(
        const NativeRagdollSnapshotGroup& snapshot, std::span<const NativeRagdollSnapshotBinding> bindings)
    {
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        return prepareActorRagdollSnapshotsLocked(snapshot, bindings);
    }

    void PhysicsTaskScheduler::commitActorRagdollSnapshots(PreparedNativeRagdollSnapshotRestore& prepared)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        commitActorRagdollSnapshotsLocked(prepared);
    }

    std::unique_ptr<PreparedNativeRagdollSnapshotRestore> PhysicsTaskScheduler::prepareActorRagdollSnapshotsLocked(const NativeRagdollSnapshotGroup& snapshot,
        std::span<const NativeRagdollSnapshotBinding> bindings)
    {
        validateActorRagdollBindings(bindings);
        if (snapshot.mActors.size() != bindings.size())
            throw std::invalid_argument("native physical snapshot actor count does not match bound owners");
        if (snapshot.mTimeCache)
            for (float value : {snapshot.mTimeCache->mStopKey, snapshot.mTimeCache->mStartKey,
                     snapshot.mTimeCache->mKeyTime, snapshot.mTimeCache->mResult})
                if (!std::isfinite(value))
                    throw std::invalid_argument("nonfinite saved native physical clock cache");
        auto data = std::make_unique<PreparedNativeRagdollSnapshotRestore::Data>();
        data->mSchedulerLifetime = mNativeRagdollRestoreLifetime;
        data->mTimeCache = snapshot.mTimeCache;
        data->mPending.reserve(bindings.size());
        for (const auto& binding : bindings)
        {
            const auto saved = snapshot.mActors.find(binding.mActor);
            if (saved == snapshot.mActors.end())
                throw std::invalid_argument("native physical snapshot omits a bound actor");
            auto& owned = actorRagdoll(binding.mPtr);
            auto prepared = prepareNativeActorRagdollSnapshot(owned.mPhysics, saved->second,
                binding.mBase, binding.mModel, owned.mDefinition);
            data->mPending.push_back({binding.mPtr, owned.mLifetime, std::move(prepared)});
        }
        return std::unique_ptr<PreparedNativeRagdollSnapshotRestore>(
            new PreparedNativeRagdollSnapshotRestore(std::move(data)));
    }

    void PhysicsTaskScheduler::commitActorRagdollSnapshotsLocked(PreparedNativeRagdollSnapshotRestore& prepared)
    {
        if (!prepared.mData || prepared.mData->mSchedulerLifetime.lock() != mNativeRagdollRestoreLifetime
            || prepared.mData->mPending.size() != mActorRagdolls.size())
            throw std::invalid_argument("consumed, foreign or changed native physical group restore");
        // Validate the entire owner set before dereferencing any staged lower
        // owner token. Weak lifetime tags cannot keep removed Bullet bodies
        // alive or accept a new owner allocated at a recycled address.
        for (const auto& entry : prepared.mData->mPending)
        {
            const auto found = mActorRagdolls.find(entry.mPtr.mRef);
            if (found == mActorRagdolls.end() || entry.mLifetime.lock() != found->second->mLifetime)
                throw std::invalid_argument("removed, replaced or rebound native physical restore owner");
        }
        for (const auto& entry : prepared.mData->mPending)
            if (!actorRagdoll(entry.mPtr).mPhysics.validatePreparedRestore(*entry.mRestore))
                throw std::invalid_argument("changed native physical restore preparation");
        try
        {
            // Admit every requested World addition before any actor pose or
            // registration selection is published. Keep the World barrier until
            // the whole batch commits or all admitted additions roll back.
            for (auto& entry : prepared.mData->mPending)
                actorRagdoll(entry.mPtr).mPhysics.admitPreparedRestore(*entry.mRestore);
            for (const auto& entry : prepared.mData->mPending)
                if (!actorRagdoll(entry.mPtr).mPhysics.validatePreparedRestore(*entry.mRestore))
                    throw std::invalid_argument("changed admitted native physical restore");
        }
        catch (...)
        {
            for (auto& entry : prepared.mData->mPending)
                actorRagdoll(entry.mPtr).mPhysics.rollbackPreparedRestore(*entry.mRestore);
            throw;
        }
        for (auto& entry : prepared.mData->mPending)
            actorRagdoll(entry.mPtr).mPhysics.commitRestore(*entry.mRestore);
        if (prepared.mData->mTimeCache)
            *mNativeBlendTimeCache = *prepared.mData->mTimeCache;
        prepared.mData.reset();
    }

    void PhysicsTaskScheduler::restoreActorRagdollSnapshots(const NativeRagdollSnapshotGroup& snapshot,
        std::span<const NativeRagdollSnapshotBinding> bindings)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        // Keep the immediate API's single barrier/lock across preparation and
        // publication. Deferred users deliberately have separate boundaries.
        auto prepared = prepareActorRagdollSnapshotsLocked(snapshot, bindings);
        commitActorRagdollSnapshotsLocked(*prepared);
    }

    void PhysicsTaskScheduler::restoreActorRagdollSnapshot(const MWWorld::Ptr& ptr,
        const ESM4::RuntimeActorRagdoll& snapshot, const ESM::FormKey& base, std::string_view model)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        auto& owned = actorRagdoll(ptr);
        restoreNativeActorRagdollSnapshot(owned.mPhysics, snapshot, base, model, owned.mDefinition);
    }

    void PhysicsTaskScheduler::removeActorRagdoll(const MWWorld::Ptr& ptr)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        discardAnimatedReferenceContacts(ptr);
        const auto found = mActorRagdolls.find(ptr.mRef);
        if (found == mActorRagdolls.end())
            return;
        for (auto* object : found->second->mPhysics.collisionObjects())
            mCollisionObjects.erase(object);
        mActorRagdolls.erase(found);
    }

    void PhysicsTaskScheduler::updateActorRagdollPtr(const MWWorld::Ptr& old, const MWWorld::Ptr& updated)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        auto found = mActorRagdolls.find(old.mRef);
        if (found == mActorRagdolls.end())
            return;
        if (updated.isEmpty() || mLooseObjects.contains(updated.mRef) || mAnimatedReferenceBodies.contains(updated.mRef))
            throw std::invalid_argument("empty or conflicting updated ragdoll owner");
        if (old.mRef != updated.mRef)
        {
            auto [destination, inserted] = mActorRagdolls.try_emplace(updated.mRef);
            if (!inserted)
                throw std::invalid_argument("duplicate updated ragdoll owner");
            // The prepared destination owns no bodies until this transfer.
            found = mActorRagdolls.find(old.mRef);
            destination->second = std::move(found->second);
            mActorRagdolls.erase(found);
            found = destination;
        }
        found->second->updatePtr(updated);
    }

    void PhysicsTaskScheduler::clearActorRagdolls()
    {
        for (auto& [_, ragdoll] : mActorRagdolls)
            for (auto* object : ragdoll->mPhysics.collisionObjects())
                mCollisionObjects.erase(object);
        mActorRagdolls.clear();
        mActorPreparationIdentity.reset();
        mActorPreparationSlots.clear();
    }

    std::vector<NifBullet::RagdollBodyState> PhysicsTaskScheduler::captureActorRagdoll(const MWWorld::Ptr& ptr)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        return actorRagdoll(ptr).mPhysics.capture();
    }

    std::vector<NifBullet::RagdollNativePackedVelocityState>
    PhysicsTaskScheduler::captureActorRagdollNativePackedVelocities(const MWWorld::Ptr& ptr)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        return actorRagdoll(ptr).mPhysics.captureNativePackedVelocities();
    }

    void PhysicsTaskScheduler::restoreActorRagdollNativePackedVelocities(const MWWorld::Ptr& ptr,
        std::span<const NifBullet::RagdollNativePackedVelocityState> states)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        actorRagdoll(ptr).mPhysics.restoreNativePackedVelocities(states);
    }

    std::vector<std::uint32_t> PhysicsTaskScheduler::synchronizeActorRagdollWorldScenes(const MWWorld::Ptr& ptr,
        std::span<const NifBullet::RagdollNativeWorldSceneRequest> requests,
        const std::function<void(std::span<const std::uint32_t>)>& beforePublish)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        auto& owner = actorRagdoll(ptr).mPhysics;
        const auto* world = dynamic_cast<const NifBullet::NativeDynamicsWorld*>(mCollisionWorld);
        const auto registered = owner.captureWorldRegistrationSelection();
        std::vector<NifBullet::RagdollNativeWorldSceneRequest> prepared(requests.begin(), requests.end());
        for (auto& request : prepared)
        {
            // Retained ownership alone no longer proves the body's World link.
            // The RAII wrapper binding resolves+2B0 only for registered bodies.
            request.mInput.mHasWorld = owner.isPublished()
                && std::find(registered.mBodies.begin(), registered.mBodies.end(), request.mRecord)
                    != registered.mBodies.end();
            request.mInput.mHasAuthority = request.mInput.mHasWorld && world && world->hasNativeSceneOwner(this);
        }
        return owner.synchronizeNativeWorldScenes(prepared, beforePublish);
    }

    void PhysicsTaskScheduler::restoreActorRagdoll(const MWWorld::Ptr& ptr,
        std::span<const NifBullet::RagdollBodyState> states)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        actorRagdoll(ptr).mPhysics.restore(states);
    }

    std::vector<NifBullet::RagdollNativeMotionRequest> PhysicsTaskScheduler::captureActorRagdollNativeMotionModes(
        const MWWorld::Ptr& ptr)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        return actorRagdoll(ptr).mPhysics.captureNativeMotionModes();
    }

    void PhysicsTaskScheduler::setActorRagdollNativeMotionModes(const MWWorld::Ptr& ptr,
        std::span<const NifBullet::RagdollNativeMotionRequest> requests)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        actorRagdoll(ptr).mPhysics.setNativeMotionModes(requests);
    }

    void PhysicsTaskScheduler::synchronizeActorRagdollKeyframedPoses(const MWWorld::Ptr& ptr,
        std::span<const NifBullet::RagdollNativeScenePoseRequest> poses)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        actorRagdoll(ptr).mPhysics.synchronizeNativeKeyframedPoses(poses);
    }

    std::vector<NifBullet::RagdollNativeBlendPublication> PhysicsTaskScheduler::updateActorRagdollBlends(
        const MWWorld::Ptr& ptr, std::span<const NifBullet::RagdollNativeBlendUpdate> updates,
        float preparedFrameSeconds, std::uint32_t rawUpdateSelector)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        return actorRagdoll(ptr).mPhysics.updateNativeBlends(
            updates, preparedFrameSeconds, rawUpdateSelector, NifBullet::RagdollNativeDefaultGravityZ);
    }

    std::vector<NifBullet::RagdollNativeGetUpNodeResult> PhysicsTaskScheduler::setupActorRagdollGetUpSnapshot(const MWWorld::Ptr& ptr,
        const ESM::FormKey& base, std::string_view model, const NifBullet::RagdollGetUpPlan& plan,
        const ESM4::PhysicalBlendDurationTables& durations, const ESM4::PhysicalBlendGainTable& gains,
        float startKey, const std::function<void(const ESM4::RuntimeActorRagdoll&)>& beforePublish)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        auto& owned = actorRagdoll(ptr);
        return owned.mPhysics.setupNativeGetUp(plan, durations, gains, startKey,
            [&](const NifBullet::RagdollNativeGetUpPublication& publication) {
                const auto snapshot = captureNativeActorRagdollGetUpSnapshot(
                    owned.mPhysics, base, model, owned.mDefinition, publication);
                if (beforePublish) beforePublish(snapshot);
            });
    }

    std::vector<NifBullet::RagdollNativeGetUpNodeResult> PhysicsTaskScheduler::setupActorRagdollGetUp(const MWWorld::Ptr& ptr,
        const NifBullet::RagdollGetUpPlan& plan, const ESM4::PhysicalBlendDurationTables& durations,
        const ESM4::PhysicalBlendGainTable& gains, float startKey)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        return actorRagdoll(ptr).mPhysics.setupNativeGetUp(plan, durations, gains, startKey);
    }

    std::vector<NifBullet::RagdollNativeKnockdownBlendDisposition> PhysicsTaskScheduler::prepareActorRagdollKnockdownBlends(
        const MWWorld::Ptr& ptr, std::span<const NifBullet::RagdollNativeKnockdownBlendRequest> requests)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        return actorRagdoll(ptr).mPhysics.prepareNativeKnockdownBlends(requests);
    }

    std::vector<NifBullet::RagdollNativeKnockdownBlendDisposition> PhysicsTaskScheduler::prepareActorRagdollKnockdownControllerSetup(
        const MWWorld::Ptr& ptr, std::span<const NifBullet::RagdollNativeKnockdownControllerSetupRequest> requests,
        NifBullet::RagdollNativePassOutSettings settings)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        return actorRagdoll(ptr).mPhysics.prepareNativeKnockdownControllerSetup(requests, settings);
    }

    void PhysicsTaskScheduler::prepareActorRagdollVelocityControllers(const MWWorld::Ptr& ptr, std::span<const NifBullet::RagdollNativeVelocitySetupRequest> requests)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        actorRagdoll(ptr).mPhysics.prepareNativeVelocityControllers(requests);
    }

    std::vector<NifBullet::RagdollNativeHitBlendDisposition> PhysicsTaskScheduler::prepareActorRagdollHitBlends(const MWWorld::Ptr& ptr, std::span<const NifBullet::RagdollNativeHitBlendSetupRequest> requests)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        return actorRagdoll(ptr).mPhysics.prepareNativeHitBlends(requests);
    }

    std::vector<NifBullet::RagdollNativeHitBlendDisposition> PhysicsTaskScheduler::prepareActorRagdollHitControllerSetup(
        const MWWorld::Ptr& ptr, std::span<const NifBullet::RagdollNativeHitBlendSetupRequest> blends,
        std::span<const NifBullet::RagdollNativeHitVelocitySetupRequest> velocities)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        return actorRagdoll(ptr).mPhysics.prepareNativeHitControllerSetup(blends, velocities);
    }

    void PhysicsTaskScheduler::prepareActorRagdollHitVelocityControllers(const MWWorld::Ptr& ptr, std::span<const NifBullet::RagdollNativeHitVelocitySetupRequest> requests)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        actorRagdoll(ptr).mPhysics.prepareNativeHitVelocityControllers(requests);
    }

    std::vector<NifBullet::RagdollNativeVelocityControllerState> PhysicsTaskScheduler::captureActorRagdollVelocityControllers(const MWWorld::Ptr& ptr)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        return actorRagdoll(ptr).mPhysics.captureNativeVelocityControllers();
    }

    void PhysicsTaskScheduler::restoreActorRagdollVelocityControllers(const MWWorld::Ptr& ptr, std::span<const NifBullet::RagdollNativeVelocityControllerState> controllers)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        actorRagdoll(ptr).mPhysics.restoreNativeVelocityControllers(controllers);
    }

    std::vector<NifBullet::RagdollNativeControllerReference> PhysicsTaskScheduler::captureActorRagdollControllerOrder(const MWWorld::Ptr& ptr, std::span<const std::uint32_t> nodeOrder)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        return actorRagdoll(ptr).mPhysics.captureNativeControllerOrder(nodeOrder);
    }

    void PhysicsTaskScheduler::advanceActorRagdollPhysicalControllers(const MWWorld::Ptr& ptr, std::span<const NifBullet::RagdollNativeControllerReference> controllerOrder, float inputTime)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        actorRagdoll(ptr).mPhysics.advanceNativePhysicalControllers(controllerOrder, inputTime, *mNativeBlendTimeCache);
    }

    void PhysicsTaskScheduler::advanceActorRagdollPhysicalNodeControllers(
        const MWWorld::Ptr& ptr, std::uint32_t nodeRecord, float inputTime)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        actorRagdoll(ptr).mPhysics.advanceNativePhysicalNodeControllers(nodeRecord, inputTime, *mNativeBlendTimeCache);
    }

    std::optional<NifBullet::RagdollNativeBlendPublication> PhysicsTaskScheduler::updateActorRagdollBlendNode(
        const MWWorld::Ptr& ptr, std::uint32_t nodeRecord, const osg::Matrixf& animatedWorld,
        float preparedFrameSeconds, std::uint32_t rawUpdateSelector,
        const std::function<void(std::span<const NifBullet::RagdollNativeBlendPublication>)>& publishScene)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        return actorRagdoll(ptr).mPhysics.updateNativeBlendNode(nodeRecord, animatedWorld,
            preparedFrameSeconds, rawUpdateSelector, NifBullet::RagdollNativeDefaultGravityZ, publishScene);
    }

    std::optional<NifBullet::RagdollNativeBlendPublication> PhysicsTaskScheduler::updateActorRagdollBlendSceneNode(
        const MWWorld::Ptr& ptr, std::uint32_t nodeRecord, const osg::Matrixf& animatedWorld,
        float preparedFrameSeconds, std::uint32_t rawUpdateSelector,
        const std::function<void(std::span<const NifBullet::RagdollNativeBlendPublication>)>& publishScene)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        return actorRagdoll(ptr).mPhysics.updateNativeBlendSceneNode(nodeRecord, animatedWorld,
            preparedFrameSeconds, rawUpdateSelector, NifBullet::RagdollNativeDefaultGravityZ, publishScene);
    }

    void PhysicsTaskScheduler::applyActorRagdollNativeForces(const MWWorld::Ptr& ptr, std::span<const NifBullet::RagdollNativeForceRequest> requests)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        actorRagdoll(ptr).mPhysics.applyNativeForces(requests);
    }

    std::vector<NifBullet::RagdollNativeBlendControllerState> PhysicsTaskScheduler::captureActorRagdollBlendControllers(
        const MWWorld::Ptr& ptr)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        return actorRagdoll(ptr).mPhysics.captureNativeBlendControllers();
    }

    std::vector<NifBullet::RagdollNativeBlendState> PhysicsTaskScheduler::captureActorRagdollBlendStates(
        const MWWorld::Ptr& ptr)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        return actorRagdoll(ptr).mPhysics.captureNativeBlendStates();
    }

    void PhysicsTaskScheduler::restoreNativeBlendTimeCache(const ESM4::PhysicalBlendTimeCache& cache)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        for (float value : {cache.mStopKey, cache.mStartKey, cache.mKeyTime, cache.mResult})
            if (!std::isfinite(value))
                throw std::invalid_argument("nonfinite saved native physical clock cache");
        *mNativeBlendTimeCache = cache;
    }

    ESM4::PhysicalBlendTimeCache PhysicsTaskScheduler::captureNativeBlendTimeCache()
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        return *mNativeBlendTimeCache;
    }

    std::vector<NifBullet::RagdollNativeBlendPublication> PhysicsTaskScheduler::updateActorRagdollBlendControllers(
        const MWWorld::Ptr& ptr, std::span<const NifBullet::RagdollNativeBlendControllerTarget> targets,
        float inputTime, float preparedFrameSeconds, std::uint32_t rawUpdateSelector)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        return actorRagdoll(ptr).mPhysics.updateNativeBlendControllers(targets, inputTime,
            *mNativeBlendTimeCache, preparedFrameSeconds, rawUpdateSelector, NifBullet::RagdollNativeDefaultGravityZ);
    }

    std::vector<NifBullet::RagdollNativeBlendPublication> PhysicsTaskScheduler::updateActorRagdollBlendFrame(
        const MWWorld::Ptr& ptr, std::span<const NifBullet::RagdollBoneWorldPose> bones,
        std::span<const std::uint32_t> controllerOrder, float inputTime,
        float preparedFrameSeconds, std::uint32_t rawUpdateSelector,
        const std::function<void(std::span<const NifBullet::RagdollNativeBlendPublication>)>& publishScene)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        return actorRagdoll(ptr).mPhysics.updateNativeBlendFrame(bones, controllerOrder, inputTime,
            *mNativeBlendTimeCache, preparedFrameSeconds, rawUpdateSelector,
            NifBullet::RagdollNativeDefaultGravityZ, publishScene);
    }

    std::vector<NifBullet::RagdollNativeBlendPublication> PhysicsTaskScheduler::updateActorRagdollPhysicalFrame(
        const MWWorld::Ptr& ptr, std::span<const NifBullet::RagdollBoneWorldPose> bones,
        std::span<const NifBullet::RagdollNativeControllerReference> controllerOrder, float inputTime,
        float preparedFrameSeconds, std::uint32_t rawUpdateSelector,
        const std::function<void(std::span<const NifBullet::RagdollNativeBlendPublication>)>& publishScene)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        return actorRagdoll(ptr).mPhysics.updateNativePhysicalFrame(bones, controllerOrder, inputTime,
            *mNativeBlendTimeCache, preparedFrameSeconds, rawUpdateSelector,
            NifBullet::RagdollNativeDefaultGravityZ, publishScene);
    }

    void PhysicsTaskScheduler::driveActorRagdollPoseVelocities(const MWWorld::Ptr& ptr,
        std::span<const NifBullet::RagdollNativeVelocityDrive> drives, float inverseFrameSeconds)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        actorRagdoll(ptr).mPhysics.driveNativePoseVelocities(
            drives, inverseFrameSeconds, NifBullet::RagdollNativeDefaultGravityZ);
    }

    void PhysicsTaskScheduler::applyActorRagdollImpulse(const MWWorld::Ptr& ptr, std::size_t body,
        const btVector3& impulse, const btVector3& worldPoint)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        actorRagdoll(ptr).mPhysics.applyImpulse(body, impulse, worldPoint);
    }

    void PhysicsTaskScheduler::rayTest(const btVector3& rayFromWorld, const btVector3& rayToWorld,
        btCollisionWorld::RayResultCallback& resultCallback) const
    {
        MaybeLock lock(mCollisionWorldMutex, mLockingPolicy);
        mCollisionWorld->rayTest(rayFromWorld, rayToWorld, resultCallback);
    }

    void PhysicsTaskScheduler::convexSweepTest(const btConvexShape* castShape, const btTransform& from,
        const btTransform& to, btCollisionWorld::ConvexResultCallback& resultCallback) const
    {
        MaybeLock lock(mCollisionWorldMutex, mLockingPolicy);
        mCollisionWorld->convexSweepTest(castShape, from, to, resultCallback);
    }

    void PhysicsTaskScheduler::contactTest(
        btCollisionObject* colObj, btCollisionWorld::ContactResultCallback& resultCallback)
    {
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        ContactTestWrapper::contactTest(mCollisionWorld, colObj, resultCallback);
    }

    std::optional<btVector3> PhysicsTaskScheduler::getHitPoint(const btTransform& from, btCollisionObject* target)
    {
        MaybeLock lock(mCollisionWorldMutex, mLockingPolicy);
        // target the collision object's world origin, this should be the center of the collision object
        btTransform rayTo;
        rayTo.setIdentity();
        rayTo.setOrigin(target->getWorldTransform().getOrigin());

        btCollisionWorld::ClosestRayResultCallback cb(from.getOrigin(), rayTo.getOrigin());

        mCollisionWorld->rayTestSingle(
            from, rayTo, target, target->getCollisionShape(), target->getWorldTransform(), cb);
        if (!cb.hasHit())
            // didn't hit the target. this could happen if point is already inside the collision box
            return std::nullopt;
        return { cb.m_hitPointWorld };
    }

    void PhysicsTaskScheduler::aabbTest(
        const btVector3& aabbMin, const btVector3& aabbMax, btBroadphaseAabbCallback& callback)
    {
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        mCollisionWorld->getBroadphase()->aabbTest(aabbMin, aabbMax, callback);
    }

    void PhysicsTaskScheduler::getAabb(const btCollisionObject* obj, btVector3& min, btVector3& max)
    {
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        obj->getCollisionShape()->getAabb(obj->getWorldTransform(), min, max);
    }

    void PhysicsTaskScheduler::setCollisionFilterMask(btCollisionObject* collisionObject, int collisionFilterMask)
    {
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        collisionObject->getBroadphaseHandle()->m_collisionFilterMask = collisionFilterMask;
    }

    void PhysicsTaskScheduler::addCollisionObject(
        btCollisionObject* collisionObject, int collisionFilterGroup, int collisionFilterMask)
    {
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        const auto [entry, inserted] = mCollisionObjects.insert(collisionObject);
        const auto* holder = static_cast<const PtrHolder*>(collisionObject->getUserPointer());
        const auto* object = dynamic_cast<const Object*>(holder);
        bool insertedPhantom = false;
        try
        {
            if (object && (object->getPtr().getType() == ESM::REC_FLOR4
                    || object->getPtr().getType() == ESM::REC_ACTI4)
                && std::ranges::any_of(object->getShapeInstance()->mTriggerBodies,
                    [](const auto& body) { return body.second.isTrapVolume(); }))
                insertedPhantom = mTrapPhantoms.insert(object).second;
            mCollisionWorld->addCollisionObject(collisionObject, collisionFilterGroup, collisionFilterMask);
        }
        catch (...)
        {
            // Bullet may have published its array/proxy before a C++ exception.
            // Roll back under the same world lock before exposing failure.
            mCollisionWorld->removeCollisionObject(collisionObject);
            if (insertedPhantom) mTrapPhantoms.erase(object);
            if (inserted)
                mCollisionObjects.erase(entry);
            throw;
        }
    }

    void PhysicsTaskScheduler::removeCollisionObject(btCollisionObject* collisionObject)
    {
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        if (const auto* holder = static_cast<const PtrHolder*>(collisionObject->getUserPointer()))
        {
            discardAnimatedReferenceContacts(holder->getPtr());
            if (const auto* object = dynamic_cast<const Object*>(holder)) mTrapPhantoms.erase(object);
        }
        mCollisionObjects.erase(collisionObject);
        mCollisionWorld->removeCollisionObject(collisionObject);
    }

    void PhysicsTaskScheduler::updateSingleAabb(const std::shared_ptr<PtrHolder>& ptr, bool immediate)
    {
        if (immediate || mNumThreads == 0)
        {
            updatePtrAabb(ptr);
        }
        else
        {
            MaybeExclusiveLock lock(mUpdateAabbMutex, mLockingPolicy);
            mUpdateAabb.insert(ptr);
        }
    }

    bool PhysicsTaskScheduler::getLineOfSight(
        const std::shared_ptr<Actor>& actor1, const std::shared_ptr<Actor>& actor2)
    {
        MaybeExclusiveLock lock(mLOSCacheMutex, mLockingPolicy);

        auto req = LOSRequest(actor1, actor2);
        auto result = std::find(mLOSCache.begin(), mLOSCache.end(), req);
        if (result == mLOSCache.end())
        {
            req.mResult = hasLineOfSight(actor1.get(), actor2.get());
            mLOSCache.push_back(req);
            return req.mResult;
        }
        result->mAge = 0;
        return result->mResult;
    }

    void PhysicsTaskScheduler::refreshLOSCache()
    {
        MaybeSharedLock lock(mLOSCacheMutex, mLockingPolicy);
        int job = 0;
        int numLOS = static_cast<int>(mLOSCache.size());
        while ((job = mNextLOS.fetch_add(1, std::memory_order_relaxed)) < numLOS)
        {
            auto& req = mLOSCache[job];
            auto actorPtr1 = req.mActors[0].lock();
            auto actorPtr2 = req.mActors[1].lock();

            if (req.mAge++ > mLOSCacheExpiry || !actorPtr1 || !actorPtr2)
                req.mStale = true;
            else
                req.mResult = hasLineOfSight(actorPtr1.get(), actorPtr2.get());
        }
    }

    void PhysicsTaskScheduler::updateAabbs()
    {
        MaybeExclusiveLock lock(mUpdateAabbMutex, mLockingPolicy);
        std::for_each(mUpdateAabb.begin(), mUpdateAabb.end(), [this](const std::weak_ptr<PtrHolder>& ptr) {
            auto p = ptr.lock();
            if (p != nullptr)
                updatePtrAabb(p);
        });
        mUpdateAabb.clear();
    }

    void PhysicsTaskScheduler::updatePtrAabb(const std::shared_ptr<PtrHolder>& ptr)
    {
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        if (const auto actor = std::dynamic_pointer_cast<Actor>(ptr))
        {
            actor->updateCollisionObjectPosition();
            if (!actor->isCollisionSuspended())
                mCollisionWorld->updateSingleAabb(actor->getCollisionObject());
        }
        else if (const auto object = std::dynamic_pointer_cast<Object>(ptr))
        {
            object->commitPositionChange();
            mCollisionWorld->updateSingleAabb(object->getCollisionObject());
        }
        else if (const auto projectile = std::dynamic_pointer_cast<Projectile>(ptr))
        {
            projectile->updateCollisionObjectPosition();
            mCollisionWorld->updateSingleAabb(projectile->getCollisionObject());
        }
    }

    void PhysicsTaskScheduler::worker()
    {
        mWorkersSync->runWorker([this] {
            std::shared_lock lock(mSimulationMutex);
            doSimulation();
        });
    }

    void PhysicsTaskScheduler::updateActorsPositions()
    {
        const Visitors::UpdatePosition impl{ mCollisionWorld };
        const Visitors::WithLockedPtr<Visitors::UpdatePosition, MaybeExclusiveLock> vis{ impl, mCollisionWorldMutex,
            mLockingPolicy };
        for (Simulation& sim : *mSimulations)
            std::visit(vis, sim);
    }

    bool PhysicsTaskScheduler::hasLineOfSight(const Actor* actor1, const Actor* actor2)
    {
        btVector3 pos1 = Misc::Convert::toBullet(
            actor1->getCollisionObjectPosition() + osg::Vec3f(0, 0, actor1->getHalfExtents().z() * 0.9f)); // eye level
        btVector3 pos2 = Misc::Convert::toBullet(
            actor2->getCollisionObjectPosition() + osg::Vec3f(0, 0, actor2->getHalfExtents().z() * 0.9f));

        btCollisionWorld::ClosestRayResultCallback resultCallback(pos1, pos2);
        resultCallback.m_collisionFilterGroup = CollisionType_AnyPhysical;
        resultCallback.m_collisionFilterMask = CollisionType_World | CollisionType_HeightMap | CollisionType_Door;

        MaybeLock lockColWorld(mCollisionWorldMutex, mLockingPolicy);
        mCollisionWorld->rayTest(pos1, pos2, resultCallback);

        return !resultCallback.hasHit();
    }

    void PhysicsTaskScheduler::doSimulation()
    {
        while (mRemainingSteps)
        {
            mPreStepBarrier->wait([this] { afterPreStep(); });
            int job = 0;
            const Visitors::Move impl{ mPhysicsDt, mCollisionWorld, *mWorldFrameData };
            const Visitors::WithLockedPtr<Visitors::Move, MaybeLock> vis{ impl, mCollisionWorldMutex, mLockingPolicy };
            while ((job = mNextJob.fetch_add(1, std::memory_order_relaxed)) < mNumJobs)
                std::visit(vis, (*mSimulations)[job]);

            mPostStepBarrier->wait([this] { afterPostStep(); });
        }

        refreshLOSCache();
        mPostSimBarrier->wait([this] { afterPostSim(); });
    }

    void PhysicsTaskScheduler::updateStats(osg::Timer_t frameStart, unsigned int frameNumber, osg::Stats& stats)
    {
        if (!stats.collectStats("engine"))
            return;
        if (mFrameNumber == frameNumber - 1)
        {
            stats.setAttribute(mFrameNumber, "physicsworker_time_begin", mTimer->delta_s(mFrameStart, mTimeBegin));
            stats.setAttribute(mFrameNumber, "physicsworker_time_taken", mTimer->delta_s(mTimeBegin, mTimeEnd));
            stats.setAttribute(mFrameNumber, "physicsworker_time_end", mTimer->delta_s(mFrameStart, mTimeEnd));
        }
        mFrameStart = frameStart;
        mTimeBegin = mTimer->tick();
        mFrameNumber = frameNumber;
    }

    void PhysicsTaskScheduler::debugDraw()
    {
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        mDebugDrawer->step();
    }

    void* PhysicsTaskScheduler::getUserPointer(const btCollisionObject* object) const
    {
        auto it = mCollisionObjects.find(object);
        if (it == mCollisionObjects.end())
            return nullptr;
        return (*it)->getUserPointer();
    }

    void PhysicsTaskScheduler::releaseSharedStates()
    {
        waitForWorkers();
        std::scoped_lock lock(mSimulationMutex, mUpdateAabbMutex);
        if (mSimulations != nullptr)
        {
            mSimulations->clear();
            mSimulations = nullptr;
        }
        mUpdateAabb.clear();
        MaybeExclusiveLock worldLock(mCollisionWorldMutex, mLockingPolicy);
        clearActorRagdolls();
        clearLooseObjects();
        clearAnimatedReferenceBodies();
    }

    void PhysicsTaskScheduler::afterPreStep()
    {
        updateAabbs();
        if (!mRemainingSteps)
            return;
        const Visitors::PreStep impl{ mCollisionWorld };
        const Visitors::WithLockedPtr<Visitors::PreStep, MaybeExclusiveLock> vis{ impl, mCollisionWorldMutex,
            mLockingPolicy };
        for (auto& sim : *mSimulations)
            std::visit(vis, sim);
    }

    void PhysicsTaskScheduler::afterPostStep()
    {
        if (mRemainingSteps)
        {
            --mRemainingSteps;
            updateActorsPositions();
            if (mWorldFrameData->mNativeCharacterPushes && !mAnimatedReferenceBodies.empty())
                for (auto& simulation : *mSimulations)
                {
                    auto* actorSimulation = std::get_if<ActorSimulation>(&simulation);
                    if (!actorSimulation) continue;
                    auto actor = actorSimulation->lock();
                    if (!actor || actor->second.get().mBodyPushes.empty()) continue;
                    // Retain the Actor before taking this lock: releasing its
                    // last shared owner may itself remove collision objects.
                    MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
                    auto& pushes = actor->second.get().mBodyPushes;
                    // A reference mass and a short response time approximate
                    // character contact, rather than claiming the original
                    // controller's exact force policy. Bound the total impulse
                    // by one character weight over this substep.
                    constexpr float characterMass = 80.f;
                    float budget = characterMass * -NifBullet::RagdollNativeDefaultGravityZ
                        * NifBullet::RagdollNativeLengthScale * mPhysicsDt;
                    for (const auto& push : pushes)
                    {
                        if (!mCollisionObjects.contains(push.mBody)) continue;
                        const auto target = std::find_if(mAnimatedReferenceBodies.begin(),
                            mAnimatedReferenceBodies.end(), [&](const auto& entry) {
                                const auto bodies = entry.second->mPhysics.collisionObjects();
                                return std::find(bodies.begin(), bodies.end(), push.mBody) != bodies.end();
                            });
                        if (target == mAnimatedReferenceBodies.end()) continue;
                        auto* body = btRigidBody::upcast(const_cast<btCollisionObject*>(push.mBody));
                        if (!body || body->isStaticOrKinematicObject() || !body->hasContactResponse()) continue;
                        auto direction = -Misc::Convert::toBullet(push.mNormal);
                        if (direction.length2() < SIMD_EPSILON) continue;
                        direction.normalize();
                        const auto point = Misc::Convert::toBullet(push.mPoint);
                        const auto relativePoint = point - body->getCenterOfMassPosition();
                        const auto pointVelocity = body->getVelocityInLocalPoint(relativePoint);
                        // Incoming hazards retain their contact/impact response.
                        // Voluntary pushing handles settled or receding props;
                        // tolerate only sub-unit settling noise toward the actor.
                        if (body->getLinearVelocity().dot(direction) < -1 || pointVelocity.dot(direction) < -1)
                            continue;
                        const auto closing = (Misc::Convert::toBullet(push.mVelocity) - pointVelocity).dot(direction);
                        if (closing <= 0) continue;
                        const auto denominator = body->computeImpulseDenominator(point, direction) + 1.f / characterMass;
                        const auto impulse = std::min(budget,
                            float(closing / denominator) * std::min(1.f, 10.f * mPhysicsDt));
                        if (!(impulse > 0)) continue;
                        const auto bodies = target->second->mPhysics.collisionObjects();
                        const auto index = std::find(bodies.begin(), bodies.end(), body) - bodies.begin();
                        target->second->mPhysics.applyImpulse(index, direction * impulse, point);
                        budget -= impulse;
                        if (std::getenv("OPENMW_TRACE_CHARACTER_PUSH"))
                        {
                            static std::atomic<unsigned> traced{0};
                            if (traced.fetch_add(1, std::memory_order_relaxed) < 160)
                                Log(Debug::Info) << "Native character push: actor="
                                    << (actor->second.get().mIsPlayer ? ESM::FormKey::dynamic("player", 1)
                                        : actor->first->getPtr().getCellRef().getFormKey()).serialize()
                                    << " reference=" << target->second->getPtr().getCellRef().getFormKey().serialize()
                                    << " impulse=" << impulse;
                        }
                    }
                    pushes.clear();
                }
            if (!mActorRagdolls.empty() || !mLooseObjects.empty() || !mAnimatedReferenceBodies.empty())
            {
                // The barrier completion runs once, after every movement job.
                // Reuse this step duration without a second Bullet accumulator.
                MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
                const auto delta = NifBullet::ragdollNativeGravityDelta(
                    {0, 0, NifBullet::RagdollNativeDefaultGravityZ}, mPhysicsDt);
                for (auto& [_, ragdoll] : mActorRagdolls)
                {
                    std::fill(ragdoll->mLinearDeltas.begin(), ragdoll->mLinearDeltas.end(), delta);
                    ragdoll->mPhysics.applyNativeVelocityStep(mPhysicsDt, ragdoll->mLinearDeltas);
                }
                for (auto& [_, object] : mLooseObjects)
                {
                    std::fill(object->mLinearDeltas.begin(), object->mLinearDeltas.end(), delta);
                    object->mPhysics.applyNativeVelocityStep(mPhysicsDt, object->mLinearDeltas);
                }
                for (auto& [_, reference] : mAnimatedReferenceBodies)
                {
                    std::fill(reference->mLinearDeltas.begin(), reference->mLinearDeltas.end(), delta);
                    reference->mPhysics.applyNativeVelocityStep(mPhysicsDt, reference->mLinearDeltas);
                }
                static_cast<btDynamicsWorld*>(mCollisionWorld)->stepSimulation(mPhysicsDt, 0);
            }
        }
        mNextJob.store(0, std::memory_order_release);
    }

    void PhysicsTaskScheduler::afterPostSim()
    {
        {
            MaybeExclusiveLock lock(mLOSCacheMutex, mLockingPolicy);
            mLOSCache.erase(
                std::remove_if(mLOSCache.begin(), mLOSCache.end(), [](const LOSRequest& req) { return req.mStale; }),
                mLOSCache.end());
        }
        mTimeEnd = mTimer->tick();
        if (mWorkersSync != nullptr)
            mWorkersSync->workIsDone();
    }

    void PhysicsTaskScheduler::syncWithMainThread()
    {
        if (mSimulations == nullptr)
            return;
        const Visitors::Sync vis{ mAdvanceSimulation, mTimeAccum, mPhysicsDt, this };
        for (auto& sim : *mSimulations)
            std::visit(vis, sim);
        mSimulations->clear();
        mSimulations = nullptr;
    }

    // Attempt to acquire unique lock on mSimulationMutex while not all worker
    // threads are holding shared lock but will have to may lead to a deadlock because
    // C++ standard does not guarantee priority for exclusive and shared locks
    // for std::shared_mutex. For example microsoft STL implementation points out
    // for the absence of such priority:
    // https://docs.microsoft.com/en-us/windows/win32/sync/slim-reader-writer--srw--locks
    void PhysicsTaskScheduler::waitForWorkers()
    {
        if (mWorkersSync != nullptr)
            mWorkersSync->waitForWorkers();
    }
}
