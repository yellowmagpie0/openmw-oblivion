#include "weather.hpp"

#include <components/esm/stringrefid.hpp>
#include <components/settings/values.hpp>

#include <components/misc/rng.hpp>
#include <components/misc/resourcehelpers.hpp>

#include <components/esm3/esmreader.hpp>
#include <components/esm3/esmwriter.hpp>
#include <components/esm3/loadregn.hpp>
#include <components/esm3/weatherstate.hpp>
#include <components/esm4/loadclmt.hpp>
#include <components/esm4/loadwatr.hpp>
#include <components/esm4/loadwthr.hpp>
#include <components/debug/debuglog.hpp>
#include <components/sceneutil/util.hpp>
#include <components/settings/values.hpp>

#include "../mwbase/environment.hpp"
#include "../mwbase/soundmanager.hpp"
#include "../mwbase/world.hpp"

#include "../mwmechanics/actorutil.hpp"

#include "../mwsound/sound.hpp"

#include "../mwrender/renderingmanager.hpp"
#include "../mwrender/sky.hpp"

#include "cellstore.hpp"
#include "esmstore.hpp"
#include "player.hpp"

#include <algorithm>
#include <cmath>
#include <set>

namespace MWWorld
{
    namespace
    {
        static const int invalidWeatherID = -1;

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

        osg::Vec3f calculateStormDirection(const std::string& particleEffect)
        {
            osg::Vec3f stormDirection = MWWorld::Weather::defaultDirection();
            if (particleEffect == Settings::models().mWeatherashcloud.get()
                || particleEffect == Settings::models().mWeatherblightcloud.get())
            {
                osg::Vec3f playerPos = MWMechanics::getPlayer().getRefData().getPosition().asVec3();
                playerPos.z() = 0;
                osg::Vec3f redMountainPos = osg::Vec3f(25000.f, 70000.f, 0.f);
                stormDirection = (playerPos - redMountainPos);
                stormDirection.normalize();
            }
            return stormDirection;
        }
    }

    template <typename T>
    T TimeOfDayInterpolator<T>::getValue(
        const float gameHour, const TimeOfDaySettings& timeSettings, const std::string& prefix) const
    {
        WeatherSetting setting = timeSettings.getSetting(prefix);
        float preSunriseTime = setting.mPreSunriseTime;
        float postSunriseTime = setting.mPostSunriseTime;
        float preSunsetTime = setting.mPreSunsetTime;
        float postSunsetTime = setting.mPostSunsetTime;

        // night
        if (gameHour < timeSettings.mNightEnd - preSunriseTime || gameHour > timeSettings.mNightStart + postSunsetTime)
            return mNightValue;
        // sunrise
        else if (gameHour >= timeSettings.mNightEnd - preSunriseTime
            && gameHour <= timeSettings.mDayStart + postSunriseTime)
        {
            float duration = timeSettings.mDayStart + postSunriseTime - timeSettings.mNightEnd + preSunriseTime;
            float middle = timeSettings.mNightEnd - preSunriseTime + duration / 2.f;

            if (gameHour <= middle)
            {
                // fade in
                float advance = middle - gameHour;
                float factor = 0.f;
                if (duration > 0)
                    factor = advance / duration * 2;
                return lerp(mSunriseValue, mNightValue, factor);
            }
            else
            {
                // fade out
                float advance = gameHour - middle;
                float factor = 1.f;
                if (duration > 0)
                    factor = advance / duration * 2;
                return lerp(mSunriseValue, mDayValue, factor);
            }
        }
        // day
        else if (gameHour > timeSettings.mDayStart + postSunriseTime && gameHour < timeSettings.mDayEnd - preSunsetTime)
            return mDayValue;
        // sunset
        else if (gameHour >= timeSettings.mDayEnd - preSunsetTime
            && gameHour <= timeSettings.mNightStart + postSunsetTime)
        {
            float duration = timeSettings.mNightStart + postSunsetTime - timeSettings.mDayEnd + preSunsetTime;
            float middle = timeSettings.mDayEnd - preSunsetTime + duration / 2.f;

            if (gameHour <= middle)
            {
                // fade in
                float advance = middle - gameHour;
                float factor = 0.f;
                if (duration > 0)
                    factor = advance / duration * 2;
                return lerp(mSunsetValue, mDayValue, factor);
            }
            else
            {
                // fade out
                float advance = gameHour - middle;
                float factor = 1.f;
                if (duration > 0)
                    factor = advance / duration * 2;
                return lerp(mSunsetValue, mNightValue, factor);
            }
        }
        // shut up compiler
        return T();
    }

    template class MWWorld::TimeOfDayInterpolator<float>;
    template class MWWorld::TimeOfDayInterpolator<osg::Vec4f>;

    osg::Vec3f Weather::defaultDirection()
    {
        static const osg::Vec3f direction = osg::Vec3f(0.f, 1.f, 0.f);
        return direction;
    }

    Weather::Weather(ESM::RefId id, int scriptId, const std::string& name, float stormWindSpeed, float rainSpeed,
        float dlFactor, float dlOffset, const std::string& particleEffect)
        : mId(id)
        , mScriptId(scriptId)
        , mName(name)
        , mCloudTexture(Fallback::Map::getString("Weather_" + name + "_Cloud_Texture"))
        , mSkyColor(Fallback::Map::getColour("Weather_" + name + "_Sky_Sunrise_Color"),
              Fallback::Map::getColour("Weather_" + name + "_Sky_Day_Color"),
              Fallback::Map::getColour("Weather_" + name + "_Sky_Sunset_Color"),
              Fallback::Map::getColour("Weather_" + name + "_Sky_Night_Color"))
        , mFogColor(Fallback::Map::getColour("Weather_" + name + "_Fog_Sunrise_Color"),
              Fallback::Map::getColour("Weather_" + name + "_Fog_Day_Color"),
              Fallback::Map::getColour("Weather_" + name + "_Fog_Sunset_Color"),
              Fallback::Map::getColour("Weather_" + name + "_Fog_Night_Color"))
        , mAmbientColor(Fallback::Map::getColour("Weather_" + name + "_Ambient_Sunrise_Color"),
              Fallback::Map::getColour("Weather_" + name + "_Ambient_Day_Color"),
              Fallback::Map::getColour("Weather_" + name + "_Ambient_Sunset_Color"),
              Fallback::Map::getColour("Weather_" + name + "_Ambient_Night_Color"))
        , mSunColor(Fallback::Map::getColour("Weather_" + name + "_Sun_Sunrise_Color"),
              Fallback::Map::getColour("Weather_" + name + "_Sun_Day_Color"),
              Fallback::Map::getColour("Weather_" + name + "_Sun_Sunset_Color"),
              Fallback::Map::getColour("Weather_" + name + "_Sun_Night_Color"))
        , mLandFogDepth(Fallback::Map::getFloat("Weather_" + name + "_Land_Fog_Day_Depth"),
              Fallback::Map::getFloat("Weather_" + name + "_Land_Fog_Day_Depth"),
              Fallback::Map::getFloat("Weather_" + name + "_Land_Fog_Day_Depth"),
              Fallback::Map::getFloat("Weather_" + name + "_Land_Fog_Night_Depth"))
        , mFogNear(0.f, 0.f, 0.f, 0.f)
        , mFogFar(0.f, 0.f, 0.f, 0.f)
        , mSunDiscSunsetColor(Fallback::Map::getColour("Weather_" + name + "_Sun_Disc_Sunset_Color"))
        , mWindSpeed(Fallback::Map::getFloat("Weather_" + name + "_Wind_Speed"))
        , mCloudSpeed(Fallback::Map::getFloat("Weather_" + name + "_Cloud_Speed"))
        , mGlareView(Fallback::Map::getFloat("Weather_" + name + "_Glare_View"))
        , mThunderSoundID(4)
        , mIsStorm(mWindSpeed > stormWindSpeed)
        , mRainSpeed(rainSpeed)
        , mRainEntranceSpeed(Fallback::Map::getFloat("Weather_" + name + "_Rain_Entrance_Speed"))
        , mRainMaxRaindrops(Fallback::Map::getInt("Weather_" + name + "_Max_Raindrops"))
        , mRainDiameter(Fallback::Map::getFloat("Weather_" + name + "_Rain_Diameter"))
        , mRainThreshold(Fallback::Map::getFloat("Weather_" + name + "_Rain_Threshold"))
        , mRainMinHeight(Fallback::Map::getFloat("Weather_" + name + "_Rain_Height_Min"))
        , mRainMaxHeight(Fallback::Map::getFloat("Weather_" + name + "_Rain_Height_Max"))
        , mParticleEffect(particleEffect)
        , mRainEffect(Fallback::Map::getBool("Weather_" + name + "_Using_Precip") ? "meshes\\raindrop.nif" : "")
        , mStormDirection(Weather::defaultDirection())
        , mCloudsMaximumPercent(Fallback::Map::getFloat("Weather_" + name + "_Clouds_Maximum_Percent"))
        , mTransitionDelta(Fallback::Map::getFloat("Weather_" + name + "_Transition_Delta"))
        // Morrowind produces roughly ten strikes per real minute at frequency 1.
        , mThunderStrikesPerSecond(Fallback::Map::getFloat("Weather_" + name + "_Thunder_Frequency") * (10.f / 60.f))
        , mThunderThreshold(Fallback::Map::getFloat("Weather_" + name + "_Thunder_Threshold"))
        , mThunderFadeOutThreshold(mThunderThreshold)
        , mFlashDecrement(Fallback::Map::getFloat("Weather_" + name + "_Flash_Decrement"))
        , mFlashBrightness(0.0f)
    {
        mDL.FogFactor = dlFactor;
        mDL.FogOffset = dlOffset;
        mThunderSoundID[0]
            = ESM::RefId::stringRefId(Fallback::Map::getString("Weather_" + name + "_Thunder_Sound_ID_0"));
        mThunderSoundID[1]
            = ESM::RefId::stringRefId(Fallback::Map::getString("Weather_" + name + "_Thunder_Sound_ID_1"));
        mThunderSoundID[2]
            = ESM::RefId::stringRefId(Fallback::Map::getString("Weather_" + name + "_Thunder_Sound_ID_2"));
        mThunderSoundID[3]
            = ESM::RefId::stringRefId(Fallback::Map::getString("Weather_" + name + "_Thunder_Sound_ID_3"));

        if (!mRainEffect.empty()) // NOTE: in vanilla, the weathers with rain seem to be hardcoded; changing
                                  // Using_Precip has no effect
        {
            mRainLoopSoundID
                = ESM::RefId::stringRefId(Fallback::Map::getString("Weather_" + name + "_Rain_Loop_Sound_ID"));
            if (mRainLoopSoundID.empty()) // default to "rain" if not set
                mRainLoopSoundID = ESM::RefId::stringRefId("rain");
            else if (mRainLoopSoundID == "None")
                mRainLoopSoundID = ESM::RefId();
        }

        mAmbientLoopSoundID
            = ESM::RefId::stringRefId(Fallback::Map::getString("Weather_" + name + "_Ambient_Loop_Sound_ID"));
        if (mAmbientLoopSoundID == "None")
            mAmbientLoopSoundID = ESM::RefId();
    }

    namespace
    {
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

