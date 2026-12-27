#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>

namespace Oblivion::Ui
{
    // A spell can supply multiple effects or be cast again before it expires.
    // Keep the clock of the application which will remove its last HUD icon.
    struct EffectTimer
    {
        std::optional<float> mRemaining;
        float mDuration = 0;

        void include(float remaining, float duration = 0)
        {
            if (remaining > mRemaining.value_or(0))
            {
                mRemaining = remaining;
                mDuration = duration;
            }
            else if (remaining == mRemaining)
                mDuration = std::max(mDuration, duration);
        }
    };

    // The Health_Bar flip controller orders frames from full to empty.
    inline std::size_t meterFrame(float fraction, std::size_t count)
    {
        if (count < 2)
            return 0;
        return std::lround((1.f - std::clamp(fraction, 0.f, 1.f)) * (count - 1));
    }
}
