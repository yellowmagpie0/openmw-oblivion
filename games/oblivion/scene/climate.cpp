#include <components/esm4/randomdraw.hpp>
#include <games/oblivion/state/weatherrestore.hpp>
#include "climate.hpp"

#include <components/esm/stringrefid.hpp>
#include <components/settings/values.hpp>

#include <components/misc/rng.hpp>
#include <components/misc/resourcehelpers.hpp>

#include <components/esm3/esmreader.hpp>
#include <components/esm3/esmwriter.hpp>
#include <components/esm3/loadregn.hpp>
#include <components/esm4/loadclmt.hpp>
#include <components/esm4/loadwatr.hpp>
#include <components/esm4/loadwthr.hpp>
#include <components/debug/debuglog.hpp>
#include <components/sceneutil/util.hpp>
#include <components/settings/values.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/soundmanager.hpp>
#include <apps/openmw/mwbase/world.hpp>

#include <apps/openmw/mwmechanics/actorutil.hpp>

#include <apps/openmw/mwsound/sound.hpp>

#include <apps/openmw/mwrender/renderingmanager.hpp>
#include <apps/openmw/mwrender/sky.hpp>

#include <apps/openmw/mwworld/cellstore.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwworld/player.hpp>

#include <algorithm>
#include <cmath>
#include <set>

namespace MWWorld
{
    namespace
    {
        constexpr int invalidWeatherID = -1;

        // linear interpolate between x and y based on factor.
        float lerp(float x, float y, float factor)
        {
            return x * (1 - factor) + y * factor;
        }

        // linear interpolate between x and y based on factor.
        osg::Vec4f lerp(const osg::Vec4f& x, const osg::Vec4f& y, float factor)
        {
            return x * (1 - factor) + y * factor;
        }

    }

    namespace
    {
        TimeOfDayInterpolator<float> fogDepth(const ESM4::Weather& weather)
        {
            const auto depth = [](float start, float end) {
                return end > 0.f ? std::clamp(1.f - start / end, 0.f, 1.f) : 0.f;
            };
            const auto& fog = weather.mFog;
            const float day = depth(fog.mDayNear, fog.mDayFar);
            const float night = depth(fog.mNightNear, fog.mNightFar);
            return { day, day, night, night };
        }

        TimeOfDayInterpolator<osg::Vec4f> skyColors(const ESM4::Weather& weather, ESM4::Weather::ColorType type)
        {
            const auto& colors = weather.mColors[type];
            return { SceneUtil::colourFromRGBA(colors[0]), SceneUtil::colourFromRGBA(colors[1]),
                SceneUtil::colourFromRGBA(colors[2]), SceneUtil::colourFromRGBA(colors[3]) };
        }

        std::string cloudTexturePath(const std::string& texture)
        {
            if (texture.empty() || VFS::Path::toNormalized(texture).view().starts_with("textures/"))
                return texture;
            return "textures/" + texture;
        }
    }

    Weather::Climate::Climate(const ESM4::Weather& weather)
        : mUpperCloudTexture(
              weather.mLowerCloudTexture.empty() ? std::string{} : cloudTexturePath(weather.mUpperCloudTexture))
        , mUpperCloudSpeed(static_cast<float>(weather.mData.mUpperCloudSpeed) / 255.f)
        , mCloudColor(skyColors(weather,
              weather.mLowerCloudTexture.empty() ? ESM4::Weather::Color_CloudsUpper : ESM4::Weather::Color_CloudsLower))
        , mUpperCloudColor(skyColors(weather, ESM4::Weather::Color_CloudsUpper))
        , mLowerSkyColor(skyColors(weather, ESM4::Weather::Color_SkyLower))
        , mHorizonColor(skyColors(weather, ESM4::Weather::Color_Horizon))
        , mFogNear(weather.mFog.mDayNear, weather.mFog.mDayNear, weather.mFog.mNightNear, weather.mFog.mNightNear)
        , mFogFar(weather.mFog.mDayFar, weather.mFog.mDayFar, weather.mFog.mNightFar, weather.mFog.mNightFar)
        , mUseExactFog(true)
    {
        // Exterior INI defaults for missing or incomplete HNAM records.
        mHdrLighting.mBloom.set(0.35f, 1.5f, 4.f, 2.f);
        mHdrLighting.mExposure.set(1.2f, 1.f, 0.7f, 1.3f);
        const auto& hdr = weather.mHdr.mValues;
        if (hdr[4] > 0.f) // Older or incomplete records may have no HNAM.
        {
            mHdrLighting.mBloom.set(hdr[7], hdr[6], hdr[1], hdr[2]);
            mHdrLighting.mExposure.set(hdr[4], hdr[5], hdr[0], hdr[11]);
        }
        mNativeClassification = weather.mData.mClassification;
    }

