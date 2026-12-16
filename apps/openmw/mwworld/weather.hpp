#ifndef GAME_MWWORLD_WEATHER_H
#define GAME_MWWORLD_WEATHER_H

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <osg/Vec4f>

#include <components/esm/refid.hpp>
#include <components/esm/formkey.hpp>
#include <components/esm3/weatherstate.hpp>
#include <components/fallback/fallback.hpp>

#include "../mwbase/soundmanager.hpp"

#include "../mwrender/skyutil.hpp"

namespace ESM
{
    struct Region;
    struct RegionWeatherState;
    class ESMWriter;
    class ESMReader;
}

namespace ESM4
{
    struct Climate;
    struct Weather;
}

namespace MWRender
{
    class RenderingManager;
}

namespace Loading
{
    class Listener;
}

namespace Fallback
{
    class Map;
}

namespace MWWorld
{
    class TimeStamp;

    struct Moon
    {
        std::string_view mName;
        MWRender::MoonState::Phase mPhase;
        unsigned int mPhaseValue;
        float mAlpha;
    };

    enum NightDayMode
    {
        Default = 0,
        ExteriorNight = 1,
        InteriorDay = 2
    };

    struct WeatherSetting
    {
        float mPreSunriseTime;
        float mPostSunriseTime;
        float mPreSunsetTime;
        float mPostSunsetTime;
    };

    struct TimeOfDaySettings
    {
        float mNightStart;
        float mNightEnd;
        float mDayStart;
        float mDayEnd;

        std::map<std::string, WeatherSetting> mSunriseTransitions;

        float mStarsPostSunsetStart;
        float mStarsPreSunriseFinish;
        float mStarsFadingDuration;

        WeatherSetting getSetting(const std::string& type) const
        {
            std::map<std::string, WeatherSetting>::const_iterator it = mSunriseTransitions.find(type);
            if (it != mSunriseTransitions.end())
            {
                return it->second;
            }
            else
            {
                return { 1.f, 1.f, 1.f, 1.f };
            }
        }

        void addSetting(const std::string& type)
        {
            WeatherSetting setting = { Fallback::Map::getFloat("Weather_" + type + "_Pre-Sunrise_Time"),
                Fallback::Map::getFloat("Weather_" + type + "_Post-Sunrise_Time"),
                Fallback::Map::getFloat("Weather_" + type + "_Pre-Sunset_Time"),
                Fallback::Map::getFloat("Weather_" + type + "_Post-Sunset_Time") };

            mSunriseTransitions[type] = setting;
        }
    };

    /// Interpolates between 4 data points (sunrise, day, sunset, night) based on the time of day.
    /// The template value could be a floating point number, or a color.
    template <typename T>
    class TimeOfDayInterpolator
    {
    public:
        TimeOfDayInterpolator(const T& sunrise, const T& day, const T& sunset, const T& night)
            : mSunriseValue(sunrise)
            , mDayValue(day)
            , mSunsetValue(sunset)
            , mNightValue(night)
        {
        }

        T getValue(const float gameHour, const TimeOfDaySettings& timeSettings, const std::string& prefix) const;

        const T& getSunriseValue() const { return mSunriseValue; }
        const T& getDayValue() const { return mDayValue; }
        const T& getSunsetValue() const { return mSunsetValue; }
        const T& getNightValue() const { return mNightValue; }

        void setSunriseValue(const T& sunriseValue) { mSunriseValue = sunriseValue; }
        void setDayValue(const T& dayValue) { mDayValue = dayValue; }
        void setSunsetValue(const T& sunsetValue) { mSunsetValue = sunsetValue; }
        void setNightValue(const T& nightValue) { mNightValue = nightValue; }

    private:
        T mSunriseValue, mDayValue, mSunsetValue, mNightValue;
    };

    /// Defines a single weather setting (according to INI)
    class Weather
    {
    public:
        static osg::Vec3f defaultDirection();

        Weather(const ESM::RefId id, const int scriptId, const std::string& name, float stormWindSpeed, float rainSpeed,
            float dlFactor, float dlOffset, const std::string& particleEffect);
        Weather(const ESM4::Weather& weather, int scriptId);

