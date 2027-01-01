#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <apps/openmw/mwphysics/mtphysics.hpp>
#include <games/oblivion/scene/oblivionragdoll.hpp>

#include <components/esm4/physicalframe.hpp>
#include <components/nifbullet/ragdollbonepose.hpp>
#include <components/nifbullet/ragdollvelocity.hpp>

#include <apps/openmw/mwphysics/actor.hpp>
#include <apps/openmw/mwphysics/object.hpp>
#include <apps/openmw/mwrender/looseobjectscenebinding.hpp>

namespace MWPhysics
{
    struct PreparedLooseObject::Data
    {
        PhysicsSystem* mOwner = nullptr;
        std::weak_ptr<const char> mIdentity;
        MWWorld::Ptr mPtr;
        std::unique_ptr<PhysicsTaskScheduler::PreparedLooseObject> mPhysical;
    };
    PreparedLooseObject::PreparedLooseObject(std::unique_ptr<Data> data) : mData(std::move(data)) {}
    PreparedLooseObject::~PreparedLooseObject() = default;
    bool PreparedLooseObject::hasLiveOwner() const noexcept
    { return mData && !mData->mIdentity.expired(); }

    std::unique_ptr<PreparedLooseObject> PhysicsSystem::prepareLooseObject(const MWWorld::Ptr& ptr,
        const NifBullet::ActorRagdollDefinition& definition, float lengthScale,
        std::span<const btTransform> poses, int group, int mask,
        std::shared_ptr<const MWRender::LooseObjectSceneBinding> sceneBinding,
        LooseObjectSceneInitialization sceneInitialization)
    {
        if (mObjects.contains(ptr.mRef) || mActors.contains(ptr.mRef) || mTriggers.contains(ptr.mRef))
            throw std::invalid_argument("loose physics reference already has static or actor collision");
        auto data = std::make_unique<PreparedLooseObject::Data>();
        data->mOwner = this;
        data->mIdentity = mLoosePreparationOwner;
        data->mPtr = ptr;
        data->mPhysical = mTaskScheduler->prepareLooseObject(ptr, definition, lengthScale, poses, group, mask,
            std::move(sceneBinding), sceneInitialization);
        return std::unique_ptr<PreparedLooseObject>(new PreparedLooseObject(std::move(data)));
    }

    std::unique_ptr<PreparedLooseObject> PhysicsSystem::prepareLooseObjectSnapshot(const MWWorld::Ptr& ptr,
        const NifBullet::ActorRagdollDefinition& definition, const ESM4::RuntimeLooseWeapon& snapshot,
        const ESM::FormKey& base, std::string_view model, int group, int mask,
        std::shared_ptr<const MWRender::LooseObjectSceneBinding> sceneBinding)
    {
        if (mObjects.contains(ptr.mRef) || mActors.contains(ptr.mRef) || mTriggers.contains(ptr.mRef))
            throw std::invalid_argument("loose physics reference already has static or actor collision");
        auto data = std::make_unique<PreparedLooseObject::Data>();
        data->mOwner = this;
        data->mIdentity = mLoosePreparationOwner;
        data->mPtr = ptr;
        data->mPhysical = mTaskScheduler->prepareLooseObjectSnapshot(ptr, definition, snapshot, base, model,
            group, mask, std::move(sceneBinding));
        return std::unique_ptr<PreparedLooseObject>(new PreparedLooseObject(std::move(data)));
    }

    ESM4::RuntimeLooseWeapon PhysicsSystem::captureLooseObjectSnapshot(
        const MWWorld::Ptr& ptr, const ESM::FormKey& base, std::string_view model)
    { return mTaskScheduler->captureLooseObjectSnapshot(ptr, base, model); }

    bool PhysicsSystem::validatePreparedLooseObject(const PreparedLooseObject& prepared)
    {
        const auto* data = prepared.mData.get();
        return data && data->mOwner == this && data->mIdentity.lock() == mLoosePreparationOwner
            && data->mPhysical && !mObjects.contains(data->mPtr.mRef) && !mActors.contains(data->mPtr.mRef)
            && !mTriggers.contains(data->mPtr.mRef)
            && mTaskScheduler->validatePreparedLooseObject(*data->mPhysical);
    }

    bool PhysicsSystem::commitLooseObject(PreparedLooseObject& prepared)
    {
        if (!validatePreparedLooseObject(prepared)) return false;
        return mTaskScheduler->commitLooseObject(*prepared.mData->mPhysical);
    }