    Weather::Weather(Source source, int scriptId)
        : mId(source.mRecord.mId)
        , mScriptId(scriptId)
        , mName(source.mRecord.mEditorId.empty() ? source.mRecord.mId.toString() : source.mRecord.mEditorId)
        , mCloudTexture(cloudTexturePath(source.mRecord.mLowerCloudTexture.empty()
                  ? source.mRecord.mUpperCloudTexture
                  : source.mRecord.mLowerCloudTexture))
        , mSkyColor(skyColors(source.mRecord, ESM4::Weather::Color_SkyUpper))
        , mFogColor(skyColors(source.mRecord, ESM4::Weather::Color_Fog))
        , mAmbientColor(skyColors(source.mRecord, ESM4::Weather::Color_Ambient))
        , mSunColor(skyColors(source.mRecord, ESM4::Weather::Color_Sunlight))
        , mLandFogDepth(fogDepth(source.mRecord))
        , mSunDiscSunsetColor(SceneUtil::colourFromRGBA(source.mRecord.mColors[ESM4::Weather::Color_Sun][2]))
        , mWindSpeed(static_cast<float>(source.mRecord.mData.mWindSpeed) / 255.f)
        , mCloudSpeed(static_cast<float>(source.mRecord.mLowerCloudTexture.empty()
                  ? source.mRecord.mData.mUpperCloudSpeed
                  : source.mRecord.mData.mLowerCloudSpeed)
              / 255.f)
        , mGlareView(static_cast<float>(source.mRecord.mData.mSunGlare) / 255.f)
        , mThunderSoundID()
        , mIsStorm(source.mRecord.mData.mWindSpeed >= 128)
        , mRainSpeed(1000.f)
        , mRainEntranceSpeed(0.1f)
        , mRainMaxRaindrops(750)
        , mRainDiameter(1200.f)
        , mRainThreshold(static_cast<float>(source.mRecord.mData.mPrecipitationBeginFadeIn) / 255.f)
        , mRainMinHeight(200.f)
        , mRainMaxHeight(700.f)
        , mParticleEffect((source.mRecord.mData.mClassification & ESM4::Weather::Classification_Snow) != 0
                  ? Misc::ResourceHelpers::correctMeshPath(source.mRecord.mModel.empty()
                            ? VFS::Path::Normalized(Settings::models().mWeathersnow.get().value())
                            : source.mRecord.mModel.getNormalized())
                        .value()
                  : "")
        , mRainEffect((source.mRecord.mData.mClassification & ESM4::Weather::Classification_Rainy) != 0 ? "native" : "")
        , mStormDirection(Weather::defaultDirection())
        , mCloudsMaximumPercent(1.f)
        , mTransitionDelta(std::max(0.005f, static_cast<float>(source.mRecord.mData.mTransitionDelta) / 255.f))
        , mThunderFrequency(0.f)
        , mThunderThreshold(0.999f * source.mRecord.mData.mLightningBeginFadeIn / 255.f)
        , mThunderFadeOutThreshold(0.999f * (255 - source.mRecord.mData.mLightningEndFadeOut) / 255.f)
        , mFlashDecrement(4.f)
        , mFlashBrightness(0.f)
        , mClimate(std::make_shared<Climate>(source.mRecord))
    {
        const auto& weather = source.mRecord;
        const float defaultEnd = std::max(1.f, Settings::fog().mDistantLandFogEnd.get());
        const float defaultStart = Settings::fog().mDistantLandFogStart.get();
        const float start = weather.mFog.mDayNear;
        const float end = weather.mFog.mDayFar;
        const float denominator = std::max(0.01f, 1.f - defaultStart / defaultEnd);
        mDL.FogFactor = std::max(0.01f, ((end - start) / defaultEnd) / denominator);
        mDL.FogOffset = 100.f * (1.f - end / (mDL.FogFactor * defaultEnd));

        for (const ESM4::Weather::Sound& sound : weather.mSounds)
        {
            const ESM::RefId id(sound.mSound);
            if (sound.mType == 1)
                mRainLoopSoundID = id;
            else if (sound.mType == 3)
            {
                if (!id.empty())
                    mThunderSoundID.push_back(id);
            }
            else
                mAmbientLoopSoundID = id;
        }

        // TES4 rolls for lightning through its thunder sound entries. The frequency byte is a
        // divisor for attempts spaced at least 30 ms apart, even Clear has it set to 255.
        if (!mThunderSoundID.empty() && weather.mData.mLightningFrequency != 0)
            // Convert the authored interval to units of ten strikes per minute.
            mThunderFrequency = 6.f / (0.030f * weather.mData.mLightningFrequency);
    }

