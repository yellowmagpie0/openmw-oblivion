#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace Oblivion::Lockpick
{
    // The display categories use inclusive upper bounds. Whether a
    // particular spell or lockpick can open the lock is a separate rule.
    constexpr int difficulty(int level, const auto& setting)
    {
        struct Threshold
        {
            std::string_view mSetting;
            std::int32_t mDefault;
        };
        constexpr std::array thresholds{ Threshold{ "iLockLevelMaxVeryEasy", 7 }, Threshold{ "iLockLevelMaxEasy", 20 },
            Threshold{ "iLockLevelMaxAverage", 40 }, Threshold{ "iLockLevelMaxHard", 80 },
            Threshold{ "iLockLevelMaxVeryHard", 99 } };
        int category = 0;
        for (const auto& [key, value] : thresholds)
        {
            if (level <= setting(key, value))
                break;
            ++category;
        }
        return category;
    }
}