    std::shared_ptr<const MWRender::LooseObjectSceneBinding>
    PhysicsSystem::captureLooseObjectSceneBinding(const MWWorld::Ptr& ptr)
    { return mTaskScheduler->captureLooseObjectSceneBinding(ptr); }
    std::vector<NifBullet::RagdollBoneWorldPose> PhysicsSystem::captureLooseObjectWorldBones(const MWWorld::Ptr& ptr)
    { return mTaskScheduler->captureLooseObjectWorldBones(ptr); }
    LooseObjectSceneTarget PhysicsSystem::captureLooseObjectSceneTarget(const MWWorld::Ptr& ptr)
    { return mTaskScheduler->captureLooseObjectSceneTarget(ptr); }
    std::optional<Nif::NiTransform> PhysicsSystem::captureLooseObjectTargetPose(
        const MWWorld::Ptr& ptr, const LooseObjectSceneTarget& target)
    { return mTaskScheduler->captureLooseObjectTargetPose(ptr, target); }
    LooseObjectSceneTarget PhysicsSystem::synchronizeLooseObjectFirstScenePose(
        const MWWorld::Ptr& ptr, const LooseObjectSceneTarget& target, const Nif::NiTransform& world)
    { return mTaskScheduler->synchronizeLooseObjectFirstScenePose(ptr, target, world); }
    std::vector<MWWorld::Ptr> PhysicsSystem::looseObjectOwners() { return mTaskScheduler->looseObjectOwners(); }
    std::vector<NifBullet::RagdollBodyState> PhysicsSystem::captureLooseObject(const MWWorld::Ptr& ptr)
    { return mTaskScheduler->captureLooseObject(ptr); }
    osg::Matrixf PhysicsSystem::captureLooseObjectRootPose(const MWWorld::Ptr& ptr)
    { return mTaskScheduler->captureLooseObjectRootPose(ptr); }
    NifBullet::RagdollBonePoseWriteback PhysicsSystem::captureLooseObjectRootFrame(
        const MWWorld::Ptr& ptr, const osg::Matrixf& initialRoot)
    { return mTaskScheduler->captureLooseObjectRootFrame(ptr, initialRoot); }
    void PhysicsSystem::commitLooseObjectRootFrame(const MWWorld::Ptr& ptr,
        const NifBullet::RagdollBonePoseWriteback& frame)
    { mTaskScheduler->commitLooseObjectRootFrame(ptr, frame); }
    std::vector<NifBullet::RagdollNativePackedVelocityState>
    PhysicsSystem::captureLooseObjectPackedVelocities(const MWWorld::Ptr& ptr)
    { return mTaskScheduler->captureLooseObjectPackedVelocities(ptr); }
    void PhysicsSystem::restoreLooseObject(const MWWorld::Ptr& ptr,
        std::span<const NifBullet::RagdollBodyState> states,
        std::span<const NifBullet::RagdollNativePackedVelocityState> velocities)
    { mTaskScheduler->restoreLooseObject(ptr, states, velocities); }

    struct PreparedActorRagdoll::Data
    {
        PhysicsSystem* mOwner = nullptr;
        std::weak_ptr<const char> mIdentity;
        std::weak_ptr<Actor> mActor;
        MWWorld::Ptr mPtr;
        ActorRagdollCapsulePolicy mCapsulePolicy = ActorRagdollCapsulePolicy::Suspend;
        std::unique_ptr<PhysicsTaskScheduler::PreparedActorRagdoll> mPhysical;
    };
    PreparedActorRagdoll::PreparedActorRagdoll(std::unique_ptr<Data> data) : mData(std::move(data)) {}
    PreparedActorRagdoll::~PreparedActorRagdoll() = default;

    NifBullet::ActorRagdollPhysics& PreparedActorRagdoll::physics()
    {
        if (!mData || mData->mIdentity.expired() || !mData->mOwner->validatePreparedActorRagdoll(*this))
            throw std::invalid_argument("consumed, stale or expired prepared physical actor");
        return mData->mPhysical->physics();
    }

    bool PreparedActorRagdoll::isValid() const
    {
        return mData && !mData->mIdentity.expired()
            && mData->mOwner->validatePreparedActorRagdoll(*this);
    }

