#pragma once

#include <algorithm>
#include <array>
#include <cstddef>

namespace Oblivion::Lockpick
{
    inline constexpr std::size_t MaxTumblers = 5;
    // The mechanism has five permanent housings. Distribute the free
    // tumblers symmetrically and retain a compact ordinal for saved progress.
    constexpr int column(int count, int index)
    {
        if (count <= 2)
            return 3 - count + index * 2;
        if (count == 3)
            return index * 2;
        if (count == 4 && index >= 2)
            return index + 1;
        return index;
    }

    constexpr int tumbler(int count, int slot)
    {
        for (int i = 0; i < count; ++i)
            if (column(count, i) == slot)
                return i;
        return -1;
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
