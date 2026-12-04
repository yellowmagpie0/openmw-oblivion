#include "actor.hpp"

#include <BulletCollision/CollisionShapes/btCylinderShape.h>
#include <BulletCollision/CollisionShapes/btCapsuleShape.h>

#include <components/debug/debuglog.hpp>
#include <components/misc/convert.hpp>
#include <components/resource/bulletshape.hpp>
#include <components/sceneutil/positionattitudetransform.hpp>

#include "../mwmechanics/creaturestats.hpp"
#include "../mwworld/class.hpp"

#include "collisiontype.hpp"
#include "mtphysics.hpp"
#include "trace.h"

#include <algorithm>
#include <cmath>

namespace MWPhysics
{

    Actor::Actor(const MWWorld::Ptr& ptr, const Resource::BulletShape* shape, PhysicsTaskScheduler* scheduler,
        bool canWaterWalk, DetourNavigator::CollisionShapeType collisionShapeType,
        const osg::Vec3f& fallbackHalfExtents)
        : PtrHolder(ptr, ptr.getRefData().getPosition().asVec3())
        , mStandingOnPtr(nullptr)
        , mCanWaterWalk(canWaterWalk)
        , mWalkingOnWater(false)
        , mMeshTranslation(shape->mCollisionBox.mCenter)
        , mOriginalHalfExtents(shape->mCollisionBox.mExtents)
        , mStuckFrames(0)
        , mLastStuckPosition{ 0, 0, 0 }
        , mForce(0.f, 0.f, 0.f)
        , mOnGround(ptr.getClass().getCreatureStats(ptr).getFallHeight() == 0)
        , mOnSlope(false)
        , mInternalCollisionMode(true)
        , mExternalCollisionMode(true)
        , mActive(false)
        , mTaskScheduler(scheduler)
    {
        const bool allowFallback = fallbackHalfExtents.length2() > 0.f;
        setBlocksActorMovement(!ptr.getClass().getCreatureStats(ptr).isDead());
        // TES4 NPC skeleton bounds describe the rendered animation envelope,
        // including outstretched limbs, rather than the movement hull. Use
        // the profile-supplied actor bounds for those multipart models while
        // leaving TES3 NPC bodypart bounds and creature collision unchanged.
        if (ptr.getClass().isNpc() && allowFallback)
        {
            mOriginalHalfExtents = fallbackHalfExtents;
            mMeshTranslation = osg::Vec3f(0.f, 0.f, mOriginalHalfExtents.z());
        }
        else if (!ptr.getClass().isNpc() && mOriginalHalfExtents.length2() == 0.f)
        {
            if (allowFallback && shape->mActorBounds.mExtents.length2() > 0.f)
            {
                // Oblivion creature skeletons can carry actor-sized bounds
                // independently of the small Havok proxy on the root.
                mOriginalHalfExtents = shape->mActorBounds.mExtents;
                mMeshTranslation = shape->mActorBounds.mCenter;
            }
            else if (shape->mCollisionShape)
            {
                btTransform transform;
                transform.setIdentity();
                btVector3 min;
                btVector3 max;

                shape->mCollisionShape->getAabb(transform, min, max);
                mOriginalHalfExtents.x() = static_cast<float>((max[0] - min[0]) / 2.f);
                mOriginalHalfExtents.y() = static_cast<float>((max[1] - min[1]) / 2.f);
                mOriginalHalfExtents.z() = static_cast<float>((max[2] - min[2]) / 2.f);

                mMeshTranslation = osg::Vec3f(0.f, 0.f, mOriginalHalfExtents.z());
            }

            if (mOriginalHalfExtents.length2() == 0.f && allowFallback)
            {
                mOriginalHalfExtents = fallbackHalfExtents;
                mMeshTranslation = osg::Vec3f(0.f, 0.f, mOriginalHalfExtents.z());
                Log(Debug::Warning) << "Using fallback collision bounds for actor \""
                                    << ptr.getCellRef().getRefId() << "\".";
            }
        }

        if (mOriginalHalfExtents.length2() == 0.f)
            Log(Debug::Error) << "Error: Failed to calculate bounding box for actor \""
                              << ptr.getCellRef().getRefId() << "\".";

        const btVector3 halfExtents = Misc::Convert::toBullet(mOriginalHalfExtents);
        float extRatio = 0.f;
        if (mOriginalHalfExtents.y() != 0.f)
            extRatio = mOriginalHalfExtents.x() / mOriginalHalfExtents.y();

        if (mMeshTranslation.x() == 0.0 && mMeshTranslation.y() == 0.0 && extRatio >= 1.f / 1.1f && extRatio <= 1.1f)
        {
            switch (collisionShapeType)
            {
                case DetourNavigator::CollisionShapeType::Aabb:
                    mShape = std::make_unique<btBoxShape>(halfExtents);
                    mRotationallyInvariant = true;
                    break;
                case DetourNavigator::CollisionShapeType::RotatingBox:
                    mShape = std::make_unique<btBoxShape>(halfExtents);
                    mRotationallyInvariant = false;
                    break;
                case DetourNavigator::CollisionShapeType::Cylinder:
                    mShape = std::make_unique<btCylinderShapeZ>(halfExtents);
                    mRotationallyInvariant = true;
                    break;
            }
            mCollisionShapeType = collisionShapeType;
        }
        else
        {
            mShape = std::make_unique<btBoxShape>(halfExtents);
            mRotationallyInvariant = false;
            mCollisionShapeType = DetourNavigator::CollisionShapeType::RotatingBox;
        }

        // Native multipart NPCs need rounded ends to negotiate rubble under
        // low openings. Keep the configured height and maximum width; legacy
        // TES3 NPCs and authored creature hulls retain their existing shapes.
        if (allowFallback && ptr.getClass().isNpc())
        {
            const float radius = std::max(mOriginalHalfExtents.x(), mOriginalHalfExtents.y());
            if (radius > 0.f && mOriginalHalfExtents.z() >= radius)
            {
                mShape = std::make_unique<btCapsuleShapeZ>(radius, 2.f * (mOriginalHalfExtents.z() - radius));
                mOriginalHalfExtents.x() = radius;
                mOriginalHalfExtents.y() = radius;
                mRotationallyInvariant = true;
                // Navigation uses the conservative enclosing cylinder.
                mCollisionShapeType = DetourNavigator::CollisionShapeType::Cylinder;
            }
        }

        mConvexShape = static_cast<btConvexShape*>(mShape.get());
        mConvexShape->setMargin(0.001); // make sure bullet isn't using the huge default convex shape margin of 0.04

        mCollisionObject = std::make_unique<btCollisionObject>();
        mCollisionObject->setCollisionFlags(btCollisionObject::CF_KINEMATIC_OBJECT);
        mCollisionObject->setActivationState(DISABLE_DEACTIVATION);
        mCollisionObject->setCollisionShape(mShape.get());
        mCollisionObject->setUserPointer(this);

        updateScaleUnsafe();

        if (!mRotationallyInvariant)
        {
            const SceneUtil::PositionAttitudeTransform* baseNode = mPtr.getRefData().getBaseNode();
            if (baseNode)
                mRotation = baseNode->getAttitude();
        }

        addCollisionMask(getCollisionMask());
        updateCollisionObjectPositionUnsafe();
    }