    bool PreparedActorRagdoll::commit()
    {
        return isValid() && mData->mOwner->commitActorRagdoll(*this);
    }

    std::unique_ptr<PreparedActorRagdoll> PhysicsSystem::prepareActorRagdoll(const MWWorld::Ptr& ptr,
        const NifBullet::ActorRagdollDefinition& definition, float lengthScale,
        std::span<const btTransform> poses, int collisionGroup, int collisionMask,
        const NifBullet::RagdollInternalCollisionFilter* internalFilter, ActorRagdollCapsulePolicy capsulePolicy)
    {
        const auto found = mActors.find(ptr.mRef);
        if (ptr.isEmpty() || found == mActors.end() || found->second->isCollisionSuspended())
            throw std::invalid_argument("physical pose requires an admitted movement actor");
        if (capsulePolicy != ActorRagdollCapsulePolicy::Suspend && capsulePolicy != ActorRagdollCapsulePolicy::Retain)
            throw std::invalid_argument("unknown physical actor capsule policy");
        auto data = std::make_unique<PreparedActorRagdoll::Data>();
        data->mOwner = this;
        data->mIdentity = mActorPreparationOwner;
        data->mActor = found->second;
        data->mPtr = ptr;
        data->mCapsulePolicy = capsulePolicy;
        data->mPhysical = mTaskScheduler->prepareActorRagdoll(
            ptr, definition, lengthScale, poses, collisionGroup, collisionMask, internalFilter,
            capsulePolicy == ActorRagdollCapsulePolicy::Retain ? found->second : nullptr);
        return std::unique_ptr<PreparedActorRagdoll>(new PreparedActorRagdoll(std::move(data)));
    }

    bool PhysicsSystem::validatePreparedActorRagdoll(const PreparedActorRagdoll& prepared)
    {
        const auto* data = prepared.mData.get();
        if (!data || data->mOwner != this || data->mIdentity.expired()
            || data->mIdentity.lock() != mActorPreparationOwner || !data->mPhysical)
            return false;
        const auto actor = data->mActor.lock();
        const auto found = mActors.find(data->mPtr.mRef);
        const auto current = actor ? actor->getPtr() : MWWorld::Ptr{};
        return actor && found != mActors.end() && found->second == actor
            && current == data->mPtr && current.isInCell() == data->mPtr.isInCell()
            && (!current.isInCell() || current.getCell() == data->mPtr.getCell())
            && !actor->isCollisionSuspended()
            && mTaskScheduler->validatePreparedActorRagdoll(*data->mPhysical);
    }

    bool PhysicsSystem::commitActorRagdoll(PreparedActorRagdoll& prepared)
    {
        if (!validatePreparedActorRagdoll(prepared)) return false;
        auto& data = *prepared.mData;
        if (!mTaskScheduler->commitActorRagdoll(*data.mPhysical)) return false;
        try
        {
            if (data.mCapsulePolicy == ActorRagdollCapsulePolicy::Suspend)
                data.mActor.lock()->suspendCollision(true);
        }
        catch (...)
        {
            mTaskScheduler->removeActorRagdoll(data.mPtr);
            throw;
        }
        return true;
    }

    void PhysicsSystem::addAnimatedReferenceBodies(const MWWorld::Ptr& ptr,
        const NifBullet::ActorRagdollDefinition& definition, float lengthScale,
        std::span<const btTransform> poses, int collisionGroup, int collisionMask,
        std::span<const NifBullet::RagdollNativeMotionRequest> motions,
        const ESM4::RuntimeActorRagdoll* saved, const ESM::FormKey& base, std::string_view model)
    {
        if (mActors.contains(ptr.mRef))
            throw std::invalid_argument("animated reference has actor collision");
        const auto found = mObjects.find(ptr.mRef);
        auto* previous = found == mObjects.end() ? nullptr : found->second->getCollisionObject();
        mTaskScheduler->addAnimatedReferenceBodies(ptr, definition, lengthScale, poses,
            collisionGroup, collisionMask, motions, previous, saved, base, model);
        if (found != mObjects.end())
        {
            clearIgnoredCollisionPairs(previous);
            found->second->mCollisionRegistered = false;
            mAnimatedObjects.erase(found->second.get());
            mObjects.erase(found);
        }
    }

    std::vector<MWWorld::Ptr> PhysicsSystem::animatedReferenceOwners()
    {
        return mTaskScheduler->animatedReferenceOwners();
    }

