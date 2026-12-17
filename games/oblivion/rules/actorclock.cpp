#include "actorclock.hpp"

#include <cmath>
#include <stdexcept>

namespace ESM4
{
    float normalizeActorManagerTime(float time) noexcept
    {
        return !std::isfinite(time) || time > ESM4::ActorClockLimitSeconds ? 0.f : time;
    }

    float advanceActorManagerTime(float time, float elapsed) noexcept
    {
        return normalizeActorManagerTime(static_cast<float>(double(time) + elapsed));
    }

    float actorManagerTimeAfterHour(float time, float timeScale) noexcept
    {
        const float elapsed = static_cast<float>(SecondsPerGameHour / timeScale);
        return advanceActorManagerTime(time, elapsed);
    }

    float actorUpdateDuration(float time, float previousTime)
    {
        if (!std::isfinite(time) || !std::isfinite(previousTime))
            throw std::invalid_argument("native actor update clock must be finite");
        if (previousTime > time || previousTime < 0.f)
        {
            constexpr float startupWindowSeconds = .3f;
            return time > 0.f && time < startupWindowSeconds ? time : 0.f;
        }
        return static_cast<float>(double(time) - previousTime);
    }
}