    Weather::Weather(const ESM4::Weather& weather, int scriptId)
        : mId(weather.mId)
        , mScriptId(scriptId)
        , mName(weather.mEditorId.empty() ? weather.mId.toString() : weather.mEditorId)
        , mCloudTexture(cloudTexturePath(
              weather.mLowerCloudTexture.empty() ? weather.mUpperCloudTexture : weather.mLowerCloudTexture))
        , mUpperCloudTexture(
              weather.mLowerCloudTexture.empty() ? std::string{} : cloudTexturePath(weather.mUpperCloudTexture))
        , mUpperCloudSpeed(static_cast<float>(weather.mData.mUpperCloudSpeed) / 255.f)
        , mCloudColor(skyColors(weather,
              weather.mLowerCloudTexture.empty() ? ESM4::Weather::Color_CloudsUpper : ESM4::Weather::Color_CloudsLower))
        , mUpperCloudColor(skyColors(weather, ESM4::Weather::Color_CloudsUpper))
        , mLowerSkyColor(skyColors(weather, ESM4::Weather::Color_SkyLower))
        , mHorizonColor(skyColors(weather, ESM4::Weather::Color_Horizon))
        , mSkyColor(skyColors(weather, ESM4::Weather::Color_SkyUpper))
        , mFogColor(skyColors(weather, ESM4::Weather::Color_Fog))
        , mAmbientColor(skyColors(weather, ESM4::Weather::Color_Ambient))
        , mSunColor(skyColors(weather, ESM4::Weather::Color_Sunlight))
        , mLandFogDepth(weather.mFog.mDayFar > 0.f
                  ? std::clamp(1.f - weather.mFog.mDayNear / weather.mFog.mDayFar, 0.f, 1.f)
                  : 0.f,
              weather.mFog.mDayFar > 0.f
                  ? std::clamp(1.f - weather.mFog.mDayNear / weather.mFog.mDayFar, 0.f, 1.f)
                  : 0.f,
              weather.mFog.mNightFar > 0.f
                  ? std::clamp(1.f - weather.mFog.mNightNear / weather.mFog.mNightFar, 0.f, 1.f)
                  : 0.f,
              weather.mFog.mNightFar > 0.f
                  ? std::clamp(1.f - weather.mFog.mNightNear / weather.mFog.mNightFar, 0.f, 1.f)
                  : 0.f)
        , mFogNear(weather.mFog.mDayNear, weather.mFog.mDayNear, weather.mFog.mNightNear, weather.mFog.mNightNear)
        , mFogFar(weather.mFog.mDayFar, weather.mFog.mDayFar, weather.mFog.mNightFar, weather.mFog.mNightFar)
        , mUseExactFog(true)
        , mSunDiscSunsetColor(SceneUtil::colourFromRGBA(weather.mColors[ESM4::Weather::Color_Sun][2]))
        , mWindSpeed(static_cast<float>(weather.mData.mWindSpeed) / 255.f)
        , mCloudSpeed(static_cast<float>(weather.mLowerCloudTexture.empty() ? weather.mData.mUpperCloudSpeed
                                                                           : weather.mData.mLowerCloudSpeed)
              / 255.f)
        , mGlareView(static_cast<float>(weather.mData.mSunGlare) / 255.f)
        , mIsStorm(weather.mData.mWindSpeed >= 128)
        , mRainSpeed(1000.f)
        , mRainEntranceSpeed(0.1f)
        , mRainMaxRaindrops(750)
        , mRainDiameter(1200.f)
        , mRainThreshold(static_cast<float>(weather.mData.mPrecipitationBeginFadeIn) / 255.f)
        , mRainMinHeight(200.f)
        , mRainMaxHeight(700.f)
        , mParticleEffect((weather.mData.mClassification & ESM4::Weather::Classification_Snow) != 0
                  ? Misc::ResourceHelpers::correctMeshPath(weather.mModel.empty()
                            ? VFS::Path::Normalized(Settings::models().mWeathersnow.get().value())
                            : weather.mModel.getNormalized())
                        .value()
                  : "")
        , mRainEffect((weather.mData.mClassification & ESM4::Weather::Classification_Rainy) != 0 ? "native" : "")
        , mStormDirection(Weather::defaultDirection())
        , mCloudsMaximumPercent(1.f)
        , mTransitionDelta(std::max(0.005f, static_cast<float>(weather.mData.mTransitionDelta) / 255.f))
        , mThunderStrikesPerSecond(0.f)
        , mThunderThreshold(0.999f * weather.mData.mLightningBeginFadeIn / 255.f)
        , mThunderFadeOutThreshold(0.999f * (255 - weather.mData.mLightningEndFadeOut) / 255.f)
        , mFlashDecrement(4.f)
        , mFlashBrightness(0.f)
    {
        const auto& hdr = weather.mHdr.mValues;
        if (hdr[4] > 0.f) // Older or incomplete records may have no HNAM.
        {
            mOblivionLighting.mBloom.set(hdr[7], hdr[6], hdr[1], hdr[2]);
            mOblivionLighting.mExposure.set(hdr[4], hdr[5], hdr[0], hdr[11]);
        }
        mNativeClassification = weather.mData.mClassification;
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
            mThunderStrikesPerSecond = 1.f / (0.030f * weather.mData.mLightningFrequency);
    }

    float Weather::transitionDelta() const
    {
        // Transition Delta describes how quickly transitioning to the weather in question will take, in Hz. Note that
        // the measurement is in real time, not in-game time.
        return mTransitionDelta;
    }

    float Weather::cloudBlendFactor(const float transitionRatio) const
    {
        // Clouds Maximum Percent affects how quickly the sky transitions from one sky texture to the next.
        return transitionRatio / mCloudsMaximumPercent;
    }

    float Weather::calculateThunder(float transitionRatio, float elapsedSeconds, bool isPaused, bool fadingOut)
    {
        // When paused, the flash brightness remains the same and no new strikes can occur.
        if (!isPaused)
        {
            // Morrowind doesn't appear to do any calculations unless the transition ratio is higher than the Thunder
            // Threshold.
            const float threshold = fadingOut ? mThunderFadeOutThreshold : mThunderThreshold;
            if (transitionRatio > threshold && mThunderStrikesPerSecond > 0.f)
            {
                flashDecrement(elapsedSeconds);
                const float strength = (transitionRatio - threshold) / (1.f - threshold);
                auto& prng = MWBase::Environment::get().getWorld()->getPrng();
                if (Misc::Rng::rollProbability(prng) < mThunderStrikesPerSecond * elapsedSeconds * strength)
                {
                    lightningAndThunder();
                }
            }
            else
            {
                mFlashBrightness = 0.0f;
            }
        }

        return mFlashBrightness;
    }

    inline void Weather::flashDecrement(const float elapsedSeconds)
    {
        // The Flash Decrement is measured in whole units per second. This means that if the flash brightness was
        // currently 1.0, then it should take approximately 0.25 seconds to decay to 0.0 (the minimum).
        float decrement = mFlashDecrement * elapsedSeconds;
        mFlashBrightness = decrement > mFlashBrightness ? 0.0f : mFlashBrightness - decrement;
    }

    inline void Weather::lightningAndThunder(void)
    {
        // Morrowind seems to vary the intensity of the brightness based on which of the four sound IDs it selects.
        // They appear to go from 0 (brightest, closest) to 3 (faintest, farthest). The value of 0.25 per distance
        // was derived by setting the Flash Decrement to 0.1 and measuring how long each value took to decay to 0.
        // TODO: Determine the distribution of each distance to see if it's evenly weighted.
        auto& prng = MWBase::Environment::get().getWorld()->getPrng();
        unsigned int distance = Misc::Rng::rollDice(4, prng);
        // Flash brightness appears additive, since if multiple strikes occur, it takes longer for it to decay to 0.
        mFlashBrightness += 1 - (distance * 0.25f);
        const auto sound = mThunderSoundID.size() == 4 ? distance : Misc::Rng::rollDice(mThunderSoundID.size(), prng);
        MWBase::Environment::get().getSoundManager()->playSound(mThunderSoundID[sound], 1.0, 1.0);
    }

    RegionWeather::RegionWeather(const ESM::Region& region)
        : mWeather(invalidWeatherID)
        , mChances(region.mData.mProbabilities.begin(), region.mData.mProbabilities.end())
    {
    }

    RegionWeather::RegionWeather(const ESM::RegionWeatherState& state)
        : mWeather(state.mWeather)
        , mChances(state.mChances)
        , mSelectionOrder(state.mSelectionOrder)
        , mFallbackWeather(state.mFallbackWeather)
    {
        if (!mSelectionOrder.empty())
        {
            if (mSelectionOrder.size() != mChances.size())
                throw std::runtime_error("Saved weather selection order is incomplete");
            std::size_t count = 0;
            for (const auto index : mSelectionOrder)
                if (index >= 0)
                    count = std::max(count, std::size_t(index) + 1);
            mProjectedChances.assign(count, 0);
            for (std::size_t i = 0; i < mSelectionOrder.size(); ++i)
                if (mSelectionOrder[i] >= 0)
                    mProjectedChances[mSelectionOrder[i]] = mChances[i];
        }
    }

    RegionWeather::RegionWeather(std::vector<uint8_t> chances)
        : mWeather(invalidWeatherID)
        , mChances(std::move(chances))
    {
    }

    RegionWeather::operator ESM::RegionWeatherState() const
    {
        ESM::RegionWeatherState state = { mWeather, mChances, mSelectionOrder, mFallbackWeather };

        return state;
    }

    void RegionWeather::setChances(std::span<const uint8_t> chances)
    {
        mChances.assign(chances.begin(), chances.end());
        mSelectionOrder.clear();
        mProjectedChances.clear();
        mFallbackWeather = 0;

        // Regional weather no longer supports the current type, select a new weather pattern.
        if ((static_cast<size_t>(mWeather) >= mChances.size()) || (mChances[mWeather] == 0))
        {
            chooseNewWeather();
        }
    }

    std::span<const uint8_t> RegionWeather::getChances() const
    {
        return mSelectionOrder.empty() ? std::span<const uint8_t>(mChances)
                                      : std::span<const uint8_t>(mProjectedChances);
    }

    void RegionWeather::setWeather(int weatherID)
    {
        mWeather = weatherID;
    }

    int RegionWeather::getWeather()
    {
        // If the region weather was already set (by ChangeWeather, or by a previous call) then just return that value.
        // Note that the region weather will be expired periodically when the weather update timer expires.
        if (mWeather == invalidWeatherID)
        {
            chooseNewWeather();
        }

        return mWeather;
    }

    void RegionWeather::chooseNewWeather()
    {
        // All probabilities must add to 100 (responsibility of the user).
        // If chances A and B has values 30 and 70 then by generating 100 numbers 1..100, 30% will be lesser or equal 30
        // and 70% will be greater than 30 (in theory).
        auto& prng = MWBase::Environment::get().getWorld()->getPrng();
        unsigned int chance = static_cast<unsigned int>(Misc::Rng::rollDice(100, prng) + 1); // 1..100
        unsigned int sum = 0;
        for (size_t i = 0; i < mChances.size(); ++i)
        {
            sum += mChances[i];
            if (chance <= sum)
            {
                mWeather = mSelectionOrder.empty() ? static_cast<int>(i) : mSelectionOrder[i];
                return;
            }
        }

        // if we hit this path then the chances don't add to 100, choose a default weather instead
        mWeather = mFallbackWeather;
    }

