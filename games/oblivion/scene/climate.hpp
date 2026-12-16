#pragma once

#include <apps/openmw/mwworld/weather.hpp>

namespace ESM4
{
    struct Weather;
}

namespace MWWorld
{
    struct Weather::Source
    {
        const ESM4::Weather& mRecord;
    };

    struct Weather::Climate
    {
        explicit Climate(const ESM4::Weather& weather);

        std::string mUpperCloudTexture;
        float mUpperCloudSpeed = 0.f;
        TimeOfDayInterpolator<osg::Vec4f> mCloudColor{ {}, {}, {}, {} };
        TimeOfDayInterpolator<osg::Vec4f> mUpperCloudColor{ {}, {}, {}, {} };
        TimeOfDayInterpolator<osg::Vec4f> mLowerSkyColor{ {}, {}, {}, {} };
        TimeOfDayInterpolator<osg::Vec4f> mHorizonColor{ {}, {}, {}, {} };
        TimeOfDayInterpolator<float> mFogNear{ 0.f, 0.f, 0.f, 0.f };
        TimeOfDayInterpolator<float> mFogFar{ 0.f, 0.f, 0.f, 0.f };
        bool mUseExactFog = false;
        MWRender::HdrLighting mHdrLighting;
        std::uint8_t mNativeClassification = 0;
    };

    inline std::uint8_t weatherClassification(const Weather& weather)
    {
        return weather.mClimate ? weather.mClimate->mNativeClassification : 0;
    }

    struct WeatherManager::Overrides
    {
        WeatherManager& mManager;

        bool forceWeatherOverride(const ESM::RefId& weatherID, bool overrideRegionalWeather);
        bool transitionWeatherOverride(const ESM::RefId& weatherID, bool overrideRegionalWeather);
        void releaseWeatherOverride();
    };

    void sampleAtmosphere(MWRender::Atmosphere& result, const Weather::Climate& current, const Weather::Climate* next,
        float factor, float hour, const TimeOfDaySettings& settings);
    const ClimateRules& climateRules();
    float oblivionExteriorIllumination(const MWRender::WeatherResult& weather);
}
