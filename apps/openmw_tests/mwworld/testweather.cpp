#include <games/oblivion/state/weatherrestore.hpp>
#include <games/oblivion/scene/climate.hpp>
#include <gtest/gtest.h>

#include <cmath>
#include <algorithm>
#include <limits>
#include <sstream>
#include <type_traits>

#include <components/esm3/esmreader.hpp>
#include <components/esm3/esmwriter.hpp>
#include <components/loadinglistener/loadinglistener.hpp>

#include <games/oblivion/rules/combatsettings.hpp>
#include <components/esm4/loadclmt.hpp>
#include <components/esm4/loadwthr.hpp>

#include "apps/openmw/mwworld/timestamp.hpp"
#include "apps/openmw/mwworld/weather.hpp"
#include "apps/openmw/mwworld/cell.hpp"
#include <components/esm4/loadcell.hpp>
#include <components/esm3/loadcell.hpp>
#include "apps/openmw/mwworld/esmstore.hpp"
#include "apps/openmw/mwbase/environment.hpp"
#include "apps/openmw/mwsound/soundmanagerimp.hpp"
#include <components/vfs/manager.hpp>

#include "oblivionworldfixture.hpp"

namespace MWWorld
{
    namespace
    {
        TEST(OblivionWeather, FogAtNightAllowsNearbyStationaryActorsToBeSeen)
        {
            // SEFog night colors. No footsteps, attacks or combat bonuses.
            MWRender::WeatherResult weather{};
            weather.mAmbientColor = osg::Vec4f(26, 31, 49, 255) / 255.f;
            weather.mSunColor = osg::Vec4f(53, 70, 96, 255) / 255.f;
            weather.mAtmosphere.mHdrLighting.mExposure.w() = 1.3f;
            ESM4::NativeDetectionInput input{};
            input.mExterior = true;
            input.mLineOfSight = true;
            input.mDistance = 48;
            const auto settings = ESM4::buildNativeDetectionSettings({});
            const auto awareness = [&] {
                input.mTargetLight = static_cast<int>(oblivionExteriorIllumination(weather) * 100);
                return ESM4::nativeDetectionAwareness(input, settings);
            };
            EXPECT_GT(awareness(), 0);
            input.mLineOfSight = false;
            EXPECT_LE(awareness(), 0);
            input.mLineOfSight = true;
            weather.mAtmosphere.mHdrLighting.mExposure.w() = 0;
            EXPECT_LE(awareness(), 0);
        }

        struct WeatherManagerFixture
        {
            MWBase::Environment mEnvironment;
            VFS::Manager mVfs;
            MWSound::SoundManager mSoundManager{&mVfs, false};
            ESMStore mStore;
            const ESM::RefId mRegion{ESM::FormId{0x300, 0}};

            WeatherManagerFixture()
            {
                mEnvironment.setSoundManager(mSoundManager);
                for (std::uint32_t id : {0x100u, 0x200u})
                {
                    ESM4::Weather weather{};
                    weather.mId = {id, 0};
                    weather.mEditorId = id == 0x100 ? "Clear" : "Other";
                    mStore.getWritable<ESM4::Weather>().insertStatic(
                        weather, ESM::FormKey::content("weather.esm", id));
                }
                ESM4::Climate climate{};
                climate.mId = {0x300, 0};
                climate.mWeather = {{{0x100, 0}, 25}, {{0x200, 0}, 75}};
                mStore.getWritable<ESM4::Climate>().insertStatic(
                    climate, ESM::FormKey::content("weather.esm", 0x300));
            }

            std::string capture(WeatherManager& manager)
            {
                std::stringstream output;
                ESM::ESMWriter writer;
                writer.setFormatVersion(ESM::CurrentSaveGameFormatVersion);
                writer.save(output);
                Loading::Listener listener;
                manager.write(writer, listener);
                return output.str();
            }

            ESM4::WeatherState decode(const std::string& bytes)
            {
                ESM::ESMReader reader;
                reader.open(std::make_unique<std::stringstream>(bytes), "manager-weather");
                reader.getRecName(); reader.getRecHeader();
                ESM4::WeatherState state{};
                state.load(reader, true);
                return state;
            }

            ESM4::WeatherState incoming(WeatherManager& manager)
            {
                auto state = decode(capture(manager));
                std::reverse(state.mWeatherIdentities->begin(), state.mWeatherIdentities->end());
                state.mCurrentRegion = mRegion;
                state.mCurrentWeather = 0;
                state.mNextWeather = 1;
                state.mQueuedWeather = -1;
                state.mWeatherOverride = true;
                state.mTimePassed = -1.25f;
                state.mFastForward = true;
                state.mWeatherUpdateTime = -0.f;
                state.mTransitionFactor = .375f;
                state.mRegions[mRegion] = {0, {25, 25}, {}, 0};
                return state;
            }

            void expectInstalled(WeatherManager& manager)
            {
                const auto state = decode(capture(manager));
                ASSERT_TRUE(state.mWeatherIdentities);
                EXPECT_EQ(state.mWeatherIdentities->at(state.mCurrentWeather),
                    ESM::FormKey::content("weather.esm", 0x200));
                EXPECT_EQ(state.mCurrentRegion, mRegion);
                EXPECT_EQ(state.mNextWeather, 0);
                EXPECT_EQ(state.mQueuedWeather, -1);
                EXPECT_TRUE(state.mWeatherOverride);
                EXPECT_TRUE(manager.hasWeatherOverride());
                EXPECT_FLOAT_EQ(state.mTimePassed, -1.25f);
                EXPECT_TRUE(state.mFastForward);
                EXPECT_TRUE(std::signbit(state.mWeatherUpdateTime));
                EXPECT_FLOAT_EQ(state.mTransitionFactor, .375f);
                const auto& region = state.mRegions.at(mRegion);
                EXPECT_EQ(region.mWeather, 1);
                EXPECT_EQ(region.mChances, (std::vector<std::uint8_t>{25, 25}));
                EXPECT_EQ(region.mSelectionOrder, (std::vector<std::int32_t>{1, 0}));
                EXPECT_EQ(region.mFallbackWeather, 1);
                EXPECT_EQ(std::vector(manager.getRegionChances(mRegion).begin(), manager.getRegionChances(mRegion).end()),
                    (std::vector<std::uint8_t>{25, 25}));
            }
        };

        TEST(MWWorldWeatherTest, managerPreparedRestoreOwnsStateAndCopiedHandlesInstallOnceAfterExactlyOneClear)
        {
            WeatherManagerFixture fixture;
            WeatherManager manager(fixture.mStore, &climateRules());
            const auto before = fixture.capture(manager);
            auto incoming = fixture.incoming(manager);
            auto install = WeatherManager::Persistence::prepare(manager, incoming);
            auto copy = install;
            incoming.mRegions.clear();
            incoming.mCurrentWeather = 99;
            EXPECT_EQ(fixture.capture(manager), before);
            EXPECT_FALSE(install()); // Premature calls do not consume the prepared state.
            EXPECT_EQ(fixture.capture(manager), before);
            manager.clear();
            EXPECT_TRUE(copy());
            fixture.expectInstalled(manager);
            const auto installed = fixture.capture(manager);
            EXPECT_FALSE(copy());
            EXPECT_FALSE(install());
            EXPECT_EQ(fixture.capture(manager), installed);
        }

        TEST(MWWorldWeatherTest, enteringRestoredRegionAppliesClimateWithoutRestartingWeather)
        {
            WeatherManagerFixture fixture;
            ESM4::Climate climate{};
            climate.mId = {0x301, 0};
            climate.mTiming.mSunriseBegin = 54; // 09:00
            climate.mTiming.mSunriseEnd = 60;
            fixture.mStore.getWritable<ESM4::Climate>().insertStatic(
                climate, ESM::FormKey::content("weather.esm", 0x301));
            const ESM::RefId region(climate.mId);
            WeatherManager manager(fixture.mStore, &climateRules());
            auto incoming = fixture.incoming(manager);
            incoming.mCurrentRegion = region;
            incoming.mWeatherOverride = false;
            auto restore = WeatherManager::Persistence::prepare(manager, incoming);
            manager.clear();
            ASSERT_TRUE(restore());
            const auto saved = fixture.capture(manager);
            manager.playerTeleported(region, false);
            EXPECT_FLOAT_EQ(manager.getSunPercentage(9.5f), 0.5f);
            EXPECT_EQ(fixture.capture(manager), saved);
        }

        TEST(MWWorldWeatherTest, managerDiscardedAndRejectedPreparationLeaveOutgoingStateUntouched)
        {
            WeatherManagerFixture fixture;
            WeatherManager manager(fixture.mStore, &climateRules());
            const auto before = fixture.capture(manager);
            { auto cancelled = WeatherManager::Persistence::prepare(manager, fixture.incoming(manager)); }
            EXPECT_EQ(fixture.capture(manager), before);
            auto invalid = fixture.incoming(manager);
            invalid.mCurrentWeather = 2;
            EXPECT_THROW(WeatherManager::Persistence::prepare(manager, invalid), std::runtime_error);
            EXPECT_EQ(fixture.capture(manager), before);
            auto valid = WeatherManager::Persistence::prepare(manager, fixture.incoming(manager));
            manager.clear();
            EXPECT_TRUE(valid());
            fixture.expectInstalled(manager);
        }

        TEST(MWWorldWeatherTest, managerExtraClearAndCompetingPlansCannotReplayOrOverwriteInstalledState)
        {
            WeatherManagerFixture fixture;
            WeatherManager manager(fixture.mStore, &climateRules());
            auto stale = WeatherManager::Persistence::prepare(manager, fixture.incoming(manager));
            auto staleCopy = stale;
            manager.clear(); manager.clear();
            const auto cleared = fixture.capture(manager);
            EXPECT_FALSE(stale()); EXPECT_FALSE(staleCopy());
            EXPECT_EQ(fixture.capture(manager), cleared);
            auto selected = WeatherManager::Persistence::prepare(manager, fixture.incoming(manager));
            auto competing = WeatherManager::Persistence::prepare(manager, fixture.decode(cleared));
            manager.clear();
            EXPECT_TRUE(selected());
            const auto installed = fixture.capture(manager);
            EXPECT_FALSE(competing());
            EXPECT_EQ(fixture.capture(manager), installed);
            fixture.expectInstalled(manager);
        }