    MoonModel::MoonModel(float fadeInStart, float fadeInFinish, float fadeOutStart, float fadeOutFinish,
        float axisOffset, float speed, float dailyIncrement, float fadeStartAngle, float fadeEndAngle,
        float moonShadowEarlyFadeAngle)
    {
        mFadeInStart = fadeInStart;
        mFadeInFinish = fadeInFinish;
        mFadeOutStart = fadeOutStart;
        mFadeOutFinish = fadeOutFinish;
        mAxisOffset = axisOffset;
        mDailyIncrement = dailyIncrement;
        mFadeStartAngle = fadeStartAngle;
        mFadeEndAngle = fadeEndAngle;
        mMoonShadowEarlyFadeAngle = moonShadowEarlyFadeAngle;

        // Morrowind appears to have a minimum speed to avoid situations where the moon can't
        // complete a full rotation in a single 24-hour period. The reverse-engineered formula is
        // 180 degrees (full hemisphere) / 23 hours / 15 degrees (1 hour travel at speed 1.0).
        mSpeed = std::max(speed, (180.0f / 23.0f / 15.0f));

        // Morrowind appears to reduce mDailyIncrement with modulo 24.0f to avoid situations where
        // the moon would increment more than an entire rotation in a single day.
        mDailyIncrement = std::fmod(mDailyIncrement, 24.0f);
    }

    MoonModel::MoonModel(const std::string& name)
        : mFadeInStart(Fallback::Map::getFloat("Moons_" + name + "_Fade_In_Start"))
        , mFadeInFinish(Fallback::Map::getFloat("Moons_" + name + "_Fade_In_Finish"))
        , mFadeOutStart(Fallback::Map::getFloat("Moons_" + name + "_Fade_Out_Start"))
        , mFadeOutFinish(Fallback::Map::getFloat("Moons_" + name + "_Fade_Out_Finish"))
        , mAxisOffset(Fallback::Map::getFloat("Moons_" + name + "_Axis_Offset"))
        , mSpeed(Fallback::Map::getFloat("Moons_" + name + "_Speed"))
        , mDailyIncrement(Fallback::Map::getFloat("Moons_" + name + "_Daily_Increment"))
        , mFadeStartAngle(Fallback::Map::getFloat("Moons_" + name + "_Fade_Start_Angle"))
        , mFadeEndAngle(Fallback::Map::getFloat("Moons_" + name + "_Fade_End_Angle"))
        , mMoonShadowEarlyFadeAngle(Fallback::Map::getFloat("Moons_" + name + "_Moon_Shadow_Early_Fade_Angle"))
    {
        // Morrowind appears to have a minimum speed to avoid situations where the moon can't
        // complete a full rotation in a single 24-hour period. The reverse-engineered formula is
        // 180 degrees (full hemisphere) / 23 hours / 15 degrees (1 hour travel at speed 1.0).
        mSpeed = std::max(mSpeed, (180.0f / 23.0f / 15.0f));

        // Morrowind appears to reduce mDailyIncrement with modulo 24.0f to avoid situations where
        // the moon would increment more than an entire rotation in a single day.
        mDailyIncrement = std::fmod(mDailyIncrement, 24.0f);
    }

    MWRender::MoonState MoonModel::calculateState(const TimeStamp& gameTime) const
    {
        float rotationFromHorizon = angle(gameTime.getDay(), gameTime.getHour());
        MWRender::MoonState state = { rotationFromHorizon,
            mAxisOffset, // Reverse engineered from Morrowind's scene graph rotation matrices.
            phase(gameTime), shadowBlend(rotationFromHorizon),
            earlyMoonShadowAlpha(rotationFromHorizon) * hourlyAlpha(gameTime.getHour()) };

        return state;
    }

    void MoonModel::setPhaseLength(unsigned days)
    {
        mPhaseLength = std::max(1u, days);
    }

    inline float MoonModel::angle(int gameDay, float gameHour) const
    {
        // Morrowind's moons start travel on one side of the horizon (let's call it H-rise) and travel 180 degrees to
        // the opposite horizon (let's call it H-set). Upon reaching H-set, they reset to H-rise until the next moon
        // rise.

        // When calculating the angle of the moon, several cases have to be taken into account:
        // 1. Moon rises and then sets in one day.
        // 2. Moon sets and doesn't rise in one day (occurs when the moon rise hour is >= 24).
        // 3. Moon sets and then rises in one day.
        float moonRiseHourToday = moonRiseHour(gameDay);
        float moonRiseAngleToday = 0.0f;

        if (gameHour < moonRiseHourToday)
        {
            // Rise hour increases by mDailyIncrement each day, so yesterday's is easy to calculate
            float moonRiseHourYesterday = moonRiseHourToday - mDailyIncrement;
            if (moonRiseHourYesterday < 24.0f)
            {
                // Morrowind offsets the increment by -1 when the previous day's visible point crosses into the next
                // day. The offset lasts from this point until the next 24-day loop starts. To find this point we add
                // mDailyIncrement to the previous visible point and check the result.
                float moonShadowEarlyFadeAngle1 = mFadeEndAngle - mMoonShadowEarlyFadeAngle;
                float timeToVisible = moonShadowEarlyFadeAngle1 / rotation(1.0f);
                float cycleOffset = moonRiseHourYesterday + timeToVisible > 24.0f ? mDailyIncrement : 0.0f;

                float moonRiseAngleYesterday = rotation(24.0f - (moonRiseHourYesterday + cycleOffset));
                if (moonRiseAngleYesterday < 180.0f)
                {
                    // The moon rose but did not set yesterday, so accumulate yesterday's angle with how much we've
                    // travelled today.
                    moonRiseAngleToday = rotation(gameHour) + moonRiseAngleYesterday;
                }
            }
        }
        else
        {
            moonRiseAngleToday = rotation(gameHour - moonRiseHourToday);
        }

        if (moonRiseAngleToday >= 180.0f)
        {
            // The moon set today, reset the angle to the horizon.
            moonRiseAngleToday = 0.0f;
        }

        return moonRiseAngleToday;
    }

    inline float MoonModel::moonPhaseHour(int gameDay) const
    {
        // Morrowind delays moon phase changes until one of these is true:
        //   * The moon is invisible at midnight.
        //   * The moon reached moonShadowEarlyFadeAngle2 one daily increment ago (therefore invisible).
        if (!isVisible(gameDay, 0.0f))
            return 0.0f;
        else
        {
            // Calculate the angle at which the moon becomes transparent and the starting angle.
            float moonShadowEarlyFadeAngle2 = (180.0f - mFadeEndAngle) + mMoonShadowEarlyFadeAngle;
            float midnightAngle = angle(gameDay, 0.0f);

            // We can assume that moonShadowEarlyFadeAngle2 > midnightAngle, because the opposite
            // case would make the moon invisible at midnight, which is checked above.
            return ((moonShadowEarlyFadeAngle2 - midnightAngle) / rotation(1.0f)) + std::max(mDailyIncrement, 0.0f);
        }
    }

    inline float MoonModel::moonRiseHour(int gameDay) const
    {
        if (mDailyIncrement == 0.0f)
            return 0.0f;

        // This arises from the start date of 16 Last Seed, 427
        // TODO: Find an alternate formula that doesn't rely on this day being fixed.
        constexpr int startDay = 16;

        // This formula finds the number of missed increments necessary to make the rise hour a 24-day loop.
        // The offset increases on the first day of the loop and is multiplied by the number of completed loops.
        float incrementOffset = (24.0f - std::abs(24.0f / mDailyIncrement)) * std::floor((gameDay + startDay) / 24.0f);

        // This odd formula arises from the fact that on 16 Last Seed, 17 increments have occurred, meaning
        // that upon starting a new game, it must only calculate the moon phase as far back as 1 Last Seed.
        // Note that we don't modulo after adding the latest daily increment because other calculations need to
        // know if doing so would cause the moon rise to be postponed until the next day (which happens when
        // the moon rise hour is >= 24 in Morrowind).
        return mDailyIncrement + std::fmod((gameDay - 1 + startDay - incrementOffset) * mDailyIncrement, 24.0f);
    }

    inline float MoonModel::rotation(float hours) const
    {
        // 15 degrees per hour was reverse engineered from the rotation matrices of the Morrowind scene graph.
        // Note that this correlates to 360 / 24, which is a full rotation every 24 hours, so speed is a measure
        // of whole rotations that could be completed in a day.
        return 15.0f * mSpeed * hours;
    }

    MWRender::MoonState::Phase MoonModel::phase(const TimeStamp& gameTime) const
    {
        // Morrowind starts with a full moon on 16 Last Seed and then begins to wane 17 Last Seed, working on 3 day
        // phase cycle.

        // If the moon didn't rise yet today, use yesterday's moon phase.
        if (gameTime.getHour() < moonPhaseHour(gameTime.getDay()))
            return static_cast<MWRender::MoonState::Phase>((gameTime.getDay() / mPhaseLength) % 8);
        else
            return static_cast<MWRender::MoonState::Phase>(((gameTime.getDay() + 1) / mPhaseLength) % 8);
    }

    inline bool MoonModel::isVisible(int gameDay, float gameHour) const
    {
        // Moons are "visible" when their alpha value is non-zero.
        return hourlyAlpha(gameHour) > 0.f && earlyMoonShadowAlpha(angle(gameDay, gameHour)) > 0.f;
    }

    inline float MoonModel::shadowBlend(float angle) const
    {
        // The Fade End Angle and Fade Start Angle describe a region where the moon transitions from a solid disk
        // that is roughly the color of the sky, to a textured surface.
        // Depending on the current angle, the following values describe the ratio between the textured moon
        // and the solid disk:
        // 1. From Fade End Angle 1 to Fade Start Angle 1 (during moon rise): 0..1
        // 2. From Fade Start Angle 1 to Fade Start Angle 2 (between moon rise and moon set): 1 (textured)
        // 3. From Fade Start Angle 2 to Fade End Angle 2 (during moon set): 1..0
        // 4. From Fade End Angle 2 to Fade End Angle 1 (between moon set and moon rise): 0 (solid disk)
        float fadeAngle = mFadeStartAngle - mFadeEndAngle;
        float fadeEndAngle2 = 180.0f - mFadeEndAngle;
        float fadeStartAngle2 = 180.0f - mFadeStartAngle;
        if ((angle >= mFadeEndAngle) && (angle < mFadeStartAngle))
            return (angle - mFadeEndAngle) / fadeAngle;
        else if ((angle >= mFadeStartAngle) && (angle < fadeStartAngle2))
            return 1.0f;
        else if ((angle >= fadeStartAngle2) && (angle < fadeEndAngle2))
            return (fadeEndAngle2 - angle) / fadeAngle;
        else
            return 0.0f;
    }

    inline float MoonModel::hourlyAlpha(float gameHour) const
    {
        // Morrowind culls the moon one minute before mFadeOutFinish
        constexpr float oneMinute = 0.0167f;
        float adjustedFadeOutFinish = mFadeOutFinish - oneMinute;

        // The Fade Out Start / Finish and Fade In Start / Finish describe the hours at which the moon
        // appears and disappears.
        // Depending on the current hour, the following values describe how transparent the moon is.
        // 1. From Fade Out Start to Fade Out Finish: 1..0
        // 2. From Fade Out Finish to Fade In Start: 0 (transparent)
        // 3. From Fade In Start to Fade In Finish: 0..1
        // 4. From Fade In Finish to Fade Out Start: 1 (solid)
        if ((gameHour >= mFadeOutStart) && (gameHour < adjustedFadeOutFinish))
            return (adjustedFadeOutFinish - gameHour) / (adjustedFadeOutFinish - mFadeOutStart);
        else if ((gameHour >= adjustedFadeOutFinish) && (gameHour < mFadeInStart))
            return 0.0f;
        else if ((gameHour >= mFadeInStart) && (gameHour < mFadeInFinish))
            return (gameHour - mFadeInStart) / (mFadeInFinish - mFadeInStart);
        else
            return 1.0f;
    }