        ESM::RefId mId;
        int mScriptId;
        std::string mName;
        std::string mCloudTexture;
        std::string mUpperCloudTexture;
        float mUpperCloudSpeed = 0.f;
        TimeOfDayInterpolator<osg::Vec4f> mCloudColor{ {}, {}, {}, {} };
        TimeOfDayInterpolator<osg::Vec4f> mUpperCloudColor{ {}, {}, {}, {} };
        TimeOfDayInterpolator<osg::Vec4f> mLowerSkyColor{ {}, {}, {}, {} };
        TimeOfDayInterpolator<osg::Vec4f> mHorizonColor{ {}, {}, {}, {} };

        // Sky (atmosphere) color
        TimeOfDayInterpolator<osg::Vec4f> mSkyColor;
        // Fog color
        TimeOfDayInterpolator<osg::Vec4f> mFogColor;
        // Ambient lighting color
        TimeOfDayInterpolator<osg::Vec4f> mAmbientColor;
        // Sun (directional) lighting color
        TimeOfDayInterpolator<osg::Vec4f> mSunColor;

        // Fog depth/density
        TimeOfDayInterpolator<float> mLandFogDepth;
        TimeOfDayInterpolator<float> mFogNear{ 0.f, 0.f, 0.f, 0.f };
        TimeOfDayInterpolator<float> mFogFar{ 0.f, 0.f, 0.f, 0.f };
        bool mUseExactFog = false;

        // Color modulation for the sun itself during sunset
        osg::Vec4f mSunDiscSunsetColor;

        // Used by scripts to animate signs, etc based on the wind (GetWindSpeed)
        float mWindSpeed;

        // Cloud animation speed multiplier
        float mCloudSpeed;

        MWRender::HdrLighting mHdrLighting;

        // Value between 0 and 1, defines the strength of the sun glare effect.
        // Also appears to modify how visible the sun, moons, and stars are for various weather effects.
        float mGlareView;

        // Fog factor and offset used with distant land rendering.
        struct
        {
            float FogFactor;
            float FogOffset;
        } mDL;

        // Sound effects
        // This is used for Blight, Ashstorm and Blizzard (Bloodmoon)
        ESM::RefId mAmbientLoopSoundID;
        // This is used for Rain and Thunderstorm
        ESM::RefId mRainLoopSoundID;

        std::vector<ESM::RefId> mThunderSoundID = std::vector<ESM::RefId>(4);

        // Is this an ash storm / blight storm? If so, the following will happen:
        // - The particles and clouds will be oriented so they appear to come from the Red Mountain.
        // - Characters will animate their hand to protect eyes from the storm when looking in its direction (idlestorm
        // animation)
        // - Slower movement when walking against the storm (fStromWalkMult)
        bool mIsStorm;

        // How fast does rain travel down?
        // In Morrowind.ini this is set globally, but we may want to change it per weather later.
        float mRainSpeed;

        // How often does a new rain mesh spawn?
        float mRainEntranceSpeed;

        // Maximum count of rain particles
        int mRainMaxRaindrops;

        // Radius of rain effect
        float mRainDiameter;

        // Transition threshold to spawn rain
        float mRainThreshold;

        // Height of rain particles spawn
        float mRainMinHeight;
        float mRainMaxHeight;

        std::string mParticleEffect;

        std::string mRainEffect;

        osg::Vec3f mStormDirection;

        float mCloudsMaximumPercent;

        std::uint8_t mNativeClassification = 0;

        // Note: For Weather Blight, there is a "Disease Chance" (=0.1) setting. But according to MWSFD this feature
        // is broken in the vanilla game and was disabled.

        float transitionDelta() const;
        float cloudBlendFactor(const float transitionRatio) const;

        float calculateThunder(float transitionRatio, float elapsedSeconds, bool isPaused, bool fadingOut = false);

    private:
        float mTransitionDelta;

        float mThunderFrequency; // Units of ten strikes per minute.
        float mThunderThreshold;
        float mThunderFadeOutThreshold = mThunderThreshold;
        float mFlashDecrement;

        float mFlashBrightness;

        void flashDecrement(const float elapsedSeconds);
        void lightningAndThunder(void);
    };

    /// A class for storing a region's weather.
    class RegionWeather
    {
    public:
        explicit RegionWeather(const ESM::Region& region);
        explicit RegionWeather(const ESM::RegionWeatherState& state);
        // A saved distribution may roll in a different order than the live catalog.
        // Only those regions need a table. Ordinary regions use mChances directly.
        struct RollTable
        {
            std::array<int, 100> mResults;
            std::vector<uint8_t> mWeights;
            std::vector<int32_t> mOrder;
            int mFallback;
        };