    float oblivionExteriorIllumination(const MWRender::WeatherResult& weather)
    {
        // Estimate the lit side of an actor without a GPU readback. The mean
        // cosine over a lit hemisphere is 1/2. The directional light also
        // supplies moonlight at night. Match the renderer's sunlight dimmer.
        const osg::Vec4f luminance(0.2126f, 0.7152f, 0.0722f, 0.f);
        return weather.mAmbientColor * luminance
            + 0.5f * weather.mAtmosphere.mHdrLighting.mExposure.w() * (weather.mSunColor * luminance);
    }

    bool WeatherManager::Overrides::forceWeatherOverride(
        const ESM::RefId& weatherID, const bool overrideRegionalWeather)
    {
        const Weather* found = mManager.getWeather(weatherID);
        if (!found)
            return false;

        mManager.forceWeather(found->mScriptId);
        mManager.mWeatherOverride = overrideRegionalWeather;
        Log(Debug::Info) << "M10 weather forced: " << found->mName
                         << " override=" << (mManager.mWeatherOverride ? "true" : "false");
        return true;
    }

    bool WeatherManager::Overrides::transitionWeatherOverride(
        const ESM::RefId& weatherID, const bool overrideRegionalWeather)
    {
        const Weather* found = mManager.getWeather(weatherID);
        if (!found)
            return false;

        if (mManager.mCurrentWeather == invalidWeatherID)
            mManager.forceWeather(found->mScriptId);
        else if (mManager.mNextWeather != found->mScriptId && mManager.mCurrentWeather != found->mScriptId)
        {
            // A scripted override takes priority over a regional transition.
            // Repeated gate requests must not restart the same authored fade.
            mManager.mNextWeather = found->mScriptId;
            mManager.mQueuedWeather = invalidWeatherID;
            mManager.mTransitionFactor = 1.f;
        }
        else if (mManager.mCurrentWeather == found->mScriptId && mManager.mNextWeather != invalidWeatherID)
            mManager.forceWeather(found->mScriptId);
        mManager.mWeatherOverride = overrideRegionalWeather;
        Log(Debug::Info) << "M10 weather transition requested: " << found->mName
                         << " override=" << (mManager.mWeatherOverride ? "true" : "false");
        return true;
    }

