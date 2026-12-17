#ifndef OPENMW_ESM4_PHYSICALSCENEWORLD_H
#define OPENMW_ESM4_PHYSICALSCENEWORLD_H

#include <array>
#include <optional>

namespace ESM4
{
    struct PhysicalWorldSceneInput
    {
        bool mHasWorld;
        bool mHasAuthority;
        std::array<float, 3> mCurrentOrigin;
        std::array<float, 4> mCurrentRotation;
        std::array<float, 4> mLocalCenter;
        std::array<float, 4> mEndCenter;
        // Already converted native XYZ and an explicitly resolved scratch W.
        std::array<float, 4> mTargetPosition;
        std::array<float, 4> mTargetRotation;
        float mFrameSeconds;
    };

    struct PhysicalWorldSceneVelocities
    {
        std::array<float, 4> mLinear;
        std::array<float, 4> mAngular;
        friend bool operator==(const PhysicalWorldSceneVelocities&, const PhysicalWorldSceneVelocities&) = default;
    };

    std::optional<PhysicalWorldSceneVelocities> preparePhysicalWorldSceneVelocities(
        const PhysicalWorldSceneInput& input);

    PhysicalWorldSceneVelocities preparePhysicalForcedSceneVelocities(
        const PhysicalWorldSceneVelocities& input);
}
#endif
