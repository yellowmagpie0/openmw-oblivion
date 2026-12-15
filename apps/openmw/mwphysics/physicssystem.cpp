#include "physicssystem.hpp"
#include "actorplacement.hpp"
#include <components/nifbullet/ragdollbonepose.hpp>
#include <components/esm4/physicalframe.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <memory>
#include <vector>

#include <osg/Group>
#include <osg/Stats>
#include <osg/Timer>

#include <BulletCollision/BroadphaseCollision/btDbvtBroadphase.h>
#include <BulletCollision/CollisionDispatch/btCollisionObject.h>
#include <BulletCollision/CollisionDispatch/btCollisionWorld.h>
#include <BulletCollision/CollisionDispatch/btDefaultCollisionConfiguration.h>
#include <BulletCollision/CollisionShapes/btCompoundShape.h>
#include <BulletCollision/CollisionShapes/btConeShape.h>
#include <BulletCollision/CollisionShapes/btSphereShape.h>
#include <BulletCollision/CollisionShapes/btStaticPlaneShape.h>

#include <BulletDynamics/ConstraintSolver/btSequentialImpulseConstraintSolver.h>
#include <components/nifbullet/nativedynamicsworld.hpp>
#include <components/nifbullet/nativecollisiondispatcher.hpp>

#include <LinearMath/btQuickprof.h>
#include <LinearMath/btVector3.h>

#include <components/debug/debuglog.hpp>
#include <components/esm3/loadgmst.hpp>
#include <components/esm3/loadmgef.hpp>
#include <components/misc/convert.hpp>
#include <components/misc/resourcehelpers.hpp>
#include <components/misc/strings/conversion.hpp>
#include <components/resource/bulletshapemanager.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/settings/values.hpp>

#include "../mwbase/environment.hpp"
#include "../mwbase/inputmanager.hpp"
#include "../mwbase/world.hpp"

#include "../mwmechanics/actorutil.hpp"
#include "../mwmechanics/creaturestats.hpp"
#include "../mwmechanics/movement.hpp"
#include "../mwmechanics/npcstats.hpp"
#include "../mwmechanics/oblivioncombat.hpp"

#include "../mwworld/cellstore.hpp"
#include "../mwworld/esmstore.hpp"
#include "../mwworld/player.hpp"
#include "../mwworld/worldimp.hpp"

#include "../mwrender/bulletdebugdraw.hpp"

#include "../mwworld/class.hpp"

#include "actor.hpp"
#include "collisiontype.hpp"

#include "closestnotmerayresultcallback.hpp"
#include "contacttestresultcallback.hpp"
#include "hasspherecollisioncallback.hpp"
#include "heightfield.hpp"
#include "movementsolver.hpp"
#include "mtphysics.hpp"
#include "object.hpp"
#include "oblivionragdoll.hpp"
#include "projectile.hpp"

namespace
{
    bool animateCollisionWithRiders(MWPhysics::Object& object, const MWPhysics::ActorMap& actors)
    {
        const auto platform = object.getPtr();
        if (platform.getType() != ESM::REC_ACTI4 || !object.isAnimated())
            return object.animateCollisionShapes();
        auto* collision = object.getCollisionObject();
        if (!collision->getCollisionShape()->isCompound())
            return object.animateCollisionShapes();
        const auto* compound = static_cast<const btCompoundShape*>(collision->getCollisionShape());
        const auto& world = collision->getWorldTransform();
        struct Rider
        {
            MWPhysics::Actor* mActor;
            int mChild;
            btVector3 mLocalContact;
            btVector3 mOldContact;
        };
        std::vector<Rider> riders;
        for (const auto& [_, actor] : actors)
        {
            if (!actor->getOnGround() || actor->isMovementSuspended() || actor->getStandingOnPtr() != platform)
                continue;
            // The frame, gates and floor can all belong to the same reference.
            // Follow only the child supporting the actor before this pose change.
            const auto foot = Misc::Convert::toBullet(osg::Vec3f(actor->getPosition()));
            const btVector3 probe(0, 0, 8);
            const btTransform from(btQuaternion::getIdentity(), foot + probe);
            const btTransform to(btQuaternion::getIdentity(), foot - probe);
            btCollisionWorld::ClosestRayResultCallback hit(from.getOrigin(), to.getOrigin());
            int support = -1;
            for (int i = 0; i < compound->getNumChildShapes(); ++i)
            {
                const auto previous = hit.m_closestHitFraction;
                btCollisionWorld::rayTestSingle(from, to, collision, compound->getChildShape(i),
                    world * compound->getChildTransform(i), hit);
                if (hit.m_closestHitFraction < previous)
                    support = i;
            }
            if (support >= 0 && hit.m_hitNormalWorld.z() > 0.7f)
            {
                const auto before = world * compound->getChildTransform(support);
                riders.push_back({actor.get(), support, before.invXform(hit.m_hitPointWorld), hit.m_hitPointWorld});
            }
        }
        if (!object.animateCollisionShapes())
            return false;
        for (const auto& rider : riders)
        {
            const auto after = world * compound->getChildTransform(rider.mChild);
            const auto delta = after * rider.mLocalContact - rider.mOldContact;
            // Ground tracing already follows descending surfaces. Lift the capsule
            // before the next ground probe so a rising floor cannot pass through it.
            if (delta.z() > 0.001f && delta.x() * delta.x() + delta.y() * delta.y() < 0.01f)
                rider.mActor->adjustPosition(osg::Vec3f(0, 0, delta.z()));
        }
        return true;
    }

    void handleJump(const MWWorld::Ptr& ptr, bool groundedTakeoff)
    {
        if (!ptr.getClass().isActor())
            return;
        if (ptr.getClass().getMovementSettings(ptr).mPosition[2] == 0)
            return;
        const bool isPlayer = (ptr == MWMechanics::getPlayer());
        // Advance acrobatics and set flag for GetPCJumping
        if (isPlayer)
        {
            ptr.getClass().skillUsageSucceeded(ptr, ESM::Skill::Acrobatics, ESM::Skill::Acrobatics_Jump);
            MWBase::Environment::get().getWorld()->getPlayer().setJumping(true);
        }

        const float verticalImpulse = ptr.getClass().getMovementSettings(ptr).mPosition[2];
        float fatigueBefore = 0.f;
        float fatigueAfter = 0.f;
        // Decrease fatigue
        if (!isPlayer || !MWBase::Environment::get().getWorld()->getGodModeState())
        {
            const auto& stats = ptr.getClass().getCreatureStats(ptr);
            if (stats.getFatigue().isNativeProjection())
            {
                fatigueBefore = stats.getFatigue().getCurrent();
                if (!MWBase::Environment::get().getWorld()->spendOblivionJumpFatigue(ptr))
                    throw std::logic_error("native jump fatigue has no owning world authority");
                fatigueAfter = stats.getFatigue().getCurrent();
            }
            else
            {
                const MWWorld::Store<ESM::GameSetting>& gmst
                    = MWBase::Environment::get().getESMStore()->get<ESM::GameSetting>();
                const float fFatigueJumpBase = gmst.find("fFatigueJumpBase")->mValue.getFloat();
                const float fFatigueJumpMult = gmst.find("fFatigueJumpMult")->mValue.getFloat();
                const float normalizedEncumbrance = std::min(1.f, ptr.getClass().getNormalizedEncumbrance(ptr));
                const float fatigueDecrease = fFatigueJumpBase + normalizedEncumbrance * fFatigueJumpMult;
                MWMechanics::DynamicStat<float> fatigue = ptr.getClass().getCreatureStats(ptr).getFatigue();
                fatigueBefore = fatigue.getCurrent();
                fatigue.setCurrent(fatigue.getCurrent() - fatigueDecrease);
                fatigueAfter = fatigue.getCurrent();
                ptr.getClass().getCreatureStats(ptr).setFatigue(fatigue);
            }
        }
        if (isPlayer
            && MWBase::Environment::get().getWorld()->getGameProfile() == ESM::GameProfile::Oblivion)
        {
            MWBase::World* world = MWBase::Environment::get().getWorld();
            auto* native = dynamic_cast<MWWorld::World*>(world);
            const auto* combat = native ? native->getOblivionCombatService() : nullptr;
            const auto* life = combat ? combat->findActorLife(ESM::FormKey::dynamic("player", 1)) : nullptr;
            if (groundedTakeoff && life && life->mPhase == ESM4::ActorLifePhase::Alive)
            {
                // The physics jump and its native fatigue debit are admitted.
                // A queued or rejected jump request does not reach this point.
                native->useOblivionPlayerSkill(26, 0);
                Log(Debug::Info) << "M16 Acrobatics jump use: experience="
                    << ptr.getClass().getNpcStats(ptr).getSkill(ESM::Skill::Acrobatics).getProgress();
            }
            const char* inputSource
                = MWBase::Environment::get().getInputManager()->joystickLastUsed() ? "gamepad" : "keyboard-mouse";
            Log(Debug::Info) << "M12 player movement: mode=jump input=" << inputSource
                             << " vertical=" << verticalImpulse << " fatigue=" << fatigueBefore << "->"
                             << fatigueAfter << " encumbrance=" << ptr.getClass().getEncumbrance(ptr)
                             << " capacity=" << ptr.getClass().getCapacity(ptr);
        }
        ptr.getClass().getMovementSettings(ptr).mPosition[2] = 0;
    }

}