        TEST(MWWorldWeatherTest, managerDestroyedOwnerAndNewManagerDoNotReviveRetainedCopies)
        {
            static_assert(!std::is_copy_constructible_v<WeatherManager>);
            static_assert(!std::is_copy_assignable_v<WeatherManager>);
            static_assert(!std::is_move_constructible_v<WeatherManager>);
            static_assert(!std::is_move_assignable_v<WeatherManager>);
            WeatherManagerFixture fixture;
            auto manager = std::make_unique<WeatherManager>(fixture.mStore, &climateRules());
            auto install = WeatherManager::Persistence::prepare(*manager, fixture.incoming(*manager));
            auto copy = install;
            manager->clear();
            manager.reset();
            EXPECT_FALSE(install()); EXPECT_FALSE(copy());
            manager = std::make_unique<WeatherManager>(fixture.mStore, &climateRules());
            manager->clear();
            const auto before = fixture.capture(*manager);
            EXPECT_FALSE(install()); EXPECT_FALSE(copy());
            EXPECT_EQ(fixture.capture(*manager), before);
        }

        TEST(MWWorldWeatherTest, managerDirectRecordRestoreInvalidatesPreparedHandlesAndRequiresRendererForFrames)
        {
            WeatherManagerFixture fixture;
            WeatherManager manager(fixture.mStore, &climateRules());
            auto incoming = fixture.incoming(manager);
            auto stale = WeatherManager::Persistence::prepare(manager, incoming);
            // A direct restore must invalidate this handle without acting as its requested clear.
            std::stringstream stream;
            ESM::ESMWriter writer; writer.setFormatVersion(ESM::CurrentSaveGameFormatVersion); writer.save(stream);
            writer.startRecord(ESM::REC_WTHR); incoming.save(writer); writer.endRecord(ESM::REC_WTHR);
            ESM::ESMReader reader;
            reader.open(std::make_unique<std::stringstream>(stream.str()), "direct-weather");
            reader.getRecName(); reader.getRecHeader();
            ASSERT_TRUE(manager.readRecord(reader, ESM::REC_WTHR));
            fixture.expectInstalled(manager);
            const auto installed = fixture.capture(manager);
            EXPECT_FALSE(stale());
            EXPECT_THROW(manager.update(1.f, false, TimeStamp(0.f, 1), true), std::logic_error);
            EXPECT_EQ(fixture.capture(manager), installed);
        }

        TEST(MWWorldWeatherTest, managerPublicationCannotActAsTheClearRequestedByANewerPreparedPlan)
        {
            WeatherManagerFixture fixture;
            WeatherManager manager(fixture.mStore, &climateRules());
            auto selected = WeatherManager::Persistence::prepare(manager, fixture.incoming(manager));
            manager.clear();
            auto incoming = fixture.incoming(manager);
            incoming.mTimePassed = 123.f;
            auto waitingForNextClear = WeatherManager::Persistence::prepare(manager, incoming);
            ASSERT_TRUE(selected());
            const auto installed = fixture.capture(manager);
            EXPECT_FALSE(waitingForNextClear());
            EXPECT_EQ(fixture.capture(manager), installed);
            manager.clear();
            const auto cleared = fixture.capture(manager);
            EXPECT_FALSE(waitingForNextClear());
            EXPECT_EQ(fixture.capture(manager), cleared);
        }

        TEST(MWWorldWeatherTest, moonPhasesHaveMwscriptCompatibleValues)
        {
            using Phase = MWRender::MoonState::Phase;

            EXPECT_EQ(MWRender::MoonState::phaseToInt(Phase::New), 0);
            EXPECT_EQ(MWRender::MoonState::phaseToInt(Phase::WaxingCrescent), 1);
            EXPECT_EQ(MWRender::MoonState::phaseToInt(Phase::WaningCrescent), 1);
            EXPECT_EQ(MWRender::MoonState::phaseToInt(Phase::FirstQuarter), 2);
            EXPECT_EQ(MWRender::MoonState::phaseToInt(Phase::ThirdQuarter), 2);
            EXPECT_EQ(MWRender::MoonState::phaseToInt(Phase::WaxingGibbous), 3);
            EXPECT_EQ(MWRender::MoonState::phaseToInt(Phase::WaningGibbous), 3);
            EXPECT_EQ(MWRender::MoonState::phaseToInt(Phase::Full), 4);
        }

        TEST(MWWorldWeatherTest, oblivionClimateTimingAndMoonFlagsAreDecodedExactly)
        {
            ESM4::Climate climate;
            climate.mTiming.mSunriseBegin = 36;
            climate.mTiming.mSunsetEnd = 114;
            climate.mTiming.mMoonsPhase = ESM4::Climate::Moon_Masser | ESM4::Climate::Moon_Secunda | 5;

            EXPECT_FLOAT_EQ(ESM4::Climate::decodeTime(climate.mTiming.mSunriseBegin), 6.f);
            EXPECT_FLOAT_EQ(ESM4::Climate::decodeTime(climate.mTiming.mSunsetEnd), 19.f);
            EXPECT_TRUE(climate.hasMasser());
            EXPECT_TRUE(climate.hasSecunda());
            EXPECT_EQ(climate.phaseLength(), 5u);
        }

        TEST(MWWorldWeatherTest, oblivionWeatherMapsExactFogPrecipitationAndCloudData)
        {
            ESM4::Weather native;
            native.mId = ESM::FormId::fromUint32(0x1234);
            native.mEditorId = "TestRain";
            native.mLowerCloudTexture = "Sky\\CloudsLower.dds";
            native.mFog = { 100.f, 2000.f, 300.f, 1200.f };
            native.mData.mWindSpeed = 128;
            native.mData.mTransitionDelta = 51;
            native.mData.mSunGlare = 153;
            native.mData.mClassification = ESM4::Weather::Classification_Rainy;

            const Weather weather(Weather::Source{ native }, 7);
            EXPECT_EQ(weather.mId, ESM::RefId(native.mId));
            EXPECT_EQ(weather.mScriptId, 7);
            EXPECT_EQ(weather.mName, "TestRain");
            EXPECT_EQ(weather.mCloudTexture, "textures/Sky\\CloudsLower.dds");
            EXPECT_TRUE(weather.mClimate->mUseExactFog);
            EXPECT_FLOAT_EQ(weather.mClimate->mFogNear.getDayValue(), 100.f);
            EXPECT_FLOAT_EQ(weather.mClimate->mFogFar.getDayValue(), 2000.f);
            EXPECT_FLOAT_EQ(weather.mClimate->mFogNear.getNightValue(), 300.f);
            EXPECT_FLOAT_EQ(weather.mClimate->mFogFar.getNightValue(), 1200.f);
            EXPECT_FLOAT_EQ(weather.transitionDelta(), 51.f / 255.f);
            EXPECT_FLOAT_EQ(weather.mGlareView, 153.f / 255.f);
            EXPECT_FALSE(weather.mRainEffect.empty());
            EXPECT_TRUE(weather.mParticleEffect.empty());

            native.mData.mClassification = ESM4::Weather::Classification_Snow;
            const Weather snow(Weather::Source{ native }, 8);
            EXPECT_TRUE(snow.mRainEffect.empty());
            EXPECT_FALSE(snow.mParticleEffect.empty());
        }

        TEST(MWWorldWeatherTest, oblivionLightningRequiresAThunderSoundEvenAtFullFrequency)
        {
            TestingOpenMW::NativeWorldFixture fixture;
            ESM4::Weather record{};
            record.mData.mLightningFrequency = 255; // Shipped Clear, Cloudy, Fog, Rain and Snow.
            record.mSounds = { { { 1, 0 }, 2 }, { { 2, 0 }, 1 }, { { 0, 0 }, 3 } };
            Weather weather(Weather::Source{ record }, 0);
            const auto rng = fixture.mWorld.getPrng();
            EXPECT_TRUE(weather.mThunderSoundID.empty());
            EXPECT_EQ(weather.calculateThunder(1.f, 60.f, false), 0.f);
            EXPECT_EQ(weather.calculateThunder(0.5f, 60.f, false, true), 0.f);
            EXPECT_EQ(fixture.mWorld.getPrng(), rng);
        }

        TEST(MWWorldWeatherTest, oblivionStormsCanFlashAtFullStrengthAndRespectBothTransitionThresholds)
        {
            TestingOpenMW::NativeWorldFixture fixture;
            ESM4::Weather record{};
            // Oblivion gate storms can have thunder without a rain classification.
            record.mData.mLightningFrequency = 188;
            record.mData.mLightningBeginFadeIn = 255;
            record.mData.mLightningEndFadeOut = 128;
            record.mSounds = { { { 1, 0 }, 3 }, { { 2, 0 }, 2 } };
            Weather weather(Weather::Source{ record }, 0);
            ASSERT_EQ(weather.mThunderSoundID, (std::vector<ESM::RefId>{ ESM::FormId{ 1, 0 } }));
            EXPECT_EQ(weather.calculateThunder(0.99f, 60.f, false), 0.f);
            EXPECT_GT(weather.calculateThunder(1.f, 60.f, false), 0.f);
            EXPECT_EQ(weather.calculateThunder(0.45f, 60.f, false, true), 0.f);
            EXPECT_GT(weather.calculateThunder(0.75f, 60.f, false, true), 0.f);

            record.mData.mLightningFrequency = 0;
            Weather disabled(Weather::Source{ record }, 0);
            EXPECT_EQ(disabled.calculateThunder(1.f, 60.f, false), 0.f);
        }

