#pragma once

#include <functional>
#include <string>
#include <string_view>

namespace MWGui
{
    struct RestRules
    {
        bool mRequireBed = false;
        bool mAllowInterruption = true;
        bool mUntilHealed = true;
        std::string_view (*mLocationError)(bool underwater) = nullptr;
        std::string_view (*mCombatError)(bool bed) = nullptr;
        std::string (*mHours)(int hours) = nullptr;
        std::string mSleepButton;
        std::string mWaitButton;
        std::string mSleepPrompt;
        std::string mWaitPrompt;
        std::function<void(bool sleeping, int completed, int total)> mAdvanceHour;
    };
}