namespace MWPhysics
{
    PhysicsSystem::PhysicsSystem(Resource::ResourceSystem* resourceSystem, osg::ref_ptr<osg::Group> parentNode,
        ESM::GameProfile profile)
        : mPhysicsDt(1.f / 60.f)
        // The Oblivion shrine stairs include walkable faces above the TES3 limit.
        , mMinimumSlopeNormalZ(
              std::cos(osg::DegreesToRadians(profile == ESM::GameProfile::Oblivion ? 50.f : Constants::sMaxSlope)))
        , mShapeManager(std::make_unique<Resource::BulletShapeManager>(resourceSystem->getVFS(),
              resourceSystem->getSceneManager(), resourceSystem->getNifFileManager(),
              Settings::cells().mCacheExpiryDelay))
        , mResourceSystem(resourceSystem)
        , mDebugDrawEnabled(false)
        , mTimeAccum(0.0f)
        , mProjectileId(0)
        , mWaterHeight(0)
        , mWaterEnabled(false)
        , mParentNode(std::move(parentNode))
    {
        if (std::getenv("OPENMW_TRACE_PLAYER_OBSTACLES"))
            Log(Debug::Info) << "Character grounding profile: " << ESM::toString(profile)
                             << " minimum_slope_normal_z=" << mMinimumSlopeNormalZ;
        mResourceSystem->addResourceManager(mShapeManager.get());

        mCollisionConfiguration = std::make_unique<btDefaultCollisionConfiguration>();
        mDispatcher = std::make_unique<NifBullet::NativeCollisionDispatcher>(mCollisionConfiguration.get());
        mBroadphase = std::make_unique<btDbvtBroadphase>();

        mConstraintSolver = std::make_unique<btSequentialImpulseConstraintSolver>();
        auto dynamicsWorld = std::make_unique<NifBullet::NativeDynamicsWorld>(mDispatcher.get(), mBroadphase.get(),
            mConstraintSolver.get(), mCollisionConfiguration.get());
        // Native owner gravity is a separate policy; do not inherit Bullet's default.
        dynamicsWorld->setGravity(btVector3(0, 0, 0));
        mCollisionWorld = std::move(dynamicsWorld);

        // Don't update AABBs of all objects every frame. Most objects in MW are static, so we don't need this.
        // Should a "static" object ever be moved, we have to update its AABB manually using
        // DynamicsWorld::updateSingleAabb.
        mCollisionWorld->setForceUpdateAllAabbs(false);

        // Check if a user decided to override a physics system FPS
        if (const char* env = getenv("OPENMW_PHYSICS_FPS"))
        {
            if (const auto physFramerate = Misc::StringUtils::toNumeric<float>(env);
                physFramerate.has_value() && *physFramerate > 0)
            {
                mPhysicsDt = 1.f / *physFramerate;
                Log(Debug::Warning) << "Warning: using custom physics framerate (" << *physFramerate << " FPS).";
            }
        }

        mDebugDrawer = std::make_unique<MWRender::DebugDrawer>(mParentNode, mCollisionWorld.get(), mDebugDrawEnabled);
        mTaskScheduler = std::make_unique<PhysicsTaskScheduler>(mPhysicsDt, mCollisionWorld.get(), mDebugDrawer.get());
    }

    PhysicsSystem::~PhysicsSystem()
    {
        mResourceSystem->removeResourceManager(mShapeManager.get());

        if (mWaterCollisionObject)
            mTaskScheduler->removeCollisionObject(mWaterCollisionObject.get());

        mTaskScheduler->releaseSharedStates();
        mHeightFields.clear();
        mObjects.clear();
        mTriggers.clear();
        mActors.clear();
        mProjectiles.clear();
    }

    Resource::BulletShapeManager* PhysicsSystem::getShapeManager()
    {
        return mShapeManager.get();
    }

    bool PhysicsSystem::toggleDebugRendering()
    {
        mDebugDrawEnabled = !mDebugDrawEnabled;

        mCollisionWorld->setDebugDrawer(mDebugDrawEnabled ? mDebugDrawer.get() : nullptr);
        mDebugDrawer->setDebugMode(mDebugDrawEnabled);
        return mDebugDrawEnabled;
    }

    void PhysicsSystem::markAsNonSolid(const MWWorld::ConstPtr& ptr)
    {
        ObjectMap::iterator found = mObjects.find(ptr.mRef);
        if (found == mObjects.end())
            return;

        found->second->setSolid(false);
    }

    bool PhysicsSystem::isOnSolidGround(const MWWorld::Ptr& actor) const
    {
        const Actor* physactor = getActor(actor);
        if (!physactor || !physactor->getOnGround() || !physactor->getCollisionMode())
            return false;

        const auto obj = physactor->getStandingOnPtr();
        if (obj.isEmpty())
            return true; // assume standing on terrain (which is a non-object, so not collision tracked)

        ObjectMap::const_iterator foundObj = mObjects.find(obj.mRef);
        if (foundObj == mObjects.end())
            return false;

        if (!foundObj->second->isSolid())
            return false;

        return true;
    }

    RayCastingResult PhysicsSystem::castRay(const osg::Vec3f& from, const osg::Vec3f& to,
        const std::vector<MWWorld::ConstPtr>& ignore, const std::vector<MWWorld::Ptr>& targets, int mask,
        int group) const
    {
        if (from == to)
        {
            RayCastingResult result;
            result.mHit = false;
            return result;
        }
        btVector3 btFrom = Misc::Convert::toBullet(from);
        btVector3 btTo = Misc::Convert::toBullet(to);

        std::vector<const btCollisionObject*> ignoreList;
        std::vector<const btCollisionObject*> targetCollisionObjects;

        for (const auto& ptr : ignore)
        {
            if (!ptr.isEmpty())
            {
                const Actor* actor = getActor(ptr);
                if (actor)
                    ignoreList.push_back(actor->getCollisionObject());
                else
                {
                    const Object* object = getObject(ptr);
                    if (object)
                        ignoreList.push_back(object->getCollisionObject());
                    else if (auto* loose = mTaskScheduler->looseObjectCollisionObject(ptr))
                        ignoreList.push_back(loose);
                }
            }
        }

        if (!targets.empty())
        {
            for (const MWWorld::Ptr& target : targets)
            {
                const Actor* actor = getActor(target);
                if (actor)
                    targetCollisionObjects.push_back(actor->getCollisionObject());
            }
        }

        ClosestNotMeRayResultCallback resultCallback(ignoreList, targetCollisionObjects, btFrom, btTo);
        resultCallback.m_collisionFilterGroup = group;
        resultCallback.m_collisionFilterMask = mask;

        mTaskScheduler->rayTest(btFrom, btTo, resultCallback);

        RayCastingResult result;
        result.mHit = resultCallback.hasHit();
        if (resultCallback.hasHit())
        {
            result.mHitPos = Misc::Convert::toOsg(resultCallback.m_hitPointWorld);
            result.mHitNormal = Misc::Convert::toOsg(resultCallback.m_hitNormalWorld);
            if (PtrHolder* ptrHolder = static_cast<PtrHolder*>(resultCallback.m_collisionObject->getUserPointer()))
                result.mHitObject = ptrHolder->getPtr();
        }
        return result;
    }

