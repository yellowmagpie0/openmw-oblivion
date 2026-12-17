#include <components/nif/tes4layers.hpp>
#include "scheduledobject.hpp"
#include "scheduledbody.hpp"

#include "actor.hpp"
#include "contacttestwrapper.h"
#include "object.hpp"
#include "schedulerlock.hpp"

#include "../mwworld/class.hpp"

#include <components/misc/convert.hpp>
#include <components/resource/bulletshape.hpp>

#include <BulletCollision/CollisionShapes/btCompoundShape.h>
#include <BulletCollision/NarrowPhaseCollision/btPersistentManifold.h>
#include <BulletDynamics/Dynamics/btDynamicsWorld.h>

namespace MWPhysics
{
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
                const auto layer = Nif::Tes4Layer::index(definition.mInfoFilter.mLayer);
                if (definition.mFixed || !Nif::Tes4Layer::trapVolume(layer)) continue;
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
}