    Actor::~Actor()
    {
        mTaskScheduler->removeCollisionObject(mCollisionObject.get());
    }

    void Actor::enableCollisionMode(bool collision)
    {
        mInternalCollisionMode = collision;
    }

    void Actor::enableCollisionBody(bool collision)
    {
        if (mExternalCollisionMode != collision)
        {
            mExternalCollisionMode = collision;
            updateCollisionMask();
        }
    }

    void Actor::suspendCollision(bool suspended)
    {
        mTaskScheduler->suspendActorCollision(*this, suspended);
    }

    void Actor::addCollisionMask(int collisionMask)
    {
        mTaskScheduler->addCollisionObject(mCollisionObject.get(), CollisionType_Actor, collisionMask);
    }

    void Actor::updateCollisionMask()
    {
        if (!mCollisionSuspended)
            mTaskScheduler->setCollisionFilterMask(mCollisionObject.get(), getCollisionMask());
    }

    int Actor::getCollisionMask() const
    {
        int collisionMask = CollisionType_World | CollisionType_HeightMap;
        if (mExternalCollisionMode)
            collisionMask |= CollisionType_Actor | CollisionType_Projectile | CollisionType_Door;
        if (mCanWaterWalk)
            collisionMask |= CollisionType_Water;
        return collisionMask;
    }

