#ifndef OPENMW_COMPONENTS_NIFBULLET_ACTORRAGDOLL_HPP
#define OPENMW_COMPONENTS_NIFBULLET_ACTORRAGDOLL_HPP

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include <osg/Matrixf>
#include <osg/Quat>
#include <osg/Vec3f>

#include <components/nif/niffile.hpp>

namespace NifBullet
{
    // An owned description, independent of NIF pointer lifetime and any live
    // Bullet world. Shape/body/joint coordinates retain their Havok units;
    // the target node's bind matrix uses the skeleton's NetImmerse units.
    struct RagdollSphere { float mRadius; };
    struct RagdollCapsule
    {
        osg::Vec3f mPoint1, mPoint2;
        float mRadius1, mRadius2;
    };
    struct RagdollHull
    {
        std::vector<osg::Vec3f> mVertices;
        float mRadius;
    };
    struct RagdollFixedMesh
    {
        std::vector<osg::Vec3f> mVertices;
        std::vector<std::array<std::uint16_t, 3>> mTriangles;
        float mRadius;
    };
    struct RagdollBox
    {
        // Native hkBoxShape stores core half extents, expanded by radius.
        osg::Vec3f mHalfExtents;
        float mRadius;
    };
    struct RagdollBodyFilter
    {
        std::uint8_t mLayer = 0, mFlags = 0;
        std::uint16_t mGroup = 0;
    };
    struct RagdollShape;
    struct RagdollList
    {
        std::vector<RagdollShape> mChildren;
        // Preserve native collection metadata; collision policy belongs to the caller.
        std::vector<RagdollBodyFilter> mFilters;
    };
    struct RagdollTransform
    {
        osg::Matrixf mTransform;
        // Wrapper metadata; the child supplies the convex collision radius.
        float mRadius;
        // Exactly one child. A vector permits a deeply owned recursive value.
        std::vector<RagdollShape> mChildren;
    };
    using RagdollShapeValue = std::variant<RagdollSphere, RagdollCapsule, RagdollHull,
        RagdollBox, RagdollFixedMesh, RagdollList, RagdollTransform>;
    struct RagdollShape : RagdollShapeValue
    {
        using RagdollShapeValue::RagdollShapeValue;
        using RagdollShapeValue::operator=;
    };

    struct RagdollBlendDefinition
    {
        std::uint32_t mRecord;
        std::uint16_t mFlags;
        float mHierarchyGain, mVelocityGain;
    };

    struct RagdollRootBlendDefinition
    {
        std::string mSourceHash;
        std::uint32_t mNodeRecord, mBodyRecord;
        RagdollBlendDefinition mBlend;
    };

    // Select from the explicitly supplied scene root using native child-slot
    // order. File root order and rigid-body record order are not substitutes.
    // The result owns metadata; it does not advance live blend state.
    std::optional<RagdollRootBlendDefinition> loadActorRagdollRootBlend(
        Nif::FileView file, std::optional<std::uint32_t> rootRecord);

    enum class RagdollGetUpCollision { None, Ordinary, Blend };
    struct RagdollGetUpNode
    {
        std::uint32_t mNodeRecord;
        RagdollGetUpCollision mCollision;
        std::optional<std::uint32_t> mBodyRecord, mControllerRecord;
    };
    struct RagdollGetUpPlan
    {
        std::string mSourceHash;
        std::optional<std::uint32_t> mVelocityResetBody;
        // Native preorder, retaining geometry leaves and omitting null no-ops.
        std::vector<RagdollGetUpNode> mNodes;
    };
    // Original8AB8A0/8AB240 selection from an explicit scene root. The
    // prepass examines literal child0/child0; recursive traversal visits every
    // NiNode child slot. Own identities only, independent of NIF lifetime.
    RagdollGetUpPlan loadActorRagdollGetUpPlan(
        Nif::FileView file, std::optional<std::uint32_t> rootRecord);

    struct RagdollBlendControllerKey
    {
        float mTime, mHierarchyGain, mVelocityGain;
    };

    // Owned authored timing/identity/keys from the first matching controller.
    // No runtime clock caches, attachment or simulation are inferred.
    struct RagdollBlendControllerDefinition
    {
        std::uint32_t mRecord;
        std::optional<std::uint32_t> mTargetRecord;
        std::uint16_t mFlags;
        float mFrequency, mPhase, mStartTime, mStopTime;
        std::vector<RagdollBlendControllerKey> mKeys;
    };

    struct RagdollBodyDefinition
    {
        std::uint32_t mRecord;
        std::uint32_t mNodeRecord;
        std::string mBone;
        osg::Matrixf mBoneBind;
        bool mUsesRigidBodyTransform = false;
        // Authored collision-object flags, separate from both Havok filters.
        // Bit0 controls ordinary physics-to-scene dispatch after registration.
        std::uint16_t mCollisionFlags = 1;
        RagdollBodyFilter mWorldObjectFilter, mInfoFilter;
        // Authored bhkBlendCollisionObject data, not live blend progression.
        std::optional<RagdollBlendDefinition> mBlend;
        std::optional<RagdollBlendControllerDefinition> mBlendController;
        osg::Vec3f mTranslation;
        osg::Quat mRotation;
        osg::Vec3f mCenter;
        std::array<float, 9> mInertia;
        float mMass;
        bool mFixed = false;
        float mLinearDamping, mAngularDamping;
        float mFriction, mRestitution;
        float mMaxLinearVelocity, mMaxAngularVelocity;
        RagdollShape mShape;
        // This body's authored constraint list, in its own source order.
        // Keep duplicates/shared references independently of the deduplicated
        // joint objects: native8A47C0 traverses these directed associations.
        std::vector<std::uint32_t> mAssociatedConstraints;
    };

