#pragma once

#include <cstdint>

namespace ESM4
{
    inline constexpr std::int8_t NoFactionRank = -1;
    inline constexpr int MaxDisposition = 100;
    inline constexpr int MaxFightScore = 100;
    inline constexpr int CrimeReportResponsibility = 100;
    inline constexpr int MaxJailSkillChecks = 10;

    // Picking excludes the key-only boundary. Open projectiles include it.
    inline constexpr int KeyOnlyLockLevel = 100;
    inline constexpr int MaxOpenSpellLevel = 100;

    constexpr bool belowKeyOnlyLevel(int level)
    {
        return level < KeyOnlyLockLevel;
    }

    constexpr bool openSpellSucceeds(int level, float magnitude)
    {
        return level >= 0 && level <= MaxOpenSpellLevel && static_cast<float>(level) <= magnitude;
    }
}
