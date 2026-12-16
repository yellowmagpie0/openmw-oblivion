#pragma once

#include <apps/openmw/mwworld/weather.hpp>

namespace MWWorld
{
    struct WeatherManager::Overrides
    {
        WeatherManager& mManager;

        bool forceWeatherOverride(const ESM::RefId& weatherID, bool overrideRegionalWeather);
        bool transitionWeatherOverride(const ESM::RefId& weatherID, bool overrideRegionalWeather);
        void releaseWeatherOverride();
    };

    const ClimateRules& climateRules();
    float oblivionExteriorIllumination(const MWRender::WeatherResult& weather);
}
