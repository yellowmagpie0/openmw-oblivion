#pragma once

#include <cstdint>

namespace ESM4::FurnitureMarker
{
    inline constexpr unsigned Count = 30;
    inline constexpr std::uint32_t Chair = 1u << Count;
    inline constexpr std::uint32_t Bed = Chair << 1;
    inline constexpr std::uint32_t KindMask = Chair | Bed;
    constexpr std::uint32_t kind(std::uint32_t flags) { return flags & KindMask; }
    constexpr bool active(std::uint32_t flags, unsigned marker)
    {
        return marker < Count && (flags & (1u << marker)) != 0;
    }
    enum Phase : std::uint8_t { Enter = 2, Occupied = 3, Leave = 4 };
    inline constexpr auto PhaseCount = Leave - Enter + 1;
}
