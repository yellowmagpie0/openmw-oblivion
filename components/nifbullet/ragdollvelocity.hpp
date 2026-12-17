#ifndef OPENMW_COMPONENTS_NIFBULLET_RAGDOLLVELOCITY_HPP
#define OPENMW_COMPONENTS_NIFBULLET_RAGDOLLVELOCITY_HPP

#include <components/esm4/physicsunits.hpp>
#include <osg/Vec3f>
#include <optional>
#include <array>
#include <cstdint>
#include <components/esm4/physicalsceneworld.hpp>

namespace NifBullet
{
    inline constexpr float RagdollNativeDefaultGravityZ = ESM4::PhysicsUnits::DefaultGravityZ;

    // Zero mass requires special handling when computing inverse mass.
    float ragdollNativeInverseMass(float mass);

    std::array<float, 4> ragdollNativeLinearVelocityAfterForce(const std::array<float, 4>& current,
        float inverseMass, float frameSeconds, const std::array<float, 4>& force);

    // Radial impulses add to the current linear velocity.
    std::array<float, 4> ragdollNativeLinearVelocityAfterPhysicalHit(
        const std::array<float, 4>& current, const osg::Vec3f& center,
        const osg::Vec3f& source, float inverseMass, std::uint32_t packedFilter, float force);

    // Apply gravity before damping and speed limits.
    osg::Vec3f ragdollNativeGravityDelta(const osg::Vec3f& gravity, float frameSeconds);

    struct RagdollNativeVelocities
    {
        osg::Vec3f mLinear;
        osg::Vec3f mAngular;
    };

    // Blend current velocities with the prepared targets.
    RagdollNativeVelocities ragdollNativeBlendVelocities(const RagdollNativeVelocities& current,
        const RagdollNativeVelocities& target, float velocityGain, float inverseFrameSeconds,
        std::optional<float> worldGravityZ);

    struct RagdollNativeTargetPose
    {
        osg::Vec3f mPosition;
        // Native quaternion layout X,Y,Z,W; world/native length units.
        std::array<float, 4> mRotation;
    };

    RagdollNativeTargetPose ragdollNativeBlendTargetPose(const RagdollNativeTargetPose& physical,
        const RagdollNativeTargetPose& animated, float hierarchyGain);

    // Prepare native target velocities from desired body origin/rotation,
    // body-local COM and current world COM/rotation. Caller resolves the
    // effective motion limits (including alternate keyframed motion).
    // Quaternion normalization uses portable reciprocal square root rather
    // than a CPU-specific approximate RSQRT instruction.
    RagdollNativeVelocities ragdollNativeTargetVelocities(const osg::Vec3f& localCenterOfMass,
        const osg::Vec3f& currentCenterOfMass, const std::array<float, 4>& currentRotation,
        const RagdollNativeTargetPose& target, float inverseFrameSeconds,
        float maximumLinearVelocity, float maximumAngularVelocity);

    struct RagdollMotionLimits
    {
        float mLinearDamping;
        float mAngularDamping;
        float mMaxLinearVelocity;
        float mAngularLimit;
    };

    // Loaded bodies always use a linear limit of 250 and keep their authored angular limit.
    RagdollMotionLimits ragdollLoadedMotionLimits(float linearDamping, float angularDamping,
        float maxLinearVelocity, float maxAngularVelocity);

    // Full packed velocity stores; squared reductions use XYZ, while delta,
    // damping and selected cap stores affect all four lanes. Explicit native
    // linear delta; World/transform/activation preparation remains caller-owned.
    ESM4::PhysicalWorldSceneVelocities ragdollNativePackedVelocityStep(
        const ESM4::PhysicalWorldSceneVelocities& input, const RagdollMotionLimits& limits,
        float frameSeconds, const std::array<float, 4>& linearDelta);

    // Original sphere/box-motion velocity stores, in native units: the supplied
    // velocity delta precedes damping, linear speed and angular rotation caps.
    // This does not integrate a transform or prepare a world gravity delta.
    RagdollNativeVelocities ragdollNativeVelocityStep(const RagdollNativeVelocities& input,
        const RagdollMotionLimits& limits, float frameSeconds, const osg::Vec3f& linearDelta);
}

#endif
