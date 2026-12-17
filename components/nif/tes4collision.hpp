#pragma once

#include "tes4layers.hpp"

#include <cstdint>

namespace Nif::Tes4Collision
{
    // The node flags, controller flags and packed filter use independent layouts.
    namespace Node
    {
        inline constexpr std::uint16_t Active = 1;
        inline constexpr std::uint16_t WriteLocal = 0x8;
        inline constexpr std::uint16_t WorldDriven = 0x20;
        inline constexpr std::uint16_t FirstSync = 0x40;
        inline constexpr std::uint16_t PhysicsDrive = 0x100;
    }

    namespace Controller
    {
        inline constexpr std::uint16_t CycleMask = 6;
        inline constexpr std::uint16_t Clamp = 4;
        inline constexpr std::uint16_t Active = 8;
        inline constexpr std::uint16_t ClearKeys = 0x40;
        inline constexpr std::uint16_t RemoveVelocity = 0x80;
        inline constexpr std::uint16_t RestoreGains = 0x100;
    }

    namespace Filter
    {
        inline constexpr unsigned BodyLayer = 8;
        inline constexpr unsigned SuppressionExemptLayer = 29;
        inline constexpr std::uint32_t Suppressed = 0x4000;
        inline constexpr std::uint32_t ExcludeAdjacent = 0x8000;
        inline constexpr std::uint32_t SystemGroup = 0xffff0000u;
        inline constexpr unsigned BoneBits = 5;
        inline constexpr unsigned BoneCount = 1u << BoneBits;
        constexpr unsigned bone(std::uint32_t packed) { return (packed >> 8) & (BoneCount - 1); }
    }
}
