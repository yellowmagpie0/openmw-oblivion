#pragma once

#include <components/misc/constants.hpp>

#include <algorithm>
#include <cmath>

namespace ESM4
{
    // Compiled fJumpFall* defaults. Oblivion.esm overrides TimeMult.
    struct FallSettings
    {
        float mVelocityMin = 600.f;
        float mTimeMin = .2f;
        float mTimeBase = 0.f;
        float mTimeMult = 20.f;
        float mSkillBase = 1.25f;
        float mSkillMult = -.01f;
    };

    inline float fallDamage(float descent, float acrobatics, const FallSettings& settings)
    {
        // The original timer counts only time above the minimum downward
        // speed. Approximate it from the solver's accumulated drop under
        // constant gravity. ResetFallDamageTimer clears that same drop.
        constexpr float gravity = Constants::GravityConst * Constants::UnitsPerMeter;
        const float time = std::sqrt(2.f * std::max(0.f, descent) / gravity) - settings.mVelocityMin / gravity;
        if (time <= settings.mTimeMin)
            return 0.f;
        const float damage = settings.mTimeBase + time * settings.mTimeMult;
        return std::max(0.f, damage * (settings.mSkillBase + settings.mSkillMult * acrobatics));
    }
}
