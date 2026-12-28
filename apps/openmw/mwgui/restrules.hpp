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
        // A game can permit resting at the water surface and handle
        // location-specific refusals with a modal prompt.
        bool (*mRejectLocation)(bool inWater, bool inAir) = nullptr;
        std::string_view (*mCombatError)(bool bed) = nullptr;
        std::string (*mHours)(int hours) = nullptr;
        std::string mSleepButton;
        std::string mWaitButton;
        std::string mSleepPrompt;
        std::string mWaitPrompt;
        std::function<void(bool sleeping, int completed, int total)> mAdvanceHour;
    };
}