    inline float MoonModel::earlyMoonShadowAlpha(float angle) const
    {
        // The Moon Shadow Early Fade Angle describes an arc relative to Fade End Angle.
        // Depending on the current angle, the following values describe how transparent the moon is.
        // 1. From Moon Shadow Early Fade Angle 1 to Fade End Angle 1 (during moon rise): 0..1
        // 2. From Fade End Angle 1 to Fade End Angle 2 (between moon rise and moon set): 1 (solid)
        // 3. From Fade End Angle 2 to Moon Shadow Early Fade Angle 2 (during moon set): 1..0
        // 4. From Moon Shadow Early Fade Angle 2 to Moon Shadow Early Fade Angle 1: 0 (transparent)
        float moonShadowEarlyFadeAngle1 = mFadeEndAngle - mMoonShadowEarlyFadeAngle;
        float fadeEndAngle2 = 180.0f - mFadeEndAngle;
        float moonShadowEarlyFadeAngle2 = fadeEndAngle2 + mMoonShadowEarlyFadeAngle;
        if ((angle >= moonShadowEarlyFadeAngle1) && (angle < mFadeEndAngle))
            return (angle - moonShadowEarlyFadeAngle1) / mMoonShadowEarlyFadeAngle;
        else if ((angle >= mFadeEndAngle) && (angle < fadeEndAngle2))
            return 1.0f;
        else if ((angle >= fadeEndAngle2) && (angle < moonShadowEarlyFadeAngle2))
            return (moonShadowEarlyFadeAngle2 - angle) / mMoonShadowEarlyFadeAngle;
        else
            return 0.0f;
    }

    std::vector<Moon> WeatherManager::getCurrentMoons(const TimeStamp& time) const
    {
        const auto makeMoon = [](std::string_view name, const MoonModel& model, const TimeStamp& timestamp) {
            const MWRender::MoonState state = model.calculateState(timestamp);
            return Moon{ name, state.mPhase, MWRender::MoonState::phaseToInt(state.mPhase), state.mMoonAlpha };
        };

        return { makeMoon("Masser", mMasser, time), makeMoon("Secunda", mSecunda, time) };
    }

    WeatherManager::WeatherManager(MWRender::RenderingManager& rendering, MWWorld::ESMStore& store)
        : WeatherManager(store, &rendering)
    {
    }

    WeatherManager::WeatherManager(MWWorld::ESMStore& store)
        : WeatherManager(store, nullptr)
    {
    }

    WeatherManager::WeatherManager(MWWorld::ESMStore& store, MWRender::RenderingManager* rendering)
        : mStore(store)
        , mRendering(rendering)
        , mSunriseTime(Fallback::Map::getFloat("Weather_Sunrise_Time"))
        , mSunsetTime(Fallback::Map::getFloat("Weather_Sunset_Time"))
        , mSunriseDuration(Fallback::Map::getFloat("Weather_Sunrise_Duration"))
        , mSunsetDuration(Fallback::Map::getFloat("Weather_Sunset_Duration"))
        , mSunPreSunsetTime(Fallback::Map::getFloat("Weather_Sun_Pre-Sunset_Time"))
        , mNightFade(0, 0, 0, 1)
        , mHoursBetweenWeatherChanges(Fallback::Map::getFloat("Weather_Hours_Between_Weather_Changes"))
        , mRainSpeed(Fallback::Map::getFloat("Weather_Precip_Gravity"))
        , mUnderwaterFog(Fallback::Map::getFloat("Water_UnderwaterSunriseFog"),
              Fallback::Map::getFloat("Water_UnderwaterDayFog"), Fallback::Map::getFloat("Water_UnderwaterSunsetFog"),
              Fallback::Map::getFloat("Water_UnderwaterNightFog"))
        , mWeatherSettings()
        , mMasser("Masser")
        , mSecunda("Secunda")
        , mWindSpeed(0.f)
        , mCurrentWindSpeed(0.f)
        , mNextWindSpeed(0.f)
        , mIsStorm(false)
        , mPrecipitation(false)
        , mStormDirection(Weather::defaultDirection())
        , mCurrentRegion()
        , mTimePassed(0)
        , mFastForward(false)
        , mWeatherUpdateTime(mHoursBetweenWeatherChanges)
        , mTransitionFactor(0)
        , mNightDayMode(Default)
        , mCurrentWeather(0)
        , mNextWeather(0)
        , mQueuedWeather(0)
        , mRegions()
        , mResult()
    {
        mTimeSettings.mNightStart = mSunsetTime + mSunsetDuration;
        mTimeSettings.mNightEnd = mSunriseTime;
        mTimeSettings.mDayStart = mSunriseTime + mSunriseDuration;
        mTimeSettings.mDayEnd = mSunsetTime;

        mTimeSettings.addSetting("Sky");
        mTimeSettings.addSetting("Ambient");
        mTimeSettings.addSetting("Fog");
        mTimeSettings.addSetting("Sun");

        // Morrowind handles stars settings differently for other ones
        mTimeSettings.mStarsPostSunsetStart = Fallback::Map::getFloat("Weather_Stars_Post-Sunset_Start");
        mTimeSettings.mStarsPreSunriseFinish = Fallback::Map::getFloat("Weather_Stars_Pre-Sunrise_Finish");
        mTimeSettings.mStarsFadingDuration = Fallback::Map::getFloat("Weather_Stars_Fading_Duration");

        WeatherSetting starSetting = { mTimeSettings.mStarsPreSunriseFinish,
            mTimeSettings.mStarsFadingDuration - mTimeSettings.mStarsPreSunriseFinish,
            mTimeSettings.mStarsPostSunsetStart,
            mTimeSettings.mStarsFadingDuration - mTimeSettings.mStarsPostSunsetStart };

        mTimeSettings.mSunriseTransitions["Stars"] = starSetting;

        mNativeWeather = store.get<ESM4::Weather>().getSize() != 0 && store.get<ESM4::Climate>().getSize() != 0;
        mWeatherSettings.reserve(mNativeWeather ? store.get<ESM4::Weather>().getSize() : 10);
        if (mNativeWeather)
        {
            for (const ESM4::Weather& weather : store.get<ESM4::Weather>())
            {
                mWeatherSettings.emplace_back(weather, static_cast<int>(mWeatherSettings.size()));
                const auto key = store.get<ESM4::Weather>().findFormKey(ESM::RefId(weather.mId));
                if (!key)
                    throw std::runtime_error("Native weather lacks a stable content identity");
                mWeatherIdentities.push_back(*key);
            }
            ESM::validateWeatherIdentityCatalog(mWeatherIdentities);
            importRegions();
            // A climate is selected once the player enters a cell. Record iteration order is not a
            // meaningful default (the base master happens to begin with a Shivering Isles test climate).
            Log(Debug::Info) << "M10 native environment: climates=" << store.get<ESM4::Climate>().getSize()
                             << " weather=" << mWeatherSettings.size() << " regions="
                             << store.get<ESM4::Region>().getSize() << " water=" << store.get<ESM4::Water>().getSize();
            const auto clear = std::find_if(mWeatherSettings.begin(), mWeatherSettings.end(),
                [](const Weather& weather) { return Misc::StringUtils::ciEqual(weather.mName, "clear"); });
            forceWeather(clear == mWeatherSettings.end() ? 0 : clear->mScriptId);
            return;
        }

        // These distant land fog factor and offset values are the defaults MGE XE provides. Should be
        // provided by settings somewhere?
        addWeather("Clear", 1.0f, 0.0f); // 0
        addWeather("Cloudy", 0.9f, 0.0f); // 1
        addWeather("Foggy", 0.2f, 30.0f); // 2
        addWeather("Overcast", 0.7f, 0.0f); // 3
        addWeather("Rain", 0.5f, 10.0f); // 4
        addWeather("Thunderstorm", 0.5f, 20.0f); // 5
        addWeather("Ashstorm", 0.2f, 50.0f, Settings::models().mWeatherashcloud.get()); // 6
        addWeather("Blight", 0.2f, 60.0f, Settings::models().mWeatherblightcloud.get()); // 7
        addWeather("Snow", 0.5f, 40.0f, Settings::models().mWeathersnow.get()); // 8
        addWeather("Blizzard", 0.16f, 70.0f, Settings::models().mWeatherblizzard.get()); // 9

        Store<ESM::Region>::iterator it = store.get<ESM::Region>().begin();
        for (; it != store.get<ESM::Region>().end(); ++it)
        {
            mRegions.insert(std::make_pair(it->mId, RegionWeather(*it)));
        }

        forceWeather(0);
    }

    WeatherManager::~WeatherManager()
    {
        stopSounds();
    }

    const Weather* WeatherManager::getWeather(size_t index) const
    {
        if (index < mWeatherSettings.size())
            return &mWeatherSettings[index];

        return nullptr;
    }

    const Weather* WeatherManager::getWeather(const ESM::RefId& id) const
    {
        auto it = std::find_if(
            mWeatherSettings.begin(), mWeatherSettings.end(), [id](const auto& weather) { return weather.mId == id; });

        if (it != mWeatherSettings.end())
            return &*it;

        return nullptr;
    }

    void WeatherManager::changeWeather(const ESM::RefId& regionID, const ESM::RefId& weatherID)
    {
        auto wIt = std::find_if(mWeatherSettings.begin(), mWeatherSettings.end(),
            [weatherID](const auto& weather) { return weather.mId == weatherID; });

        if (wIt != mWeatherSettings.end())
        {
            ESM::RefId environment = regionID;
            if (mNativeWeather && environment.empty())
                environment = getPlayerEnvironment();
            auto rIt = mRegions.find(environment);
            if (rIt != mRegions.end())
            {
                rIt->second.setWeather(wIt->mScriptId);
                regionalWeatherChanged(rIt->first, rIt->second);
                if (mNativeWeather)
                    Log(Debug::Info) << "M10 weather requested: " << wIt->mName << " environment=" << environment;
            }
        }
    }

    void WeatherManager::changeWeather(const ESM::RefId& regionID, const unsigned int weatherID)
    {
        // In Morrowind, this seems to have the following behavior, when applied to the current region:
        // - When there is no transition in progress, start transitioning to the new weather.
        // - If there is a transition in progress, queue up the transition and process it when the current one
        // completes.
        // - If there is a transition in progress, and a queued transition, overwrite the queued transition.
        // - If multiple calls to ChangeWeather are made while paused (console up), only the last call will be used,
        //   meaning that if there was no transition in progress, only the last ChangeWeather will be processed.
        // If the region isn't current, Morrowind will store the new weather for the region in question.

        if (weatherID < mWeatherSettings.size())
        {
            ESM::RefId environment = regionID;
            if (mNativeWeather && environment.empty())
                environment = getPlayerEnvironment();
            auto it = mRegions.find(environment);
            if (it != mRegions.end())
            {
                it->second.setWeather(weatherID);
                regionalWeatherChanged(it->first, it->second);
            }
        }
    }

    bool WeatherManager::forceWeatherOverride(
        const ESM::RefId& weatherID, const bool overrideRegionalWeather)
    {
        const auto found = std::find_if(mWeatherSettings.begin(), mWeatherSettings.end(),
            [&](const Weather& weather) { return weather.mId == weatherID; });
        if (found == mWeatherSettings.end())
            return false;

        forceWeather(found->mScriptId);
        mWeatherOverride = overrideRegionalWeather;
        Log(Debug::Info) << "M10 weather forced: " << found->mName
                         << " override=" << (mWeatherOverride ? "true" : "false");
        return true;
    }