        TEST(MWWorldWeatherTest, oblivionCloudShellsKeepTheirAuthoredTexturesTintsAndSpeeds)
        {
            ESM4::Weather record{};
            record.mLowerCloudTexture = "sky/lower.dds";
            record.mUpperCloudTexture = "textures/sky/upper.dds";
            record.mData.mLowerCloudSpeed = 51;
            record.mData.mUpperCloudSpeed = 153;
            record.mColors[ESM4::Weather::Color_CloudsLower][1] = 0x000000ff;
            record.mColors[ESM4::Weather::Color_CloudsUpper][1] = 0x00ff0000;
            record.mColors[ESM4::Weather::Color_Horizon][1] = 0x0000ff00;
            const Weather both(Weather::Source{ record }, 0);
            EXPECT_EQ(both.mCloudTexture, "textures/sky/lower.dds");
            EXPECT_EQ(both.mClimate->mUpperCloudTexture, "textures/sky/upper.dds");
            EXPECT_EQ(both.mClimate->mCloudColor.getDayValue(), osg::Vec4f(1, 0, 0, 0));
            EXPECT_EQ(both.mClimate->mUpperCloudColor.getDayValue(), osg::Vec4f(0, 0, 1, 0));
            EXPECT_EQ(both.mClimate->mHorizonColor.getDayValue(), osg::Vec4f(0, 1, 0, 0));
            EXPECT_FLOAT_EQ(both.mCloudSpeed, 0.2f);
            EXPECT_FLOAT_EQ(both.mClimate->mUpperCloudSpeed, 0.6f);

            record.mLowerCloudTexture.clear();
            const Weather single(Weather::Source{ record }, 0);
            EXPECT_EQ(single.mCloudTexture, both.mClimate->mUpperCloudTexture);
            EXPECT_TRUE(single.mClimate->mUpperCloudTexture.empty());
            EXPECT_EQ(single.mClimate->mCloudColor.getDayValue(), both.mClimate->mUpperCloudColor.getDayValue());
            EXPECT_FLOAT_EQ(single.mCloudSpeed, both.mClimate->mUpperCloudSpeed);
        }

        TEST(MWWorldWeatherTest, oblivionLightingLoadsWeatherHdrAndFallsBackForEmptyRecords)
        {
            ESM4::Weather native{};
            const Weather defaults(Weather::Source{ native }, 0);
            EXPECT_EQ(defaults.mClimate->mHdrLighting.mBloom, osg::Vec4f(0.35f, 1.5f, 4.f, 2.f));
            EXPECT_EQ(defaults.mClimate->mHdrLighting.mExposure, osg::Vec4f(1.2f, 1.f, 0.7f, 1.3f));

            native.mHdr.mValues = { 0.5f, 8.f, 3.f, 1.f, 1.2f, 1.1f, 2.f, 0.275f, 1.f, 0.f, 0.f, 0.6f, 1.f, 1.f };
            const Weather rainy(Weather::Source{ native }, 1);
            EXPECT_EQ(rainy.mClimate->mHdrLighting.mBloom, osg::Vec4f(0.275f, 2.f, 8.f, 3.f));
            EXPECT_EQ(rainy.mClimate->mHdrLighting.mExposure, osg::Vec4f(1.2f, 1.1f, 0.5f, 0.6f));
        }

        TEST(MWWorldWeatherTest, interiorDirectionIsResolvedOnlyForAuthoredInteriors)
        {
            MWWorld::ESMStore store;
            MWBase::Environment environment;
            environment.setESMStore(store);
            ESM4::Cell room{};
            room.mCellFlags = ESM4::CELL_Interior;
            room.mLighting.rotationXY = 90;
            room.mLighting.rotationZ = 30;
            const MWWorld::Cell cell(room);
            const auto& direction = cell.getMood().mSunDirection;
            ASSERT_TRUE(direction);
            EXPECT_NEAR(direction->x(), 0.8660254f, 1e-6f);
            EXPECT_NEAR(direction->y(), 0.f, 1e-6f);
            EXPECT_NEAR(direction->z(), 0.5f, 1e-6f);
            EXPECT_EQ(direction->w(), 0.f);
            room.mCellFlags |= ESM4::CELL_QuasiExt;
            EXPECT_FALSE(MWWorld::Cell(room).getMood().mSunDirection);
            ESM::Cell legacy{};
            legacy.mData.mFlags = ESM::Cell::Interior;
            EXPECT_FALSE(MWWorld::Cell(legacy).getMood().mSunDirection);
        }

        TEST(MWWorldWeatherTest, atmosphereBlendsFogAndLightingAndClearsTheSecondLayer)
        {
            ESM4::Weather record{};
            Weather::Climate first(record);
            Weather::Climate second(record);
            first.mFogNear = { 100.f, 100.f, 100.f, 100.f };
            second.mFogNear = { 300.f, 300.f, 300.f, 300.f };
            first.mUpperCloudTexture = "a";
            second.mUpperCloudTexture = "b";
            first.mHdrLighting.mBloom.x() = 1.f;
            second.mHdrLighting.mBloom.x() = 3.f;
            TimeOfDaySettings settings{};
            MWRender::Atmosphere result;
            sampleAtmosphere(result, first, &second, 0.25f, 12.f, settings);
            EXPECT_EQ(result.mUpperCloudTexture, "a");
            EXPECT_EQ(result.mNextUpperCloudTexture, "b");
            EXPECT_FLOAT_EQ(result.mFogNear, 150.f);
            EXPECT_FLOAT_EQ(result.mHdrLighting.mBloom.x(), 1.5f);
            sampleAtmosphere(result, second, nullptr, 0.f, 12.f, settings);
            EXPECT_EQ(result.mUpperCloudTexture, "b");
            EXPECT_TRUE(result.mNextUpperCloudTexture.empty());
            EXPECT_FLOAT_EQ(result.mFogNear, 300.f);
            EXPECT_FLOAT_EQ(result.mHdrLighting.mBloom.x(), 3.f);
        }

        TEST(MWWorldWeatherTest, nativeWeatherRestoreStagesFreshRegionsAndChecksConsumedIndexDomains)
        {
            const auto known = ESM::RefId::stringRefId("known-climate");
            const auto added = ESM::RefId::stringRefId("added-climate");
            const auto removed = ESM::RefId::stringRefId("removed-climate");
            for (std::size_t count : {1u, 3u, 10u, 17u})
            for (int field = 0; field != 4; ++field)
            for (int index : {-2, -1, 0, int(count - 1), int(count), std::numeric_limits<int>::max()})
            {
                SCOPED_TRACE(count);
                SCOPED_TRACE(field);
                SCOPED_TRACE(index);
                ESM4::WeatherState state{};
                state.mNextWeather = state.mQueuedWeather = -1;
                state.mRegions[known] = {-1, {100}};
                // Removed data is ignored even when its values cannot be consumed.
                state.mRegions[removed] = {std::numeric_limits<int>::max(), {0, 0, 0, 100}};
                if (field == 0) state.mCurrentWeather = index;
                if (field == 1) state.mNextWeather = index;
                if (field == 2) state.mQueuedWeather = index;
                if (field == 3) state.mRegions[known].mWeather = index;
                std::map<ESM::RefId, RegionWeather> defaults;
                defaults.emplace(known, RegionWeather(std::vector<uint8_t>{0, 100}));
                defaults.emplace(added, RegionWeather(std::vector<uint8_t>{100}));
                const bool accepted = (index >= 0 && std::size_t(index) < count) || (field != 0 && index == -1);
                if (!accepted)
                    EXPECT_THROW(prepareWeatherRestore(state, count, defaults), std::runtime_error);
                else
                {
                    auto prepared = prepareWeatherRestore(state, count, defaults);
                    state.mRegions.clear(); // The plan owns its saved overlay.
                    ASSERT_EQ(prepared.mRegions.size(), 2u);
                    EXPECT_EQ(ESM::RegionWeatherState(prepared.mRegions.at(known)).mChances,
                        std::vector<uint8_t>({100}));
                    EXPECT_EQ(ESM::RegionWeatherState(prepared.mRegions.at(added)).mWeather, -1);
                    EXPECT_EQ(ESM::RegionWeatherState(prepared.mRegions.at(added)).mChances,
                        std::vector<uint8_t>({100}));
                }
                // Neither successful nor rejected preparation changes caller defaults.
                EXPECT_EQ(ESM::RegionWeatherState(defaults.at(known)).mChances,
                    std::vector<uint8_t>({0, 100}));
                EXPECT_EQ(ESM::RegionWeatherState(defaults.at(known)).mWeather, -1);
            }
        }

        TEST(MWWorldWeatherTest, nativeWeatherRestorePreservesUnreachableProbabilityTailsAndFiniteCountdowns)
        {
            const auto region = ESM::RefId::stringRefId("climate");
            std::map<ESM::RefId, RegionWeather> defaults;
            defaults.emplace(region, RegionWeather(std::vector<uint8_t>{100}));
            ESM4::WeatherState state{};
            state.mNextWeather = state.mQueuedWeather = -1;
            state.mTimePassed = -3.f;
            state.mWeatherUpdateTime = -7.f;
            state.mTransitionFactor = 1.25f; // Domain enforcement follows consumption, not an invented clamp.
            for (const auto& chances : std::initializer_list<std::vector<uint8_t>>{{}, {0}, {99, 0, 0}, {100, 255}, {255, 1}})
            {
                state.mRegions[region] = {-1, chances};
                auto prepared = prepareWeatherRestore(state, 1, defaults);
                EXPECT_EQ(ESM::RegionWeatherState(prepared.mRegions.at(region)).mChances, chances);
                EXPECT_EQ(prepared.mState.mTimePassed, -3.f);
                EXPECT_EQ(prepared.mState.mWeatherUpdateTime, -7.f);
                EXPECT_EQ(prepared.mState.mTransitionFactor, 1.25f);
            }
            for (const auto& chances : std::initializer_list<std::vector<uint8_t>>{{0, 1}, {99, 1}, {0, 0, 100}})
            {
                state.mRegions[region] = {-1, chances};
                EXPECT_THROW(prepareWeatherRestore(state, 1, defaults), std::runtime_error);
            }
            state.mRegions.clear();
            EXPECT_THROW(prepareWeatherRestore(state, 0, defaults), std::runtime_error);
            for (float invalid : {std::numeric_limits<float>::quiet_NaN(),
                std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity()})
            for (int field = 0; field != 3; ++field)
            {
                auto corrupt = state;
                if (field == 0) corrupt.mTimePassed = invalid;
                if (field == 1) corrupt.mWeatherUpdateTime = invalid;
                if (field == 2) corrupt.mTransitionFactor = invalid;
                EXPECT_THROW(prepareWeatherRestore(corrupt, 1, defaults), std::runtime_error);
            }
        }