    std::vector<AnimatedReferenceContactStep> PhysicsSystem::takeAnimatedReferenceContacts(bool keepEmptySteps)
    {
        return mTaskScheduler->takeAnimatedReferenceContacts(keepEmptySteps);
    }

    std::vector<NifBullet::RagdollBodyState> PhysicsSystem::captureAnimatedReferenceBodies(const MWWorld::Ptr& ptr)
    {
        return mTaskScheduler->captureAnimatedReferenceBodies(ptr);
    }

    ESM4::RuntimeActorRagdoll PhysicsSystem::captureAnimatedReferenceSnapshot(
        const MWWorld::Ptr& ptr, const ESM::FormKey& base, std::string_view model)
    {
        return mTaskScheduler->captureAnimatedReferenceSnapshot(ptr, base, model);
    }

    void PhysicsSystem::restoreAnimatedReferenceSnapshot(const MWWorld::Ptr& ptr,
        const ESM4::RuntimeActorRagdoll& snapshot, const ESM::FormKey& base, std::string_view model)
    {
        mTaskScheduler->restoreAnimatedReferenceSnapshot(ptr, snapshot, base, model);
    }

    void PhysicsSystem::addActorRagdoll(const MWWorld::Ptr& ptr,
        const NifBullet::ActorRagdollDefinition& definition, float lengthScale,
        std::span<const btTransform> poses, int collisionGroup, int collisionMask,
        const NifBullet::RagdollInternalCollisionFilter* internalFilter)
    {
        auto prepared = prepareActorRagdoll(ptr, definition, lengthScale, poses, collisionGroup, collisionMask, internalFilter);
        if (!commitActorRagdoll(*prepared))
            throw std::invalid_argument("physical actor changed before admission");
    }

    void PhysicsSystem::removeActorRagdoll(const MWWorld::Ptr& ptr)
    {
        if (!mTaskScheduler->hasActorRagdoll(ptr))
            return;
        // Both registration changes wait for workers. Restore the capsule
        // before releasing the physical owner so a failed resume preserves it.
        if (const auto found = mActors.find(ptr.mRef); found != mActors.end())
            found->second->suspendCollision(false);
        mTaskScheduler->removeActorRagdoll(ptr);
    }

    NifBullet::ActorRagdollDefinition PhysicsSystem::actorRagdollDefinition(const MWWorld::Ptr& ptr)
    {
        return mTaskScheduler->actorRagdollDefinition(ptr);
    }

    NifBullet::RagdollWorldRegistration PhysicsSystem::captureActorRagdollWorldRegistrationSelection(
        const MWWorld::Ptr& ptr)
    {
        return mTaskScheduler->captureActorRagdollWorldRegistrationSelection(ptr);
    }

    void PhysicsSystem::setActorRagdollWorldRegistrationSelection(
        const MWWorld::Ptr& ptr, const NifBullet::RagdollWorldRegistration& selection)
    {
        mTaskScheduler->setActorRagdollWorldRegistrationSelection(ptr, selection);
    }

    std::vector<NifBullet::RagdollBodyState> PhysicsSystem::captureActorRagdoll(const MWWorld::Ptr& ptr)
    {
        return mTaskScheduler->captureActorRagdoll(ptr);
    }

    std::vector<NifBullet::RagdollNativePackedVelocityState>
    PhysicsSystem::captureActorRagdollNativePackedVelocities(const MWWorld::Ptr& ptr)
    {
        return mTaskScheduler->captureActorRagdollNativePackedVelocities(ptr);
    }

    void PhysicsSystem::restoreActorRagdollNativePackedVelocities(const MWWorld::Ptr& ptr,
        std::span<const NifBullet::RagdollNativePackedVelocityState> states)
    {
        mTaskScheduler->restoreActorRagdollNativePackedVelocities(ptr, states);
    }

    std::vector<std::uint32_t> PhysicsSystem::synchronizeActorRagdollWorldScenes(const MWWorld::Ptr& ptr,
        std::span<const NifBullet::RagdollNativeWorldSceneRequest> requests,
        const std::function<void(std::span<const std::uint32_t>)>& beforePublish)
    {
        return mTaskScheduler->synchronizeActorRagdollWorldScenes(ptr, requests, beforePublish);
    }

