#pragma once

namespace ESM4::Movement
{
    constexpr float carryingCapacity(float strength)
    {
        constexpr float capacityPerStrength = 5.f;
        return strength * capacityPerStrength;
    }
    constexpr float breathSeconds(float endurance)
    {
        constexpr float baseSeconds = 4.f;
        constexpr float secondsPerEndurance = 0.3f;
        return baseSeconds + endurance * secondsPerEndurance;
    }

    inline constexpr float CreatureJumpAcrobatics = 50.f;
    inline constexpr float BaseWalkSpeed = 90.f;
    inline constexpr float SpeedContribution = 0.4f;
    inline constexpr float FullLoadPenalty = 0.4f;
    inline constexpr float SneakMultiplier = 0.6f;
    inline constexpr float RunMultiplier = 3.f;
    inline constexpr float BaseJumpHeight = 64.f;
    inline constexpr float RunFatiguePerSecond = 8.f;
    inline constexpr float JumpFatigue = 30.f;
    inline constexpr float FatigueRecoveryPerSecond = 10.f;
}
