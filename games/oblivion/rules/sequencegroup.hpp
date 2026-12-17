#pragma once

#include <array>
#include <utility>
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
        TurnLeft,
        TurnRight,
        Equip,
        Unequip,
        AttackBow,
        AttackLeft,
        AttackRight,
        AttackPower,
        AttackForwardPower,
        AttackBackPower,
        AttackLeftPower,
        AttackRightPower,
        BlockIdle,
        BlockHit,
        BlockAttack,
        Recoil,
        Stagger,
        CastSelf = 34,
        CastTouch,
        CastTarget,
        CastSelfAlt,
        CastTouchAlt,
        CastTargetAlt,
        FirstAttack = Equip,
        LastAttack = AttackRightPower,
        FirstCast = CastSelf,
        LastCast = CastTargetAlt,
        MissingGroup = 0xffff
    };

    // Match weapon-prefixed KF stems. Check "unequip" before its "equip" suffix.
    constexpr std::uint16_t firstPersonGroup(std::string_view group)
    {
        constexpr auto suffixes = std::to_array<std::pair<std::string_view, Base>>({
            { "unequip", Unequip }, { "equip", Equip }, { "attackbow", AttackBow }, { "bowattack", AttackBow },
            { "attackleft", AttackLeft }, { "attackright", AttackRight }, { "attackpower", AttackPower },
            { "attackforwardpower", AttackForwardPower }, { "attackbackpower", AttackBackPower },
            { "attackleftpower", AttackLeftPower }, { "attackrightpower", AttackRightPower },
            { "castself", CastSelf }, { "casttouch", CastTouch }, { "casttarget", CastTarget },
            { "castselfalt", CastSelfAlt }, { "casttouchalt", CastTouchAlt }, { "casttargetalt", CastTargetAlt }
        });
        for (const auto& [suffix, id] : suffixes)
            if (group.ends_with(suffix))
                return id;
        return MissingGroup;
    }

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