    ESM4::RuntimeActorRagdoll PhysicsSystem::captureActorRagdollSnapshot(
        const MWWorld::Ptr& ptr, const ESM::FormKey& base, std::string_view model)
    {
        return mTaskScheduler->captureActorRagdollSnapshot(ptr, base, model);
    }

    std::vector<MWWorld::Ptr> PhysicsSystem::actorRagdollOwners()
    {
        return mTaskScheduler->actorRagdollOwners();
    }

    NativeRagdollSnapshotGroup PhysicsSystem::captureActorRagdollSnapshots(
        std::span<const NativeRagdollSnapshotBinding> bindings)
    {
        return mTaskScheduler->captureActorRagdollSnapshots(bindings);
    }
    std::unique_ptr<PreparedNativeRagdollSnapshotRestore> PhysicsSystem::prepareActorRagdollSnapshots(
        const NativeRagdollSnapshotGroup& snapshot, std::span<const NativeRagdollSnapshotBinding> bindings)
    {
        return mTaskScheduler->prepareActorRagdollSnapshots(snapshot, bindings);
    }
    void PhysicsSystem::commitActorRagdollSnapshots(PreparedNativeRagdollSnapshotRestore& prepared)
    {
        mTaskScheduler->commitActorRagdollSnapshots(prepared);
    }

    void PhysicsSystem::restoreActorRagdollSnapshots(const NativeRagdollSnapshotGroup& snapshot,
        std::span<const NativeRagdollSnapshotBinding> bindings)
    {
        mTaskScheduler->restoreActorRagdollSnapshots(snapshot, bindings);
    }

    void PhysicsSystem::restoreActorRagdollSnapshot(const MWWorld::Ptr& ptr,
        const ESM4::RuntimeActorRagdoll& snapshot, const ESM::FormKey& base, std::string_view model)
    {
        mTaskScheduler->restoreActorRagdollSnapshot(ptr, snapshot, base, model);
    }

    std::vector<NifBullet::RagdollNativeMotionRequest> PhysicsSystem::captureActorRagdollNativeMotionModes(
        const MWWorld::Ptr& ptr)
    {
        return mTaskScheduler->captureActorRagdollNativeMotionModes(ptr);
    }

    void PhysicsSystem::setActorRagdollNativeMotionModes(const MWWorld::Ptr& ptr,
        std::span<const NifBullet::RagdollNativeMotionRequest> requests)
    {
        mTaskScheduler->setActorRagdollNativeMotionModes(ptr, requests);
    }

    void PhysicsSystem::synchronizeActorRagdollKeyframedPoses(const MWWorld::Ptr& ptr,
        std::span<const NifBullet::RagdollNativeScenePoseRequest> poses)
    {
        mTaskScheduler->synchronizeActorRagdollKeyframedPoses(ptr, poses);
    }

    std::vector<NifBullet::RagdollNativeBlendPublication> PhysicsSystem::updateActorRagdollBlends(
        const MWWorld::Ptr& ptr, std::span<const NifBullet::RagdollNativeBlendUpdate> updates,
        float preparedFrameSeconds, std::uint32_t rawUpdateSelector)
    {
        return mTaskScheduler->updateActorRagdollBlends(ptr, updates, preparedFrameSeconds, rawUpdateSelector);
    }

    std::vector<NifBullet::RagdollNativeGetUpNodeResult> PhysicsSystem::setupActorRagdollGetUpSnapshot(const MWWorld::Ptr& ptr,
        const ESM::FormKey& base, std::string_view model, const NifBullet::RagdollGetUpPlan& plan,
        const ESM4::PhysicalBlendDurationTables& durations, const ESM4::PhysicalBlendGainTable& gains,
        float startKey, const std::function<void(const ESM4::RuntimeActorRagdoll&)>& beforePublish)
    {
        return mTaskScheduler->setupActorRagdollGetUpSnapshot(
            ptr, base, model, plan, durations, gains, startKey, beforePublish);
    }

    std::vector<NifBullet::RagdollNativeGetUpNodeResult> PhysicsSystem::setupActorRagdollGetUp(const MWWorld::Ptr& ptr,
        const NifBullet::RagdollGetUpPlan& plan, const ESM4::PhysicalBlendDurationTables& durations,
        const ESM4::PhysicalBlendGainTable& gains, float startKey)
    {
        return mTaskScheduler->setupActorRagdollGetUp(ptr, plan, durations, gains, startKey);
    }