    RayCastingResult PhysicsSystem::castSphere(
        const osg::Vec3f& from, const osg::Vec3f& to, float radius, int mask, int group) const
    {
        btCollisionWorld::ClosestConvexResultCallback callback(
            Misc::Convert::toBullet(from), Misc::Convert::toBullet(to));
        callback.m_collisionFilterGroup = group;
        callback.m_collisionFilterMask = mask;

        btSphereShape shape(radius);
        const btQuaternion btrot = btQuaternion::getIdentity();

        mTaskScheduler->convexSweepTest(&shape, btTransform(btrot, Misc::Convert::toBullet(from)),
            btTransform(btrot, Misc::Convert::toBullet(to)), callback);

        RayCastingResult result;
        result.mHit = callback.hasHit();
        if (result.mHit)
        {
            result.mHitPos = Misc::Convert::toOsg(callback.m_hitPointWorld);
            result.mHitNormal = Misc::Convert::toOsg(callback.m_hitNormalWorld);
            if (auto* ptrHolder = static_cast<PtrHolder*>(callback.m_hitCollisionObject->getUserPointer()))
                result.mHitObject = ptrHolder->getPtr();
        }
        return result;
    }

    bool PhysicsSystem::getLineOfSight(const MWWorld::ConstPtr& actor1, const MWWorld::ConstPtr& actor2) const
    {
        if (actor1 == actor2)
            return true;

        const auto it1 = mActors.find(actor1.mRef);
        const auto it2 = mActors.find(actor2.mRef);
        if (it1 == mActors.end() || it2 == mActors.end())
            return false;

        return mTaskScheduler->getLineOfSight(it1->second, it2->second);
    }

    bool PhysicsSystem::isOnGround(const MWWorld::Ptr& actor)
    {
        Actor* physactor = getActor(actor);
        return physactor && physactor->getOnGround() && physactor->getCollisionMode();
    }

    bool PhysicsSystem::canMoveToWaterSurface(const MWWorld::ConstPtr& actor, const float waterlevel)
    {
        const auto* physactor = getActor(actor);
        return physactor && physactor->canMoveToWaterSurface(waterlevel, mCollisionWorld.get());
    }

    osg::Vec3f PhysicsSystem::getHalfExtents(const MWWorld::ConstPtr& actor) const
    {
        const Actor* physactor = getActor(actor);
        if (physactor)
            return physactor->getHalfExtents();
        else
            return osg::Vec3f();
    }

    osg::Vec3f PhysicsSystem::getOriginalHalfExtents(const MWWorld::ConstPtr& actor) const
    {
        if (const Actor* physactor = getActor(actor))
            return physactor->getOriginalHalfExtents();
        else
            return osg::Vec3f();
    }

    osg::Vec3f PhysicsSystem::getRenderingHalfExtents(const MWWorld::ConstPtr& actor) const
    {
        const Actor* physactor = getActor(actor);
        if (physactor)
            return physactor->getRenderingHalfExtents();
        else
            return osg::Vec3f();
    }

    osg::BoundingBox PhysicsSystem::getBoundingBox(const MWWorld::ConstPtr& object) const
    {
        const Object* physobject = getObject(object);
        if (!physobject)
            return osg::BoundingBox();
        btVector3 min, max;
        mTaskScheduler->getAabb(physobject->getCollisionObject(), min, max);
        return osg::BoundingBox(Misc::Convert::toOsg(min), Misc::Convert::toOsg(max));
    }

    osg::Vec3f PhysicsSystem::getCollisionObjectPosition(const MWWorld::ConstPtr& actor) const
    {
        const Actor* physactor = getActor(actor);
        if (physactor)
            return physactor->getCollisionObjectPosition();
        else
            return osg::Vec3f();
    }

    std::vector<ContactPoint> PhysicsSystem::getCollisionsPoints(
        const MWWorld::ConstPtr& ptr, int collisionGroup, int collisionMask) const
    {
        btCollisionObject* me = nullptr;

        auto found = mObjects.find(ptr.mRef);
        if (found != mObjects.end())
            me = found->second->getCollisionObject();
        else
            return {};

        ContactTestResultCallback resultCallback(me);
        resultCallback.m_collisionFilterGroup = collisionGroup;
        resultCallback.m_collisionFilterMask = collisionMask;
        mTaskScheduler->contactTest(me, resultCallback);
        return resultCallback.mResult;
    }

    std::vector<MWWorld::Ptr> PhysicsSystem::getCollisions(
        const MWWorld::ConstPtr& ptr, int collisionGroup, int collisionMask) const
    {
        std::vector<MWWorld::Ptr> actors;
        for (auto& [actor, point, normal] : getCollisionsPoints(ptr, collisionGroup, collisionMask))
            actors.emplace_back(actor);
        return actors;
    }

    std::vector<MWWorld::Ptr> PhysicsSystem::getTriggerActors(const MWWorld::ConstPtr& ptr) const
    {
        const auto found = mTriggers.find(ptr.mRef);
        if (found == mTriggers.end())
            return {};
        // Apply queued script-side transform changes before an overlap query.
        mTaskScheduler->updateSingleAabb(found->second, true);
        btCollisionObject* volume = found->second->getCollisionObject();
        ContactTestResultCallback callback(volume, true);
        callback.m_collisionFilterGroup = CollisionType_World;
        callback.m_collisionFilterMask = CollisionType_Actor;
        mTaskScheduler->contactTest(volume, callback);
        std::vector<MWWorld::Ptr> result;
        for (const auto& contact : callback.mResult)
            if (std::find(result.begin(), result.end(), contact.mObject) == result.end())
                result.push_back(contact.mObject);
        return result;
    }

    osg::Vec3f PhysicsSystem::traceDown(const MWWorld::Ptr& ptr, const osg::Vec3f& position, float maxHeight)
    {
        ActorMap::iterator found = mActors.find(ptr.mRef);
        if (found == mActors.end())
            return ptr.getRefData().getPosition().asVec3();
        return MovementSolver::traceDown(
            ptr, position, found->second.get(), mCollisionWorld.get(), maxHeight, mMinimumSlopeNormalZ);
    }

    void PhysicsSystem::addHeightField(
        const float* heights, int x, int y, int size, int verts, float minH, float maxH, const osg::Object* holdObject)
    {
        mHeightFields[std::make_pair(x, y)]
            = std::make_unique<HeightField>(heights, x, y, size, verts, minH, maxH, holdObject, mTaskScheduler.get());
    }

    void PhysicsSystem::removeHeightField(int x, int y)
    {
        HeightFieldMap::iterator heightfield = mHeightFields.find(std::make_pair(x, y));
        if (heightfield != mHeightFields.end())
            mHeightFields.erase(heightfield);
    }

    const HeightField* PhysicsSystem::getHeightField(int x, int y) const
    {
        const auto heightField = mHeightFields.find(std::make_pair(x, y));
        if (heightField == mHeightFields.end())
            return nullptr;
        return heightField->second.get();
    }