        TEST(MWWorldWeatherTest, nativeIdentityCatalogSkipsUnusedMissingWeatherAndRejectsConsumedDependencies)
        {
            const auto region = ESM::RefId::stringRefId("catalog-climate");
            const std::vector<ESM::FormKey> old{ESM::FormKey::content("weather.esm", 1),
                ESM::FormKey::content("removed.esp", 2), ESM::FormKey::content("weather.esm", 3),
                ESM::FormKey::content("removed.esp", 4)};
            const std::vector<ESM::FormKey> loaded{old[2], old[0]};
            std::map<ESM::RefId, RegionWeather> defaults;
            defaults.emplace(region, RegionWeather(std::vector<uint8_t>{100}));
            ESM4::WeatherState state{};
            state.mWeatherIdentities = old;
            state.mCurrentWeather = 0; state.mNextWeather = 2; state.mQueuedWeather = -1;
            state.mRegions[region] = {-1, {10, 0, 25, 0}};
            const auto prepared = prepareWeatherRestore(state, loaded.size(), defaults, loaded);
            EXPECT_EQ(prepared.mState.mCurrentWeather, 1); EXPECT_EQ(prepared.mState.mNextWeather, 0);
            EXPECT_EQ(prepared.mState.mRegions.at(region).mSelectionOrder,
                (std::vector<int32_t>{1, -1, 0, -1}));
            EXPECT_EQ(prepared.mState.mRegions.at(region).mFallbackWeather, 1);
            EXPECT_TRUE(state.mRegions.at(region).mSelectionOrder.empty()); // Detached input untouched.
            auto restored = prepared.mRegions.at(region);
            ASSERT_NE(restored.rollTable(), nullptr);
            const auto chances = restored.getChances();
            EXPECT_EQ(std::vector<uint8_t>(chances.begin(), chances.end()), (std::vector<uint8_t>{ 25, 10 }));
            for (int roll = 1; roll <= 100; ++roll)
                EXPECT_EQ(restored.rollTable()->mResults[roll - 1], roll > 10 && roll <= 35 ? 0 : 1);
            restored.setWeather(0);
            restored.setChances(std::array<uint8_t, 1>{ 100 });
            EXPECT_EQ(restored.rollTable(), nullptr);
            EXPECT_NE(prepared.mRegions.at(region).rollTable(), nullptr);
            for (int fault = 0; fault != 11; ++fault)
            {
                SCOPED_TRACE(fault);
                auto corrupt = state;
                if (fault == 0) corrupt.mCurrentWeather = 1;
                if (fault == 1) corrupt.mNextWeather = 1;
                if (fault == 2) corrupt.mQueuedWeather = 3;
                if (fault == 3) corrupt.mRegions[region].mWeather = 1;
                if (fault == 4) corrupt.mRegions[region].mChances[1] = 1;
                if (fault == 5) corrupt.mRegions[region].mFallbackWeather = 1;
                if (fault == 6) corrupt.mCurrentWeather = 4;
                if (fault == 7) corrupt.mRegions[region].mSelectionOrder = {0};
                if (fault == 8) corrupt.mRegions[region].mSelectionOrder = {0, -2, 2, 3};
                if (fault == 9) corrupt.mRegions[region].mFallbackWeather = 4;
                if (fault == 10) corrupt.mWeatherIdentities->push_back(old[0]);
                EXPECT_THROW(prepareWeatherRestore(corrupt, loaded.size(), defaults, loaded), std::runtime_error);
            }
            auto removed = state;
            removed.mRegions[region].mWeather = 12345;
            EXPECT_NO_THROW(prepareWeatherRestore(removed, loaded.size(), {}, loaded));
            EXPECT_THROW(prepareWeatherRestore(state, 3, defaults, loaded), std::runtime_error);
            const std::vector<ESM::FormKey> duplicate{old[0], old[0]};
            EXPECT_THROW(prepareWeatherRestore(state, 2, defaults, duplicate), std::runtime_error);
            auto legacy = state;
            legacy.mWeatherIdentities.reset(); legacy.mNextWeather = -1;
            legacy.mRegions[region].mChances = {100, 255};
            EXPECT_EQ(prepareWeatherRestore(legacy, 2, defaults, loaded).mState.mCurrentWeather, 0);
        }

        TEST(MWWorldWeatherTest, nativeCatalogPreservesUnreachableLegacyTailsThroughRepeatedRestoration)
        {
            const auto region = ESM::RefId::stringRefId("climate");
            const std::vector<ESM::FormKey> keys{ESM::FormKey::content("weather.esm", 1)};
            ESM4::WeatherState state{};
            state.mWeatherIdentities = keys;
            state.mNextWeather = state.mQueuedWeather = -1;
            state.mRegions[region] = {-1, {100, 255}};
            std::map<ESM::RefId, RegionWeather> defaults;
            defaults.emplace(region, RegionWeather(std::vector<uint8_t>{100}));
            const auto first = prepareWeatherRestore(state, 1, defaults, keys);
            const auto second = prepareWeatherRestore(first.mState, 1, defaults, keys);
            EXPECT_EQ(second.mState.mRegions.at(region).mChances, (std::vector<uint8_t>{100, 255}));
            EXPECT_EQ(second.mState.mRegions.at(region).mSelectionOrder, (std::vector<int32_t>{0, -1}));
        }

        // MASSER PHASES

        TEST(MWWorldWeatherTest, masserPhasesFullToWaningGibbousAtCorrectTimes)
        {
            float dailyIncrement = 1.0f;
            float speed = 0.5f;
            float fadeEndAngle = 40.0f;
            float fadeStartAngle = 50.0f;
            float moonShadowEarlyFadeAngle = 0.5f;
            float fadeInStart = 14.0f;
            float fadeInFinish = 15.0f;
            float fadeOutStart = 7.0f;
            float fadeOutFinish = 10.0f;
            float axisOffset = 35.0f;

            // Days 2 and 26, 11:57
            TimeStamp timeStampBefore, timeStampAfter, timeStampBeforePostLoop, timeStampAfterPostLoop;
            timeStampBefore += (24.0f * 2 + 11.0f + 56.0f / 60.0f);
            timeStampAfter += (24.0f * 2 + 11.0f + 58.0f / 60.0f);
            timeStampBeforePostLoop += (24.0f * 26 + 11.0f + 56.0f / 60.0f);
            timeStampAfterPostLoop += (24.0f * 26 + 11.0f + 58.0f / 60.0f);

            MWWorld::MoonModel moon = MWWorld::MoonModel(fadeInStart, fadeInFinish, fadeOutStart, fadeOutFinish,
                axisOffset, speed, dailyIncrement, fadeStartAngle, fadeEndAngle, moonShadowEarlyFadeAngle);

            MWRender::MoonState beforeState = moon.calculateState(timeStampBefore);
            MWRender::MoonState afterState = moon.calculateState(timeStampAfter);
            MWRender::MoonState beforeStatePostLoop = moon.calculateState(timeStampBeforePostLoop);
            MWRender::MoonState afterStatePostLoop = moon.calculateState(timeStampAfterPostLoop);

            EXPECT_EQ(beforeState.mPhase, static_cast<MWRender::MoonState::Phase>(0));
            EXPECT_EQ(afterState.mPhase, static_cast<MWRender::MoonState::Phase>(1));
            EXPECT_EQ(beforeStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(0));
            EXPECT_EQ(afterStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(1));
        }

        TEST(MWWorldWeatherTest, masserPhasesWaningGibbousToThirdQuarterAtCorrectTimes)
        {
            float dailyIncrement = 1.0f;
            float speed = 0.5f;
            float fadeEndAngle = 40.0f;
            float fadeStartAngle = 50.0f;
            float moonShadowEarlyFadeAngle = 0.5f;
            float fadeInStart = 14.0f;
            float fadeInFinish = 15.0f;
            float fadeOutStart = 7.0f;
            float fadeOutFinish = 10.0f;
            float axisOffset = 35.0f;

            // Days 5 and 29, 0:00
            TimeStamp timeStampBefore, timeStampAfter, timeStampBeforePostLoop, timeStampAfterPostLoop;
            timeStampBefore += (24.0f * 4 + 23.0f + 59.0f / 60.0f);
            timeStampAfter += (24.0f * 5 + 0.0f + 1.0f / 60.0f);
            timeStampBeforePostLoop += (24.0f * 28 + 23.0f + 59.0f / 60.0f);
            timeStampAfterPostLoop += (24.0f * 29 + 0.0f + 1.0f / 60.0f);

            MWWorld::MoonModel moon = MWWorld::MoonModel(fadeInStart, fadeInFinish, fadeOutStart, fadeOutFinish,
                axisOffset, speed, dailyIncrement, fadeStartAngle, fadeEndAngle, moonShadowEarlyFadeAngle);

            MWRender::MoonState beforeState = moon.calculateState(timeStampBefore);
            MWRender::MoonState afterState = moon.calculateState(timeStampAfter);
            MWRender::MoonState beforeStatePostLoop = moon.calculateState(timeStampBeforePostLoop);
            MWRender::MoonState afterStatePostLoop = moon.calculateState(timeStampAfterPostLoop);

            EXPECT_EQ(beforeState.mPhase, static_cast<MWRender::MoonState::Phase>(1));
            EXPECT_EQ(afterState.mPhase, static_cast<MWRender::MoonState::Phase>(2));
            EXPECT_EQ(beforeStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(1));
            EXPECT_EQ(afterStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(2));
        }