    bool WeatherManager::transitionWeatherOverride(
        const ESM::RefId& weatherID, const bool overrideRegionalWeather)
    {
        const auto found = std::find_if(mWeatherSettings.begin(), mWeatherSettings.end(),
            [&](const Weather& weather) { return weather.mId == weatherID; });
        if (found == mWeatherSettings.end())
            return false;

        if (mCurrentWeather == invalidWeatherID)
            forceWeather(found->mScriptId);
        else if (mNextWeather != found->mScriptId && mCurrentWeather != found->mScriptId)
        {
            // A scripted override takes priority over a regional transition.
            // Repeated gate requests must not restart the same authored fade.
            mNextWeather = found->mScriptId;
            mQueuedWeather = invalidWeatherID;
            mTransitionFactor = 1.f;
        }
        else if (mCurrentWeather == found->mScriptId && mNextWeather != invalidWeatherID)
            forceWeather(found->mScriptId);
        mWeatherOverride = overrideRegionalWeather;
        Log(Debug::Info) << "M10 weather transition requested: " << found->mName
                         << " override=" << (mWeatherOverride ? "true" : "false");
        return true;
    }

    void WeatherManager::releaseWeatherOverride()
    {
        if (!mWeatherOverride)
            return;
        mWeatherOverride = false;
        const auto found = mRegions.find(mCurrentRegion);
        if (found != mRegions.end())
            addWeatherTransition(found->second.getWeather());
        Log(Debug::Info) << "M10 weather override released: environment=" << mCurrentRegion;
    }

    void WeatherManager::modRegion(const ESM::RefId& regionID, std::span<const uint8_t> chances)
    {
        // Sets the region's probability for various weather patterns. Note that this appears to be saved permanently.
        // In Morrowind, this seems to have the following behavior when applied to the current region:
        // - If the region supports the current weather, no change in current weather occurs.
        // - If the region no longer supports the current weather, and there is no transition in progress, begin to
        //   transition to a new supported weather type.
        // - If the region no longer supports the current weather, and there is a transition in progress, queue a
        //   transition to a new supported weather type.

        auto it = mRegions.find(regionID);
        if (it != mRegions.end())
        {
            it->second.setChances(chances);
            regionalWeatherChanged(it->first, it->second);
        }
    }

    std::span<const uint8_t> WeatherManager::getRegionChances(const ESM::RefId& regionID) const
    {
        auto it = mRegions.find(regionID);
        if (it != mRegions.end())
            return it->second.getChances();
        return {};
    }

    void WeatherManager::playerTeleported(const ESM::RefId& playerRegion, bool isExterior)
    {
        // If the player teleports to an outdoors cell in a new region (for instance, by travelling), the weather needs
        // to be changed immediately, and any transitions for the previous region discarded.
        {
            const ESM::RefId environment = mNativeWeather && isExterior ? getPlayerEnvironment() : playerRegion;
            auto it = mRegions.find(environment);
            if (it != mRegions.end() && updateWeatherRegion(environment) && !mWeatherOverride)
                forceWeather(it->second.getWeather());
        }
    }

    float WeatherManager::calculateWindSpeed(int weatherId, float currentSpeed)
    {
        float targetSpeed = std::min(8.0f * mWeatherSettings[weatherId].mWindSpeed, 70.f);
        if (currentSpeed == 0.f)
            currentSpeed = targetSpeed;

        float multiplier = mWeatherSettings[weatherId].mRainEffect.empty() ? 1.f : 0.5f;
        auto& prng = MWBase::Environment::get().getWorld()->getPrng();
        float updatedSpeed = (Misc::Rng::rollClosedProbability(prng) - 0.5f) * multiplier * targetSpeed + currentSpeed;

        if (updatedSpeed > 0.5f * targetSpeed && updatedSpeed < 2.f * targetSpeed)
            currentSpeed = updatedSpeed;

        return currentSpeed;
    }

    void WeatherManager::update(float duration, bool paused, const TimeStamp& time, bool isExterior)
    {
        if (!mRendering)
            throw std::logic_error("Weather frame updates require a scene renderer");
        auto& rendering = *mRendering;
        MWWorld::ConstPtr player = MWMechanics::getPlayer();

        if (!paused || mFastForward)
        {
            // Add new transitions when either the player's current external region changes.
            const ESM::RefId environment = mNativeWeather ? getPlayerEnvironment() : player.getCell()->getCell()->getRegion();
            if (updateWeatherTime() || updateWeatherRegion(environment))
            {
                auto it = mRegions.find(mCurrentRegion);
                if (it != mRegions.end() && !mWeatherOverride)
                {
                    addWeatherTransition(it->second.getWeather());
                }
            }

            updateWeatherTransitions(duration);
        }

        bool isDay = time.getHour() >= mSunriseTime && time.getHour() <= mTimeSettings.mNightStart;
        if (isExterior && !isDay)
            mNightDayMode = ExteriorNight;
        else if (!isExterior && isDay && mWeatherSettings[mCurrentWeather].mGlareView >= 0.5f)
            mNightDayMode = InteriorDay;
        else
            mNightDayMode = Default;

        if (!isExterior)
        {
            rendering.setSkyEnabled(false);
            stopSounds();
            mWindSpeed = 0.f;
            mCurrentWindSpeed = 0.f;
            mNextWindSpeed = 0.f;
            return;
        }

        calculateWeatherResult(time.getHour(), duration, paused);

        if (!paused)
        {
            mWindSpeed = mResult.mWindSpeed;
            mCurrentWindSpeed = mResult.mCurrentWindSpeed;
            mNextWindSpeed = mResult.mNextWindSpeed;
        }

        mIsStorm = mResult.mIsStorm;

        // For some reason Ash Storm is not considered as a precipitation weather in game
        mPrecipitation = !(mResult.mParticleEffect.empty() && mResult.mRainEffect.empty())
            && mResult.mParticleEffect != Settings::models().mWeatherashcloud.get();

        mStormDirection = calculateStormDirection(mResult.mParticleEffect);
        rendering.getSkyManager()->setStormParticleDirection(mStormDirection);

        // disable sun during night
        if (time.getHour() >= mTimeSettings.mNightStart || time.getHour() <= mSunriseTime)
            rendering.getSkyManager()->sunDisable();
        else
            rendering.getSkyManager()->sunEnable();

        // Update the sun direction.  Run it east to west at a fixed angle from overhead.
        // The sun's speed at day and night may differ, since mSunriseTime and mNightStart
        // mark when the sun is level with the horizon.
        {
            // Shift times into a 24-hour window beginning at mSunriseTime...
            float adjustedHour = time.getHour();
            float adjustedNightStart = mTimeSettings.mNightStart;
            if (time.getHour() < mSunriseTime)
                adjustedHour += 24.f;
            if (mTimeSettings.mNightStart < mSunriseTime)
                adjustedNightStart += 24.f;

            const bool isNight = adjustedHour >= adjustedNightStart;
            const float dayDuration = adjustedNightStart - mSunriseTime;
            const float nightDuration = 24.f - dayDuration;

            float orbit;
            if (!isNight)
            {
                float t = (adjustedHour - mSunriseTime) / dayDuration;
                orbit = 1.f - 2.f * t;
            }
            else
            {
                float t = (adjustedHour - adjustedNightStart) / nightDuration;
                orbit = 2.f * t - 1.f;
            }

            // Hardcoded constant from Morrowind
            const osg::Vec3f sunDir(-400.f * orbit, 75.f, -100.f);
            rendering.setSunDirection(sunDir);
            rendering.setNight(isNight);
        }

        float underwaterFog = mUnderwaterFog.getValue(time.getHour(), mTimeSettings, "Fog");

        float peakHour = mSunriseTime + (mTimeSettings.mNightStart - mSunriseTime) / 2;
        float glareFade = 1.f;
        if (time.getHour() < mSunriseTime || time.getHour() > mTimeSettings.mNightStart)
            glareFade = 0.f;
        else if (time.getHour() < peakHour)
            glareFade = 1.f - (peakHour - time.getHour()) / (peakHour - mSunriseTime);
        else
            glareFade = 1.f - (time.getHour() - peakHour) / (mTimeSettings.mNightStart - peakHour);

        rendering.getSkyManager()->setGlareTimeOfDayFade(glareFade);

        rendering.getSkyManager()->setMasserState(mMasser.calculateState(time));
        rendering.getSkyManager()->setSecundaState(mSecunda.calculateState(time));

        if (mResult.mUseExactFog)
            rendering.configureFogExact(mResult.mFogNear, mResult.mFogFar, mResult.mFogColor);
        else
            rendering.configureFog(
                mResult.mFogDepth, underwaterFog, mResult.mDLFogFactor, mResult.mDLFogOffset / 100.0f, mResult.mFogColor);

        const ESM::RefId waterId = player.getCell()->getCell()->getWaterType();
        if (const ESM4::Water* water = mStore.get<ESM4::Water>().search(waterId))
            rendering.configureUnderwaterFog(water->mData.mFogNear, water->mData.mFogFar,
                SceneUtil::colourFromRGBA(water->mData.mDeepColor));
        rendering.setAmbientColour(mResult.mAmbientColor);
        auto sunlight = mResult.mSunColor;
        if (mNativeWeather)
        {
            const auto& hdr = mResult.mOblivionLighting;
            const float cloudCover = lerp(mResult.mCloudTexture.empty() ? 0.f : 1.f,
                mResult.mNextCloudTexture.empty() ? 0.f : 1.f, std::clamp(mResult.mCloudBlendFactor, 0.f, 1.f));
            const auto windowSky = lerp(mResult.mLowerSkyColor, mResult.mCloudColor, 0.5f * cloudCover);
            sunlight *= hdr.mExposure.w();
            sunlight.a() = mResult.mSunColor.a();

            // Approximate daylight reflected into shade. The weather supplies both the sky fill
            // and the illuminant, so overcast days and moonlit nights retain their own palettes.
            const osg::Vec4f luminance(0.2126f, 0.7152f, 0.0722f, 0.f);
            const float skyLevel = mResult.mAmbientColor * luminance;
            const float sunLevel = sunlight * luminance;
            const auto bounce = lerp(sunlight, osg::Vec4f(sunLevel, sunLevel, sunLevel, 0.f), 0.35f) * (1.4f * skyLevel);
            rendering.setOblivionLighting(hdr.mBloom, hdr.mExposure, windowSky, { bounce.r(), bounce.g(), bounce.b() });
        }
        rendering.setSunColour(sunlight, sunlight, mResult.mGlareView * glareFade);

        rendering.getSkyManager()->setWeather(mResult);

        // Play sounds
        if (mPlayingAmbientSoundID != mResult.mAmbientLoopSoundID)
        {
            if (mAmbientSound)
            {
                MWBase::Environment::get().getSoundManager()->stopSound(mAmbientSound);
                mAmbientSound = nullptr;
            }
            if (!mResult.mAmbientLoopSoundID.empty())
                mAmbientSound = MWBase::Environment::get().getSoundManager()->playSound(mResult.mAmbientLoopSoundID,
                    mResult.mAmbientSoundVolume, 1.0, MWSound::Type::Sfx, MWSound::PlayMode::Loop);
            mPlayingAmbientSoundID = mResult.mAmbientLoopSoundID;
        }
        else if (mAmbientSound)
            mAmbientSound->setVolume(mResult.mAmbientSoundVolume);

        if (mPlayingRainSoundID != mResult.mRainLoopSoundID)
        {
            if (mRainSound)
            {
                MWBase::Environment::get().getSoundManager()->stopSound(mRainSound);
                mRainSound = nullptr;
            }
            if (!mResult.mRainLoopSoundID.empty())
                mRainSound = MWBase::Environment::get().getSoundManager()->playSound(mResult.mRainLoopSoundID,
                    mResult.mAmbientSoundVolume, 1.0, MWSound::Type::Sfx, MWSound::PlayMode::Loop);
            mPlayingRainSoundID = mResult.mRainLoopSoundID;
        }
        else if (mRainSound)
            mRainSound->setVolume(mResult.mAmbientSoundVolume);
    }