    void PhysicsSystem::addObject(
        const MWWorld::Ptr& ptr, VFS::Path::NormalizedView mesh, osg::Quat rotation, int collisionType,
        bool respectVisualCollisionType)
    {
        if (mTaskScheduler->hasLooseObject(ptr) || mTaskScheduler->hasAnimatedReferenceBodies(ptr))
            throw std::invalid_argument("reference already has independently owned physics");
        if (ptr.mRef->mData.mPhysicsPostponed)
            return;

        const VFS::Path::Normalized animationMesh = ptr.getClass().useAnim()
            ? Misc::ResourceHelpers::correctActorModelPath(mesh, mResourceSystem->getVFS())
            : VFS::Path::Normalized(mesh);
        osg::ref_ptr<Resource::BulletShapeInstance> shapeInstance = mShapeManager->getInstance(animationMesh);
        if (!shapeInstance)
            return;

        if (shapeInstance->mTriggerCollisionShape)
        {
            assert(!mTriggers.contains(ptr.mRef));
            auto triggerShape = Resource::makeInstance(shapeInstance->getSource());
            triggerShape->mCollisionShape = std::move(triggerShape->mTriggerCollisionShape);
            triggerShape->mAnimatedShapes = std::move(triggerShape->mAnimatedTriggerShapes);
            triggerShape->mAvoidCollisionShape.reset();
            auto trigger = std::make_shared<Object>(ptr, triggerShape, rotation, 0, mTaskScheduler.get(), true);
            mTriggers.emplace(ptr.mRef, std::move(trigger));
            shapeInstance->mTriggerCollisionShape.reset();
            shapeInstance->mAnimatedTriggerShapes.clear();
            shapeInstance->mTriggerBodies.clear();
        }
        if (!shapeInstance->mCollisionShape)
            return;

        assert(!getObject(ptr));

        // Override collision type based on shape content.
        switch (respectVisualCollisionType ? shapeInstance->mVisualCollisionType
                                          : Resource::VisualCollisionType::None)
        {
            case Resource::VisualCollisionType::None:
                break;
            case Resource::VisualCollisionType::Default:
                collisionType = CollisionType_VisualOnly;
                break;
            case Resource::VisualCollisionType::Camera:
                collisionType = CollisionType_CameraOnly;
                break;
        }

        auto obj = std::make_shared<Object>(ptr, shapeInstance, rotation, collisionType, mTaskScheduler.get());
        mObjects.emplace(ptr.mRef, obj);

        if (obj->isAnimated())
            mAnimatedObjects.emplace(obj.get(), false);
    }

    struct PhysicsSystem::PreparedObjectRemoval::Data
    {
        PhysicsSystem& mOwner;
        MWWorld::Ptr mPtr;
        int mCount;
        std::shared_ptr<Object> mObject;
        std::unique_ptr<PhysicsTaskScheduler::PreparedObjectRemoval> mScheduler;
        bool mCommitted = false;

        Data(PhysicsSystem& owner, const MWWorld::Ptr& ptr)
            : mOwner(owner), mPtr(ptr), mCount(ptr.getCellRef().getCount()) {}
    };

    PhysicsSystem::PreparedObjectRemoval::PreparedObjectRemoval(std::unique_ptr<Data> data)
        : mData(std::move(data)) {}
    PhysicsSystem::PreparedObjectRemoval::~PreparedObjectRemoval() = default;

    bool PhysicsSystem::PreparedObjectRemoval::isValid() const
    {
        const auto& data = *mData;
        if (data.mCommitted || data.mOwner.mActors.contains(data.mPtr.mRef)
            || data.mOwner.mTriggers.contains(data.mPtr.mRef) || !data.mScheduler->isValid())
            return false;
        const auto object = data.mOwner.mObjects.find(data.mPtr.mRef);
        if (data.mObject ? object == data.mOwner.mObjects.end() || object->second != data.mObject
                        : object != data.mOwner.mObjects.end())
            return false;
        return data.mPtr.getCellRef().getCount() == data.mCount
            && (!data.mObject || data.mObject->mCollisionRegistered);
    }

    bool PhysicsSystem::PreparedObjectRemoval::commit()
    {
        if (!isValid())
            return false;
        auto& data = *mData;
        // The scheduler lock is already held and its snapshot is valid.
        for (auto* object : data.mScheduler->collisionObjects())
            data.mOwner.clearIgnoredCollisionPairs(object);
        if (!data.mScheduler->commit())
            return false;
        if (data.mObject)
        {
            data.mObject->mCollisionRegistered = false;
            data.mOwner.mAnimatedObjects.erase(data.mObject.get());
            data.mOwner.mObjects.erase(data.mPtr.mRef);
        }
        data.mCommitted = true;
        return true;
    }

    std::unique_ptr<PhysicsSystem::PreparedObjectRemoval> PhysicsSystem::prepareObjectRemoval(const MWWorld::Ptr& ptr)
    {
        if (ptr.isEmpty() || !ptr.isInCell() || ptr.getClass().isActor() || ptr.getClass().useAnim()
            || ptr.getContainerStore() || ptr.getCellRef().getCount() <= 0
            || mActors.contains(ptr.mRef) || mTriggers.contains(ptr.mRef))
            throw std::invalid_argument("prepared physics removal requires a live world item");
        auto data = std::make_unique<PreparedObjectRemoval::Data>(*this, ptr);
        const auto object = mObjects.find(ptr.mRef);
        if (object != mObjects.end())
            data->mObject = object->second;
        data->mScheduler = mTaskScheduler->prepareObjectRemoval(ptr,
            data->mObject ? data->mObject->getCollisionObject() : nullptr);
        return std::unique_ptr<PreparedObjectRemoval>(new PreparedObjectRemoval(std::move(data)));
    }

    void PhysicsSystem::remove(const MWWorld::Ptr& ptr)
    {
        mTaskScheduler->removeActorRagdoll(ptr);
        mTaskScheduler->removeAnimatedReferenceBodies(ptr);
        removeLooseObject(ptr);
        mTriggers.erase(ptr.mRef);
        if (auto foundObject = mObjects.find(ptr.mRef); foundObject != mObjects.end())
        {
            mAnimatedObjects.erase(foundObject->second.get());
            clearIgnoredCollisionPairs(foundObject->second->getCollisionObject());
            mObjects.erase(foundObject);
        }
        else if (auto foundActor = mActors.find(ptr.mRef); foundActor != mActors.end())
        {
            clearIgnoredCollisionPairs(foundActor->second->getCollisionObject());
            mActors.erase(foundActor);
        }
    }

    void PhysicsSystem::removeProjectile(const int projectileId)
    {
        ProjectileMap::iterator foundProjectile = mProjectiles.find(projectileId);
        if (foundProjectile != mProjectiles.end())
            mProjectiles.erase(foundProjectile);
    }

