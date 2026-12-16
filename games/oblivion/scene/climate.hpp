#pragma once

#include <apps/openmw/mwworld/weather.hpp>

namespace MWWorld
{
    const ClimateRules& climateRules();
    float oblivionExteriorIllumination(const MWRender::WeatherResult& weather);
}
