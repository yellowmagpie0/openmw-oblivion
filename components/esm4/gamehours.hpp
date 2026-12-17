#pragma once

#include <chrono>

namespace ESM4
{
    inline constexpr int HoursPerGameDay = std::chrono::duration_cast<std::chrono::hours>(std::chrono::days{1}).count();

    constexpr double elapsedGameHours(double days, double hour)
    {
        return days * HoursPerGameDay + hour;
    }
}
