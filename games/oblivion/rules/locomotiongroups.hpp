#pragma once

#include "sequencegroup.hpp"

#include <utility>

namespace ESM4::SequenceGroup
{
    // Native slot 0, except SpecialIdle which belongs to slot 4.
    inline constexpr auto Locomotion = std::to_array<std::pair<std::string_view, std::uint16_t>>({
        { "idle", Idle }, { "dynamicidle", DynamicIdle }, { "forward", Forward }, { "backward", Backward },
        { "left", Left }, { "right", Right }, { "fastforward", FastForward }, { "fastbackward", FastBackward },
        { "fastleft", FastLeft }, { "fastright", FastRight }, { "dodgeforward", DodgeForward },
        { "dodgeback", DodgeBack }, { "dodgeleft", DodgeLeft }, { "dodgeright", DodgeRight },
        { "turnleft", TurnLeft }, { "turnright", TurnRight }
    });

    constexpr std::string_view dodgeName(std::uint16_t group)
    {
        if (group >= DodgeForward && group <= DodgeRight)
            for (const auto& [name, id] : Locomotion)
                if (id == group)
                    return name;
        return {};
    }
}
