#ifndef OPENMW_COMPONENTS_ESM4_NATIVECLAMPFRAME_H
#define OPENMW_COMPONENTS_ESM4_NATIVECLAMPFRAME_H

#include "nativeclampsequence.hpp"

namespace ESM4
{
    NativeClampSequenceState advanceNativeResidentClampSequence(const NativeClampSequenceState& state,
        float previousAnimationClock, float animationClock, float frequency, float begin, float end,
        const std::array<float, 2>& keyTimes, float retirementDuration,
        bool freezeSlot = false, std::optional<float> transitionFrame = std::nullopt);
}

#endif