    std::vector<NifBullet::RagdollNativeKnockdownBlendDisposition> PhysicsSystem::prepareActorRagdollKnockdownBlends(
        const MWWorld::Ptr& ptr, std::span<const NifBullet::RagdollNativeKnockdownBlendRequest> requests)
    {
        return mTaskScheduler->prepareActorRagdollKnockdownBlends(ptr, requests);
    }

    std::vector<NifBullet::RagdollNativeKnockdownBlendDisposition> PhysicsSystem::prepareActorRagdollKnockdownControllerSetup(
        const MWWorld::Ptr& ptr, std::span<const NifBullet::RagdollNativeKnockdownControllerSetupRequest> requests,
        NifBullet::RagdollNativePassOutSettings settings)
    {
        return mTaskScheduler->prepareActorRagdollKnockdownControllerSetup(ptr, requests, settings);
    }

    void PhysicsSystem::prepareActorRagdollVelocityControllers(const MWWorld::Ptr& ptr, std::span<const NifBullet::RagdollNativeVelocitySetupRequest> requests)
    {
        mTaskScheduler->prepareActorRagdollVelocityControllers(ptr, requests);
    }

    std::vector<NifBullet::RagdollNativeHitBlendDisposition> PhysicsSystem::prepareActorRagdollHitBlends(const MWWorld::Ptr& ptr, std::span<const NifBullet::RagdollNativeHitBlendSetupRequest> requests)
    {
        return mTaskScheduler->prepareActorRagdollHitBlends(ptr, requests);
    }

    std::vector<NifBullet::RagdollNativeHitBlendDisposition> PhysicsSystem::prepareActorRagdollHitControllerSetup(
        const MWWorld::Ptr& ptr, std::span<const NifBullet::RagdollNativeHitBlendSetupRequest> blends,
        std::span<const NifBullet::RagdollNativeHitVelocitySetupRequest> velocities)
    {
        return mTaskScheduler->prepareActorRagdollHitControllerSetup(ptr, blends, velocities);
    }

    void PhysicsSystem::prepareActorRagdollHitVelocityControllers(const MWWorld::Ptr& ptr, std::span<const NifBullet::RagdollNativeHitVelocitySetupRequest> requests)
    {
        mTaskScheduler->prepareActorRagdollHitVelocityControllers(ptr, requests);
    }

    std::vector<NifBullet::RagdollNativeVelocityControllerState> PhysicsSystem::captureActorRagdollVelocityControllers(const MWWorld::Ptr& ptr)
    {
        return mTaskScheduler->captureActorRagdollVelocityControllers(ptr);
    }

    void PhysicsSystem::restoreActorRagdollVelocityControllers(const MWWorld::Ptr& ptr, std::span<const NifBullet::RagdollNativeVelocityControllerState> controllers)
    {
        mTaskScheduler->restoreActorRagdollVelocityControllers(ptr, controllers);
    }

    std::vector<NifBullet::RagdollNativeControllerReference> PhysicsSystem::captureActorRagdollControllerOrder(const MWWorld::Ptr& ptr, std::span<const std::uint32_t> nodeOrder)
    {
        return mTaskScheduler->captureActorRagdollControllerOrder(ptr, nodeOrder);
    }

    void PhysicsSystem::advanceActorRagdollPhysicalControllers(const MWWorld::Ptr& ptr, std::span<const NifBullet::RagdollNativeControllerReference> controllerOrder, float inputTime)
    {
        mTaskScheduler->advanceActorRagdollPhysicalControllers(ptr, controllerOrder, inputTime);
    }

    void PhysicsSystem::advanceActorRagdollPhysicalNodeControllers(
        const MWWorld::Ptr& ptr, std::uint32_t nodeRecord, float inputTime)
    {
        mTaskScheduler->advanceActorRagdollPhysicalNodeControllers(ptr, nodeRecord, inputTime);
    }

    std::optional<NifBullet::RagdollNativeBlendPublication> PhysicsSystem::updateActorRagdollBlendNode(
        const MWWorld::Ptr& ptr, std::uint32_t nodeRecord, const osg::Matrixf& animatedWorld,
        float preparedFrameSeconds, std::uint32_t rawUpdateSelector,
        const std::function<void(std::span<const NifBullet::RagdollNativeBlendPublication>)>& publishScene)
    {
        return mTaskScheduler->updateActorRagdollBlendNode(ptr, nodeRecord, animatedWorld,
            preparedFrameSeconds, rawUpdateSelector, publishScene);
    }

