#pragma once

namespace ESM4
{
    inline constexpr int FullPercent = 100;
    constexpr float resistanceMultiplier(float percent)
    {
        const float remaining = 1.f - percent / FullPercent;
        return remaining > 0.f ? remaining : 0.f;
    }
}

namespace ESM4::RandomDraw
{
    inline constexpr unsigned PercentileCount = FullPercent;
    inline constexpr unsigned RawMaximum = 32767;

    constexpr bool validRaw(unsigned value) { return value <= RawMaximum; }
    constexpr bool validPercentile(unsigned value) { return value < PercentileCount; }
    constexpr double rawFraction(unsigned value) { return static_cast<double>(value) / RawMaximum; }
}
