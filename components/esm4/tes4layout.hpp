#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace ESM4::Tes4Layout
{
    // Wire sizes, independent of host alignment.
    inline constexpr std::size_t Word = sizeof(std::uint32_t);
    namespace Condition
    {
        inline constexpr auto Comparison = Word;
        inline constexpr auto Function = Comparison + Word;
        inline constexpr auto FirstParameter = Function + Word;
        inline constexpr auto SecondParameter = FirstParameter + Word;
        inline constexpr auto LegacySize = SecondParameter + Word; // CTDT
        inline constexpr auto Size = LegacySize + Word; // CTDA adds an opaque word
        inline constexpr auto ExtendedRunOn = Size;
        inline constexpr auto ExtendedMaximum = Size + 3 * Word;

        constexpr bool nativeSize(std::size_t size) { return size == LegacySize || size == Size; }
    }

    inline constexpr auto WeatherChanceSize = Word + Word;
    inline constexpr auto WeatherSoundSize = Word + Word;
    inline constexpr auto RegionGrassSize = Word + Word;
    inline constexpr std::size_t RegionObjectSize = 52;
    inline constexpr auto LevelledEntrySize = 3 * Word;
    inline constexpr auto LoadingScreenLocationSize = 3 * Word;
    inline constexpr std::array WaterReferences{ std::size_t{ 0 }, Word, 2 * Word };
    inline constexpr auto RelatedWaterSize = WaterReferences.size() * Word;
    inline constexpr std::array<std::size_t, 5> WaterDataSizes{ 2, 42, 62, 86, 102 };

    inline constexpr std::size_t NpcAI = 12;
    inline constexpr std::size_t NpcConfig = 16;
    inline constexpr std::size_t NpcStats = 33;
    inline constexpr std::size_t RaceData = 36;
}
