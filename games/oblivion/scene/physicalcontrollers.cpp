#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <apps/openmw/mwphysics/mtphysics.hpp>
#include <apps/openmw/mwphysics/oblivionragdoll.hpp>

#include <components/esm4/physicalframe.hpp>
#include <components/nifbullet/ragdollbonepose.hpp>
#include <components/nifbullet/ragdollvelocity.hpp>

#include <apps/openmw/mwphysics/scheduledbody.hpp>
#include <apps/openmw/mwphysics/schedulerlock.hpp>
#include <components/nifbullet/nativedynamicsworld.hpp>
#include <algorithm>
#include <stdexcept>

namespace MWPhysics
{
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
}
