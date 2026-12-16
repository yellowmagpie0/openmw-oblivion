#pragma once

#include <components/esm/refid.hpp>
#include <algorithm>
#include <cstdint>

namespace MWWorld { class Cell; }

namespace Oblivion
{
    ESM::RefId selectRegionSound(const MWWorld::Cell& cell);

    inline std::uint32_t regionWeatherMask(std::uint8_t weatherClassification)
    {
        constexpr std::uint8_t cloudy = 2;
        constexpr std::uint8_t rainy = 4;
        constexpr std::uint8_t snow = 8;
        if ((weatherClassification & snow) != 0)
            return 8;
        if ((weatherClassification & rainy) != 0)
            return 4;
        if ((weatherClassification & cloudy) != 0)
            return 2;
        return 1;
    }

    inline std::uint32_t regionSoundChance(std::uint32_t encodedChance)
    {
        // TES4 RDSD stores percent in units of 1/100000 (1,500,000 is 15%).
        return std::min(encodedChance / 100000, 100u);
    }

    inline bool regionSoundMatches(
        std::uint32_t flags, std::uint32_t encodedChance, std::uint32_t weatherMask, std::uint32_t roll)
    {
        return (flags & weatherMask) != 0 && roll < regionSoundChance(encodedChance);
    }
}