        TEST(MWWorldWeatherTest, masserPhasesThirdQuarterToWaningCrescentAtCorrectTimes)
        {
            float dailyIncrement = 1.0f;
            float speed = 0.5f;
            float fadeEndAngle = 40.0f;
            float fadeStartAngle = 50.0f;
            float moonShadowEarlyFadeAngle = 0.5f;
            float fadeInStart = 14.0f;
            float fadeInFinish = 15.0f;
            float fadeOutStart = 7.0f;
            float fadeOutFinish = 10.0f;
            float axisOffset = 35.0f;

            // Days 8 and 32, 0:00
            TimeStamp timeStampBefore, timeStampAfter, timeStampBeforePostLoop, timeStampAfterPostLoop;
            timeStampBefore += (24.0f * 7 + 23.0f + 59.0f / 60.0f);
            timeStampAfter += (24.0f * 8 + 0.0f + 1.0f / 60.0f);
            timeStampBeforePostLoop += (24.0f * 31 + 23.0f + 59.0f / 60.0f);
            timeStampAfterPostLoop += (24.0f * 32 + 0.0f + 1.0f / 60.0f);

            MWWorld::MoonModel moon = MWWorld::MoonModel(fadeInStart, fadeInFinish, fadeOutStart, fadeOutFinish,
                axisOffset, speed, dailyIncrement, fadeStartAngle, fadeEndAngle, moonShadowEarlyFadeAngle);

            MWRender::MoonState beforeState = moon.calculateState(timeStampBefore);
            MWRender::MoonState afterState = moon.calculateState(timeStampAfter);
            MWRender::MoonState beforeStatePostLoop = moon.calculateState(timeStampBeforePostLoop);
            MWRender::MoonState afterStatePostLoop = moon.calculateState(timeStampAfterPostLoop);

            EXPECT_EQ(beforeState.mPhase, static_cast<MWRender::MoonState::Phase>(2));
            EXPECT_EQ(afterState.mPhase, static_cast<MWRender::MoonState::Phase>(3));
            EXPECT_EQ(beforeStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(2));
            EXPECT_EQ(afterStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(3));
        }

        TEST(MWWorldWeatherTest, masserPhasesWaningCrescentToNewAtCorrectTimes)
        {
            float dailyIncrement = 1.0f;
            float speed = 0.5f;
            float fadeEndAngle = 40.0f;
            float fadeStartAngle = 50.0f;
            float moonShadowEarlyFadeAngle = 0.5f;
            float fadeInStart = 14.0f;
            float fadeInFinish = 15.0f;
            float fadeOutStart = 7.0f;
            float fadeOutFinish = 10.0f;
            float axisOffset = 35.0f;

            // Days 11 and 35, 0:00
            TimeStamp timeStampBefore, timeStampAfter, timeStampBeforePostLoop, timeStampAfterPostLoop;
            timeStampBefore += (24.0f * 10 + 23.0f + 59.0f / 60.0f);
            timeStampAfter += (24.0f * 11 + 0.0f + 1.0f / 60.0f);
            timeStampBeforePostLoop += (24.0f * 34 + 23.0f + 59.0f / 60.0f);
            timeStampAfterPostLoop += (24.0f * 35 + 0.0f + 1.0f / 60.0f);

            MWWorld::MoonModel moon = MWWorld::MoonModel(fadeInStart, fadeInFinish, fadeOutStart, fadeOutFinish,
                axisOffset, speed, dailyIncrement, fadeStartAngle, fadeEndAngle, moonShadowEarlyFadeAngle);

            MWRender::MoonState beforeState = moon.calculateState(timeStampBefore);
            MWRender::MoonState afterState = moon.calculateState(timeStampAfter);
            MWRender::MoonState beforeStatePostLoop = moon.calculateState(timeStampBeforePostLoop);
            MWRender::MoonState afterStatePostLoop = moon.calculateState(timeStampAfterPostLoop);

            EXPECT_EQ(beforeState.mPhase, static_cast<MWRender::MoonState::Phase>(3));
            EXPECT_EQ(afterState.mPhase, static_cast<MWRender::MoonState::Phase>(4));
            EXPECT_EQ(beforeStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(3));
            EXPECT_EQ(afterStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(4));
        }

        TEST(MWWorldWeatherTest, masserPhasesNewToWaxingCrescentAtCorrectTimes)
        {
            float dailyIncrement = 1.0f;
            float speed = 0.5f;
            float fadeEndAngle = 40.0f;
            float fadeStartAngle = 50.0f;
            float moonShadowEarlyFadeAngle = 0.5f;
            float fadeInStart = 14.0f;
            float fadeInFinish = 15.0f;
            float fadeOutStart = 7.0f;
            float fadeOutFinish = 10.0f;
            float axisOffset = 35.0f;

            // Days 14 and 38, 0:00
            TimeStamp timeStampBefore, timeStampAfter, timeStampBeforePostLoop, timeStampAfterPostLoop;
            timeStampBefore += (24.0f * 13 + 23.0f + 59.0f / 60.0f);
            timeStampAfter += (24.0f * 14 + 0.0f + 1.0f / 60.0f);
            timeStampBeforePostLoop += (24.0f * 37 + 23.0f + 59.0f / 60.0f);
            timeStampAfterPostLoop += (24.0f * 38 + 0.0f + 1.0f / 60.0f);

            MWWorld::MoonModel moon = MWWorld::MoonModel(fadeInStart, fadeInFinish, fadeOutStart, fadeOutFinish,
                axisOffset, speed, dailyIncrement, fadeStartAngle, fadeEndAngle, moonShadowEarlyFadeAngle);

            MWRender::MoonState beforeState = moon.calculateState(timeStampBefore);
            MWRender::MoonState afterState = moon.calculateState(timeStampAfter);
            MWRender::MoonState beforeStatePostLoop = moon.calculateState(timeStampBeforePostLoop);
            MWRender::MoonState afterStatePostLoop = moon.calculateState(timeStampAfterPostLoop);

            EXPECT_EQ(beforeState.mPhase, static_cast<MWRender::MoonState::Phase>(4));
            EXPECT_EQ(afterState.mPhase, static_cast<MWRender::MoonState::Phase>(5));
            EXPECT_EQ(beforeStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(4));
            EXPECT_EQ(afterStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(5));
        }

        TEST(MWWorldWeatherTest, masserPhasesWaxingCrescentToFirstQuarterAtCorrectTimes)
        {
            float dailyIncrement = 1.0f;
            float speed = 0.5f;
            float fadeEndAngle = 40.0f;
            float fadeStartAngle = 50.0f;
            float moonShadowEarlyFadeAngle = 0.5f;
            float fadeInStart = 14.0f;
            float fadeInFinish = 15.0f;
            float fadeOutStart = 7.0f;
            float fadeOutFinish = 10.0f;
            float axisOffset = 35.0f;

            // Days 17 and 41, 2:57
            TimeStamp timeStampBefore, timeStampAfter, timeStampBeforePostLoop, timeStampAfterPostLoop;
            timeStampBefore += (24.0f * 17 + 2.0f + 56.0f / 60.0f);
            timeStampAfter += (24.0f * 17 + 2.0f + 58.0f / 60.0f);
            timeStampBeforePostLoop += (24.0f * 41 + 2.0f + 56.0f / 60.0f);
            timeStampAfterPostLoop += (24.0f * 41 + 2.0f + 58.0f / 60.0f);

            MWWorld::MoonModel moon = MWWorld::MoonModel(fadeInStart, fadeInFinish, fadeOutStart, fadeOutFinish,
                axisOffset, speed, dailyIncrement, fadeStartAngle, fadeEndAngle, moonShadowEarlyFadeAngle);

            MWRender::MoonState beforeState = moon.calculateState(timeStampBefore);
            MWRender::MoonState afterState = moon.calculateState(timeStampAfter);
            MWRender::MoonState beforeStatePostLoop = moon.calculateState(timeStampBeforePostLoop);
            MWRender::MoonState afterStatePostLoop = moon.calculateState(timeStampAfterPostLoop);

            EXPECT_EQ(beforeState.mPhase, static_cast<MWRender::MoonState::Phase>(5));
            EXPECT_EQ(afterState.mPhase, static_cast<MWRender::MoonState::Phase>(6));
            EXPECT_EQ(beforeStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(5));
            EXPECT_EQ(afterStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(6));
        }

        TEST(MWWorldWeatherTest, masserPhasesFirstQuarterToWaxingGibbousAtCorrectTimes)
        {
            float dailyIncrement = 1.0f;
            float speed = 0.5f;
            float fadeEndAngle = 40.0f;
            float fadeStartAngle = 50.0f;
            float moonShadowEarlyFadeAngle = 0.5f;
            float fadeInStart = 14.0f;
            float fadeInFinish = 15.0f;
            float fadeOutStart = 7.0f;
            float fadeOutFinish = 10.0f;
            float axisOffset = 35.0f;

            // Days 20 and 44, 5:57
            TimeStamp timeStampBefore, timeStampAfter, timeStampBeforePostLoop, timeStampAfterPostLoop;
            timeStampBefore += (24.0f * 20 + 5.0f + 56.0f / 60.0f);
            timeStampAfter += (24.0f * 20 + 5.0f + 58.0f / 60.0f);
            timeStampBeforePostLoop += (24.0f * 44 + 5.0f + 56.0f / 60.0f);
            timeStampAfterPostLoop += (24.0f * 44 + 5.0f + 58.0f / 60.0f);

            MWWorld::MoonModel moon = MWWorld::MoonModel(fadeInStart, fadeInFinish, fadeOutStart, fadeOutFinish,
                axisOffset, speed, dailyIncrement, fadeStartAngle, fadeEndAngle, moonShadowEarlyFadeAngle);

            MWRender::MoonState beforeState = moon.calculateState(timeStampBefore);
            MWRender::MoonState afterState = moon.calculateState(timeStampAfter);
            MWRender::MoonState beforeStatePostLoop = moon.calculateState(timeStampBeforePostLoop);
            MWRender::MoonState afterStatePostLoop = moon.calculateState(timeStampAfterPostLoop);

            EXPECT_EQ(beforeState.mPhase, static_cast<MWRender::MoonState::Phase>(6));
            EXPECT_EQ(afterState.mPhase, static_cast<MWRender::MoonState::Phase>(7));
            EXPECT_EQ(beforeStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(6));
            EXPECT_EQ(afterStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(7));
        }

