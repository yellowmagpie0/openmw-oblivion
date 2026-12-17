#pragma once

#include <algorithm>
#include <array>
#include <cstddef>

namespace Oblivion::Lockpick
{
    inline constexpr std::size_t MaxTumblers = 5;
    inline constexpr int Inset = 4;
    inline constexpr int Pitch = 76;
    inline constexpr int ButtonWidth = Pitch - 2 * Inset;
    inline constexpr int ButtonHeight = 94;
    inline constexpr int PinWidth = ButtonWidth - 2 * Inset;
    inline constexpr int PinHeight = 22;
    inline constexpr int Top = 6;
    inline constexpr int Bottom = ButtonHeight - PinHeight - Inset;

    constexpr int columnLeft(int width, int count, int index)
    {
        return (width - Pitch * count) / 2 + index * Pitch + Inset;
    }

    inline constexpr float FallSeconds = 0.28f;
    constexpr float riseSeconds(unsigned lift, unsigned index)
    {
        constexpr std::array cycle{ 0.48f, 0.32f, 0.57f, 0.40f };
        return cycle[(lift + index) % cycle.size()];
    }

    constexpr float holdSeconds(int security)
    {
        constexpr float minimumSeconds = 0.15f;
        constexpr float secondsPerPoint = 0.0014f;
        constexpr int skillCap = 100;
        return minimumSeconds + std::clamp(security, 0, skillCap) * secondsPerPoint;
    }

    constexpr int droppedTumblers(int security)
    {
        constexpr int novicePenalty = 4;
        constexpr int pointsPerRank = 25;
        return std::max(0, novicePenalty - security / pointsPerRank);
    }
}