    void Actor::updatePosition()
    {
        std::scoped_lock lock(mPositionMutex);
        const auto worldPosition = mPtr.getRefData().getPosition().asVec3();
        mPreviousPosition = worldPosition;
        mPosition = worldPosition;
        mSimulationPosition = worldPosition;
        mPositionOffset = osg::Vec3f();
        mStandingOnPtr = nullptr;
        mSkipSimulation = true;
    }

    void Actor::setSimulationPosition(const osg::Vec3f& position)
    {
        if (!std::exchange(mSkipSimulation, false))
            mSimulationPosition = position;
    }

    osg::Vec3f Actor::getScaledMeshTranslation() const
    {
        return mRotation * osg::componentMultiply(mMeshTranslation, mScale);
    }

    void Actor::updateCollisionObjectPosition()
    {
        std::scoped_lock lock(mPositionMutex);
        updateCollisionObjectPositionUnsafe();
    }

    void Actor::updateCollisionObjectPositionUnsafe()
    {
        mShape->setLocalScaling(Misc::Convert::toBullet(mScale));
        osg::Vec3f newPosition = getScaledMeshTranslation() + mPosition;

        auto& trans = mCollisionObject->getWorldTransform();
        trans.setOrigin(Misc::Convert::toBullet(newPosition));
        trans.setRotation(Misc::Convert::toBullet(mRotation));
        mCollisionObject->setWorldTransform(trans);
    }

    osg::Vec3f Actor::getCollisionObjectPosition() const
    {
        std::scoped_lock lock(mPositionMutex);
        return getScaledMeshTranslation() + mPosition;
    }

    bool Actor::setPosition(const osg::Vec3f& position)
    {
        std::scoped_lock lock(mPositionMutex);
        const bool worldPositionChanged = mPositionOffset.length2() != 0;
        applyOffsetChange();
        if (worldPositionChanged || mSkipSimulation)
            return true;
        mPreviousPosition = mPosition;
        mPosition = position;
        return mPreviousPosition != mPosition;
    }

    void Actor::adjustPosition(const osg::Vec3f& offset)
    {
        std::scoped_lock lock(mPositionMutex);
        mPositionOffset += offset;
    }

    osg::Vec3f Actor::applyOffsetChange()
    {
        if (mPositionOffset.length2() != 0)
        {
            mPosition += mPositionOffset;
            mPreviousPosition += mPositionOffset;
            mSimulationPosition += mPositionOffset;
            mPositionOffset = osg::Vec3f();
        }
        return mPosition;
    }

    void Actor::setRotation(osg::Quat quat)
    {
        std::scoped_lock lock(mPositionMutex);
        mRotation = quat;
    }

    bool Actor::isRotationallyInvariant() const
    {
        return mRotationallyInvariant;
    }

    void Actor::updateScale()
    {
        std::scoped_lock lock(mPositionMutex);
        updateScaleUnsafe();
    }

    void Actor::updateScaleUnsafe()
    {
        float scale = mPtr.getCellRef().getScale();
        osg::Vec3f scaleVec(scale, scale, scale);

        mPtr.getClass().adjustScale(mPtr, scaleVec, false);
        mScale = scaleVec;
        mHalfExtents = osg::componentMultiply(mOriginalHalfExtents, scaleVec);

        scaleVec = osg::Vec3f(scale, scale, scale);
        mPtr.getClass().adjustScale(mPtr, scaleVec, true);
        mRenderingHalfExtents = osg::componentMultiply(mOriginalHalfExtents, scaleVec);
    }

    osg::Vec3f Actor::getHalfExtents() const
    {
        return mHalfExtents;
    }

    osg::Vec3f Actor::getOriginalHalfExtents() const
    {
        return mOriginalHalfExtents;
    }

    osg::Vec3f Actor::getRenderingHalfExtents() const
    {
        return mRenderingHalfExtents;
    }

