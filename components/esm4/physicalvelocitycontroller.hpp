#ifndef OPENMW_ESM4_PHYSICALVELOCITYCONTROLLER_H
#define OPENMW_ESM4_PHYSICALVELOCITYCONTROLLER_H

#include "physicalmotion.hpp"

#include <array>
#include <optional>

namespace ESM4
{
    struct PhysicalVelocityControllerState
    {
        PhysicalBlendTiming mTiming{0, 1.f, 0.f, 0.f, 0.f};
        PhysicalBlendClock mClock;
        std::array<float, 4> mForceVector{};
        float mFrameDelta = 0.016f;
        friend bool operator==(const PhysicalVelocityControllerState&, const PhysicalVelocityControllerState&) = default;
    };

    PhysicalVelocityControllerState preparePhysicalVelocityController(
        const std::optional<PhysicalVelocityControllerState>& previous, const std::array<float, 4>& sourceVector,
        float duration, bool hasPhysicalBody, float inverseMass, float linearDamping);

    // Replace the previous hit vector and timing together.
    PhysicalVelocityControllerState preparePhysicalHitVelocityController(
        const std::optional<PhysicalVelocityControllerState>& previous, const std::array<float, 4>& sourceVector,
        bool hasPhysicalBody, float inverseMass, float linearDamping, float resolvedMassMultiplier);

    struct PhysicalVelocityControllerUpdate
    {
        PhysicalVelocityControllerState mController;
        PhysicalBlendTimeCache mTimeCache;
        std::optional<std::array<float, 4>> mForce;
    };

    PhysicalVelocityControllerUpdate advancePhysicalVelocityController(
        const PhysicalVelocityControllerState& controller, const PhysicalBlendTimeCache& timeCache,
        bool hasTarget, std::optional<float> hierarchyGain, bool hasPhysicalBody, float inputTime);
}

#endif