    std::optional<NifBullet::RagdollNativeBlendPublication> PhysicsSystem::updateActorRagdollBlendSceneNode(
        const MWWorld::Ptr& ptr, std::uint32_t nodeRecord, const osg::Matrixf& animatedWorld,
        float preparedFrameSeconds, std::uint32_t rawUpdateSelector,
        const std::function<void(std::span<const NifBullet::RagdollNativeBlendPublication>)>& publishScene)
    {
        return mTaskScheduler->updateActorRagdollBlendSceneNode(ptr, nodeRecord, animatedWorld,
            preparedFrameSeconds, rawUpdateSelector, publishScene);
    }

    void PhysicsSystem::applyActorRagdollNativeForces(const MWWorld::Ptr& ptr, std::span<const NifBullet::RagdollNativeForceRequest> requests)
    {
        mTaskScheduler->applyActorRagdollNativeForces(ptr, requests);
    }

    std::vector<NifBullet::RagdollNativeBlendControllerState> PhysicsSystem::captureActorRagdollBlendControllers(
        const MWWorld::Ptr& ptr)
    {
        return mTaskScheduler->captureActorRagdollBlendControllers(ptr);
    }

    std::vector<NifBullet::RagdollNativeBlendState> PhysicsSystem::captureActorRagdollBlendStates(const MWWorld::Ptr& ptr)
    {
        return mTaskScheduler->captureActorRagdollBlendStates(ptr);
    }

    ESM4::PhysicalBlendTimeCache PhysicsSystem::captureNativeBlendTimeCache()
    {
        return mTaskScheduler->captureNativeBlendTimeCache();
    }

    std::vector<NifBullet::RagdollNativeBlendPublication> PhysicsSystem::updateActorRagdollBlendControllers(
        const MWWorld::Ptr& ptr, std::span<const NifBullet::RagdollNativeBlendControllerTarget> targets,
        float inputTime, float preparedFrameSeconds, std::uint32_t rawUpdateSelector)
    {
        return mTaskScheduler->updateActorRagdollBlendControllers(ptr, targets, inputTime,
            preparedFrameSeconds, rawUpdateSelector);
    }

    std::vector<NifBullet::RagdollNativeBlendPublication> PhysicsSystem::updateActorRagdollBlendFrame(
        const MWWorld::Ptr& ptr, std::span<const NifBullet::RagdollBoneWorldPose> bones,
        std::span<const std::uint32_t> controllerOrder, float inputTime,
        float preparedFrameSeconds, std::uint32_t rawUpdateSelector,
        const std::function<void(std::span<const NifBullet::RagdollNativeBlendPublication>)>& publishScene)
    {
        return mTaskScheduler->updateActorRagdollBlendFrame(ptr, bones, controllerOrder, inputTime,
            preparedFrameSeconds, rawUpdateSelector, publishScene);
    }

    std::vector<NifBullet::RagdollNativeBlendPublication> PhysicsSystem::updateActorRagdollPhysicalFrame(
        const MWWorld::Ptr& ptr, std::span<const NifBullet::RagdollBoneWorldPose> bones,
        std::span<const NifBullet::RagdollNativeControllerReference> controllerOrder, float inputTime,
        float preparedFrameSeconds, std::uint32_t rawUpdateSelector,
        const std::function<void(std::span<const NifBullet::RagdollNativeBlendPublication>)>& publishScene)
    {
        return mTaskScheduler->updateActorRagdollPhysicalFrame(ptr, bones, controllerOrder, inputTime,
            preparedFrameSeconds, rawUpdateSelector, publishScene);
    }

    void PhysicsSystem::driveActorRagdollPoseVelocities(const MWWorld::Ptr& ptr,
        std::span<const NifBullet::RagdollNativeVelocityDrive> drives, float inverseFrameSeconds)
    {
        mTaskScheduler->driveActorRagdollPoseVelocities(ptr, drives, inverseFrameSeconds);
    }

    void PhysicsSystem::applyActorRagdollImpulse(const MWWorld::Ptr& ptr, std::size_t body,
        const btVector3& impulse, const btVector3& worldPoint)
    {
        mTaskScheduler->applyActorRagdollImpulse(ptr, body, impulse, worldPoint);
    }
}
