#ifndef OPENMW_APPS_OPENMW_MWSOUND_CONSTANTS_H
#define OPENMW_APPS_OPENMW_MWSOUND_CONSTANTS_H

#include "regionsoundselector.hpp"
#include <components/vfs/pathutil.hpp>
#include <string_view>

namespace MWSound
{
    constexpr VFS::Path::NormalizedView battlePlaylist("battle");
    constexpr VFS::Path::NormalizedView explorePlaylist("explore");
    constexpr VFS::Path::NormalizedView titleMusic("music/special/morrowind title.mp3");
    constexpr VFS::Path::NormalizedView triumphMusic("music/special/mw_triumph.mp3");
    constexpr VFS::Path::NormalizedView deathMusic("music/special/mw_death.mp3");

    struct AudioSettings
    {
        VFS::Path::NormalizedView mTitle = titleMusic;
        std::string_view (*mPlaylist)() = nullptr;
        std::string_view mPlaylistLabel = "Music state ";
        RegionSoundSelector::Select mRegion = &RegionSoundSelector::select;
        std::string_view mRegionLabel = "Ambient region sound: ";
    };
}

#endif