    void WeatherManager::Overrides::releaseWeatherOverride()
    {
        if (!mManager.mWeatherOverride)
            return;
        mManager.mWeatherOverride = false;
        const auto found = mManager.mRegions.find(mManager.mCurrentRegion);
        if (found != mManager.mRegions.end())
            mManager.addWeatherTransition(found->second.getWeather());
        Log(Debug::Info) << "M10 weather override released: environment=" << mManager.mCurrentRegion;
    }

    void sampleAtmosphere(MWRender::Atmosphere& result, const Weather::Climate& current, const Weather::Climate* next,
        float factor, float hour, const TimeOfDaySettings& settings)
    {
        const auto sample = [&](auto field, const std::string& type) {
            const auto value = (current.*field).getValue(hour, settings, type);
            return next ? lerp(value, (next->*field).getValue(hour, settings, type), factor) : value;
        };
        result.mCloudColor = sample(&Weather::Climate::mCloudColor, "Sky");
        result.mUpperCloudColor = sample(&Weather::Climate::mUpperCloudColor, "Sky");
        result.mLowerSkyColor = sample(&Weather::Climate::mLowerSkyColor, "Sky");
        result.mHorizonColor = sample(&Weather::Climate::mHorizonColor, "Sky");
        result.mFogNear = sample(&Weather::Climate::mFogNear, "Fog");
        result.mFogFar = sample(&Weather::Climate::mFogFar, "Fog");
        result.mUseExactFog = current.mUseExactFog && (!next || next->mUseExactFog);
        result.mUpperCloudTexture = current.mUpperCloudTexture;
        if (next)
        {
            result.mNextUpperCloudTexture = next->mUpperCloudTexture;
            result.mUpperCloudSpeed = lerp(current.mUpperCloudSpeed, next->mUpperCloudSpeed, factor);
            result.mHdrLighting.mBloom = lerp(current.mHdrLighting.mBloom, next->mHdrLighting.mBloom, factor);
            result.mHdrLighting.mExposure = lerp(current.mHdrLighting.mExposure, next->mHdrLighting.mExposure, factor);
        }
        else
        {
            result.mNextUpperCloudTexture.clear();
            result.mUpperCloudSpeed = current.mUpperCloudSpeed;
            result.mHdrLighting = current.mHdrLighting;
        }
    }

    struct WeatherManager::Game
    {
        static bool available(const ESMStore& store)
        {
            return store.get<ESM4::Weather>().getSize() != 0 && store.get<ESM4::Climate>().getSize() != 0;
        }

        static void initialize(WeatherManager& self)
        {
            auto& store = self.mStore;
            self.mWeatherSettings.reserve(store.get<ESM4::Weather>().getSize());
            for (const ESM4::Weather& weather : store.get<ESM4::Weather>())
            {
                self.mWeatherSettings.emplace_back(
                    Weather::Source{ weather }, static_cast<int>(self.mWeatherSettings.size()));
                const auto key = store.get<ESM4::Weather>().findFormKey(ESM::RefId(weather.mId));
                if (!key)
                    throw std::runtime_error("Native weather lacks a stable content identity");
                self.mWeatherIdentities.push_back(*key);
            }
            ESM4::validateWeatherIdentityCatalog(self.mWeatherIdentities);
            self.importRegions();
            // A climate is selected once the player enters a cell. Record iteration order is not a
            // meaningful default (the base master happens to begin with a Shivering Isles test climate).
            Log(Debug::Info) << "M10 native environment: climates=" << store.get<ESM4::Climate>().getSize()
                             << " weather=" << self.mWeatherSettings.size() << " regions="
                             << store.get<ESM4::Region>().getSize() << " water=" << store.get<ESM4::Water>().getSize();
            const auto clear = std::find_if(self.mWeatherSettings.begin(), self.mWeatherSettings.end(),
                [](const Weather& weather) { return Misc::StringUtils::ciEqual(weather.mName, "clear"); });
            self.forceWeather(clear == self.mWeatherSettings.end() ? 0 : clear->mScriptId);
        }

