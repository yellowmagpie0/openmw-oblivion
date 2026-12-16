#ifndef OPENMW_MWPHYSICS_SCHEDULEDOBJECT_H
#define OPENMW_MWPHYSICS_SCHEDULEDOBJECT_H

#include "mtphysics.hpp"
#include "../mwrender/looseobjectscenebinding.hpp"

#include <components/nifbullet/actorragdollphysics.hpp>
#include <components/nifbullet/nativecompoundcollision.hpp>
#include <components/nifbullet/nativedynamicsworld.hpp>
#include <components/nifbullet/ragdollbonepose.hpp>
#include <components/nifbullet/ragdollvelocity.hpp>

#include <BulletDynamics/Dynamics/btRigidBody.h>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace MWPhysics
{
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
}

#endif