        explicit RegionWeather(std::vector<uint8_t> chances, std::shared_ptr<const RollTable> rolls = {});
        int savedWeather() const { return mWeather; }
        const RollTable* rollTable() const { return mRolls.get(); }

        operator ESM::RegionWeatherState() const;

        void setChances(std::span<const uint8_t> chances);
        std::span<const uint8_t> getChances() const;

        void setWeather(int weatherID);

        int getWeather();

    private:
        int mWeather;
        std::vector<uint8_t> mChances;
        std::shared_ptr<const RollTable> mRolls;

        void chooseNewWeather();
    };

    /// A class that acts as a model for the moons.
    class MoonModel
    {
    public:
        MoonModel(const std::string& name);
        MoonModel(float fadeInStart, float fadeInFinish, float fadeOutStart, float fadeOutFinish, float axisOffset,
            float speed, float dailyIncrement, float fadeStartAngle, float fadeEndAngle,
            float moonShadowEarlyFadeAngle);

        MWRender::MoonState calculateState(const TimeStamp& gameTime) const;
        void setPhaseLength(unsigned days) { mPhaseLength = days ? days : 1; }

    private:
        float mFadeInStart;
        float mFadeInFinish;
        float mFadeOutStart;
        float mFadeOutFinish;
        float mAxisOffset;
        float mSpeed;
        float mDailyIncrement;
        float mFadeStartAngle;
        float mFadeEndAngle;
        float mMoonShadowEarlyFadeAngle;
        unsigned mPhaseLength = 3;

        float angle(int gameDay, float gameHour) const;
        float moonPhaseHour(int gameDay) const;
        float moonRiseHour(int gameDay) const;
        float rotation(float hours) const;
        MWRender::MoonState::Phase phase(const TimeStamp& gameTime) const;
        bool isVisible(int gameDay, float gameHour) const;
        float shadowBlend(float angle) const;
        float hourlyAlpha(float gameHour) const;
        float earlyMoonShadowAlpha(float angle) const;
    };

    class WeatherManager;
    struct ClimateRules
    {
        bool (*mAvailable)(const ESMStore&);
        void (*mInitialize)(WeatherManager&);
        std::map<ESM::RefId, RegionWeather> (*mRegions)(const WeatherManager&);
        void (*mConfigure)(WeatherManager&, const ESM::RefId&);
        ESM::RefId (*mEnvironment)(const WeatherManager&);
        void (*mUnderwaterFog)(const ESMStore&, MWRender::RenderingManager&, const ESM::RefId&);
        osg::Vec4f (*mLighting)(WeatherManager&, float, MWRender::RenderingManager&);
        void (*mActive)(const Weather&);
        void (*mRequested)(const Weather&, const ESM::RefId&);
        void (*mWrite)(const WeatherManager&, ESM::ESMWriter&);
        void (*mRead)(WeatherManager&, ESM::ESMReader&);
    };

    /// Interface for weather settings
    class WeatherManager
    {
    public:
        struct Game;
        struct Persistence;
        struct Overrides;
        // Have to pass fallback and Store, can't use singleton since World isn't fully constructed yet at the time
        WeatherManager(MWRender::RenderingManager& rendering, MWWorld::ESMStore& store, const ClimateRules* rules = nullptr);
        // State preparation, installation and persistence need no scene renderer.
        // Frame updates still require the rendering constructor above.
        explicit WeatherManager(MWWorld::ESMStore& store, const ClimateRules* rules = nullptr);
        ~WeatherManager();
        // Prepared callbacks retain this owner's address and lifetime identity.
        WeatherManager(const WeatherManager&) = delete;
        WeatherManager& operator=(const WeatherManager&) = delete;
        WeatherManager(WeatherManager&&) = delete;
        WeatherManager& operator=(WeatherManager&&) = delete;

        /**
         * Change the weather in the specified region by id of the weather
         * @param region that should be changed
         * @param ID of the weather setting to shift to
         */
        void changeWeather(const ESM::RefId& regionID, const unsigned int weatherID);
        void changeWeather(const ESM::RefId& regionID, const ESM::RefId& weatherID);
        bool hasWeatherOverride() const { return mWeatherOverride; }
        void modRegion(const ESM::RefId& regionID, std::span<const uint8_t> chances);
        std::span<const uint8_t> getRegionChances(const ESM::RefId& regionID) const;
        void playerTeleported(const ESM::RefId& playerRegion, bool isExterior);

