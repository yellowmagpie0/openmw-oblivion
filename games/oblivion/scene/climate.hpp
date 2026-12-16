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

    void sampleAtmosphere(MWRender::Atmosphere& result, const Weather& current, const Weather* next, float factor,
        float hour, const TimeOfDaySettings& settings);
    const ClimateRules& climateRules();
    float oblivionExteriorIllumination(const MWRender::WeatherResult& weather);
}
