#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace ESM4::SequenceGroup
{
    enum Movement : unsigned { Normal, Sneak, Swim, Fly, MovementCount };
    enum Family : unsigned { Unarmed, HandToHand, OneHand, TwoHand, Staff, Bow, FamilyCount };
    inline constexpr unsigned SneakFlag = 0x400, SwimFlag = 0x800, FlyFlag = 0x2000;
    inline constexpr std::uint8_t Missing = 0xff;
    inline constexpr std::array<std::string_view, MovementCount> Movements{ "", "sneak", "swim", "fly" };
    inline constexpr std::array<std::string_view, FamilyCount> Families{ "", "handtohand", "onehand", "twohand", "staff", "bow" };
    enum Base : std::uint16_t
    {
        Idle, DynamicIdle, SpecialIdle, Forward, Backward, Left, Right,
        FastForward, FastBackward, FastLeft, FastRight, DodgeForward, DodgeBack, DodgeLeft, DodgeRight,
        TurnLeft, TurnRight, FirstAttack = 17, LastAttack = 26, BlockIdle, BlockHit, BlockAttack, Recoil, Stagger,
        FirstCast = 34, LastCast = 39
    };

    // TES4 animation IDs pack movement and weapon nibbles above the base byte.
    inline constexpr unsigned FamilyShift = 8;
    inline constexpr unsigned MovementShift = 12;
    inline constexpr unsigned FamilyMask = (1u << (MovementShift - FamilyShift)) - 1;
    inline constexpr unsigned BaseMask = (1u << FamilyShift) - 1;

    constexpr std::uint16_t pack(unsigned movement, unsigned family, unsigned base)
    {
        return static_cast<std::uint16_t>((movement << MovementShift) | (family << FamilyShift) | base);
    }
    constexpr std::uint16_t withBase(unsigned group, Base value)
    {
        return static_cast<std::uint16_t>((group & ~BaseMask) | value);
    }
    constexpr unsigned base(unsigned id) { return id & BaseMask; }
    constexpr unsigned family(unsigned id) { return (id >> FamilyShift) & FamilyMask; }
    constexpr unsigned movement(unsigned id) { return id >> MovementShift; }
}
