#pragma once

#include <cstdint>

namespace ESM4
{
    namespace AnimationCategory
    {
        inline constexpr unsigned FirstAttack = 4;
        inline constexpr unsigned Cast = 5;
        inline constexpr unsigned AttackBow = 7;
    }

    namespace MotionState
    {
        enum Code : std::uint32_t { Grounded = 0, Airborne = 2, Flying = 4, Swimming = 5 };
        inline constexpr std::uint8_t FirstJumpGroup = 40;
        inline constexpr std::uint8_t LastJumpGroup = 42;
    }

    constexpr float meleeBlendSeconds(std::int8_t frames)
    {
        constexpr double framesPerSecond = 30.;
        constexpr float fallbackSeconds = .1f;
        return frames == 0 ? fallbackSeconds : static_cast<float>(frames / framesPerSecond);
    }
}
