#pragma once

#include <cstdint>
#include <array>
#include <optional>
#include <span>
#include <cstddef>
#include <string_view>

namespace ESM4
{
    // Original47DA70/47F7B0: sphere(x,y,z,r), planes(nx,ny,nz,d)
    // using normal.dot(point)-d. A sphere tangent on the negative side is
    // outside, including a zero-radius point exactly on a plane.
    bool nativeReactionSphereInFrustum(const std::array<float, 4>& sphere,
        const std::array<std::array<float, 4>, 6>& planes);

    struct PhysicalBlendGains
    {
        float mHierarchy;
        float mVelocity;
        friend bool operator==(const PhysicalBlendGains&, const PhysicalBlendGains&) = default;
    };

    struct PhysicalBlendKey
    {
        float mTime;
        PhysicalBlendGains mGains;
        friend bool operator==(const PhysicalBlendKey&, const PhysicalBlendKey&) = default;
    };

    // The native one-shot transition creates at most two keys. Empty keys
    // leave gains unchanged; one key is constant. Two-key evaluation requires
    // a caller-clamped time and keeps the native float-store boundaries.
    std::optional<PhysicalBlendGains> evaluatePhysicalBlend(
        std::span<const PhysicalBlendKey> keys, float time);

    struct PhysicalBlendEvaluation
    {
        std::optional<PhysicalBlendGains> mGains;
        std::uint32_t mCursor;
    };

    // Original8AA990 general authored-key evaluation with an explicit cached
    // lower segment cursor. Return the next cursor without mutating input.
    // Empty/single-key paths ignore unused time/cursor fields. Ordered multi-key
    // input extrapolates before the first key and retains a terminal last-key
    // cursor after the final key. Used times and gains must remain finite.
    PhysicalBlendEvaluation evaluatePhysicalBlendKeys(
        std::span<const PhysicalBlendKey> keys, float time, std::uint32_t cursor);

    struct PhysicalBlendClock
    {
        // Original NiTimeController sentinel (-FLT_MAX), not an actor timer.
        float mStartTime = -3.40282346638528859812e+38F;
        float mPreviousTime = -3.40282346638528859812e+38F;
        float mElapsed = 0.f;
        friend bool operator==(const PhysicalBlendClock&, const PhysicalBlendClock&) = default;
    };

    // Absolute, speed1, phase0, one-shot controller clock (flags0xc5).
    // The returned key time is clamped; stored elapsed time is not. The first
    // update establishes the origin. This is not native controller attachment.
    float advancePhysicalBlendClock(PhysicalBlendClock& clock, float absoluteTime, float duration);

    struct PhysicalBlendTiming
    {
        std::uint16_t mFlags;
        float mFrequency, mPhase, mStartKey, mStopKey;
        friend bool operator==(const PhysicalBlendTiming&, const PhysicalBlendTiming&) = default;
    };

    // Original7155A0 uses a shared last-result cache. Its identity includes
    // cycle mode, bounds and uncycled key time, but excludes the reverse flag.
    // The runtime authority owns this cache; it is not static helper state.
    struct PhysicalBlendTimeCache
    {
        std::uint32_t mCycle = 0xffffffffu;
        float mStopKey = 0.f, mStartKey = 0.f, mKeyTime = 0.f, mResult = 0.f;
        friend bool operator==(const PhysicalBlendTimeCache&, const PhysicalBlendTimeCache&) = default;
    };

    // General finite-bound controller clock, including reversed raw bounds.
    // Clamp tests Stop before Start. Stage clock/cache writes
    // together; malformed inputs or arithmetic overflow leave both unchanged.
    // Controller active/attachment/update eligibility belongs to the caller.
    float advancePhysicalBlendClock(PhysicalBlendClock& clock, PhysicalBlendTimeCache& cache,
        const PhysicalBlendTiming& timing, float inputTime);

    // Original Havok character storage, in its native units. This pulse is
    // separate from gravity/inertia and is replaced only by a stronger pulse.
    struct TimedKnockbackState
    {
        std::array<float, 3> mAcceleration{};
        float mRemaining = 0;
        friend bool operator==(const TimedKnockbackState&, const TimedKnockbackState&) = default;
    };
    std::array<float, 3> nativeKnockbackVector(const std::array<float, 3>& delta, float force);
    TimedKnockbackState replaceNativeKnockback(const TimedKnockbackState& previous,
        const std::array<float, 3>& worldVector, float duration);
    // Composition and expiry are separate operations. The movement adapter
    // must resolve their ordering from the original dispatcher.
    std::array<float, 3> nativeKnockbackVelocity(TimedKnockbackState& state,
        const std::array<float, 3>& baseVelocity, std::uint32_t flags);
    void advanceNativeKnockback(TimedKnockbackState& state, float elapsed);
}
