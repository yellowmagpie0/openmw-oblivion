#include "oblivionragdoll.hpp"

#include <apps/openmw/mwphysics/scheduledbody.hpp>
#include <apps/openmw/mwphysics/scheduledobject.hpp>
#include <apps/openmw/mwphysics/schedulerlock.hpp>
#include <apps/openmw/mwphysics/object.hpp>
#include <components/esm4/physicalframe.hpp>
#include <components/nifbullet/nativedynamicsworld.hpp>

#include <algorithm>
#include <stdexcept>

namespace MWPhysics
{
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

    std::vector<MWWorld::Ptr> PhysicsTaskScheduler::animatedReferenceOwners()
    {
        {
            MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
            if (mAnimatedReferenceBodies.empty()) return {};
        }
        waitForWorkers();
        MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
        std::vector<MWWorld::Ptr> result;
        for (const auto& [_, reference] : mAnimatedReferenceBodies) result.push_back(reference->getPtr());
        return result;
    }

    std::vector<AnimatedReferenceContactStep> PhysicsTaskScheduler::takeAnimatedReferenceContacts(bool keepEmptySteps)
    {
        if (!keepEmptySteps)
        {
            {
                MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
                if (mAnimatedReferenceBodies.empty() && mTrapPhantoms.empty() && mAnimatedReferenceContacts.empty())
                    return {};
            }
            MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
            // With neither a contact producer nor a latch to clear, the
            // workers can only add empty steps. Keep any queued real contacts.
            if (mAnimatedReferenceBodies.empty() && mTrapPhantoms.empty()
                && std::ranges::all_of(mAnimatedReferenceContacts, [](const auto& step) { return step.mContacts.empty(); }))
            {
                mAnimatedReferenceContacts.clear();
                return {};
            }
        }
        waitForWorkers();
        MaybeExclusiveLock lock(mCollisionWorldMutex, mLockingPolicy);
        return std::exchange(mAnimatedReferenceContacts, {});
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
        // Resolve translation and rotation independently of scale.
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
        {
            MaybeSharedLock lock(mCollisionWorldMutex, mLockingPolicy);
            if (mLooseObjects.empty()) return {};
        }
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
        // Compose the root from its previous local transform.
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
}
