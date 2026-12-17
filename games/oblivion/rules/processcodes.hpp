#pragma once

#include <cstdint>

namespace ESM4
{
    // Signed High-process action codes. An absent optional is distinct from idle.
    namespace ProcessAction
    {
        inline constexpr std::int16_t Idle = -1;
        inline constexpr std::int16_t AttackWindup = 2;
        inline constexpr std::int16_t AttackRelease = 3;
        inline constexpr std::int16_t DrawBow = 4;
        inline constexpr std::int16_t ArrowAttached = 5;
        inline constexpr std::int16_t Block = 6;
        inline constexpr std::int16_t Recoil = 7;
        inline constexpr std::int16_t Stagger = 8;
        inline constexpr std::int16_t BlockingDodge = 9;
        inline constexpr std::int16_t PlayIdle = 11;
    }

    // Raw actor life states are separate from ActorLifePhase in the save.
    // The two refresh states share a death callback but differ for crime witnesses.
    namespace NativeLife
    {
        inline constexpr unsigned RefreshWithoutWitness = 3;
        inline constexpr unsigned RefreshWithWitness = 5;
        inline constexpr unsigned EssentialUnconscious = 6;

        constexpr bool deadOrDying(unsigned state) { return state == 1 || state == 2; }
        constexpr bool skipHealthCallback(unsigned state)
        {
            return deadOrDying(state) || state == EssentialUnconscious;
        }
    }

    // Native knocked-state byte, separate from the action and life-state fields.
    namespace Knocked
    {
        inline constexpr std::int8_t Upright = 0;
        inline constexpr std::int8_t HitDown = 1;
        inline constexpr std::int8_t HitEntry = 2;
        inline constexpr std::int8_t Incapacitated = 3;
        inline constexpr std::int8_t FatigueEntry = 4;
        inline constexpr std::int8_t GetUpPending = 5;
        inline constexpr std::int8_t GetUpPlaying = 6;
    }
}
