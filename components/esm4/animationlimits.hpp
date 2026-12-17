#pragma once

#include <cstdint>
#include <limits>

namespace ESM4
{
    inline constexpr unsigned MaxBlendLayers = std::numeric_limits<std::uint8_t>::max();
    inline constexpr unsigned MaxRagdollBones = 512;
    inline constexpr unsigned IdleOptional = 0x80;
    inline constexpr unsigned IdleGroupMask = IdleOptional - 1;
    inline constexpr unsigned PickIdleGroup = 4;
}