    void WeatherManager::stopSounds()
    {
        MWBase::SoundManager* sndMgr = MWBase::Environment::get().getSoundManager();
        if (mAmbientSound)
        {
            sndMgr->stopSound(mAmbientSound);
            mAmbientSound = nullptr;
        }
        mPlayingAmbientSoundID = ESM::RefId();

        if (mRainSound)
        {
            sndMgr->stopSound(mRainSound);
            mRainSound = nullptr;
        }
        mPlayingRainSoundID = ESM::RefId();

        for (ESM::RefId soundId : mWeatherSettings[mCurrentWeather].mThunderSoundID)
            if (!soundId.empty() && sndMgr->getSoundPlaying(MWWorld::ConstPtr(), soundId))
                sndMgr->stopSound3D(MWWorld::ConstPtr(), soundId);

        if (inTransition())
            for (ESM::RefId soundId : mWeatherSettings[mNextWeather].mThunderSoundID)
                if (!soundId.empty() && sndMgr->getSoundPlaying(MWWorld::ConstPtr(), soundId))
                    sndMgr->stopSound3D(MWWorld::ConstPtr(), soundId);
    }

    float WeatherManager::getWindSpeed() const
    {
        return mWindSpeed;
    }

    bool WeatherManager::isInStorm() const
    {
        return mIsStorm;
    }

    osg::Vec3f WeatherManager::getStormDirection() const
    {
        return mStormDirection;
    }

    void WeatherManager::advanceTime(double hours, bool incremental)
    {
        // In Morrowind, when the player sleeps/waits, serves jail time, travels, or trains, all weather transitions are
        // immediately applied, regardless of whatever transition time might have been remaining.
        mTimePassed += static_cast<float>(hours);
        mFastForward = !incremental ? true : mFastForward;
    }

    NightDayMode WeatherManager::getNightDayMode() const
    {
        return mNightDayMode;
    }

    bool WeatherManager::useTorches(float hour) const
    {
        bool isDark = hour < mSunriseTime || hour > mTimeSettings.mNightStart;

        return isDark && !mPrecipitation;
    }

    float WeatherManager::getSunPercentage(float hour) const
    {
        if (hour <= mTimeSettings.mNightEnd || hour >= mTimeSettings.mNightStart)
            return 0.f;
        else if (hour <= mTimeSettings.mDayStart)
            return (hour - mTimeSettings.mNightEnd) / mSunriseDuration;
        else if (hour > mTimeSettings.mDayEnd)
            return 1.f - ((hour - mTimeSettings.mDayEnd) / mSunsetDuration);
        return 1.f;
    }

    float oblivionExteriorIllumination(const MWRender::WeatherResult& weather)
    {
        // Estimate the lit side of an actor without a GPU readback. The mean
        // cosine over a lit hemisphere is 1/2. The directional light also
        // supplies moonlight at night. Match the renderer's sunlight dimmer.
        const osg::Vec4f luminance(0.2126f, 0.7152f, 0.0722f, 0.f);
        return weather.mAmbientColor * luminance
            + 0.5f * weather.mOblivionLighting.mExposure.w() * (weather.mSunColor * luminance);
    }

    float WeatherManager::getSunVisibility() const
    {
        if (inTransition() && mTransitionFactor < mWeatherSettings[mNextWeather].mCloudsMaximumPercent)
        {
            float t = mTransitionFactor / mWeatherSettings[mNextWeather].mCloudsMaximumPercent;
            return (1.f - t) * mWeatherSettings[mCurrentWeather].mGlareView
                + t * mWeatherSettings[mNextWeather].mGlareView;
        }
        return mWeatherSettings[mCurrentWeather].mGlareView;
    }

    void WeatherManager::write(ESM::ESMWriter& writer, Loading::Listener& progress)
    {
        ESM::WeatherState state;
        state.mCurrentRegion = mCurrentRegion;
        state.mTimePassed = mTimePassed;
        state.mFastForward = mFastForward;
        state.mWeatherUpdateTime = mWeatherUpdateTime;
        state.mTransitionFactor = mTransitionFactor;
        state.mCurrentWeather = mCurrentWeather;
        state.mNextWeather = mNextWeather;
        state.mQueuedWeather = mQueuedWeather;
        state.mWeatherOverride = mWeatherOverride;
        if (mNativeWeather)
            state.mWeatherIdentities = mWeatherIdentities;

        auto it = mRegions.begin();
        for (; it != mRegions.end(); ++it)
        {
            state.mRegions.insert(std::make_pair(it->first, it->second));
        }

        writer.startRecord(ESM::REC_WTHR);
        state.save(writer);
        writer.endRecord(ESM::REC_WTHR);
    }

    bool WeatherManager::readRecord(ESM::ESMReader& reader, uint32_t type)
    {
        if (ESM::REC_WTHR == type)
        {
            ESM::WeatherState state;
            state.load(reader);

            auto prepared = mNativeWeather
                ? prepareWeatherRestore(state, mWeatherSettings.size(), makeRegions(), mWeatherIdentities)
                : PreparedWeatherRestore{ state, makeRegions() };
            if (!mNativeWeather)
                for (const auto& [id, region] : state.mRegions)
                    if (auto found = prepared.mRegions.find(id); found != prepared.mRegions.end())
                        found->second = RegionWeather(region);
            applyRestore(prepared);
            // Only clear() may advance to the generation a prepared handle awaits.
            // Publication skips it so direct reads cannot impersonate a clear.
            mRestoreGeneration += 2;

            return true;
        }

        return false;
    }

    void WeatherManager::clear()
    {
        ++mRestoreGeneration;
        stopSounds();

        mCurrentRegion = ESM::RefId();
        mConfiguredClimate = ESM::RefId();
        mTimePassed = 0.0f;
        mWeatherUpdateTime = 0.0f;
        mWeatherOverride = false;
        forceWeather(0);
        mRegions.clear();
        importRegions();
    }

    inline void WeatherManager::addWeather(
        const std::string& name, float dlFactor, float dlOffset, const std::string& particleEffect)
    {
        static const float fStromWindSpeed = mStore.get<ESM::GameSetting>().find("fStromWindSpeed")->mValue.getFloat();
        ESM::StringRefId id(name);
        Weather weather(id, static_cast<int>(mWeatherSettings.size()), name, fStromWindSpeed, mRainSpeed, dlFactor,
            dlOffset, particleEffect);

        mWeatherSettings.push_back(std::move(weather));
    }

    std::map<ESM::RefId, RegionWeather> WeatherManager::makeRegions() const
    {
        std::map<ESM::RefId, RegionWeather> regions;
        if (mNativeWeather)
        {
            std::map<ESM::RefId, std::size_t> weatherIndices;
            for (std::size_t i = 0; i < mWeatherSettings.size(); ++i)
                weatherIndices[mWeatherSettings[i].mId] = i;
            for (const ESM4::Climate& climate : mStore.get<ESM4::Climate>())
            {
                std::vector<std::uint8_t> chances(mWeatherSettings.size(), 0);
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
                    const int chance = std::clamp(value.mChance * 100 / total, 0, 100 - assigned);
                    chances[last] = static_cast<std::uint8_t>(chance);
                    assigned += chance;
                }
                if (assigned < 100 && !chances.empty())
                    chances[last] = static_cast<std::uint8_t>(chances[last] + 100 - assigned);
                regions.emplace(ESM::RefId(climate.mId), RegionWeather(std::move(chances)));
            }
            return regions;
        }
        for (const ESM::Region& region : mStore.get<ESM::Region>())
        {
            regions.insert(std::make_pair(region.mId, RegionWeather(region)));
        }
        return regions;
    }

    void WeatherManager::importRegions()
    {
        mRegions = makeRegions();
    }

    PreparedWeatherRestore prepareWeatherRestore(const ESM::WeatherState& state,
        std::size_t weatherCount, std::map<ESM::RefId, RegionWeather> regions,
        std::span<const ESM::FormKey> identities)
    {
        const auto valid = [weatherCount](int id, bool optional) {
            if ((optional && id == invalidWeatherID) || (id >= 0 && std::size_t(id) < weatherCount))
                return;
            throw std::runtime_error("Saved game weather index is outside loaded weather settings");
        };
        if (!std::isfinite(state.mTimePassed) || !std::isfinite(state.mWeatherUpdateTime)
            || !std::isfinite(state.mTransitionFactor))
            throw std::runtime_error("Saved game weather contains a nonfinite timer or transition");
        ESM::WeatherState prepared = state;
        std::map<ESM::FormKey, int32_t> indices;
        if (state.mWeatherIdentities)
        {
            ESM::validateWeatherIdentityCatalog(*state.mWeatherIdentities);
            ESM::validateWeatherIdentityCatalog(identities);
            if (identities.size() != weatherCount)
                throw std::runtime_error("Loaded weather identity catalog has an invalid size");
            for (std::size_t i = 0; i < identities.size(); ++i)
                indices.emplace(identities[i], static_cast<int32_t>(i));
            prepared.mWeatherIdentities = std::vector<ESM::FormKey>(identities.begin(), identities.end());
        }
        const auto remap = [&](int32_t index, bool optional) -> int32_t {
            if (!state.mWeatherIdentities)
            {
                valid(index, optional);
                return index;
            }
            if (optional && index == invalidWeatherID)
                return index;
            if (index < 0 || std::size_t(index) >= state.mWeatherIdentities->size())
                throw std::runtime_error("Saved game weather index is outside saved identity catalog");
            const auto found = indices.find((*state.mWeatherIdentities)[index]);
            if (found == indices.end())
                throw std::runtime_error("Saved game uses a weather identity missing from loaded content");
            return found->second;
        };
        prepared.mCurrentWeather = remap(state.mCurrentWeather, false);
        prepared.mNextWeather = remap(state.mNextWeather, true);
        prepared.mQueuedWeather = remap(state.mQueuedWeather, true);
        if (state.mWeatherIdentities)
            std::erase_if(prepared.mRegions, [&](const auto& entry) { return !regions.contains(entry.first); });
        for (auto& [id, saved] : prepared.mRegions)
        {
            auto found = regions.find(id);
            if (found == regions.end())
                continue; // Removed regions have always been skipped by the consumer.
            saved.mWeather = remap(saved.mWeather, true);
            if (!saved.mSelectionOrder.empty() && saved.mSelectionOrder.size() != saved.mChances.size())
                throw std::runtime_error("Saved weather selection order is incomplete");
            if (!state.mWeatherIdentities && (!saved.mSelectionOrder.empty() || saved.mFallbackWeather != 0))
                throw std::runtime_error("Saved weather selection identities require a catalog");
            if (state.mWeatherIdentities && (saved.mFallbackWeather < 0
                    || std::size_t(saved.mFallbackWeather) >= state.mWeatherIdentities->size()))
                throw std::runtime_error("Saved weather fallback is outside saved identity catalog");
            // Only a bucket reachable by the 1..100 roll can select an index.
            // Preserve zero tails and unreachable probabilities from older saves.
            unsigned int sum = 0;
            std::vector<int32_t> order;
            if (state.mWeatherIdentities)
                order.assign(saved.mChances.size(), invalidWeatherID);
            std::set<int64_t> selections;
            for (std::size_t i = 0; i < saved.mChances.size(); ++i)
            {
                if (!state.mWeatherIdentities && sum >= 100)
                    break;
                const bool reachable = saved.mChances[i] != 0 && sum < 100;
                if (state.mWeatherIdentities)
                {
                    const auto old = saved.mSelectionOrder.empty() ? static_cast<int64_t>(i) : saved.mSelectionOrder[i];
                    if (!saved.mSelectionOrder.empty()
                        && (old < -1 || (old >= 0 && std::size_t(old) >= state.mWeatherIdentities->size())))
                        throw std::runtime_error("Saved weather selection index is outside saved identity catalog");
                    if (!saved.mSelectionOrder.empty() && old >= 0 && !selections.insert(old).second)
                        throw std::runtime_error("Saved weather selection order contains duplicate identities");
                    if (reachable)
                    {
                        if (old < 0 || std::size_t(old) >= state.mWeatherIdentities->size())
                            throw std::runtime_error("Saved weather selection index is outside saved identity catalog");
                        order[i] = remap(static_cast<int32_t>(old), false);
                    }
                    else if (old >= 0 && std::size_t(old) < state.mWeatherIdentities->size())
                        if (auto entry = indices.find((*state.mWeatherIdentities)[old]); entry != indices.end())
                            order[i] = entry->second;
                }
                else if (reachable && i >= weatherCount)
                    throw std::runtime_error("Saved game regional weather can select an unavailable weather");
                if (sum < 100)
                    sum += saved.mChances[i];
            }
            if (state.mWeatherIdentities)
            {
                if (sum < 100)
                    saved.mFallbackWeather = remap(saved.mFallbackWeather, false);
                else
                    saved.mFallbackWeather = 0;
                saved.mSelectionOrder = std::move(order);
            }
            found->second = RegionWeather(saved);
        }
        return { std::move(prepared), std::move(regions) };
    }