        static std::map<ESM::RefId, RegionWeather> regions(const WeatherManager& self)
        {
            std::map<ESM::RefId, RegionWeather> regions;
            std::map<ESM::RefId, std::size_t> weatherIndices;
            for (std::size_t i = 0; i < self.mWeatherSettings.size(); ++i)
                weatherIndices[self.mWeatherSettings[i].mId] = i;
            for (const ESM4::Climate& climate : self.mStore.get<ESM4::Climate>())
            {
                std::vector<std::uint8_t> chances(self.mWeatherSettings.size(), 0);
                int total = 0;
                for (const auto& value : climate.mWeather)
                    total += std::max(0, value.mChance);
                int assigned = 0;
                std::size_t last = 0;
                for (const auto& value : climate.mWeather)
                {
                    const auto found = weatherIndices.find(ESM::RefId(value.mWeather));
                    if (found == weatherIndices.end() || total <= 0)
                        continue;
                    last = found->second;
                    const int chance
                        = std::clamp(value.mChance * ESM4::FullPercent / total, 0, ESM4::FullPercent - assigned);
                    chances[last] = static_cast<std::uint8_t>(chance);
                    assigned += chance;
                }
                if (assigned < ESM4::FullPercent && !chances.empty())
                    chances[last] = static_cast<std::uint8_t>(chances[last] + ESM4::FullPercent - assigned);
                regions.emplace(ESM::RefId(climate.mId), RegionWeather(std::move(chances)));
            }
            return regions;
        }

        static void configure(WeatherManager& self, const ESM::RefId& climateId)
        {
            const ESM4::Climate* climate = self.mStore.get<ESM4::Climate>().search(climateId);
            if (climate == nullptr)
                return;
            self.mSunriseTime = ESM4::Climate::decodeTime(climate->mTiming.mSunriseBegin);
            self.mSunsetTime = ESM4::Climate::decodeTime(climate->mTiming.mSunsetBegin);
            self.mSunriseDuration = ESM4::Climate::decodeTime(climate->mTiming.mSunriseEnd)
                - ESM4::Climate::decodeTime(climate->mTiming.mSunriseBegin);
            self.mSunsetDuration = ESM4::Climate::decodeTime(climate->mTiming.mSunsetEnd)
                - ESM4::Climate::decodeTime(climate->mTiming.mSunsetBegin);
            self.mTimeSettings.mNightEnd = self.mSunriseTime;
            self.mTimeSettings.mDayStart = self.mSunriseTime + self.mSunriseDuration;
            self.mTimeSettings.mDayEnd = self.mSunsetTime;
            self.mTimeSettings.mNightStart = self.mSunsetTime + self.mSunsetDuration;
            const WeatherSetting exact{ 0.f, 0.f, 0.f, 0.f };
            for (const char* key : { "Sky", "Ambient", "Fog", "Sun" })
                self.mTimeSettings.mSunriseTransitions[key] = exact;

            auto correctTexture = [](std::string_view value) {
                if (value.empty())
                    return VFS::Path::Normalized();
                std::string path(value);
                if (!VFS::Path::toNormalized(path).view().starts_with("textures/"))
                    path = "textures/" + path;
                return VFS::Path::Normalized(std::move(path));
            };
            const VFS::Path::Normalized sun = correctTexture(climate->mSunTexture);
            const VFS::Path::Normalized glare = correctTexture(climate->mSunGlareTexture);
            const VFS::Path::Normalized stars = climate->mModel.empty()
                ? VFS::Path::Normalized("meshes/sky/stars.nif")
                : Misc::ResourceHelpers::correctMeshPath(climate->mModel.getNormalized());
            if (self.mRendering)
                self.mRendering->getSkyManager()->setNativeClimate(sun, glare, stars, climate->hasMasser(), climate->hasSecunda());
            self.mMasser.setPhaseLength(climate->phaseLength());
            self.mSecunda.setPhaseLength(climate->phaseLength());

            Log(Debug::Info) << "M10 climate " << climate->mEditorId << ": sunrise=" << self.mSunriseTime << '-'
                             << self.mTimeSettings.mDayStart << " sunset=" << self.mSunsetTime << '-'
                             << self.mTimeSettings.mNightStart << " phase-days=" << climate->phaseLength() << " sun=" << sun
                             << " glare=" << glare << " stars=" << stars << " moons=" << climate->hasMasser() << '/'
                             << climate->hasSecunda();
        }