    void PhysicsSystem::updatePtr(const MWWorld::Ptr& old, const MWWorld::Ptr& updated)
    {
        const bool animatedReference = mTaskScheduler->hasAnimatedReferenceBodies(old);
        if ((mTaskScheduler->hasLooseObject(old) || animatedReference) &&
            (mObjects.contains(updated.mRef) || mActors.contains(updated.mRef)
                || (mTriggers.contains(updated.mRef) && !(animatedReference && old.mRef == updated.mRef))))
            throw std::invalid_argument("updated loose physics reference has static or actor collision");
        const bool hasActor = mActors.contains(old.mRef);
        if (hasActor && updated.isEmpty())
            throw std::invalid_argument("empty updated movement actor owner");
        const bool moveActor = hasActor && old.mRef != updated.mRef;
        if (moveActor)
        {
            if (mObjects.contains(updated.mRef) || mTriggers.contains(updated.mRef)
                || !mActors.try_emplace(updated.mRef).second)
                throw std::invalid_argument("duplicate updated movement actor owner");
        }
        const bool moveTrigger = animatedReference && old.mRef != updated.mRef && mTriggers.contains(old.mRef);
        if (moveTrigger)
            mTriggers.try_emplace(updated.mRef);
        try
        {
            // Allocate the capsule destination before moving physical ownership.
            // A failed scheduler rebind rolls back the empty destination slot.
            mTaskScheduler->updateActorRagdollPtr(old, updated);
            mTaskScheduler->updateLooseObjectPtr(old, updated);
            mTaskScheduler->updateAnimatedReferencePtr(old, updated);
        }
        catch (...)
        {
            if (moveActor)
                mActors.erase(updated.mRef);
            if (moveTrigger)
                mTriggers.erase(updated.mRef);
            throw;
        }
        if (moveActor)
        {
            auto actor = std::move(mActors.at(old.mRef));
            mActors.erase(old.mRef);
            mActors.at(updated.mRef) = std::move(actor);
            mActors.at(updated.mRef)->updatePtr(updated);
        }
        if (moveTrigger)
        {
            mTriggers.at(updated.mRef) = std::move(mTriggers.at(old.mRef));
            mTriggers.erase(old.mRef);
            mTriggers.at(updated.mRef)->updatePtr(updated);
        }
        else if (auto trigger = mTriggers.find(old.mRef); trigger != mTriggers.end())
            trigger->second->updatePtr(updated);
        if (auto foundObject = mObjects.find(old.mRef); foundObject != mObjects.end())
            foundObject->second->updatePtr(updated);
        else if (auto foundActor = mActors.find(old.mRef); foundActor != mActors.end())
            foundActor->second->updatePtr(updated);

        for (auto& [_, actor] : mActors)
        {
            if (actor->getStandingOnPtr() == old)
                actor->setStandingOnPtr(updated);
        }

        for (auto& [_, projectile] : mProjectiles)
        {
            if (projectile->getCaster() == old)
                projectile->setCaster(updated);
        }
    }

    Actor* PhysicsSystem::getActor(const MWWorld::Ptr& ptr)
    {
        ActorMap::iterator found = mActors.find(ptr.mRef);
        if (found != mActors.end())
            return found->second.get();
        return nullptr;
    }

    const Actor* PhysicsSystem::getActor(const MWWorld::ConstPtr& ptr) const
    {
        ActorMap::const_iterator found = mActors.find(ptr.mRef);
        if (found != mActors.end())
            return found->second.get();
        return nullptr;
    }

    const Object* PhysicsSystem::getObject(const MWWorld::ConstPtr& ptr) const
    {
        ObjectMap::const_iterator found = mObjects.find(ptr.mRef);
        if (found != mObjects.end())
            return found->second.get();
        return nullptr;
    }

    void PhysicsSystem::setIgnoreCollision(const MWWorld::Ptr& first, const MWWorld::Ptr& second, bool ignore)
    {
        PtrHolder* firstHolder = getActor(first);
        if (firstHolder == nullptr)
        {
            const auto found = mObjects.find(first.mRef);
            if (found != mObjects.end())
                firstHolder = found->second.get();
        }

        PtrHolder* secondHolder = getActor(second);
        if (secondHolder == nullptr)
        {
            const auto found = mObjects.find(second.mRef);
            if (found != mObjects.end())
                secondHolder = found->second.get();
        }

        if (firstHolder == nullptr || secondHolder == nullptr)
            return;

        btCollisionObject* firstObject = firstHolder->getCollisionObject();
        btCollisionObject* secondObject = secondHolder->getCollisionObject();
        if (firstObject == secondObject)
            return;
        if (std::less<btCollisionObject*>{}(secondObject, firstObject))
            std::swap(firstObject, secondObject);
        const IgnoredCollisionPair pair{ firstObject, secondObject };
        const bool changed = ignore ? mIgnoredCollisionPairs.insert(pair).second
                                    : mIgnoredCollisionPairs.erase(pair) != 0;
        if (!changed)
            return;
        firstObject->setIgnoreCollisionCheck(secondObject, ignore);
        secondObject->setIgnoreCollisionCheck(firstObject, ignore);
    }

    void PhysicsSystem::clearIgnoredCollisionPairs(btCollisionObject* object)
    {
        for (auto pair = mIgnoredCollisionPairs.begin(); pair != mIgnoredCollisionPairs.end();)
        {
            if (pair->first != object && pair->second != object)
            {
                ++pair;
                continue;
            }
            btCollisionObject* other = pair->first == object ? pair->second : pair->first;
            object->setIgnoreCollisionCheck(other, false);
            other->setIgnoreCollisionCheck(object, false);
            pair = mIgnoredCollisionPairs.erase(pair);
        }
    }

    Projectile* PhysicsSystem::getProjectile(int projectileId) const
    {
        ProjectileMap::const_iterator found = mProjectiles.find(projectileId);
        if (found != mProjectiles.end())
            return found->second.get();
        return nullptr;
    }

    void PhysicsSystem::updateScale(const MWWorld::Ptr& ptr)
    {
        if (auto trigger = mTriggers.find(ptr.mRef); trigger != mTriggers.end())
        {
            trigger->second->setScale(ptr.getCellRef().getScale());
            mTaskScheduler->updateSingleAabb(trigger->second);
        }
        if (auto foundObject = mObjects.find(ptr.mRef); foundObject != mObjects.end())
        {
            float scale = ptr.getCellRef().getScale();
            foundObject->second->setScale(scale);
            mTaskScheduler->updateSingleAabb(foundObject->second);
        }
        else if (auto foundActor = mActors.find(ptr.mRef); foundActor != mActors.end())
        {
            foundActor->second->updateScale();
            mTaskScheduler->updateSingleAabb(foundActor->second);
        }
    }

    void PhysicsSystem::updateRotation(const MWWorld::Ptr& ptr, osg::Quat rotate)
    {
        if (auto trigger = mTriggers.find(ptr.mRef); trigger != mTriggers.end())
        {
            trigger->second->setRotation(rotate);
            mTaskScheduler->updateSingleAabb(trigger->second);
        }
        if (auto foundObject = mObjects.find(ptr.mRef); foundObject != mObjects.end())
        {
            foundObject->second->setRotation(rotate);
            mTaskScheduler->updateSingleAabb(foundObject->second);
        }
        else if (auto foundActor = mActors.find(ptr.mRef); foundActor != mActors.end())
        {
            if (!foundActor->second->isRotationallyInvariant())
            {
                foundActor->second->setRotation(rotate);
                mTaskScheduler->updateSingleAabb(foundActor->second);
            }
        }
        else if (mTaskScheduler->hasLooseObject(ptr))
            mTaskScheduler->updateLooseObjectRootPose(ptr,
                osg::Matrixf::rotate(rotate) * osg::Matrixf::translate(ptr.getRefData().getPosition().asVec3()));
    }

    void PhysicsSystem::updatePosition(const MWWorld::Ptr& ptr)
    {
        if (auto trigger = mTriggers.find(ptr.mRef); trigger != mTriggers.end())
        {
            trigger->second->updatePosition();
            mTaskScheduler->updateSingleAabb(trigger->second);
        }
        if (auto foundObject = mObjects.find(ptr.mRef); foundObject != mObjects.end())
        {
            foundObject->second->updatePosition();
            mTaskScheduler->updateSingleAabb(foundObject->second);
        }
        else if (auto foundActor = mActors.find(ptr.mRef); foundActor != mActors.end())
        {
            foundActor->second->updatePosition();
            mTaskScheduler->updateSingleAabb(foundActor->second, true);
        }
        else if (mTaskScheduler->hasLooseObject(ptr))
        {
            auto root = mTaskScheduler->captureLooseObjectRootPose(ptr);
            root.setTrans(ptr.getRefData().getPosition().asVec3());
            mTaskScheduler->updateLooseObjectRootPose(ptr, root);
        }
    }

