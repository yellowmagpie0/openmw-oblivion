#include "mtphysics.hpp"

#include <components/esm4/physicalframe.hpp>
#include <components/nifbullet/ragdollvelocity.hpp>

#include <cmath>
#include <stdexcept>

namespace MWPhysics
{
    void PhysicsTaskScheduler::validatePreparedNativeFrame(const ESM4::PhysicalFrameResult& frame, float remaining)
    {
        // Validate before waiting, consuming queued jobs or publishing state.
        // Native nonpositive frames retain signed carry and execute no steps.
        if (!std::isfinite(remaining) || !std::isfinite(frame.mInputDelta) || frame.mInputDelta < 0.f
            || !std::isfinite(frame.mFrameSeconds) || !std::isfinite(frame.mSubstepSeconds)
            || frame.mSubstepCount > ESM4::MaxPhysicalSubsteps
            || (frame.mSubstepCount == 0
                ? frame.mFrameSeconds > 0.f || frame.mSubstepSeconds != 0.f
                : frame.mFrameSeconds <= 0.f || frame.mSubstepSeconds <= 0.f))
            throw std::invalid_argument("invalid prepared native physics frame");
        if (frame.mSubstepCount != 0)
            (void)NifBullet::ragdollNativeGravityDelta(
                {0, 0, NifBullet::RagdollNativeDefaultGravityZ}, frame.mSubstepSeconds);
    }

    void PhysicsTaskScheduler::applyPreparedNativeFrame(const ESM4::PhysicalFrameResult& frame, float remaining,
        std::vector<Simulation>& simulations, osg::Timer_t frameStart, unsigned int frameNumber,
        osg::Stats& stats, const WorldFrameData& worldData)
    {
        applyQueuedMovements(remaining, simulations, frameStart, frameNumber, stats, worldData, &frame);
    }
}