        /**
         * Per-frame update
         * @param duration
         * @param paused
         */
        void update(float duration, bool paused, const TimeStamp& time, bool isExterior);

        void stopSounds();

        float getWindSpeed() const;
        NightDayMode getNightDayMode() const;

        /// Are we in an ash or blight storm?
        bool isInStorm() const;

        osg::Vec3f getStormDirection() const;

        void advanceTime(double hours, bool incremental);

        const std::vector<Weather>& getAllWeather() { return mWeatherSettings; }

        const Weather& getWeather() { return mWeatherSettings[mCurrentWeather]; }

        const Weather* getWeather(size_t index) const;

        const Weather* getWeather(const ESM::RefId& id) const;

        int getWeatherID() const { return mCurrentWeather; }

        const Weather* getNextWeather()
        {
            if (mNextWeather > -1)
                return &mWeatherSettings[mNextWeather];
            return nullptr;
        }

        int getNextWeatherID() const { return mNextWeather; }

        float getTransitionFactor() const { return mTransitionFactor; }

        bool useTorches(float hour) const;

        float getSunPercentage(float hour) const;

        float getSunVisibility() const;

        const MWRender::WeatherResult& result() const { return mResult; }

        std::vector<Moon> getCurrentMoons(const TimeStamp& time) const;

        void write(ESM::ESMWriter& writer, Loading::Listener& progress);

        bool readRecord(ESM::ESMReader& reader, uint32_t type);

        void clear();

    private:
        MWWorld::ESMStore& mStore;
        WeatherManager(MWWorld::ESMStore& store, MWRender::RenderingManager* rendering, const ClimateRules* rules);

        MWRender::RenderingManager* mRendering;
        float mSunriseTime;
        float mSunsetTime;
        float mSunriseDuration;
        float mSunsetDuration;
        float mSunPreSunsetTime;

        TimeOfDaySettings mTimeSettings;

        // fading of night skydome
        TimeOfDayInterpolator<float> mNightFade;

        float mHoursBetweenWeatherChanges;
        float mRainSpeed;

        // underwater fog not really related to weather, but we handle it here because it's convenient
        TimeOfDayInterpolator<float> mUnderwaterFog;

        std::vector<Weather> mWeatherSettings;
        MoonModel mMasser;
        MoonModel mSecunda;

        float mWindSpeed;
        float mCurrentWindSpeed;
        float mNextWindSpeed;
        bool mIsStorm;
        bool mPrecipitation;
        osg::Vec3f mStormDirection;

        ESM::RefId mCurrentRegion;
        ESM::RefId mConfiguredClimate;
        float mTimePassed;
        bool mFastForward;
        float mWeatherUpdateTime;
        float mTransitionFactor;
        NightDayMode mNightDayMode;
        int mCurrentWeather;
        int mNextWeather;
        int mQueuedWeather;
        std::map<ESM::RefId, RegionWeather> mRegions;
        decltype(ClimateRules::mUnderwaterFog) mConfigureUnderwaterFog = nullptr;
        const ClimateRules* mClimate = nullptr;
        std::vector<ESM::FormKey> mWeatherIdentities;
        bool mWeatherOverride = false;
        MWRender::WeatherResult mResult;

        MWBase::Sound* mAmbientSound{ nullptr };
        ESM::RefId mPlayingAmbientSoundID;
        MWBase::Sound* mRainSound{ nullptr };
        ESM::RefId mPlayingRainSoundID;

        void addWeather(
            const std::string& name, float dlFactor, float dlOffset, const std::string& particleEffect = "");

        std::map<ESM::RefId, RegionWeather> makeRegions() const;
        void importRegions();
        const std::shared_ptr<const char> mRestoreIdentity = std::make_shared<const char>();
        std::uint64_t mRestoreGeneration = 0;

        void regionalWeatherChanged(const ESM::RefId& regionID, RegionWeather& region);
        bool updateWeatherTime();
        bool updateWeatherRegion(const ESM::RefId& playerRegion);
        void updateWeatherTransitions(const float elapsedRealSeconds);
        void forceWeather(const int weatherID);

        bool inTransition() const;
        void addWeatherTransition(const int weatherID);

        void calculateWeatherResult(const float gameHour, const float elapsedSeconds, const bool isPaused);
        void calculateResult(const int weatherID, const float gameHour);
        void calculateTransitionResult(const float factor, const float gameHour);
        float calculateWindSpeed(int weatherId, float currentSpeed);
    };
}

#endif // GAME_MWWORLD_WEATHER_H
