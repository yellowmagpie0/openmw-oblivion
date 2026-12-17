#pragma once

namespace ESM4
{
    inline constexpr int MaxRepathAttempts = 8;
    inline constexpr double MaxDetectionScore = 100.0;
    inline constexpr double NeutralDetectionScore = MaxDetectionScore / 2;
    inline constexpr int ConcealedAwareness = -100;
}