        static ESM::RefId environment(const WeatherManager& self)
        {
            const MWWorld::ConstPtr player = MWMechanics::getPlayer();
            if (!player.isInCell())
                return {};
            ESM::RefId climate = player.getCell()->getCell()->getClimate();
            if (climate.empty())
            {
                const auto& climates = self.mStore.get<ESM4::Climate>();
                const auto found = std::find_if(climates.begin(), climates.end(), [](const ESM4::Climate& value) {
                    return Misc::StringUtils::ciEqual(value.mEditorId, "DefaultClimate");
                });
                if (found != climates.end())
                    climate = ESM::RefId(found->mId);
            }
            if (!climate.empty() && !self.mRegions.contains(climate))
                Log(Debug::Warning) << "M10 climate " << climate << " is not present in the imported climate map";
            return self.mRegions.contains(climate) ? climate : ESM::RefId();
        }

        static void underwaterFog(const ESMStore& store, MWRender::RenderingManager& rendering, const ESM::RefId& waterId)
        {
            if (const ESM4::Water* water = store.get<ESM4::Water>().search(waterId))
                rendering.configureUnderwaterFog(water->mData.mFogNear, water->mData.mFogFar,
                    SceneUtil::colourFromRGBA(water->mData.mDeepColor));
        }

        static osg::Vec4f lighting(WeatherManager& self, float hour, MWRender::RenderingManager& rendering)
        {
            auto& result = self.mResult;
            const Weather* next = self.getNextWeather();
            sampleAtmosphere(result.mAtmosphere, *self.getWeather().mClimate, next ? next->mClimate.get() : nullptr,
                1.f - self.getTransitionFactor(), hour, self.mTimeSettings);
            auto sunlight = result.mSunColor;
            const auto& hdr = result.mAtmosphere.mHdrLighting;
            const float cloudCover = lerp(result.mCloudTexture.empty() ? 0.f : 1.f,
                result.mNextCloudTexture.empty() ? 0.f : 1.f, std::clamp(result.mCloudBlendFactor, 0.f, 1.f));
            const auto windowSky = lerp(result.mAtmosphere.mLowerSkyColor, result.mAtmosphere.mCloudColor, 0.5f * cloudCover);
            sunlight *= hdr.mExposure.w();
            sunlight.a() = result.mSunColor.a();

            // Approximate daylight reflected into shade. The weather supplies both the sky fill
            // and the illuminant, so overcast days and moonlit nights retain their own palettes.
            const osg::Vec4f luminance(0.2126f, 0.7152f, 0.0722f, 0.f);
            const float skyLevel = result.mAmbientColor * luminance;
            const float sunLevel = sunlight * luminance;
            const auto bounce = lerp(sunlight, osg::Vec4f(sunLevel, sunLevel, sunLevel, 0.f), 0.35f) * (1.4f * skyLevel);
            rendering.setHdrLighting(hdr.mBloom, hdr.mExposure, windowSky, { bounce.r(), bounce.g(), bounce.b() });
            return sunlight;
        }
    };

    const ClimateRules& climateRules()
    {
        using Game = WeatherManager::Game;
        static const ClimateRules rules{ Game::available, Game::initialize, Game::regions, Game::configure,
            Game::environment, Game::underwaterFog, Game::lighting, [](const Weather& weather) {
                Log(Debug::Info) << "M10 weather active: " << weather.mName;
            }, [](const Weather& weather, const ESM::RefId& environment) {
                Log(Debug::Info) << "M10 weather requested: " << weather.mName << " environment=" << environment;
            }, WeatherManager::Persistence::write, WeatherManager::Persistence::read };
        return rules;
    }
}
