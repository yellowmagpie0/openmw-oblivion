#pragma once

#include <apps/openmw/mwsound/constants.hpp>
#include <cstdint>

namespace VFS { class Manager; }

namespace Oblivion
{
    inline constexpr VFS::Path::NormalizedView triumphMusic("music/special/success.mp3");

    constexpr std::string_view musicPlaylist(bool inCombat, bool isExterior, std::uint8_t musicType)
    {
        if (inCombat)
            return "music/battle";
        if (!isExterior && musicType == 2)
            return "music/dungeon";
        if (!isExterior && musicType == 1)
            return "music/public";
        return isExterior ? "music/explore" : "music/dungeon";
    }

    MWSound::MusicSettings musicSettings(const VFS::Manager& vfs);
}
