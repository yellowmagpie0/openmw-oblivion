#include "music.hpp"
#include "region.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwmechanics/actorutil.hpp>
#include <apps/openmw/mwworld/cellstore.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <components/esm4/loadcell.hpp>
#include <components/vfs/manager.hpp>

namespace Oblivion
{
    static std::string_view currentPlaylist()
    {
        const auto world = MWBase::Environment::get().getWorld();
        const MWWorld::ConstPtr player = world->getPlayerPtr();
        if (!player.isInCell())
            return {};
        const MWWorld::Cell& cell = *player.getCell()->getCell();
        const bool exterior = cell.isExterior() || cell.isQuasiExterior();
        const std::uint8_t musicType = cell.isEsm4() ? cell.getEsm4().mMusicType : 0;
        const bool nearbyFight = MWMechanics::isPlayerInCombat() && world->getPlayer().enemiesNearby();
        return musicPlaylist(nearbyFight, exterior, musicType);
    }

    MWSound::AudioSettings audioSettings(const VFS::Manager& vfs)
    {
        constexpr VFS::Path::NormalizedView title("music/special/tes4title.mp3");
        MWSound::AudioSettings settings;
        settings.mRegion = &selectRegionSound;
        settings.mRegionLabel = "M10 native ambient region sound: ";
        if (vfs.exists(title))
        {
            settings.mTitle = title;
            settings.mPlaylist = &currentPlaylist;
            settings.mPlaylistLabel = "M10 native music state ";
        }
        return settings;
    }
}
