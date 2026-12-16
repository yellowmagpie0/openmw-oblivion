#include "region.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwsound/regionsoundselector.hpp>
#include <apps/openmw/mwworld/cell.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <games/oblivion/scene/climate.hpp>
#include <components/esm4/loadregn.hpp>
#include <components/misc/rng.hpp>

namespace Oblivion
{
    ESM::RefId selectRegionSound(const MWWorld::Cell& cell)
    {
        if (!cell.isEsm4())
            return MWSound::RegionSoundSelector::select(cell);
        const auto store = MWBase::Environment::get().getESMStore();
        const ESM4::Region* region = store->get<ESM4::Region>().search(cell.getRegion());
        if (region == nullptr)
            return {};
        const std::uint8_t classification = MWWorld::weatherClassification(MWBase::Environment::get().getWorld()->getCurrentWeather());
        const std::uint32_t weatherFlag = regionWeatherMask(classification);
        for (const ESM4::Region::RegionSound& sound : region->mSounds)
        {
            if (regionSoundMatches(sound.flags, sound.chance, weatherFlag,
                    static_cast<std::uint32_t>(Misc::Rng::roll0to99())))
                return ESM::RefId(sound.sound);
        }
        return {};
    }
}
