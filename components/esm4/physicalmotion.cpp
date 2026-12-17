#include <components/esm4/physicsunits.hpp>
#include "physicalmotion.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace ESM4
{
    namespace
    {
        void finite(float value)
        {
            if (!std::isfinite(value))
                throw std::invalid_argument("nonfinite native physical combat input");
        }
        void nonnegative(float value)
        {
            finite(value);
            if (value < 0)
                throw std::invalid_argument("negative native physical combat factor");
        }
        float rounded(double value)
        {
            if (!std::isfinite(value) || std::abs(value) > std::numeric_limits<float>::max())
                throw std::invalid_argument("native physical combat arithmetic overflow");
            return static_cast<float>(value);
        }
    }

    std::array<float, 3> nativeKnockbackVector(const std::array<float, 3>& delta, float force)
    {
        finite(force);
        for (float component : delta)
            finite(component);
        const float squared = rounded(double(delta[0]) * delta[0] + double(delta[1]) * delta[1]
            + double(delta[2]) * delta[2]);
        const float length = rounded(std::sqrt(double(squared)));
        if (length <= 9.999999974752427e-7f)
        {
            // Original43F350 clears the direction first; its caller still
            // multiplies all three zero components by the signed force.
            const float zero = std::copysign(0.f, force);
            return {zero, zero, zero};
        }
        const float reciprocal = rounded(1.0 / length);
        std::array<float, 3> result;
        for (std::size_t i = 0; i < result.size(); ++i)
            result[i] = rounded(double(rounded(double(delta[i]) * reciprocal)) * force);
        return result;
    }

    namespace
    {
        void validateKnockbackState(const TimedKnockbackState& state)
        {
            nonnegative(state.mRemaining);
            for (float component : state.mAcceleration)
                finite(component);
        }
        float squaredKnockback(const std::array<float, 3>& vector)
        {
            // MULPS and ADDSS store after every operation, unlike x87 length.
            const float xy = rounded(double(rounded(double(vector[0]) * vector[0]))
                + rounded(double(vector[1]) * vector[1]));
            return rounded(double(xy) + rounded(double(vector[2]) * vector[2]));
        }
    }

    TimedKnockbackState replaceNativeKnockback(const TimedKnockbackState& previous,
        const std::array<float, 3>& worldVector, float duration)
    {
        validateKnockbackState(previous);
        nonnegative(duration);
        if (duration == 0)
            throw std::invalid_argument("zero native knockback duration");
        const float reciprocal = rounded(1.0 / duration);
        TimedKnockbackState candidate{{}, duration};
        for (std::size_t i = 0; i < worldVector.size(); ++i)
        {
            finite(worldVector[i]);
            const float scaled = rounded(ESM4::PhysicsUnits::toHavok(worldVector[i]));
            candidate.mAcceleration[i] = rounded(double(scaled) * reciprocal);
        }
        // Original890854 skips on equality as well as a weaker magnitude.
        return squaredKnockback(candidate.mAcceleration) > squaredKnockback(previous.mAcceleration)
            ? candidate : previous;
    }

    std::array<float, 3> nativeKnockbackVelocity(TimedKnockbackState& state,
        const std::array<float, 3>& baseVelocity, std::uint32_t flags)
    {
        validateKnockbackState(state);
        for (float component : baseVelocity)
            finite(component);
        auto result = baseVelocity;
        if (state.mRemaining <= 0)
            state.mAcceleration = {};
        else if ((flags & 0x1800) == 0)
            for (std::size_t i = 0; i < result.size(); ++i)
                result[i] = rounded(double(rounded(double(state.mAcceleration[i]) * state.mRemaining))
                    + baseVelocity[i]);
        return result;
    }

    void advanceNativeKnockback(TimedKnockbackState& state, float elapsed)
    {
        validateKnockbackState(state);
        nonnegative(elapsed);
        if (state.mRemaining <= 0)
            return;
        const float next = rounded(double(state.mRemaining) - elapsed);
        state.mRemaining = std::max(0.f, next);
        if (next <= 0)
            state.mAcceleration = {};
    }

    bool nativeReactionSphereInFrustum(const std::array<float, 4>& sphere,
        const std::array<std::array<float, 4>, 6>& planes)
    {
        for (float value : sphere) finite(value);
        nonnegative(sphere[3]);
        for (const auto& plane : planes)
            for (float value : plane) finite(value);
        for (const auto& plane : planes)
        {
            // The original first stores the three-product sum, then subtracts
            // the plane constant and stores again before either comparison.
            const float dot = rounded(double(sphere[1]) * plane[1]
                + double(sphere[0]) * plane[0] + double(sphere[2]) * plane[2]);
            const float distance = rounded(double(dot) - plane[3]);
            finite(distance);
            if (distance <= -sphere[3]) return false;
        }
        return true;
    }

    static PhysicalBlendGains interpolatePhysicalBlend(
        const PhysicalBlendKey& first, const PhysicalBlendKey& last, float time)
    {
        const float interval = rounded(double(last.mTime) - first.mTime);
        if (interval == 0.f)
            return first.mGains;
        const float fraction = rounded((double(time) - first.mTime) / interval);
        const auto interpolate = [fraction](float from, float to) {
            return rounded((1.0 - fraction) * from + double(fraction) * to);
        };
        return {interpolate(first.mGains.mHierarchy, last.mGains.mHierarchy),
            interpolate(first.mGains.mVelocity, last.mGains.mVelocity)};
    }

    std::optional<PhysicalBlendGains> evaluatePhysicalBlend(
        std::span<const PhysicalBlendKey> keys, float time)
    {
        finite(time);
        if (keys.size() > 2)
            throw std::invalid_argument("unsupported native physical blend key count");
        for (const auto& key : keys)
        {
            finite(key.mTime);
            finite(key.mGains.mHierarchy);
            finite(key.mGains.mVelocity);
        }
        if (keys.empty())
            return std::nullopt;
        if (keys.size() == 1)
            return keys.front().mGains;
        const auto& first = keys.front();
        const auto& last = keys.back();
        if (first.mTime > last.mTime || time < first.mTime || time > last.mTime)
            throw std::invalid_argument("invalid native physical blend key interval");
        // Original8AAB0F stores the key interval, not the numerator. Even the
        // first endpoint follows interpolation (including signed-zero sums).
        return interpolatePhysicalBlend(first, last, time);
    }

    PhysicalBlendEvaluation evaluatePhysicalBlendKeys(
        std::span<const PhysicalBlendKey> keys, float time, std::uint32_t cursor)
    {
        if (keys.empty())
            return {std::nullopt, cursor};
        for (const auto& key : keys)
        {
            finite(key.mGains.mHierarchy);
            finite(key.mGains.mVelocity);
        }
        // Original8AA990 does not inspect the clock or cached segment for a
        // constant controller. Its authored key time is unused as well.
        if (keys.size() == 1)
            return {keys.front().mGains, cursor};
        finite(time);
        if (keys.size() > std::numeric_limits<std::uint32_t>::max() || cursor >= keys.size())
            throw std::invalid_argument("invalid native physical blend cursor");
        for (std::size_t i = 0; i < keys.size(); ++i)
        {
            finite(keys[i].mTime);
            if (i != 0 && keys[i - 1].mTime > keys[i].mTime)
                throw std::invalid_argument("invalid native physical blend key order");
        }
        if (keys[cursor].mTime > time)
            cursor = 0;
        // Equality retains the cached segment, including duplicate key times.
        while (cursor + 1 < keys.size() && keys[cursor + 1].mTime < time)
            ++cursor;
        if (cursor == keys.size() - 1)
            return {keys.back().mGains, cursor};
        return {interpolatePhysicalBlend(keys[cursor], keys[cursor + 1], time), cursor};
    }

    float advancePhysicalBlendClock(PhysicalBlendClock& clock, float absoluteTime, float duration)
    {
        finite(absoluteTime);
        finite(duration);
        finite(clock.mStartTime);
        finite(clock.mPreviousTime);
        finite(clock.mElapsed);
        if (duration < 0.f)
            throw std::invalid_argument("invalid native physical blend duration");
        auto next = clock;
        constexpr float sentinel = -std::numeric_limits<float>::max();
        if (next.mStartTime == sentinel)
            next.mStartTime = absoluteTime;
        if (next.mPreviousTime == sentinel)
            next.mElapsed = 0.f;
        else
        {
            const float delta = rounded(double(absoluteTime) - next.mPreviousTime);
            next.mElapsed = rounded(double(next.mElapsed) + delta);
        }
        next.mPreviousTime = absoluteTime;
        // Original715619 adds the positive-zero phase before clamping. Keep
        // this store separate from elapsed so a stored -0 yields key time +0.
        const float keyTime = rounded(double(next.mElapsed) + 0.0);
        const float result = std::clamp(keyTime, 0.f, duration);
        clock = next;
        return result;
    }

    float advancePhysicalBlendClock(PhysicalBlendClock& clock, PhysicalBlendTimeCache& cache,
        const PhysicalBlendTiming& timing, float inputTime)
    {
        for (float value : {inputTime, timing.mFrequency, timing.mPhase, timing.mStartKey, timing.mStopKey,
                 clock.mStartTime, clock.mPreviousTime, clock.mElapsed})
            finite(value);
        if (cache.mCycle != 0xffffffffu)
        {
            if (cache.mCycle > 3)
                throw std::invalid_argument("invalid native physical blend time cache");
            for (float value : {cache.mStartKey, cache.mStopKey, cache.mKeyTime, cache.mResult})
                finite(value);
        }
        auto next = clock;
        auto nextCache = cache;
        constexpr float sentinel = -std::numeric_limits<float>::max();
        if (next.mStartTime == sentinel)
            next.mStartTime = inputTime;
        float delta;
        if (next.mPreviousTime == sentinel)
        {
            next.mElapsed = 0.f;
            delta = (timing.mFlags & 1) ? 0.f : inputTime;
        }
        else
            delta = rounded(double(inputTime) - next.mPreviousTime);
        next.mElapsed = rounded(double(timing.mFrequency) * delta + next.mElapsed);
        next.mPreviousTime = inputTime;
        const float keyTime = rounded(double(next.mElapsed) + timing.mPhase);
        const std::uint32_t cycle = (timing.mFlags >> 1) & 3u;
        float result;
        if (cache.mCycle == cycle && cache.mStopKey == timing.mStopKey
            && cache.mStartKey == timing.mStartKey && cache.mKeyTime == keyTime)
            result = cache.mResult;
        else
        {
            result = keyTime;
            if (cycle <= 1)
            {
                const float interval = rounded(double(timing.mStopKey) - timing.mStartKey);
                if (interval == 0.f)
                    result = timing.mStartKey;
                else if (cycle == 0)
                {
                    const float offset = rounded(double(keyTime) - timing.mStartKey);
                    const float remainder = rounded(std::fmod(double(offset), double(interval)));
                    result = rounded(double(remainder) + timing.mStartKey);
                    if (result < timing.mStartKey)
                        result = rounded(double(result) + interval);
                }
                else
                {
                    const float period = rounded(double(interval) + interval);
                    float remainder = rounded(std::fmod(double(keyTime), double(period)));
                    if (remainder < 0.f)
                        remainder = rounded(double(remainder) + period);
                    // Native ping-pong uses the unshifted key time. Reflection
                    // and start-key addition share one final float store.
                    result = rounded((remainder >= interval ? double(period) - remainder : double(remainder))
                        + timing.mStartKey);
                }
            }
            // Original7157B1 tests Stop first and only then Start. Recovery's
            // startKey=1 can exceed a configured duration; retain that order.
            if (result > timing.mStopKey)
                result = timing.mStopKey;
            else if (result < timing.mStartKey)
                result = timing.mStartKey;
            if (timing.mFlags & 0x10)
                result = rounded(double(timing.mStopKey) - (double(result) - timing.mStartKey));
            nextCache = {cycle, timing.mStopKey, timing.mStartKey, keyTime, result};
        }
        clock = next;
        cache = nextCache;
        return result;
    }
}