    void PhysicsSystem::addActor(const MWWorld::Ptr& ptr, VFS::Path::NormalizedView mesh)
    {
        if (mTaskScheduler->hasLooseObject(ptr) || mTaskScheduler->hasAnimatedReferenceBodies(ptr))
            throw std::invalid_argument("reference already has independently owned physics");
        const VFS::Path::Normalized animationMesh
            = Misc::ResourceHelpers::correctActorModelPath(mesh, mResourceSystem->getVFS());
        osg::ref_ptr<const Resource::BulletShape> shape = mShapeManager->getShape(animationMesh);
        const bool oblivion = MWBase::Environment::get().getWorld()->getGameProfile() == ESM::GameProfile::Oblivion;

        // Try to get shape from basic model as fallback for creatures
        if (!ptr.getClass().isNpc() && shape && shape->mCollisionBox.mExtents.length2() == 0
            && (!oblivion || shape->mActorBounds.mExtents.length2() == 0))
        {
            if (animationMesh != mesh)
            {
                shape = mShapeManager->getShape(mesh);
            }
        }

        if (!shape)
            return;

        // check if Actor should spawn above water
        const bool canWaterWalk = MWMechanics::hasWaterWalking(ptr);

        osg::Vec3f fallbackHalfExtents = oblivion ? Settings::game().mDefaultActorPathfindHalfExtents : osg::Vec3f{};
        if (oblivion && ptr.getClass().isNpc())
        {
            // Oblivion humanoids can pass each other with about 46 units of lateral clearance.
            constexpr float humanoidRadius = 23.f;
            fallbackHalfExtents.x() = std::min(fallbackHalfExtents.x(), humanoidRadius);
            fallbackHalfExtents.y() = std::min(fallbackHalfExtents.y(), humanoidRadius);
        }
        auto actor = std::make_shared<Actor>(ptr, shape, mTaskScheduler.get(), canWaterWalk,
            Settings::game().mActorCollisionShapeType, fallbackHalfExtents);

        mActors.emplace(ptr.mRef, std::move(actor));
    }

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

    bool PhysicsSystem::hasLooseObject(const MWWorld::Ptr& ptr) { return mTaskScheduler->hasLooseObject(ptr); }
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
    void PhysicsSystem::removeLooseObject(const MWWorld::Ptr& ptr)
    {
        if (auto* body = mTaskScheduler->looseObjectCollisionObject(ptr))
            clearIgnoredCollisionPairs(body);
        mTaskScheduler->removeLooseObject(ptr);
    }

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

    bool PhysicsSystem::hasAnimatedReferenceBodies(const MWWorld::Ptr& ptr)
    {
        return mTaskScheduler->hasAnimatedReferenceBodies(ptr);
    }

    std::vector<MWWorld::Ptr> PhysicsSystem::animatedReferenceOwners()
    {
        return mTaskScheduler->animatedReferenceOwners();
    }