        TEST(MWWorldWeatherTest, masserPhasesWaxingGibbousToFullAtCorrectTimes)
        {
            float dailyIncrement = 1.0f;
            float speed = 0.5f;
            float fadeEndAngle = 40.0f;
            float fadeStartAngle = 50.0f;
            float moonShadowEarlyFadeAngle = 0.5f;
            float fadeInStart = 14.0f;
            float fadeInFinish = 15.0f;
            float fadeOutStart = 7.0f;
            float fadeOutFinish = 10.0f;
            float axisOffset = 35.0f;

            // Days 23 and 47, 8:57
            TimeStamp timeStampBefore, timeStampAfter, timeStampBeforePostLoop, timeStampAfterPostLoop;
            timeStampBefore += (24.0f * 23 + 8.0f + 56.0f / 60.0f);
            timeStampAfter += (24.0f * 23 + 8.0f + 58.0f / 60.0f);
            timeStampBeforePostLoop += (24.0f * 47 + 8.0f + 56.0f / 60.0f);
            timeStampAfterPostLoop += (24.0f * 47 + 8.0f + 58.0f / 60.0f);

            MWWorld::MoonModel moon = MWWorld::MoonModel(fadeInStart, fadeInFinish, fadeOutStart, fadeOutFinish,
                axisOffset, speed, dailyIncrement, fadeStartAngle, fadeEndAngle, moonShadowEarlyFadeAngle);

            MWRender::MoonState beforeState = moon.calculateState(timeStampBefore);
            MWRender::MoonState afterState = moon.calculateState(timeStampAfter);
            MWRender::MoonState beforeStatePostLoop = moon.calculateState(timeStampBeforePostLoop);
            MWRender::MoonState afterStatePostLoop = moon.calculateState(timeStampAfterPostLoop);

            EXPECT_EQ(beforeState.mPhase, static_cast<MWRender::MoonState::Phase>(7));
            EXPECT_EQ(afterState.mPhase, static_cast<MWRender::MoonState::Phase>(0));
            EXPECT_EQ(beforeStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(7));
            EXPECT_EQ(afterStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(0));
        }

        // SECUNDA PHASES

        TEST(MWWorldWeatherTest, secundaPhasesFullToWaningGibbousAtCorrectTimes)
        {
            float dailyIncrement = 1.2f;
            float speed = 0.6f;
            float fadeEndAngle = 30.0f;
            float fadeStartAngle = 50.0f;
            float moonShadowEarlyFadeAngle = 0.5f;
            float fadeInStart = 14.0f;
            float fadeInFinish = 15.0f;
            float fadeOutStart = 7.0f;
            float fadeOutFinish = 10.0f;
            float axisOffset = 50.0f;

            // Days 2 and 26, 14:19
            TimeStamp timeStampBefore, timeStampAfter, timeStampBeforePostLoop, timeStampAfterPostLoop;
            timeStampBefore += (24.0f * 2 + 14.0f + 18.0f / 60.0f);
            timeStampAfter += (24.0f * 2 + 14.0f + 20.0f / 60.0f);
            timeStampBeforePostLoop += (24.0f * 26 + 14.0f + 18.0f / 60.0f);
            timeStampAfterPostLoop += (24.0f * 26 + 14.0f + 20.0f / 60.0f);

            MWWorld::MoonModel moon = MWWorld::MoonModel(fadeInStart, fadeInFinish, fadeOutStart, fadeOutFinish,
                axisOffset, speed, dailyIncrement, fadeStartAngle, fadeEndAngle, moonShadowEarlyFadeAngle);

            MWRender::MoonState beforeState = moon.calculateState(timeStampBefore);
            MWRender::MoonState afterState = moon.calculateState(timeStampAfter);
            MWRender::MoonState beforeStatePostLoop = moon.calculateState(timeStampBeforePostLoop);
            MWRender::MoonState afterStatePostLoop = moon.calculateState(timeStampAfterPostLoop);

            EXPECT_EQ(beforeState.mPhase, static_cast<MWRender::MoonState::Phase>(0));
            EXPECT_EQ(afterState.mPhase, static_cast<MWRender::MoonState::Phase>(1));
            EXPECT_EQ(beforeStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(0));
            EXPECT_EQ(afterStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(1));
        }

        TEST(MWWorldWeatherTest, secundaPhasesWaningGibbousToThirdQuarterAtCorrectTimes)
        {
            float dailyIncrement = 1.2f;
            float speed = 0.6f;
            float fadeEndAngle = 30.0f;
            float fadeStartAngle = 50.0f;
            float moonShadowEarlyFadeAngle = 0.5f;
            float fadeInStart = 14.0f;
            float fadeInFinish = 15.0f;
            float fadeOutStart = 7.0f;
            float fadeOutFinish = 10.0f;
            float axisOffset = 50.0f;

            // Days 5 and 29, 0:00
            TimeStamp timeStampBefore, timeStampAfter, timeStampBeforePostLoop, timeStampAfterPostLoop;
            timeStampBefore += (24.0f * 4 + 23.0f + 59.0f / 60.0f);
            timeStampAfter += (24.0f * 5 + 0.0f + 1.0f / 60.0f);
            timeStampBeforePostLoop += (24.0f * 28 + 23.0f + 59.0f / 60.0f);
            timeStampAfterPostLoop += (24.0f * 29 + 0.0f + 1.0f / 60.0f);

            MWWorld::MoonModel moon = MWWorld::MoonModel(fadeInStart, fadeInFinish, fadeOutStart, fadeOutFinish,
                axisOffset, speed, dailyIncrement, fadeStartAngle, fadeEndAngle, moonShadowEarlyFadeAngle);

            MWRender::MoonState beforeState = moon.calculateState(timeStampBefore);
            MWRender::MoonState afterState = moon.calculateState(timeStampAfter);
            MWRender::MoonState beforeStatePostLoop = moon.calculateState(timeStampBeforePostLoop);
            MWRender::MoonState afterStatePostLoop = moon.calculateState(timeStampAfterPostLoop);

            EXPECT_EQ(beforeState.mPhase, static_cast<MWRender::MoonState::Phase>(1));
            EXPECT_EQ(afterState.mPhase, static_cast<MWRender::MoonState::Phase>(2));
            EXPECT_EQ(beforeStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(1));
            EXPECT_EQ(afterStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(2));
        }

        TEST(MWWorldWeatherTest, secundaPhasesThirdQuarterToWaningCrescentAtCorrectTimes)
        {
            float dailyIncrement = 1.2f;
            float speed = 0.6f;
            float fadeEndAngle = 30.0f;
            float fadeStartAngle = 50.0f;
            float moonShadowEarlyFadeAngle = 0.5f;
            float fadeInStart = 14.0f;
            float fadeInFinish = 15.0f;
            float fadeOutStart = 7.0f;
            float fadeOutFinish = 10.0f;
            float axisOffset = 50.0f;

            // Days 8 and 32, 0:00
            TimeStamp timeStampBefore, timeStampAfter, timeStampBeforePostLoop, timeStampAfterPostLoop;
            timeStampBefore += (24.0f * 7 + 23.0f + 59.0f / 60.0f);
            timeStampAfter += (24.0f * 8 + 0.0f + 1.0f / 60.0f);
            timeStampBeforePostLoop += (24.0f * 31 + 23.0f + 59.0f / 60.0f);
            timeStampAfterPostLoop += (24.0f * 32 + 0.0f + 1.0f / 60.0f);

            MWWorld::MoonModel moon = MWWorld::MoonModel(fadeInStart, fadeInFinish, fadeOutStart, fadeOutFinish,
                axisOffset, speed, dailyIncrement, fadeStartAngle, fadeEndAngle, moonShadowEarlyFadeAngle);

            MWRender::MoonState beforeState = moon.calculateState(timeStampBefore);
            MWRender::MoonState afterState = moon.calculateState(timeStampAfter);
            MWRender::MoonState beforeStatePostLoop = moon.calculateState(timeStampBeforePostLoop);
            MWRender::MoonState afterStatePostLoop = moon.calculateState(timeStampAfterPostLoop);

            EXPECT_EQ(beforeState.mPhase, static_cast<MWRender::MoonState::Phase>(2));
            EXPECT_EQ(afterState.mPhase, static_cast<MWRender::MoonState::Phase>(3));
            EXPECT_EQ(beforeStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(2));
            EXPECT_EQ(afterStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(3));
        }

        TEST(MWWorldWeatherTest, secundaPhasesWaningCrescentToNewAtCorrectTimes)
        {
            float dailyIncrement = 1.2f;
            float speed = 0.6f;
            float fadeEndAngle = 30.0f;
            float fadeStartAngle = 50.0f;
            float moonShadowEarlyFadeAngle = 0.5f;
            float fadeInStart = 14.0f;
            float fadeInFinish = 15.0f;
            float fadeOutStart = 7.0f;
            float fadeOutFinish = 10.0f;
            float axisOffset = 50.0f;

            // Days 11 and 35, 0:00
            TimeStamp timeStampBefore, timeStampAfter, timeStampBeforePostLoop, timeStampAfterPostLoop;
            timeStampBefore += (24.0f * 10 + 23.0f + 59.0f / 60.0f);
            timeStampAfter += (24.0f * 11 + 0.0f + 1.0f / 60.0f);
            timeStampBeforePostLoop += (24.0f * 34 + 23.0f + 59.0f / 60.0f);
            timeStampAfterPostLoop += (24.0f * 35 + 0.0f + 1.0f / 60.0f);

            MWWorld::MoonModel moon = MWWorld::MoonModel(fadeInStart, fadeInFinish, fadeOutStart, fadeOutFinish,
                axisOffset, speed, dailyIncrement, fadeStartAngle, fadeEndAngle, moonShadowEarlyFadeAngle);

            MWRender::MoonState beforeState = moon.calculateState(timeStampBefore);
            MWRender::MoonState afterState = moon.calculateState(timeStampAfter);
            MWRender::MoonState beforeStatePostLoop = moon.calculateState(timeStampBeforePostLoop);
            MWRender::MoonState afterStatePostLoop = moon.calculateState(timeStampAfterPostLoop);

            EXPECT_EQ(beforeState.mPhase, static_cast<MWRender::MoonState::Phase>(3));
            EXPECT_EQ(afterState.mPhase, static_cast<MWRender::MoonState::Phase>(4));
            EXPECT_EQ(beforeStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(3));
            EXPECT_EQ(afterStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(4));
        }