    void WeatherManager::applyRestore(PreparedWeatherRestore& prepared)
    {
        auto& state = prepared.mState;
        std::swap(mCurrentRegion, state.mCurrentRegion);
        mTimePassed = state.mTimePassed;
        mFastForward = state.mFastForward;
        mWeatherUpdateTime = state.mWeatherUpdateTime;
        mTransitionFactor = state.mTransitionFactor;
        mCurrentWeather = state.mCurrentWeather;
        mNextWeather = state.mNextWeather;
        mQueuedWeather = state.mQueuedWeather;
        mWeatherOverride = state.mWeatherOverride;
        mRegions.swap(prepared.mRegions);
    }

    std::function<bool()> WeatherManager::prepareRead(const ESM::WeatherState& state)
    {
        auto prepared = std::make_shared<PreparedWeatherRestore>(
            prepareWeatherRestore(state, mWeatherSettings.size(), makeRegions(), mWeatherIdentities));
        const std::weak_ptr<const char> identity = mRestoreIdentity;
        const auto generation = mRestoreGeneration + 1;
        return [this, identity, generation, prepared = std::move(prepared)]() mutable {
            if (!prepared || identity.expired() || mRestoreGeneration != generation)
                return false;
            applyRestore(*prepared);
            // Consume this and competing plans without enabling a plan that was
            // prepared after the last clear and still awaits the next one.
            mRestoreGeneration += 2;
            prepared.reset();
            return true;
        };
    }

    void WeatherManager::configureClimate(const ESM::RefId& climateId)
    {
        const ESM4::Climate* climate = mStore.get<ESM4::Climate>().search(climateId);
        if (climate == nullptr)
            return;
        mSunriseTime = ESM4::Climate::decodeTime(climate->mTiming.mSunriseBegin);
        mSunsetTime = ESM4::Climate::decodeTime(climate->mTiming.mSunsetBegin);
        mSunriseDuration = ESM4::Climate::decodeTime(climate->mTiming.mSunriseEnd)
            - ESM4::Climate::decodeTime(climate->mTiming.mSunriseBegin);
        mSunsetDuration = ESM4::Climate::decodeTime(climate->mTiming.mSunsetEnd)
            - ESM4::Climate::decodeTime(climate->mTiming.mSunsetBegin);
        mTimeSettings.mNightEnd = mSunriseTime;
        mTimeSettings.mDayStart = mSunriseTime + mSunriseDuration;
        mTimeSettings.mDayEnd = mSunsetTime;
        mTimeSettings.mNightStart = mSunsetTime + mSunsetDuration;
        const WeatherSetting exact{ 0.f, 0.f, 0.f, 0.f };
        for (const char* key : { "Sky", "Ambient", "Fog", "Sun" })
            mTimeSettings.mSunriseTransitions[key] = exact;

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
        if (mRendering)
            mRendering->getSkyManager()->setNativeClimate(sun, glare, stars, climate->hasMasser(), climate->hasSecunda());
        mMasser.setPhaseLength(climate->phaseLength());
        mSecunda.setPhaseLength(climate->phaseLength());

        Log(Debug::Info) << "M10 climate " << climate->mEditorId << ": sunrise=" << mSunriseTime << '-'
                         << mTimeSettings.mDayStart << " sunset=" << mSunsetTime << '-'
                         << mTimeSettings.mNightStart << " phase-days=" << climate->phaseLength() << " sun=" << sun
                         << " glare=" << glare << " stars=" << stars << " moons=" << climate->hasMasser() << '/'
                         << climate->hasSecunda();
    }

    ESM::RefId WeatherManager::getPlayerEnvironment() const
    {
        const MWWorld::ConstPtr player = MWMechanics::getPlayer();
        if (!player.isInCell())
            return {};
        ESM::RefId climate = player.getCell()->getCell()->getClimate();
        if (climate.empty())
        {
            const auto& climates = mStore.get<ESM4::Climate>();
            const auto found = std::find_if(climates.begin(), climates.end(), [](const ESM4::Climate& value) {
                return Misc::StringUtils::ciEqual(value.mEditorId, "DefaultClimate");
            });
            if (found != climates.end())
                climate = ESM::RefId(found->mId);
        }
        if (!climate.empty() && !mRegions.contains(climate))
            Log(Debug::Warning) << "M10 climate " << climate << " is not present in the imported climate map";
        return mRegions.contains(climate) ? climate : ESM::RefId();
    }

    inline void WeatherManager::regionalWeatherChanged(const ESM::RefId& regionID, RegionWeather& region)
    {
        // If the region is current, then add a weather transition for it.
        MWWorld::ConstPtr player = MWMechanics::getPlayer();
        if (player.isInCell())
        {
            if (regionID == mCurrentRegion && !mWeatherOverride)
            {
                addWeatherTransition(region.getWeather());
            }
        }
    }

    inline bool WeatherManager::updateWeatherTime()
    {
        mWeatherUpdateTime -= mTimePassed;
        mTimePassed = 0.0f;
        if (mWeatherUpdateTime <= 0.0f)
        {
            // Expire all regional weather, so that any call to getWeather() will return a new weather ID.
            auto it = mRegions.begin();
            for (; it != mRegions.end(); ++it)
            {
                it->second.setWeather(invalidWeatherID);
            }

            mWeatherUpdateTime += mHoursBetweenWeatherChanges;

            return true;
        }

        return false;
    }

    inline bool WeatherManager::updateWeatherRegion(const ESM::RefId& playerRegion)
    {
        if (playerRegion.empty())
            return false;
        // A save restores the current region and its weather transition. Sky assets and
        // daylight timings still need to be configured when the player enters that region.
        if (mNativeWeather && playerRegion != mConfiguredClimate)
        {
            configureClimate(playerRegion);
            mConfiguredClimate = playerRegion;
        }
        if (playerRegion == mCurrentRegion)
            return false;
        mCurrentRegion = playerRegion;
        return true;
    }

    inline void WeatherManager::updateWeatherTransitions(const float elapsedRealSeconds)
    {
        // When a player chooses to train, wait, or serves jail time, any transitions will be fast forwarded to the last
        // weather type set, regardless of the remaining transition time.
        if (!mFastForward && inTransition())
        {
            const float delta = mWeatherSettings[mNextWeather].transitionDelta();
            mTransitionFactor -= elapsedRealSeconds * delta;
            if (mTransitionFactor <= 0.0f)
            {
                mCurrentWeather = mNextWeather;
                if (mNativeWeather)
                    Log(Debug::Info) << "M10 weather active: " << mWeatherSettings[mCurrentWeather].mName;
                mNextWeather = mQueuedWeather;
                mQueuedWeather = invalidWeatherID;

                // We may have begun processing the queued transition, so we need to apply the remaining time towards
                // it.
                if (inTransition())
                {
                    const float newDelta = mWeatherSettings[mNextWeather].transitionDelta();
                    const float remainingSeconds = -(mTransitionFactor / delta);
                    mTransitionFactor = 1.0f - (remainingSeconds * newDelta);
                }
                else
                {
                    mTransitionFactor = 0.0f;
                }
            }
        }
        else
        {
            const int previousWeather = mCurrentWeather;
            if (mQueuedWeather != invalidWeatherID)
            {
                mCurrentWeather = mQueuedWeather;
            }
            else if (mNextWeather != invalidWeatherID)
            {
                mCurrentWeather = mNextWeather;
            }

            mNextWeather = invalidWeatherID;
            mQueuedWeather = invalidWeatherID;
            mFastForward = false;
            if (mNativeWeather && mCurrentWeather != previousWeather)
                Log(Debug::Info) << "M10 weather active: " << mWeatherSettings[mCurrentWeather].mName;
        }
    }

    inline void WeatherManager::forceWeather(const int weatherID)
    {
        mTransitionFactor = 0.0f;
        mCurrentWeather = weatherID;
        mNextWeather = invalidWeatherID;
        mQueuedWeather = invalidWeatherID;
        if (mNativeWeather && weatherID >= 0 && static_cast<std::size_t>(weatherID) < mWeatherSettings.size())
            Log(Debug::Info) << "M10 weather active: " << mWeatherSettings[weatherID].mName;
    }

    inline bool WeatherManager::inTransition() const
    {
        return mNextWeather != invalidWeatherID;
    }

    inline void WeatherManager::addWeatherTransition(const int weatherID)
    {
        // In order to work like ChangeWeather expects, this method begins transitioning to the new weather immediately
        // if no transition is in progress, otherwise it queues it to be transitioned.

        assert(weatherID >= 0 && static_cast<size_t>(weatherID) < mWeatherSettings.size());

        if (!inTransition() && (weatherID != mCurrentWeather))
        {
            mNextWeather = weatherID;
            mTransitionFactor = 1.0f;
        }
        else if (inTransition() && (weatherID != mNextWeather))
        {
            mQueuedWeather = weatherID;
        }
    }

    inline void WeatherManager::calculateWeatherResult(
        const float gameHour, const float elapsedSeconds, const bool isPaused)
    {
        float flash = 0.0f;
        if (!inTransition())
        {
            calculateResult(mCurrentWeather, gameHour);
            flash = mWeatherSettings[mCurrentWeather].calculateThunder(1.0f, elapsedSeconds, isPaused);
        }
        else
        {
            calculateTransitionResult(1 - mTransitionFactor, gameHour);
            float currentFlash
                = mWeatherSettings[mCurrentWeather].calculateThunder(mTransitionFactor, elapsedSeconds, isPaused, true);
            float nextFlash
                = mWeatherSettings[mNextWeather].calculateThunder(1 - mTransitionFactor, elapsedSeconds, isPaused);
            flash = currentFlash + nextFlash;
        }
        osg::Vec4f flashColor(flash, flash, flash, 0.0f);

        mResult.mFogColor += flashColor;
        mResult.mAmbientColor += flashColor;
        mResult.mSunColor += flashColor;
    }

