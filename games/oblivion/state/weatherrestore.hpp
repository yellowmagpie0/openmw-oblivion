#pragma once

#include "weatherstate.hpp"
#include <apps/openmw/mwworld/weather.hpp>

namespace MWWorld
{
    // Detached restore data: static region defaults plus accepted saved overlays.
    // Preparation does not roll weather, publish sound, or borrow outgoing regions.
    struct PreparedWeatherRestore
    {
        ESM4::WeatherState mState;
        std::map<ESM::RefId, RegionWeather> mRegions;
    };

    PreparedWeatherRestore prepareWeatherRestore(const ESM4::WeatherState& state,
        std::size_t weatherCount, std::map<ESM::RefId, RegionWeather> regions,
        std::span<const ESM::FormKey> identities = {});

    struct WeatherManager::Persistence
    {
        static void write(const WeatherManager& manager, ESM::ESMWriter& writer);
        static void read(WeatherManager& manager, ESM::ESMReader& reader);
        // Only the next clear may make this plan publishable. Copies cannot replay it.
        static std::function<bool()> prepare(WeatherManager& manager, const ESM4::WeatherState& state);

    private:
        static void apply(WeatherManager& manager, PreparedWeatherRestore& prepared);
    };
}