        TEST(MWWorldWeatherTest, secundaPhasesNewToWaxingCrescentAtCorrectTimes)
        {
            float dailyIncrement = 1.2f;
            float speed = 0.6f;
            float fadeEndAngle = 30.0f;
            float fadeStartAngle = 50.0f;
            float moonShadowEarlyFadeAngle = 0.5f;
            float fadeInStart = 14.0f;
            float fadeInFinish = 15.0f;
            float fadeOutStart = 7.0f;
            float fadeOutFinish = 10.0f;
            float axisOffset = 50.0f;

            // Days 14 and 38, 0:00
            TimeStamp timeStampBefore, timeStampAfter, timeStampBeforePostLoop, timeStampAfterPostLoop;
            timeStampBefore += (24.0f * 13 + 23.0f + 59.0f / 60.0f);
            timeStampAfter += (24.0f * 14 + 0.0f + 1.0f / 60.0f);
            timeStampBeforePostLoop += (24.0f * 37 + 23.0f + 59.0f / 60.0f);
            timeStampAfterPostLoop += (24.0f * 38 + 0.0f + 1.0f / 60.0f);

            MWWorld::MoonModel moon = MWWorld::MoonModel(fadeInStart, fadeInFinish, fadeOutStart, fadeOutFinish,
                axisOffset, speed, dailyIncrement, fadeStartAngle, fadeEndAngle, moonShadowEarlyFadeAngle);

            MWRender::MoonState beforeState = moon.calculateState(timeStampBefore);
            MWRender::MoonState afterState = moon.calculateState(timeStampAfter);
            MWRender::MoonState beforeStatePostLoop = moon.calculateState(timeStampBeforePostLoop);
            MWRender::MoonState afterStatePostLoop = moon.calculateState(timeStampAfterPostLoop);

            EXPECT_EQ(beforeState.mPhase, static_cast<MWRender::MoonState::Phase>(4));
            EXPECT_EQ(afterState.mPhase, static_cast<MWRender::MoonState::Phase>(5));
            EXPECT_EQ(beforeStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(4));
            EXPECT_EQ(afterStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(5));
        }

        TEST(MWWorldWeatherTest, secundaPhasesWaxingCrescentToFirstQuarterAtCorrectTimes)
        {
            float dailyIncrement = 1.2f;
            float speed = 0.6f;
            float fadeEndAngle = 30.0f;
            float fadeStartAngle = 50.0f;
            float moonShadowEarlyFadeAngle = 0.5f;
            float fadeInStart = 14.0f;
            float fadeInFinish = 15.0f;
            float fadeOutStart = 7.0f;
            float fadeOutFinish = 10.0f;
            float axisOffset = 50.0f;

            // Days 17 and 41, 3:31
            TimeStamp timeStampBefore, timeStampAfter, timeStampBeforePostLoop, timeStampAfterPostLoop;
            timeStampBefore += (24.0f * 17 + 3.0f + 30.0f / 60.0f);
            timeStampAfter += (24.0f * 17 + 3.0f + 32.0f / 60.0f);
            timeStampBeforePostLoop += (24.0f * 41 + 3.0f + 30.0f / 60.0f);
            timeStampAfterPostLoop += (24.0f * 41 + 3.0f + 32.0f / 60.0f);

            MWWorld::MoonModel moon = MWWorld::MoonModel(fadeInStart, fadeInFinish, fadeOutStart, fadeOutFinish,
                axisOffset, speed, dailyIncrement, fadeStartAngle, fadeEndAngle, moonShadowEarlyFadeAngle);

            MWRender::MoonState beforeState = moon.calculateState(timeStampBefore);
            MWRender::MoonState afterState = moon.calculateState(timeStampAfter);
            MWRender::MoonState beforeStatePostLoop = moon.calculateState(timeStampBeforePostLoop);
            MWRender::MoonState afterStatePostLoop = moon.calculateState(timeStampAfterPostLoop);

            EXPECT_EQ(beforeState.mPhase, static_cast<MWRender::MoonState::Phase>(5));
            EXPECT_EQ(afterState.mPhase, static_cast<MWRender::MoonState::Phase>(6));
            EXPECT_EQ(beforeStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(5));
            EXPECT_EQ(afterStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(6));
        }

        TEST(MWWorldWeatherTest, secundaPhasesFirstQuarterToWaxingGibbousAtCorrectTimes)
        {
            float dailyIncrement = 1.2f;
            float speed = 0.6f;
            float fadeEndAngle = 30.0f;
            float fadeStartAngle = 50.0f;
            float moonShadowEarlyFadeAngle = 0.5f;
            float fadeInStart = 14.0f;
            float fadeInFinish = 15.0f;
            float fadeOutStart = 7.0f;
            float fadeOutFinish = 10.0f;
            float axisOffset = 50.0f;

            // Days 20 and 44, 7:07
            TimeStamp timeStampBefore, timeStampAfter, timeStampBeforePostLoop, timeStampAfterPostLoop;
            timeStampBefore += (24.0f * 20 + 7.0f + 6.0f / 60.0f);
            timeStampAfter += (24.0f * 20 + 7.0f + 8.0f / 60.0f);
            timeStampBeforePostLoop += (24.0f * 44 + 7.0f + 6.0f / 60.0f);
            timeStampAfterPostLoop += (24.0f * 44 + 7.0f + 8.0f / 60.0f);

            MWWorld::MoonModel moon = MWWorld::MoonModel(fadeInStart, fadeInFinish, fadeOutStart, fadeOutFinish,
                axisOffset, speed, dailyIncrement, fadeStartAngle, fadeEndAngle, moonShadowEarlyFadeAngle);

            MWRender::MoonState beforeState = moon.calculateState(timeStampBefore);
            MWRender::MoonState afterState = moon.calculateState(timeStampAfter);
            MWRender::MoonState beforeStatePostLoop = moon.calculateState(timeStampBeforePostLoop);
            MWRender::MoonState afterStatePostLoop = moon.calculateState(timeStampAfterPostLoop);

            EXPECT_EQ(beforeState.mPhase, static_cast<MWRender::MoonState::Phase>(6));
            EXPECT_EQ(afterState.mPhase, static_cast<MWRender::MoonState::Phase>(7));
            EXPECT_EQ(beforeStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(6));
            EXPECT_EQ(afterStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(7));
        }

        TEST(MWWorldWeatherTest, secundaPhasesWaxingGibbousToFullAtCorrectTimes)
        {
            float dailyIncrement = 1.2f;
            float speed = 0.6f;
            float fadeEndAngle = 30.0f;
            float fadeStartAngle = 50.0f;
            float moonShadowEarlyFadeAngle = 0.5f;
            float fadeInStart = 14.0f;
            float fadeInFinish = 15.0f;
            float fadeOutStart = 7.0f;
            float fadeOutFinish = 10.0f;
            float axisOffset = 50.0f;

            // Days 23 and 47, 10:43
            TimeStamp timeStampBefore, timeStampAfter, timeStampBeforePostLoop, timeStampAfterPostLoop;
            timeStampBefore += (24.0f * 23 + 10.0f + 42.0f / 60.0f);
            timeStampAfter += (24.0f * 23 + 10.0f + 44.0f / 60.0f);
            timeStampBeforePostLoop += (24.0f * 47 + 10.0f + 42.0f / 60.0f);
            timeStampAfterPostLoop += (24.0f * 47 + 10.0f + 44.0f / 60.0f);

            MWWorld::MoonModel moon = MWWorld::MoonModel(fadeInStart, fadeInFinish, fadeOutStart, fadeOutFinish,
                axisOffset, speed, dailyIncrement, fadeStartAngle, fadeEndAngle, moonShadowEarlyFadeAngle);

            MWRender::MoonState beforeState = moon.calculateState(timeStampBefore);
            MWRender::MoonState afterState = moon.calculateState(timeStampAfter);
            MWRender::MoonState beforeStatePostLoop = moon.calculateState(timeStampBeforePostLoop);
            MWRender::MoonState afterStatePostLoop = moon.calculateState(timeStampAfterPostLoop);

            EXPECT_EQ(beforeState.mPhase, static_cast<MWRender::MoonState::Phase>(7));
            EXPECT_EQ(afterState.mPhase, static_cast<MWRender::MoonState::Phase>(0));
            EXPECT_EQ(beforeStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(7));
            EXPECT_EQ(afterStatePostLoop.mPhase, static_cast<MWRender::MoonState::Phase>(0));
        }

        // OFFSETS

