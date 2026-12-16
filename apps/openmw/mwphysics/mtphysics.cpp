#include "scheduledobject.hpp"
#include "scheduledbody.hpp"
#include "schedulerlock.hpp"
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
#include <components/esm4/actormovementstate.hpp>
#include "physicssystem.hpp"
#include "projectile.hpp"

namespace MWPhysics
{
    namespace
    {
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

    void PhysicsTaskScheduler::discardAnimatedReferenceContacts(const MWWorld::Ptr& ptr)
    {
        for (auto& step : mAnimatedReferenceContacts)
            std::erase_if(step.mContacts, [&](const auto& contact) {
                return contact.mReference == ptr || contact.mActor == ptr;
            });
    }

    bool PhysicsTaskScheduler::hasLooseObject(const MWWorld::Ptr& ptr)
    {
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        return mLooseObjects.contains(ptr.mRef);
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

    void PhysicsTaskScheduler::restoreNativeBlendTimeCache(const ESM4::PhysicalBlendTimeCache& cache)
    {
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        for (float value : {cache.mStopKey, cache.mStartKey, cache.mKeyTime, cache.mResult})
            if (!std::isfinite(value))
                throw std::invalid_argument("nonfinite saved native physical clock cache");
        *mNativeBlendTimeCache = cache;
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