    void Actor::setInertialForce(const osg::Vec3f& force)
    {
        mForce = force;
    }

    void Actor::setOnGround(bool grounded)
    {
        mOnGround = grounded;
    }

    void Actor::setOnSlope(bool slope)
    {
        mOnSlope = slope;
    }

    bool Actor::isWalkingOnWater() const
    {
        return mWalkingOnWater;
    }

    void Actor::setWalkingOnWater(bool walkingOnWater)
    {
        mWalkingOnWater = walkingOnWater;
    }

    void Actor::setCanWaterWalk(bool waterWalk)
    {
        if (waterWalk != mCanWaterWalk)
        {
            mCanWaterWalk = waterWalk;
            updateCollisionMask();
        }
    }

    MWWorld::Ptr Actor::getStandingOnPtr() const
    {
        std::scoped_lock lock(mPositionMutex);
        return mStandingOnPtr;
    }

    void Actor::setStandingOnPtr(const MWWorld::Ptr& ptr)
    {
        std::scoped_lock lock(mPositionMutex);
        mStandingOnPtr = ptr;
    }

    ActorMovementSnapshot Actor::captureMovement() const
    {
        std::scoped_lock lock(mPositionMutex);
        ActorMovementSnapshot result{mPtr, mStandingOnPtr, {}};
        auto& state = result.mState;
        for (unsigned i = 0; i < 3; ++i)
        {
            state.mPosition[i] = mPosition[i];
            state.mPreviousPosition[i] = mPreviousPosition[i];
            state.mSimulationPosition[i] = mSimulationPosition[i];
            state.mVelocity[i] = mVelocity[i];
            state.mPositionOffset[i] = mPositionOffset[i];
            state.mInertia[i] = mForce[i];
            state.mLastStuckPosition[i] = mLastStuckPosition[i];
        }
        state.mStuckFrames = mStuckFrames;
        state.mOnGround = mOnGround;
        state.mOnSlope = mOnSlope;
        state.mWalkingOnWater = mWalkingOnWater;
        state.mSkipSimulation = mSkipSimulation;
        state.mActive = mActive;
        state.mCollisionMode = mInternalCollisionMode;
        state.mCollisionBody = mExternalCollisionMode;
        state.mCanWaterWalk = mCanWaterWalk;
        return result;
    }

    void Actor::restoreMovement(const ActorMovementSnapshot& snapshot)
    {
        std::scoped_lock lock(mPositionMutex);
        const auto& state = snapshot.mState;
        for (unsigned i = 0; i < 3; ++i)
        {
            mPosition[i] = state.mPosition[i];
            mPreviousPosition[i] = state.mPreviousPosition[i];
            mSimulationPosition[i] = state.mSimulationPosition[i];
            mVelocity[i] = state.mVelocity[i];
            mPositionOffset[i] = state.mPositionOffset[i];
            mForce[i] = state.mInertia[i];
            mLastStuckPosition[i] = state.mLastStuckPosition[i];
        }
        mStandingOnPtr = snapshot.mStandingOn;
        mStuckFrames = state.mStuckFrames;
        mOnGround = state.mOnGround;
        mOnSlope = state.mOnSlope;
        mWalkingOnWater = state.mWalkingOnWater;
        mSkipSimulation = state.mSkipSimulation;
        mActive = state.mActive;
        mInternalCollisionMode = state.mCollisionMode;
        mExternalCollisionMode = state.mCollisionBody;
        mCanWaterWalk = state.mCanWaterWalk;
        updateCollisionObjectPositionUnsafe();
    }

    bool Actor::canMoveToWaterSurface(float waterlevel, const btCollisionWorld* world) const
    {
        const float halfZ = getHalfExtents().z();
        const osg::Vec3f actorPosition = getPosition();
        const osg::Vec3f startingPosition(actorPosition.x(), actorPosition.y(), actorPosition.z() + halfZ);
        const osg::Vec3f destinationPosition(actorPosition.x(), actorPosition.y(), waterlevel + halfZ);
        MWPhysics::ActorTracer tracer;
        tracer.doTrace(getCollisionObject(), startingPosition, destinationPosition, world);
        return (tracer.mFraction >= 1.0f);
    }

}