        TEST(MWWorldWeatherTest, secundaShouldApplyIncrementOffsetAfterFirstLoop)
        {
            float dailyIncrement = 1.2f;
            float speed = 0.6f;
            float fadeEndAngle = 30.0f;
            float fadeStartAngle = 50.0f;
            float moonShadowEarlyFadeAngle = 0.5f;
            float fadeInStart = 14.0f;
            float fadeInFinish = 15.0f;
            float fadeOutStart = 7.0f;
            float fadeOutFinish = 10.0f;
            float axisOffset = 50.0f;

            // Days 8 and 32, 3:16
            TimeStamp timeStampBefore, timeStampAfter, timeStampBeforePostLoop, timeStampAfterPostLoop;
            timeStampBefore += (24.0f * 8 + 3.0f + 15.0f / 60.0f);
            timeStampAfter += (24.0f * 8 + 3.0f + 17.0f / 60.0f);
            timeStampBeforePostLoop += (24.0f * 32 + 3.0f + 15.0f / 60.0f);
            timeStampAfterPostLoop += (24.0f * 32 + 3.0f + 17.0f / 60.0f);

            MWWorld::MoonModel moon = MWWorld::MoonModel(fadeInStart, fadeInFinish, fadeOutStart, fadeOutFinish,
                axisOffset, speed, dailyIncrement, fadeStartAngle, fadeEndAngle, moonShadowEarlyFadeAngle);

            MWRender::MoonState beforeState = moon.calculateState(timeStampBefore);
            MWRender::MoonState afterState = moon.calculateState(timeStampAfter);
            MWRender::MoonState beforeStatePostLoop = moon.calculateState(timeStampBeforePostLoop);
            MWRender::MoonState afterStatePostLoop = moon.calculateState(timeStampAfterPostLoop);

            EXPECT_LE(beforeState.mMoonAlpha, 0.0f);
            EXPECT_GT(afterState.mMoonAlpha, 0.0f);
            EXPECT_LE(beforeStatePostLoop.mMoonAlpha, 0.0f);
            EXPECT_GT(afterStatePostLoop.mMoonAlpha, 0.0f);
        }

        TEST(MWWorldWeatherTest, moonWithLowIncrementShouldApplyIncrementOffsetAfterCycle)
        {
            float dailyIncrement = 0.9f;
            float speed = 0.5f;
            float fadeEndAngle = 40.0f;
            float fadeStartAngle = 50.0f;
            float moonShadowEarlyFadeAngle = 0.5f;
            float fadeInStart = 0.0f;
            float fadeInFinish = 0.0f;
            float fadeOutStart = 0.0f;
            float fadeOutFinish = 0.0f;
            float axisOffset = 35.0f;

            // Days 7 and 31, 1:44
            TimeStamp timeStampBefore, timeStampAfter, timeStampBeforePostLoop, timeStampAfterPostLoop;
            timeStampBefore += (24.0f * 7 + 1.0f + 43.0f / 60.0f);
            timeStampAfter += (24.0f * 7 + 1.0f + 45.0f / 60.0f);
            timeStampBeforePostLoop += (24.0f * 31 + 1.0f + 43.0f / 60.0f);
            timeStampAfterPostLoop += (24.0f * 31 + 1.0f + 45.0f / 60.0f);

            MWWorld::MoonModel moon = MWWorld::MoonModel(fadeInStart, fadeInFinish, fadeOutStart, fadeOutFinish,
                axisOffset, speed, dailyIncrement, fadeStartAngle, fadeEndAngle, moonShadowEarlyFadeAngle);

            MWRender::MoonState beforeState = moon.calculateState(timeStampBefore);
            MWRender::MoonState afterState = moon.calculateState(timeStampAfter);
            MWRender::MoonState beforeStatePostLoop = moon.calculateState(timeStampBeforePostLoop);
            MWRender::MoonState afterStatePostLoop = moon.calculateState(timeStampAfterPostLoop);

            EXPECT_LE(beforeState.mMoonAlpha, 0.0f);
            EXPECT_GT(afterState.mMoonAlpha, 0.0f);
            EXPECT_LE(beforeStatePostLoop.mMoonAlpha, 0.0f);
            EXPECT_GT(afterStatePostLoop.mMoonAlpha, 0.0f);
        }

        TEST(MWWorldWeatherTest, masserShouldApplyIncrementOffsetAfterCycle)
        {
            float dailyIncrement = 1.0f;
            float speed = 0.5f;
            float fadeEndAngle = 40.0f;
            float fadeStartAngle = 50.0f;
            float moonShadowEarlyFadeAngle = 0.5f;
            float fadeInStart = 0.0f;
            float fadeInFinish = 0.0f;
            float fadeOutStart = 0.0f;
            float fadeOutFinish = 0.0f;
            float axisOffset = 35.0f;

            // Days 4 and 28, 1:02
            TimeStamp timeStampBefore, timeStampAfter, timeStampBeforePostLoop, timeStampAfterPostLoop;
            timeStampBefore += (24.0f * 4 + 1.0f + 1.0f / 60.0f);
            timeStampAfter += (24.0f * 4 + 1.0f + 3.0f / 60.0f);
            timeStampBeforePostLoop += (24.0f * 28 + 1.0f + 1.0f / 60.0f);
            timeStampAfterPostLoop += (24.0f * 28 + 1.0f + 3.0f / 60.0f);

            MWWorld::MoonModel moon = MWWorld::MoonModel(fadeInStart, fadeInFinish, fadeOutStart, fadeOutFinish,
                axisOffset, speed, dailyIncrement, fadeStartAngle, fadeEndAngle, moonShadowEarlyFadeAngle);

            MWRender::MoonState beforeState = moon.calculateState(timeStampBefore);
            MWRender::MoonState afterState = moon.calculateState(timeStampAfter);
            MWRender::MoonState beforeStatePostLoop = moon.calculateState(timeStampBeforePostLoop);
            MWRender::MoonState afterStatePostLoop = moon.calculateState(timeStampAfterPostLoop);

            EXPECT_LE(beforeState.mMoonAlpha, 0.0f);
            EXPECT_GT(afterState.mMoonAlpha, 0.0f);
            EXPECT_LE(beforeStatePostLoop.mMoonAlpha, 0.0f);
            EXPECT_GT(afterStatePostLoop.mMoonAlpha, 0.0f);
        }

        TEST(MWWorldWeatherTest, secundaShouldApplyIncrementOffsetAfterCycle)
        {
            float dailyIncrement = 1.2f;
            float speed = 0.6f;
            float fadeEndAngle = 30.0f;
            float fadeStartAngle = 50.0f;
            float moonShadowEarlyFadeAngle = 0.5f;
            float fadeInStart = 0.0f;
            float fadeInFinish = 0.0f;
            float fadeOutStart = 0.0f;
            float fadeOutFinish = 0.0f;
            float axisOffset = 50.0f;

            // Days 3 and 27, 2:04
            TimeStamp timeStampBefore, timeStampAfter, timeStampBeforePostLoop, timeStampAfterPostLoop;
            timeStampBefore += (24.0f * 3 + 2.0f + 3.0f / 60.0f);
            timeStampAfter += (24.0f * 3 + 2.0f + 5.0f / 60.0f);
            timeStampBeforePostLoop += (24.0f * 27 + 2.0f + 3.0f / 60.0f);
            timeStampAfterPostLoop += (24.0f * 27 + 2.0f + 5.0f / 60.0f);

            MWWorld::MoonModel moon = MWWorld::MoonModel(fadeInStart, fadeInFinish, fadeOutStart, fadeOutFinish,
                axisOffset, speed, dailyIncrement, fadeStartAngle, fadeEndAngle, moonShadowEarlyFadeAngle);

            MWRender::MoonState beforeState = moon.calculateState(timeStampBefore);
            MWRender::MoonState afterState = moon.calculateState(timeStampAfter);
            MWRender::MoonState beforeStatePostLoop = moon.calculateState(timeStampBeforePostLoop);
            MWRender::MoonState afterStatePostLoop = moon.calculateState(timeStampAfterPostLoop);

            EXPECT_LE(beforeState.mMoonAlpha, 0.0f);
            EXPECT_GT(afterState.mMoonAlpha, 0.0f);
            EXPECT_LE(beforeStatePostLoop.mMoonAlpha, 0.0f);
            EXPECT_GT(afterStatePostLoop.mMoonAlpha, 0.0f);
        }

        TEST(MWWorldWeatherTest, moonWithIncreasedSpeedShouldApplyIncrementOffsetAfterCycle)
        {
            float dailyIncrement = 1.2f;
            float speed = 1.6f;
            float fadeEndAngle = 30.0f;
            float fadeStartAngle = 50.0f;
            float moonShadowEarlyFadeAngle = 0.5f;
            float fadeInStart = 0.0f;
            float fadeInFinish = 0.0f;
            float fadeOutStart = 0.0f;
            float fadeOutFinish = 0.0f;
            float axisOffset = 50.0f;

            // Days 4 and 28, 1:13
            TimeStamp timeStampBefore, timeStampAfter, timeStampBeforePostLoop, timeStampAfterPostLoop;
            timeStampBefore += (24.0f * 4 + 1.0f + 12.0f / 60.0f);
            timeStampAfter += (24.0f * 4 + 1.0f + 14.0f / 60.0f);
            timeStampBeforePostLoop += (24.0f * 28 + 1.0f + 12.0f / 60.0f);
            timeStampAfterPostLoop += (24.0f * 28 + 1.0f + 14.0f / 60.0f);

            MWWorld::MoonModel moon = MWWorld::MoonModel(fadeInStart, fadeInFinish, fadeOutStart, fadeOutFinish,
                axisOffset, speed, dailyIncrement, fadeStartAngle, fadeEndAngle, moonShadowEarlyFadeAngle);

            MWRender::MoonState beforeState = moon.calculateState(timeStampBefore);
            MWRender::MoonState afterState = moon.calculateState(timeStampAfter);
            MWRender::MoonState beforeStatePostLoop = moon.calculateState(timeStampBeforePostLoop);
            MWRender::MoonState afterStatePostLoop = moon.calculateState(timeStampAfterPostLoop);

            EXPECT_LE(beforeState.mMoonAlpha, 0.0f);
            EXPECT_GT(afterState.mMoonAlpha, 0.0f);
            EXPECT_LE(beforeStatePostLoop.mMoonAlpha, 0.0f);
            EXPECT_GT(afterStatePostLoop.mMoonAlpha, 0.0f);
        }
    }
}