    // Scale cached mass, inertia, center and supported shape properties only.
    // Does not scale bone/body/joint transforms or admit a scaled live actor.
    RagdollBodyDefinition ragdollBodyWithNativeScaledProperties(
        const RagdollBodyDefinition& source, float resolvedActorScale);

    struct RagdollJointFrame
    {
        osg::Vec3f mPivot;
        osg::Vec3f mAxis;
        osg::Vec3f mPlane;
    };
    struct RagdollConeJoint
    {
        RagdollJointFrame mA, mB;
        float mConeAngle;
        float mPlaneMin, mPlaneMax;
        float mTwistMin, mTwistMax;
        float mFriction;
    };
    struct RagdollHingeJoint
    {
        RagdollJointFrame mA, mB;
        float mMin, mMax;
        float mFriction;
    };
    // A zero-travel prismatic joint has no remaining relative degree of freedom.
    // Keep the authored raw-body A frame expressed in B, in native length units.
    struct RagdollLockedJoint
    {
        osg::Matrixf mFrameB;
    };
    using RagdollJoint = std::variant<RagdollConeJoint, RagdollHingeJoint, RagdollLockedJoint>;
    struct RagdollJointDefinition
    {
        std::uint32_t mRecord;
        std::size_t mBodyA, mBodyB;
        bool mMalleable = false;
        float mTau = 1;
        float mDamping = 1;
        RagdollJoint mJoint;
    };
    struct ActorRagdollDefinition
    {
        std::string mSourceHash;
        std::vector<RagdollBodyDefinition> mBodies;
        std::vector<RagdollJointDefinition> mJoints;
        // Present only for a new placed reference. This node owns the normalized
        // reference pose, independently of any retained file-root transform.
        std::optional<std::uint32_t> mReferenceRoot;
        // Ordinary transformed/controller-bearing file roots survive below a
        // synthetic reference root (record identity = source record count).
        // Otherwise the file-root identity represents the normalized wrapper.
        std::optional<std::uint32_t> mReferenceAssetRoot;
        // Weapon generation detaches this source branch. Source child slots
        // remain authored; registration treats its slot as null.
        std::optional<std::uint32_t> mReferenceScabbard;
        // The original child remains visible after its collision is relocated.
        // Retain its identity for model admission without treating it as a body.
        struct ReferenceCollisionSource
        {
            std::uint32_t mNodeRecord;
            std::string mBone;
            // Preserve the pre-relocation inputs. Native cloning scales bodyT
            // properties before registration combines them with unchanged Ni
            // child R/T. Scaling the combined offset would also scale that R/T.
            std::uint32_t mBodyRecord;
            osg::Matrixf mNodeLocal;
            bool mUsesRigidBodyTransform;
            osg::Vec3f mBodyTranslation;
            osg::Quat mBodyRotation;
        };
        std::optional<ReferenceCollisionSource> mReferenceCollisionSource;
    };

    // Own a native property-scaled graph, including bodyT translation and
    // joint pivots. Bone bind matrices remain authored; renderer placement
    // supplies actor scale separately. Does not admit a scaled live binding.
    ActorRagdollDefinition ragdollDefinitionWithNativeScaledProperties(
        const ActorRagdollDefinition& source, float resolvedActorScale);

    // The currently admitted Oblivion skeleton graph uses sphere/capsule/hull
    // bodies, box/list/transformed weapon shapes and ragdoll/limited-hinge joints, including malleable wrappers.
    // Unsupported or malformed graphs are diagnosed as a whole. Shape trees
    // are bounded to 128 edges and 4096 expanded instances per body.
    ActorRagdollDefinition loadActorRagdollDefinition(Nif::FileView file);
    // Prepare an ordinary model's reference-root mapping. A NiNode with a
    // controller or nonidentity rotation retains its local pose beneath the
    // normalized wrapper. Registration selection uses that prepared hierarchy.
    // Other special model-root policies still require their own admission.
    ActorRagdollDefinition loadReferenceRagdollDefinition(Nif::FileView file);
    // Original480770: inspect immediate slots, remove the first complete Scb
    // name, or descend into the first FadeNode-space prefix and never resume
    // siblings. ASCII case-insensitive, C-string names, no generic DFS. The
    // supplied root is the ordinary prepared model's file-root equivalent.
    std::optional<std::uint32_t> findWeaponScabbard(
        Nif::FileView file, std::optional<std::uint32_t> rootRecord);
    // WEAP generation alone removes Scb before registration. A removed branch
    // containing physical bodies is outside current single-body admission.
    ActorRagdollDefinition loadWeaponReferenceRagdollDefinition(Nif::FileView file);
}

#endif