    inline void WeatherManager::calculateResult(const int weatherID, const float gameHour)
    {
        const Weather& current = mWeatherSettings[weatherID];

        mResult.mCloudTexture = current.mCloudTexture;
        mResult.mUpperCloudTexture = current.mUpperCloudTexture;
        mResult.mNextUpperCloudTexture.clear();
        mResult.mUpperCloudSpeed = current.mUpperCloudSpeed;
        mResult.mCloudBlendFactor = 0;
        mResult.mNextWindSpeed = 0;
        mResult.mWindSpeed = mResult.mCurrentWindSpeed = calculateWindSpeed(weatherID, mWindSpeed);
        mResult.mBaseWindSpeed = mWeatherSettings[weatherID].mWindSpeed;

        mResult.mCloudSpeed = current.mCloudSpeed;
        mResult.mOblivionLighting = current.mOblivionLighting;
        mResult.mGlareView = current.mGlareView;
        mResult.mAmbientLoopSoundID = current.mAmbientLoopSoundID;
        mResult.mRainLoopSoundID = current.mRainLoopSoundID;
        mResult.mAmbientSoundVolume = 1.f;
        mResult.mPrecipitationAlpha = 1.f;

        mResult.mIsStorm = current.mIsStorm;

        mResult.mRainSpeed = current.mRainSpeed;
        mResult.mRainEntranceSpeed = current.mRainEntranceSpeed;
        mResult.mRainDiameter = current.mRainDiameter;
        mResult.mRainMinHeight = current.mRainMinHeight;
        mResult.mRainMaxHeight = current.mRainMaxHeight;
        mResult.mRainMaxRaindrops = current.mRainMaxRaindrops;

        mResult.mParticleEffect = current.mParticleEffect;
        mResult.mRainEffect = current.mRainEffect;

        mResult.mNight = (gameHour < mSunriseTime
            || gameHour
                > mTimeSettings.mNightStart + mTimeSettings.mStarsPostSunsetStart - mTimeSettings.mStarsFadingDuration);

        mResult.mFogDepth = current.mLandFogDepth.getValue(gameHour, mTimeSettings, "Fog");
        mResult.mFogNear = current.mFogNear.getValue(gameHour, mTimeSettings, "Fog");
        mResult.mFogFar = current.mFogFar.getValue(gameHour, mTimeSettings, "Fog");
        mResult.mUseExactFog = current.mUseExactFog;
        mResult.mFogColor = current.mFogColor.getValue(gameHour, mTimeSettings, "Fog");
        mResult.mAmbientColor = current.mAmbientColor.getValue(gameHour, mTimeSettings, "Ambient");
        mResult.mSunColor = current.mSunColor.getValue(gameHour, mTimeSettings, "Sun");
        if (mNativeWeather)
        {
            mResult.mCloudColor = current.mCloudColor.getValue(gameHour, mTimeSettings, "Sky");
            mResult.mUpperCloudColor = current.mUpperCloudColor.getValue(gameHour, mTimeSettings, "Sky");
            mResult.mLowerSkyColor = current.mLowerSkyColor.getValue(gameHour, mTimeSettings, "Sky");
            mResult.mHorizonColor = current.mHorizonColor.getValue(gameHour, mTimeSettings, "Sky");
        }
        mResult.mSkyColor = current.mSkyColor.getValue(gameHour, mTimeSettings, "Sky");
        mResult.mNightFade = mNightFade.getValue(gameHour, mTimeSettings, "Stars");
        mResult.mDLFogFactor = current.mDL.FogFactor;
        mResult.mDLFogOffset = current.mDL.FogOffset;

        WeatherSetting setting = mTimeSettings.getSetting("Sun");
        float preSunsetTime = setting.mPreSunsetTime;

        if (gameHour >= mTimeSettings.mDayEnd - preSunsetTime)
        {
            float factor = 1.f;
            if (preSunsetTime > 0)
                factor = (gameHour - (mTimeSettings.mDayEnd - preSunsetTime)) / preSunsetTime;
            factor = std::min(1.f, factor);
            mResult.mSunDiscColor = lerp(osg::Vec4f(1, 1, 1, 1), current.mSunDiscSunsetColor, factor);
            // The SunDiscSunsetColor in the INI isn't exactly the resulting color on screen, most likely because
            // MW applied the color to the ambient term as well. After the ambient and emissive terms are added
            // together, the fixed pipeline would then clamp the total lighting to (1,1,1). A noticeable change in color
            // tone can be observed when only one of the color components gets clamped. Unfortunately that means we
            // can't use the INI color as is, have to replicate the above nonsense.
            mResult.mSunDiscColor
                = mResult.mSunDiscColor + osg::componentMultiply(mResult.mSunDiscColor, mResult.mAmbientColor);
            for (int i = 0; i < 3; ++i)
                mResult.mSunDiscColor[i] = std::min(1.f, mResult.mSunDiscColor[i]);
        }
        else
            mResult.mSunDiscColor = osg::Vec4f(1, 1, 1, 1);

        if (gameHour >= mTimeSettings.mDayEnd)
        {
            // sunset
            float fade = std::min(
                1.f, (gameHour - mTimeSettings.mDayEnd) / (mTimeSettings.mNightStart - mTimeSettings.mDayEnd));
            fade = fade * fade;
            mResult.mSunDiscColor.a() = 1.f - fade;
        }
        else if (gameHour >= mTimeSettings.mNightEnd && gameHour <= mTimeSettings.mNightEnd + mSunriseDuration / 2.f)
        {
            // sunrise
            mResult.mSunDiscColor.a() = gameHour - mTimeSettings.mNightEnd;
        }
        else
            mResult.mSunDiscColor.a() = 1;

        mResult.mStormDirection = calculateStormDirection(mResult.mParticleEffect);
    }

    inline void WeatherManager::calculateTransitionResult(const float factor, const float gameHour)
    {
        calculateResult(mCurrentWeather, gameHour);
        const MWRender::WeatherResult current = mResult;
        calculateResult(mNextWeather, gameHour);
        const MWRender::WeatherResult other = mResult;

        mResult.mStormDirection = current.mStormDirection;
        mResult.mNextStormDirection = other.mStormDirection;

        mResult.mCloudTexture = current.mCloudTexture;
        mResult.mNextCloudTexture = other.mCloudTexture;
        mResult.mUpperCloudTexture = current.mUpperCloudTexture;
        mResult.mNextUpperCloudTexture = other.mUpperCloudTexture;
        mResult.mUpperCloudSpeed = lerp(current.mUpperCloudSpeed, other.mUpperCloudSpeed, factor);
        mResult.mCloudColor = lerp(current.mCloudColor, other.mCloudColor, factor);
        mResult.mUpperCloudColor = lerp(current.mUpperCloudColor, other.mUpperCloudColor, factor);
        mResult.mLowerSkyColor = lerp(current.mLowerSkyColor, other.mLowerSkyColor, factor);
        mResult.mHorizonColor = lerp(current.mHorizonColor, other.mHorizonColor, factor);
        mResult.mCloudBlendFactor = mWeatherSettings[mNextWeather].cloudBlendFactor(factor);

        mResult.mFogColor = lerp(current.mFogColor, other.mFogColor, factor);
        mResult.mSunColor = lerp(current.mSunColor, other.mSunColor, factor);
        mResult.mSkyColor = lerp(current.mSkyColor, other.mSkyColor, factor);

        mResult.mAmbientColor = lerp(current.mAmbientColor, other.mAmbientColor, factor);
        mResult.mSunDiscColor = lerp(current.mSunDiscColor, other.mSunDiscColor, factor);
        mResult.mFogDepth = lerp(current.mFogDepth, other.mFogDepth, factor);
        mResult.mFogNear = lerp(current.mFogNear, other.mFogNear, factor);
        mResult.mFogFar = lerp(current.mFogFar, other.mFogFar, factor);
        mResult.mUseExactFog = current.mUseExactFog && other.mUseExactFog;
        mResult.mDLFogFactor = lerp(current.mDLFogFactor, other.mDLFogFactor, factor);
        mResult.mDLFogOffset = lerp(current.mDLFogOffset, other.mDLFogOffset, factor);

        mResult.mCurrentWindSpeed = calculateWindSpeed(mCurrentWeather, mCurrentWindSpeed);
        mResult.mNextWindSpeed = calculateWindSpeed(mNextWeather, mNextWindSpeed);
        mResult.mBaseWindSpeed = lerp(current.mBaseWindSpeed, other.mBaseWindSpeed, factor);

        mResult.mWindSpeed = lerp(mResult.mCurrentWindSpeed, mResult.mNextWindSpeed, factor);
        mResult.mCloudSpeed = lerp(current.mCloudSpeed, other.mCloudSpeed, factor);
        mResult.mOblivionLighting.mBloom
            = lerp(current.mOblivionLighting.mBloom, other.mOblivionLighting.mBloom, factor);
        mResult.mOblivionLighting.mExposure
            = lerp(current.mOblivionLighting.mExposure, other.mOblivionLighting.mExposure, factor);
        mResult.mGlareView = lerp(current.mGlareView, other.mGlareView, factor);
        mResult.mNightFade = lerp(current.mNightFade, other.mNightFade, factor);

        mResult.mNight = current.mNight;

        float threshold = mWeatherSettings[mNextWeather].mRainThreshold;
        if (threshold <= 0.f)
            threshold = 0.5f;

        if (factor < threshold)
        {
            mResult.mIsStorm = current.mIsStorm;
            mResult.mParticleEffect = current.mParticleEffect;
            mResult.mRainEffect = current.mRainEffect;
            mResult.mRainSpeed = current.mRainSpeed;
            mResult.mRainEntranceSpeed = current.mRainEntranceSpeed;
            mResult.mAmbientSoundVolume = 1.f - factor / threshold;
            mResult.mPrecipitationAlpha = mResult.mAmbientSoundVolume;
            mResult.mAmbientLoopSoundID = current.mAmbientLoopSoundID;
            mResult.mRainLoopSoundID = current.mRainLoopSoundID;
            mResult.mRainDiameter = current.mRainDiameter;
            mResult.mRainMinHeight = current.mRainMinHeight;
            mResult.mRainMaxHeight = current.mRainMaxHeight;
            mResult.mRainMaxRaindrops = current.mRainMaxRaindrops;
        }
        else
        {
            mResult.mIsStorm = other.mIsStorm;
            mResult.mParticleEffect = other.mParticleEffect;
            mResult.mRainEffect = other.mRainEffect;
            mResult.mRainSpeed = other.mRainSpeed;
            mResult.mRainEntranceSpeed = other.mRainEntranceSpeed;
            mResult.mAmbientSoundVolume = (factor - threshold) / (1 - threshold);
            mResult.mPrecipitationAlpha = mResult.mAmbientSoundVolume;
            mResult.mAmbientLoopSoundID = other.mAmbientLoopSoundID;
            mResult.mRainLoopSoundID = other.mRainLoopSoundID;

            mResult.mRainDiameter = other.mRainDiameter;
            mResult.mRainMinHeight = other.mRainMinHeight;
            mResult.mRainMaxHeight = other.mRainMaxHeight;
            mResult.mRainMaxRaindrops = other.mRainMaxRaindrops;
        }
    }
}