    std::vector<AnimatedReferenceContactStep> PhysicsSystem::takeAnimatedReferenceContacts()
    {
        return mTaskScheduler->takeAnimatedReferenceContacts();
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

    bool PhysicsSystem::hasActorRagdoll(const MWWorld::Ptr& ptr)
    {
        return mTaskScheduler->hasActorRagdoll(ptr);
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

    void PhysicsSystem::restoreNativeBlendTimeCache(const ESM4::PhysicalBlendTimeCache& cache)
    {
        mTaskScheduler->restoreNativeBlendTimeCache(cache);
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

    struct PreparedProjectile::Data
    {
        PhysicsSystem* mOwner;
        std::shared_ptr<const char> mOwnerIdentity;
        std::map<int, std::shared_ptr<Projectile>>::node_type mNode;
    };

    PreparedProjectile::PreparedProjectile(std::unique_ptr<Data> data)
        : mData(std::move(data))
    {
    }

    PreparedProjectile::~PreparedProjectile() = default;

    std::unique_ptr<PreparedProjectile> PhysicsSystem::prepareProjectile(
        const MWWorld::Ptr& caster, const osg::Vec3f& position, float radius)
    {
        if (!std::isfinite(radius) || radius <= 0
            || !std::isfinite(position.x()) || !std::isfinite(position.y()) || !std::isfinite(position.z()))
            throw std::invalid_argument("invalid projectile collision geometry");
        auto projectile = std::make_shared<Projectile>(
            caster, position, radius, mTaskScheduler.get(), this, false);
        ProjectileMap staged;
        staged.emplace(0, std::move(projectile));
        auto data = std::make_unique<PreparedProjectile::Data>();
        data->mOwner = this;
        data->mOwnerIdentity = mProjectilePreparationOwner;
        data->mNode = staged.extract(staged.begin());
        return std::unique_ptr<PreparedProjectile>(new PreparedProjectile(std::move(data)));
    }

    int PhysicsSystem::commitProjectile(PreparedProjectile& prepared)
    {
        if (!prepared.mData || prepared.mData->mOwner != this
            || prepared.mData->mOwnerIdentity != mProjectilePreparationOwner || prepared.mData->mNode.empty())
            throw std::invalid_argument("foreign or consumed projectile preparation");
        if (mProjectileId >= static_cast<unsigned>(std::numeric_limits<int>::max()))
            throw std::overflow_error("projectile ID space exhausted");
        const int id = static_cast<int>(mProjectileId + 1);
        if (mProjectiles.contains(id))
            throw std::logic_error("projectile ID already exists");
        auto& node = prepared.mData->mNode;
        node.mapped()->registerCollision();
        node.key() = id;
        mProjectiles.insert(std::move(node)); // Prepared node: no allocation.
        mProjectileId = static_cast<unsigned>(id);
        return id;
    }

    std::unique_ptr<PreparedProjectile> PhysicsSystem::prepareProjectile(
        const MWWorld::Ptr& caster, const osg::Vec3f& position, VFS::Path::NormalizedView mesh, bool computeRadius)
    {
        osg::ref_ptr<Resource::BulletShapeInstance> shapeInstance = mShapeManager->getInstance(mesh);
        if (!shapeInstance)
            throw std::invalid_argument("projectile mesh has no collision shape");
        const float radius = computeRadius ? shapeInstance->mCollisionBox.mExtents.length() / 2.f : 1.f;
        return prepareProjectile(caster, position, radius);
    }

    int PhysicsSystem::addProjectile(
        const MWWorld::Ptr& caster, const osg::Vec3f& position, VFS::Path::NormalizedView mesh, bool computeRadius)
    {
        auto prepared = prepareProjectile(caster, position, mesh, computeRadius);
        return commitProjectile(*prepared);
    }

    void PhysicsSystem::setCaster(int projectileId, const MWWorld::Ptr& caster)
    {
        const auto foundProjectile = mProjectiles.find(projectileId);
        assert(foundProjectile != mProjectiles.end());
        auto* projectile = foundProjectile->second.get();

        projectile->setCaster(caster);
    }

    bool PhysicsSystem::toggleCollisionMode()
    {
        ActorMap::iterator found = mActors.find(MWMechanics::getPlayer().mRef);
        if (found != mActors.end())
        {
            bool cmode = found->second->getCollisionMode();
            cmode = !cmode;
            found->second->enableCollisionMode(cmode);
            // NB: Collision body isn't disabled for vanilla TCL compatibility
            return cmode;
        }

        return false;
    }

    void PhysicsSystem::queueObjectMovement(const MWWorld::Ptr& ptr, const osg::Vec3f& velocity)
    {
        ActorMap::iterator found = mActors.find(ptr.mRef);
        if (found != mActors.end())
            found->second->setVelocity(velocity);
    }

    void PhysicsSystem::clearQueuedMovement()
    {
        for (const auto& [_, actor] : mActors)
        {
            actor->setVelocity(osg::Vec3f());
            actor->setInertialForce(osg::Vec3f());
        }
    }

    void PhysicsSystem::setActorMovementSuspended(const MWWorld::Ptr& ptr, bool suspended)
    {
        if (auto* actor = getActor(ptr))
        {
            actor->setMovementSuspended(suspended);
            if (suspended)
            {
                actor->setVelocity(osg::Vec3f());
                actor->setInertialForce(osg::Vec3f());
            }
        }
    }

    void PhysicsSystem::prepareSimulation(bool willSimulate, std::vector<Simulation>& simulations)
    {
        assert(simulations.empty());
        mTaskScheduler->updateActorRagdollMovementCollision();
        simulations.reserve(mActors.size() + mProjectiles.size());
        for (const auto& [ref, physicActor] : mActors)
        {
            const auto owner = physicActor->getPtr();
            physicActor->setBlocksActorMovement(!owner.getClass().getCreatureStats(owner).isDead());
            if (!physicActor->isActive() || physicActor->isCollisionSuspended()
                || physicActor->isMovementSuspended())
                continue;

            auto ptr = physicActor->getPtr();
            if (!ptr.getClass().isMobile(ptr))
                continue;

            const MWWorld::CellStore& cell = *ptr.getCell();
            const auto& stats = ptr.getClass().getCreatureStats(ptr);
            const MWMechanics::MagicEffects& effects = stats.getMagicEffects();

            float waterlevel = -std::numeric_limits<float>::max();
            bool waterCollision = false;
            if (cell.getCell()->hasWater())
            {
                waterlevel = cell.getWaterLevel();
                if (physicActor->getCollisionMode())
                    waterCollision = effects.getOrDefault(ESM::MagicEffect::WaterWalking).getMagnitude() != 0
                        || (ptr.getType() == ESM::REC_CREA4 && MWMechanics::hasWaterWalking(ptr));
            }

            physicActor->setCanWaterWalk(waterCollision);

            // Slow fall reduces fall speed by a factor of (effect magnitude / 200)
            const float slowFall
                = 1.f - std::clamp(effects.getOrDefault(ESM::MagicEffect::SlowFall).getMagnitude() * 0.005f, 0.f, 1.f);
            const MWBase::World* world = MWBase::Environment::get().getWorld();
            const bool isPlayer = ptr == world->getPlayerConstPtr();
            const bool godmode = isPlayer && world->getGodModeState();
            // An unconscious native NPC cannot swim for air. Let the
            // existing passive ascent carry it during recovery, otherwise
            // the next drowning tick can knock it out again on waking.
            const bool floatingKnockout = !isPlayer && stats.getHealth().isNativeProjection()
                && stats.getKnockedDown() && world->isSwimming(ptr);
            const bool inert = floatingKnockout || stats.isDead()
                || (!godmode && stats.getMagicEffects().getOrDefault(ESM::MagicEffect::Paralyze).getModifier() > 0);

            ActorFrameData frame{ *physicActor, inert, waterCollision, slowFall, waterlevel, isPlayer };
            if (floatingKnockout)
                frame.mMovement.z() = 1.f;
            // ActorFrameData consumes velocity(); use its captured movement.
            const bool groundedTakeoff = frame.mMovement.z() > 0.f
                && frame.mIsOnGround && !frame.mIsOnSlope && !frame.mInert
                && !frame.mSkipCollisionDetection && !world->isSwimming(ptr) && !frame.mFlying;
            simulations.emplace_back(ActorSimulation{ physicActor, std::move(frame) });

            // if the simulation will run, a jump request will be fulfilled. Update mechanics accordingly.
            if (willSimulate)
            {
                handleJump(ptr, groundedTakeoff);
            }
        }

        for (const auto& [id, projectile] : mProjectiles)
        {
            simulations.emplace_back(ProjectileSimulation{ projectile, ProjectileFrameData{ *projectile } });
        }
    }

    void PhysicsSystem::stepSimulation(
        float dt, bool skipSimulation, osg::Timer_t frameStart, unsigned int frameNumber, osg::Stats& stats)
    {
        stepSimulationImpl(dt, skipSimulation, frameStart, frameNumber, stats, nullptr, 0.f);
    }

    void PhysicsSystem::stepPreparedNativeFrame(const ESM4::PhysicalFrameResult& frame, float remaining,
        bool skipSimulation, osg::Timer_t frameStart, unsigned int frameNumber, osg::Stats& stats)
    {
        const auto prepared = frame;
        PhysicsTaskScheduler::validatePreparedNativeFrame(prepared, remaining);
        stepSimulationImpl(0.f, skipSimulation, frameStart, frameNumber, stats, &prepared, remaining);
    }

    void PhysicsSystem::stepSimulationImpl(float dt, bool skipSimulation, osg::Timer_t frameStart,
        unsigned int frameNumber, osg::Stats& stats, const ESM4::PhysicalFrameResult* nativeFrame, float remaining)
    {
        for (const auto& [_, trigger] : mTriggers)
            if (trigger->isAnimated() && trigger->animateCollisionShapes())
                mTaskScheduler->updateSingleAabb(trigger);
        for (auto& [animatedObject, changed] : mAnimatedObjects)
        {
            if (animateCollisionWithRiders(*animatedObject, mActors))
            {
                auto obj = mObjects.find(animatedObject->getPtr().mRef);
                assert(obj != mObjects.end());
                mTaskScheduler->updateSingleAabb(obj->second);
                changed = true;
            }
            else
            {
                changed = false;
            }
        }
        for (auto& [_, object] : mObjects)
            object->resetCollisions();

#ifndef BT_NO_PROFILE
        CProfileManager::Reset();
        CProfileManager::Increment_Frame_Counter();
#endif

        if (!nativeFrame) mTimeAccum += dt;

        if (skipSimulation)
            mTaskScheduler->resetSimulation(mActors);
        else
        {
            std::vector<Simulation>& simulations = mSimulations[mSimulationsCounter++ % mSimulations.size()];
            prepareSimulation(nativeFrame ? nativeFrame->mSubstepCount != 0 : mTimeAccum >= mPhysicsDt, simulations);
            // Weather affects actor movement, not projectiles or owned bodies.
            const bool hasActorMovement = std::any_of(simulations.begin(), simulations.end(),
                [](const Simulation& sim) { return std::holds_alternative<ActorSimulation>(sim); });
            auto worldData = hasActorMovement ? WorldFrameData{} : WorldFrameData(false, osg::Vec3f(0, 1, 0));
            worldData.mNativeCharacterPushes = nativeFrame != nullptr;
            worldData.mMinimumSlopeNormalZ = mMinimumSlopeNormalZ;
            if (nativeFrame)
                mTaskScheduler->applyPreparedNativeFrame(*nativeFrame, remaining, simulations,
                    frameStart, frameNumber, stats, worldData);
            else
                mTaskScheduler->applyQueuedMovements(
                    mTimeAccum, simulations, frameStart, frameNumber, stats, worldData);
        }
    }

    void PhysicsSystem::synchronizeCompletedMovements()
    {
        mTaskScheduler->synchronizeCompletedMovements();
    }

    std::vector<ActorMovementSnapshot> PhysicsSystem::captureActorMovements()
    {
        return mTaskScheduler->captureActorMovements(mActors);
    }

    void PhysicsSystem::restoreActorMovements(std::span<const ActorMovementSnapshot> snapshots)
    {
        mTaskScheduler->restoreActorMovements(mActors, snapshots);
    }

    void PhysicsSystem::moveActors()
    {
        auto* player = getActor(MWMechanics::getPlayer());
        const auto world = MWBase::Environment::get().getWorld();

        // copy new ptr position in temporary vector. player is handled separately as its movement might change active
        // cell.
        mActorsPositions.clear();
        if (!mActors.empty())
            mActorsPositions.reserve(mActors.size() - 1);
        for (const auto& [ptr, physicActor] : mActors)
        {
            if (physicActor.get() == player || physicActor->isCollisionSuspended())
                continue;
            mActorsPositions.emplace_back(physicActor->getPtr(), physicActor->getSimulationPosition());
        }

        for (const auto& [ptr, pos] : mActorsPositions)
            world->moveObject(ptr, pos, false, false);

        if (player != nullptr && !player->isCollisionSuspended())
            world->moveObject(player->getPtr(), player->getSimulationPosition(), false, false);
    }

    void PhysicsSystem::updateAnimatedCollisionShape(const MWWorld::Ptr& object)
    {
        ObjectMap::iterator found = mObjects.find(object.mRef);
        if (found != mObjects.end())
            if (animateCollisionWithRiders(*found->second, mActors))
                mTaskScheduler->updateSingleAabb(found->second);
    }

    void PhysicsSystem::debugDraw()
    {
        if (mDebugDrawEnabled)
            mTaskScheduler->debugDraw();
    }

    bool PhysicsSystem::isActorStandingOn(const MWWorld::Ptr& actor, const MWWorld::ConstPtr& object) const
    {
        const auto physActor = mActors.find(actor.mRef);
        if (physActor != mActors.end())
            return physActor->second->getStandingOnPtr() == object;
        return false;
    }

    void PhysicsSystem::getActorsStandingOn(const MWWorld::ConstPtr& object, std::vector<MWWorld::Ptr>& out) const
    {
        for (const auto& [_, actor] : mActors)
        {
            if (actor->getStandingOnPtr() == object)
                out.emplace_back(actor->getPtr());
        }
    }

    bool PhysicsSystem::isObjectCollidingWith(const MWWorld::ConstPtr& object, ScriptedCollisionType type) const
    {
        auto found = mObjects.find(object.mRef);
        if (found != mObjects.end())
            return found->second->collidedWith(type);
        return false;
    }

    void PhysicsSystem::getActorsCollidingWith(const MWWorld::ConstPtr& object, std::vector<MWWorld::Ptr>& out) const
    {
        std::vector<MWWorld::Ptr> collisions = getCollisions(object, CollisionType_World, CollisionType_Actor);
        out.insert(out.end(), collisions.begin(), collisions.end());
    }

    void PhysicsSystem::disableWater()
    {
        if (mWaterEnabled)
        {
            mWaterEnabled = false;
            updateWater();
        }
    }

    void PhysicsSystem::enableWater(float height)
    {
        if (!mWaterEnabled || mWaterHeight != height)
        {
            mWaterEnabled = true;
            mWaterHeight = height;
            updateWater();
        }
    }

    void PhysicsSystem::setWaterHeight(float height)
    {
        if (mWaterHeight != height)
        {
            mWaterHeight = height;
            updateWater();
        }
    }

    void PhysicsSystem::updateWater()
    {
        if (mWaterCollisionObject)
        {
            mTaskScheduler->removeCollisionObject(mWaterCollisionObject.get());
        }

        if (!mWaterEnabled)
        {
            mWaterCollisionObject.reset();
            return;
        }

        mWaterCollisionObject = std::make_unique<btCollisionObject>();
        mWaterCollisionShape = std::make_unique<btStaticPlaneShape>(btVector3(0, 0, 1), mWaterHeight);
        mWaterCollisionObject->setCollisionShape(mWaterCollisionShape.get());
        mTaskScheduler->addCollisionObject(
            mWaterCollisionObject.get(), CollisionType_Water, CollisionType_Actor | CollisionType_Projectile);
    }

    bool PhysicsSystem::isActorPlacementClear(const MWWorld::ConstPtr& actor, const osg::Vec3f& fromFeet,
        const osg::Vec3f& toFeet, const osg::Vec3f& halfExtents, bool actorsOnly)
    {
        const auto* body = getActor(actor);
        return MWPhysics::isActorPlacementClear(*mTaskScheduler,
            body ? body->getCollisionObject() : nullptr, fromFeet, toFeet, halfExtents, actorsOnly);
    }

    bool PhysicsSystem::isAreaOccupiedByOtherActor(
        const MWWorld::LiveCellRefBase* actor, const osg::Vec3f& position, const float radius) const
    {
        const btCollisionObject* ignoredObject = nullptr;
        if (const auto it = mActors.find(actor); it != mActors.end())
            ignoredObject = it->second->getCollisionObject();
        const btVector3 bulletPosition = Misc::Convert::toBullet(position);
        const btVector3 aabbMin = bulletPosition - btVector3(radius, radius, radius);
        const btVector3 aabbMax = bulletPosition + btVector3(radius, radius, radius);
        const int mask = MWPhysics::CollisionType_Actor;
        const int group = MWPhysics::CollisionType_AnyPhysical;
        HasSphereCollisionCallback callback(bulletPosition, radius, mask, group, ignoredObject);
        mTaskScheduler->aabbTest(aabbMin, aabbMax, callback);
        return callback.getResult();
    }

    void PhysicsSystem::reportStats(unsigned int frameNumber, osg::Stats& stats) const
    {
        stats.setAttribute(frameNumber, "Physics Actors", static_cast<double>(mActors.size()));
        stats.setAttribute(frameNumber, "Physics Objects", static_cast<double>(mObjects.size()));
        stats.setAttribute(frameNumber, "Physics Projectiles", static_cast<double>(mProjectiles.size()));
        stats.setAttribute(frameNumber, "Physics HeightFields", static_cast<double>(mHeightFields.size()));
    }

    void PhysicsSystem::reportCollision(const btVector3& position, const btVector3& normal)
    {
        if (mDebugDrawEnabled)
            mDebugDrawer->addCollision(position, normal);
    }

    ActorFrameData::ActorFrameData(
        Actor& actor, bool inert, bool waterCollision, float slowFall, float waterlevel, bool isPlayer)
        : mPosition()
        , mStandingOn(nullptr)
        , mIsOnGround(actor.getOnGround())
        , mIsOnSlope(actor.getOnSlope())
        , mWalkingOnWater(false)
        , mInert(inert)
        , mCollisionObject(actor.getCollisionObject())
        , mSwimLevel(waterlevel
              - (actor.getRenderingHalfExtents().z() * 2
                  * MWBase::Environment::get()
                        .getESMStore()
                        ->get<ESM::GameSetting>()
                        .find("fSwimHeightScale")
                        ->mValue.getFloat()))
        , mSlowFall(slowFall)
        , mRotation()
        , mMovement(actor.velocity())
        , mWaterlevel(waterlevel)
        , mHalfExtentsZ(actor.getHalfExtents().z())
        , mOldHeight(0)
        , mStuckFrames(0)
        , mFlying(MWBase::Environment::get().getWorld()->isFlying(actor.getPtr()))
        , mWasOnGround(actor.getOnGround())
        , mIsAquatic(actor.getPtr().getClass().isPureWaterCreature(actor.getPtr()))
        , mWaterCollision(waterCollision)
        , mSkipCollisionDetection(!actor.getCollisionMode())
        , mIsPlayer(isPlayer)
    {
    }

    ProjectileFrameData::ProjectileFrameData(Projectile& projectile)
        : mPosition(projectile.getPosition())
        , mMovement(projectile.velocity())
        , mCaster(projectile.getCasterCollisionObject())
        , mCollisionObject(projectile.getCollisionObject())
        , mProjectile(&projectile)
    {
    }

    WorldFrameData::WorldFrameData()
        : mIsInStorm(MWBase::Environment::get().getWorld()->isInStorm())
        , mStormDirection(MWBase::Environment::get().getWorld()->getStormDirection())
    {
    }

    WorldFrameData::WorldFrameData(bool isInStorm, const osg::Vec3f& stormDirection)
        : mIsInStorm(isInStorm)
        , mStormDirection(stormDirection)
    {
    }

    LOSRequest::LOSRequest(const std::weak_ptr<Actor>& a1, const std::weak_ptr<Actor>& a2)
        : mResult(false)
        , mStale(false)
        , mAge(0)
    {
        // we use raw actor pointer pair to uniquely identify request
        // sort the pointer value in ascending order to not duplicate equivalent requests, eg. getLOS(A, B) and
        // getLOS(B, A)
        auto* raw1 = a1.lock().get();
        auto* raw2 = a2.lock().get();
        assert(raw1 != raw2);
        if (raw1 < raw2)
        {
            mActors = { a1, a2 };
            mRawActors = { raw1, raw2 };
        }
        else
        {
            mActors = { a2, a1 };
            mRawActors = { raw2, raw1 };
        }
    }

    bool operator==(const LOSRequest& lhs, const LOSRequest& rhs) noexcept
    {
        return lhs.mRawActors == rhs.mRawActors;
    }
}
