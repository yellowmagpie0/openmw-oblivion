#pragma once

#include <string_view>

namespace Oblivion
{
    // Use the same point on the actor for breath and underwater prompts.
    inline constexpr float BreathHeightRatio = 0.875f;

    constexpr std::string_view waitLocationError(bool airborne, bool swimming, bool headUnderwater)
    {
        if (headUnderwater)
            return "sNoWaitUnderWater";
        // A floating player has no supporting ground, but can still wait.
        if (airborne && !swimming)
            return "sNoWaitWhileFalling";
        return {};
    }
}
