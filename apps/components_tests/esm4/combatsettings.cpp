#include <components/esm4/effectprofiles.hpp>
#include <games/oblivion/rules/magicprojectilesettings.hpp>
#include <games/oblivion/rules/combatsettings.hpp>
#include <games/oblivion/rules/combatstylepolicy.hpp>
#include <components/esm4/loadgmst.hpp>
#include <gtest/gtest.h>
#include <array>
#include <limits>
#include <stdexcept>

TEST(ESM4CombatSettings, NativeInitializersAreOverriddenByTypedWinningContent)
{
    const auto compiled = ESM4::buildCombatStyleDefaults({});
    EXPECT_EQ(compiled.mStandard.mDodgeChance, 75);
    EXPECT_EQ(compiled.mStandard.mAttackRecoilBonus, 5);
    EXPECT_EQ(compiled.mStandard.mIdle.mMaximum, 1.5);
    EXPECT_EQ(compiled.mAdvanced.mAttackSkillBase, 0);
    EXPECT_EQ(compiled.mAdvanced.mAttackSkillMultiplier, 20);
    EXPECT_EQ(compiled.mAdvanced.mDodgeFatigueMultiplier, -20);
    ESM4::GameSetting bonus{};
    bonus.mEditorId = "fAIDefaultAttackDuringRecoilStaggerBonus";
    bonus.mData = 30.f; // Independently observed in original 1.2.0416 with Oblivion.esm.
    std::array<const ESM4::GameSetting*, 1> settings{&bonus};
    EXPECT_EQ(ESM4::buildCombatStyleDefaults(settings).mStandard.mAttackRecoilBonus, 30);
    EXPECT_EQ(compiled.mStandard.mAttackRecoilBonus, 5); // Immutable earlier result.
}

TEST(ESM4CombatSettings, CaseInsensitiveFlagsAndRangesRetainNativeDefaultSemantics)
{
    ESM4::GameSetting range{}, flag{};
    range.mEditorId = "FAIDEFAULTOPTIMALRANGEMULT";
    range.mData = 2.f;
    flag.mEditorId = "iAIDefaultDoNotAcquire";
    flag.mData = std::int32_t{-1}; // Original flag getters test nonzero.
    std::array<const ESM4::GameSetting*, 2> settings{&range, &flag};
    const auto native = ESM4::buildCombatStyleDefaults(settings);
    EXPECT_EQ((*native.mStandard.mRangeMultipliers)[0], 2);
    EXPECT_EQ(native.mStandard.mDoNotAcquire, true);
    ESM4::CombatStyleStandard historical;
    const auto authored = ESM4::resolveCombatStyleStandard(&historical, native.mStandard);
    EXPECT_EQ((*authored.mRangeMultipliers)[0], 1);
    EXPECT_EQ(authored.mDoNotAcquire, false);
    flag.mEditorId = "iAIDefaultYieldEnabled";
    EXPECT_TRUE(ESM4::buildCombatStyleDefaults(settings).mStandard.has(ESM4::CombatStyleFlag::WillYield));
}

TEST(ESM4CombatSettings, InvalidOverridesCannotHideBehindCompiledFallbacks)
{
    ESM4::GameSetting value{};
    value.mEditorId = "iAIDefaultDodgeChance";
    std::array<const ESM4::GameSetting*, 1> settings{&value};
    for (const auto chance : {-1, 0, 1, 100, 101})
    {
        value.mData = std::int32_t{chance};
        if (chance >= 0 && chance <= 100)
            EXPECT_EQ(ESM4::buildCombatStyleDefaults(settings).mStandard.mDodgeChance, chance);
        else
            EXPECT_THROW(ESM4::buildCombatStyleDefaults(settings), std::invalid_argument);
    }
    value.mData = 50.f;
    EXPECT_THROW(ESM4::buildCombatStyleDefaults(settings), std::invalid_argument);
    value.mEditorId = "fAIDefaultIdleMaxTime";
    for (const auto invalid : {-1.f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()})
    {
        value.mData = invalid;
        EXPECT_THROW(ESM4::buildCombatStyleDefaults(settings), std::invalid_argument);
    }
    value.mData = std::int32_t{2};
    EXPECT_THROW(ESM4::buildCombatStyleDefaults(settings), std::invalid_argument);
    value.mEditorId = "fAIDefaultDodgeFatigueMult";
    value.mData = -30.f;
    EXPECT_EQ(ESM4::buildCombatStyleDefaults(settings).mAdvanced.mDodgeFatigueMultiplier, -30);
    value.mData = std::numeric_limits<float>::quiet_NaN();
    EXPECT_THROW(ESM4::buildCombatStyleDefaults(settings), std::invalid_argument);
}

TEST(ESM4CombatSettings, AmbiguousOrMissingRecordsFailAndUnrelatedSettingsStaySeparate)
{
    ESM4::GameSetting first{}, second{};
    first.mEditorId = "fAIDefaultIdleMaxTime";
    first.mData = 2.f;
    second.mEditorId = "faidefaultidlemaxtime";
    second.mData = 3.f;
    std::array<const ESM4::GameSetting*, 2> settings{&first, &second};
    EXPECT_THROW(ESM4::buildCombatStyleDefaults(settings), std::invalid_argument);
    settings[1] = nullptr;
    EXPECT_THROW(ESM4::buildCombatStyleDefaults(settings), std::invalid_argument);
    second.mEditorId.clear();
    settings[1] = &second;
    EXPECT_THROW(ESM4::buildCombatStyleDefaults(settings), std::invalid_argument);
    second.mEditorId = "sUnrelatedDisplayText";
    second.mData = std::string("native text");
    EXPECT_EQ(ESM4::buildCombatStyleDefaults(settings).mStandard.mIdle.mMaximum, 2);
}

TEST(ESM4CombatSettings, ReachDefaultsAndTypedOverrides)
{
    const auto defaults = ESM4::buildMeleeReachSettings({});
    EXPECT_EQ(defaults.mCombatDistance, 128);
    EXPECT_EQ(defaults.mHandMultiplier, .5f);
    EXPECT_EQ(defaults.mGiantMultiplier, 2);
    ESM4::GameSetting record{};
    const std::array<const ESM4::GameSetting*, 1> settings{&record};
    for (const auto* name : {"fCombatDistance", "fHandReachMult", "fCombatGiantCreatureReachMult"})
    {
        record.mEditorId = name;
        for (float valid : {0.f, 1.f, .6f, 2.2f})
        {
            record.mData = valid;
            const auto result = ESM4::buildMeleeReachSettings(settings);
            EXPECT_EQ(std::string_view(name) == "fCombatDistance" ? result.mCombatDistance
                : std::string_view(name) == "fHandReachMult" ? result.mHandMultiplier : result.mGiantMultiplier, valid);
        }
        record.mData = std::int32_t{1};
        EXPECT_THROW(ESM4::buildMeleeReachSettings(settings), std::invalid_argument);
        for (float invalid : {-1.f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()})
        {
            record.mData = invalid;
            EXPECT_THROW(ESM4::buildMeleeReachSettings(settings), std::invalid_argument);
        }
    }
}

TEST(ESM4CombatSettings, HitConeAngleUsesNativeDefaultAndTypedOverride)
{
    EXPECT_EQ(ESM4::buildCombatHitConeAngle({}), 20);
    ESM4::GameSetting value{};
    value.mEditorId = "fCombatHitConeAngle";
    const std::array<const ESM4::GameSetting*, 1> settings{&value};
    for (float degrees : {0.f, 1.f, 35.f, 180.f, 360.f})
    {
        value.mData = degrees;
        EXPECT_EQ(ESM4::buildCombatHitConeAngle(settings), degrees);
    }
    value.mData = std::int32_t{35};
    EXPECT_THROW(ESM4::buildCombatHitConeAngle(settings), std::invalid_argument);
    for (float invalid : {-1.f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()})
    {
        value.mData = invalid;
        EXPECT_THROW(ESM4::buildCombatHitConeAngle(settings), std::invalid_argument);
    }
}

TEST(ESM4CombatSettings, TrespassTimerUsesNativeDefaultAndTypedWinningOverride)
{
    EXPECT_EQ(ESM4::buildTrespassWarningSettings({}).mTimerLimit, 10);
    ESM4::GameSetting setting;
    setting.mEditorId = "fAITrespassWarningTimer";
    setting.mData = 30.f; // Installed Oblivion.esm:005682.
    const std::array<const ESM4::GameSetting*, 1> settings{&setting};
    EXPECT_EQ(ESM4::buildTrespassWarningSettings(settings).mTimerLimit, 30);
    setting.mData = 0.f;
    EXPECT_EQ(ESM4::buildTrespassWarningSettings(settings).mTimerLimit, 0);
    setting.mData = std::int32_t{30};
    EXPECT_THROW(ESM4::buildTrespassWarningSettings(settings), std::invalid_argument);
    for (float invalid : {-1.f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()})
    {
        setting.mData = invalid;
        EXPECT_THROW(ESM4::buildTrespassWarningSettings(settings), std::invalid_argument);
    }
}

TEST(ESM4CombatSettings, AlarmRecipientDistanceUsesNativeIntegerDefaultAndOverride)
{
    EXPECT_EQ(ESM4::buildCrimeAlarmSettings({}).mRecipientDistance, 10000);
    ESM4::GameSetting setting;
    setting.mEditorId = "iCrimeAlarmRecDistance";
    setting.mData = std::int32_t{4000}; // Installed Oblivion.esm:02be94.
    const std::array<const ESM4::GameSetting*, 1> settings{&setting};
    EXPECT_EQ(ESM4::buildCrimeAlarmSettings(settings).mRecipientDistance, 4000);
    setting.mData = std::int32_t{0};
    EXPECT_EQ(ESM4::buildCrimeAlarmSettings(settings).mRecipientDistance, 0);
    setting.mData = 4000.f;
    EXPECT_THROW(ESM4::buildCrimeAlarmSettings(settings), std::invalid_argument);
    setting.mData = std::int32_t{-1};
    EXPECT_THROW(ESM4::buildCrimeAlarmSettings(settings), std::invalid_argument);
}

TEST(ESM4CombatSettings, FightScoreUsesTypedNativeDefaultsAndWinningOverrides)
{
    const auto compiled = ESM4::buildFightScoreSettings({});
    EXPECT_EQ(compiled.mDispositionBase, 50);
    EXPECT_EQ(compiled.mDispositionMultiplier, -1);
    EXPECT_EQ(compiled.mAggressionBase, -80);
    EXPECT_EQ(compiled.mAggressionMultiplier, 1);
    EXPECT_EQ(compiled.mDistanceBase, 1);
    EXPECT_EQ(compiled.mDistanceMultiplier, -.005f);
    EXPECT_EQ(compiled.mFriendDispositionBase, -50);
    EXPECT_EQ(compiled.mFriendDispositionMultiplier, 1);
    EXPECT_EQ(compiled.mResponsibilityMultiplier, 1.7f);
    ESM4::GameSetting aggression, friendBase, responsibility;
    aggression.mEditorId = "fFightAggrBase";
    aggression.mData = -55.f;
    friendBase.mEditorId = "fFightFriendDispBase";
    friendBase.mData = -25.f;
    responsibility.mEditorId = "fCrimeAlarmRespMult";
    responsibility.mData = 2.f;
    const std::array<const ESM4::GameSetting*, 3> settings{&aggression, &friendBase, &responsibility};
    const auto installed = ESM4::buildFightScoreSettings(settings);
    EXPECT_EQ(installed.mAggressionBase, -55);
    EXPECT_EQ(installed.mFriendDispositionBase, -25);
    EXPECT_EQ(installed.mResponsibilityMultiplier, 2);
    aggression.mData = std::int32_t{-55};
    EXPECT_THROW(ESM4::buildFightScoreSettings(settings), std::invalid_argument);
    aggression.mData = std::numeric_limits<float>::quiet_NaN();
    EXPECT_THROW(ESM4::buildFightScoreSettings(settings), std::invalid_argument);
}

TEST(ESM4CombatSettings, CrimeInfamyThresholdUsesCompiledDefaultAndTypedOverride)
{
    EXPECT_EQ(ESM4::buildCrimeInfamySettings({}).mBountyThreshold, 2000);
    ESM4::GameSetting setting;
    setting.mEditorId = "fInfamyBountyMod";
    setting.mData = 500.f; // Oblivion.esm:06c64b.
    const std::array<const ESM4::GameSetting*, 1> settings{&setting};
    EXPECT_EQ(ESM4::buildCrimeInfamySettings(settings).mBountyThreshold, 500);
    setting.mData = std::int32_t{500};
    EXPECT_THROW(ESM4::buildCrimeInfamySettings(settings), std::invalid_argument);
    for (float value : {0.f, -1.f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()})
    {
        setting.mData = value;
        EXPECT_THROW(ESM4::buildCrimeInfamySettings(settings), std::invalid_argument);
    }
}

TEST(ESM4CombatSettings, PlayerDynamicSettingsUseNativeTypedOverridesWithoutClamping)
{
    const auto defaults = ESM4::buildPlayerDynamicBaseSettings({});
    EXPECT_EQ(defaults.mHealthMultiplier, 2);
    EXPECT_EQ(defaults.mMagickaMultiplier, .5f);
    EXPECT_EQ(defaults.mStrengthEncumbranceMultiplier, 5);
    ESM4::GameSetting health{}, magicka{}, capacity{};
    health.mEditorId = "fPCBaseHealthMult";
    health.mData = -2.f;
    magicka.mEditorId = "FPCBASEMAGICKAMULT";
    magicka.mData = 1.f; // Winning installed TES4 value, not compiled .5.
    capacity.mEditorId = "fActorStrengthEncumbranceMult";
    capacity.mData = 0.f;
    const std::array<const ESM4::GameSetting*, 3> inputs{&health, &magicka, &capacity};
    const auto custom = ESM4::buildPlayerDynamicBaseSettings(inputs);
    EXPECT_EQ(custom.mHealthMultiplier, -2);
    EXPECT_EQ(custom.mMagickaMultiplier, 1);
    EXPECT_EQ(custom.mStrengthEncumbranceMultiplier, 0);
    for (auto* setting : {&health, &magicka, &capacity})
    {
        const auto value = setting->mData;
        setting->mData = std::int32_t{1};
        EXPECT_THROW(ESM4::buildPlayerDynamicBaseSettings(inputs), std::invalid_argument);
        setting->mData = std::numeric_limits<float>::quiet_NaN();
        EXPECT_THROW(ESM4::buildPlayerDynamicBaseSettings(inputs), std::invalid_argument);
        setting->mData = std::numeric_limits<float>::infinity();
        EXPECT_THROW(ESM4::buildPlayerDynamicBaseSettings(inputs), std::invalid_argument);
        setting->mData = value;
    }
    ESM4::GameSetting duplicate = magicka;
    duplicate.mEditorId = "fPCBaseMagickaMult";
    const std::array<const ESM4::GameSetting*, 2> ambiguous{&magicka, &duplicate};
    EXPECT_THROW(ESM4::buildPlayerDynamicBaseSettings(ambiguous), std::invalid_argument);
    const std::array<const ESM4::GameSetting*, 1> missing{nullptr};
    EXPECT_THROW(ESM4::buildPlayerDynamicBaseSettings(missing), std::invalid_argument);
}

TEST(ESM4CombatSettings, NpcDynamicStatsUseTypedCompiledDefaultsAndInstalledOverrides)
{
    const auto compiled = ESM4::buildNpcDynamicStatsSettings({});
    EXPECT_EQ(compiled.mAttributeHealthMultiplier, .5f);
    EXPECT_EQ(compiled.mPerLevelHealthMultiplier, 4);
    EXPECT_EQ(compiled.mLowLevelMaximum, 3);
    EXPECT_EQ(compiled.mLowLevelHealthMultiplier, .25f);
    EXPECT_EQ(compiled.mMagickaMultiplier, .2f);
    ESM4::GameSetting lowLevel, health, magicka;
    lowLevel.mEditorId = "iLowLevelNPCMaxLevel";
    lowLevel.mData = std::int32_t{4};
    health.mEditorId = "fLowLevelNPCBaseHealthMult";
    health.mData = .4f;
    magicka.mEditorId = "fNPCBaseMagickaMult";
    magicka.mData = 1.5f;
    const std::array<const ESM4::GameSetting*, 3> inputs{&lowLevel, &health, &magicka};
    const auto installed = ESM4::buildNpcDynamicStatsSettings(inputs);
    EXPECT_EQ(installed.mLowLevelMaximum, 4);
    EXPECT_EQ(installed.mLowLevelHealthMultiplier, .4f);
    EXPECT_EQ(installed.mMagickaMultiplier, 1.5f);
    lowLevel.mData = 4.f;
    EXPECT_THROW(ESM4::buildNpcDynamicStatsSettings(inputs), std::invalid_argument);
    lowLevel.mData = std::int32_t{4};
    health.mData = std::numeric_limits<float>::quiet_NaN();
    EXPECT_THROW(ESM4::buildNpcDynamicStatsSettings(inputs), std::invalid_argument);
}

TEST(ESM4CombatSettings, NpcAttributeBonusesUseTypedDefaultsAndOverrides)
{
    const auto compiled = ESM4::buildNpcAutoStatsSettings({});
    EXPECT_EQ(compiled.mPrimaryAttributeBonus, 5);
    EXPECT_EQ(compiled.mSecondaryAttributeBonus, 5);
    ESM4::GameSetting first, second;
    first.mEditorId = "fAttributeClassPrimaryBonus";
    first.mData = 5.5f;
    second.mEditorId = "fAttributeClassSecondaryBonus";
    second.mData = -2.f;
    const std::array<const ESM4::GameSetting*, 2> inputs{&first, &second};
    const auto modified = ESM4::buildNpcAutoStatsSettings(inputs);
    EXPECT_EQ(modified.mPrimaryAttributeBonus, 5.5f);
    EXPECT_EQ(modified.mSecondaryAttributeBonus, -2);
    first.mData = std::int32_t{5};
    EXPECT_THROW(ESM4::buildNpcAutoStatsSettings(inputs), std::invalid_argument);
    first.mData = std::numeric_limits<float>::infinity();
    EXPECT_THROW(ESM4::buildNpcAutoStatsSettings(inputs), std::invalid_argument);
}

TEST(ESM4CombatSettings, CreatureScalingUsesVerifiedDefaultsAndTypedWinningOverrides)
{
    const auto compiled = ESM4::buildCreatureBaseStatsSettings({});
    EXPECT_EQ(compiled.mCombatMultiplier, 2);
    EXPECT_EQ(compiled.mMagicMultiplier, 2);
    EXPECT_EQ(compiled.mStealthMultiplier, 2);
    EXPECT_EQ(compiled.mDamageMultiplier, 1);
    ESM4::GameSetting setting;
    setting.mEditorId = "fCreatureCalcDamage";
    setting.mData = -1.25f;
    const std::array<const ESM4::GameSetting*, 1> inputs{&setting};
    EXPECT_EQ(ESM4::buildCreatureBaseStatsSettings(inputs).mDamageMultiplier, -1.25f);
    setting.mData = std::int32_t{2};
    EXPECT_THROW(ESM4::buildCreatureBaseStatsSettings(inputs), std::invalid_argument);
    setting.mData = std::numeric_limits<float>::quiet_NaN();
    EXPECT_THROW(ESM4::buildCreatureBaseStatsSettings(inputs), std::invalid_argument);
}

TEST(ESM4CombatSettings, CharacterGenerationClassUsesTypedWinningFullFormIdBits)
{
    EXPECT_EQ(ESM4::buildCharacterGenerationClassId({}), 143590u);
    ESM4::GameSetting setting{};
    setting.mEditorId = "iClassCharactergenClass";
    setting.mData = std::int32_t(-1);
    std::array<const ESM4::GameSetting*, 1> inputs{&setting};
    EXPECT_EQ(ESM4::buildCharacterGenerationClassId(inputs), 0xffffffffu);
    setting.mData = 143590.f;
    EXPECT_THROW(ESM4::buildCharacterGenerationClassId(inputs), std::invalid_argument);
    ESM4::GameSetting duplicate = setting;
    duplicate.mEditorId = "ICLASSCHARACTERGENCLASS";
    std::array<const ESM4::GameSetting*, 2> ambiguous{&setting, &duplicate};
    EXPECT_THROW(ESM4::buildCharacterGenerationClassId(ambiguous), std::invalid_argument);
}

TEST(ESM4CombatSettings, MeleeInputDelayRetainsSignedOverridesAndRejectsAmbiguousOrMalformedSettings)
{
    const auto defaults = ESM4::buildMeleeInputSettings({});
    EXPECT_FLOAT_EQ(defaults.mPowerAttackDelay, .3f);
    EXPECT_EQ(defaults.mMastery.mMinimumSkill, (std::array<std::int32_t, 4>{25, 50, 75, 100}));
    ESM4::GameSetting delay{};
    delay.mEditorId = "FPOWERATTACKDELAY";
    delay.mData = -.1f; // Original input oracle retains this finite signed override.
    std::array<const ESM4::GameSetting*, 1> settings{&delay};
    EXPECT_FLOAT_EQ(ESM4::buildMeleeInputSettings(settings).mPowerAttackDelay, -.1f);
    delay.mData = 0.f;
    EXPECT_FLOAT_EQ(ESM4::buildMeleeInputSettings(settings).mPowerAttackDelay, 0.f);
    delay.mData = std::int32_t{0};
    EXPECT_THROW(ESM4::buildMeleeInputSettings(settings), std::invalid_argument);
    for (const float value : {std::numeric_limits<float>::infinity(),
             -std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()})
    {
        delay.mData = value;
        EXPECT_THROW(ESM4::buildMeleeInputSettings(settings), std::invalid_argument);
    }
    delay.mData = .5f;
    auto duplicate = delay;
    duplicate.mEditorId = "fPowerAttackDelay";
    std::array<const ESM4::GameSetting*, 2> ambiguous{&delay, &duplicate};
    EXPECT_THROW(ESM4::buildMeleeInputSettings(ambiguous), std::invalid_argument);
    EXPECT_FLOAT_EQ(defaults.mPowerAttackDelay, .3f);
}

TEST(ESM4CombatSettings, PowerInputSpeechUsesInclusiveNativeWordAndUnclampedFiniteSetting)
{
    EXPECT_FLOAT_EQ(ESM4::buildMeleeInputSettings({}).mPowerAttackSpeechChance, .5f);
    EXPECT_TRUE(ESM4::powerAttackSpeechRoll(0, 0.f));
    EXPECT_FALSE(ESM4::powerAttackSpeechRoll(1, 0.f));
    EXPECT_TRUE(ESM4::powerAttackSpeechRoll(16383, .5f));
    EXPECT_FALSE(ESM4::powerAttackSpeechRoll(16384, .5f));
    EXPECT_TRUE(ESM4::powerAttackSpeechRoll(32767, 1.f));
    EXPECT_FALSE(ESM4::powerAttackSpeechRoll(0, -.5f));
    EXPECT_TRUE(ESM4::powerAttackSpeechRoll(32767, 1.5f));
    EXPECT_THROW(ESM4::powerAttackSpeechRoll(32768, 1.f), std::invalid_argument);
    ESM4::GameSetting chance{};
    chance.mEditorId = "FCOMBATSPEAKPOWERATTACKCHANCE";
    const std::array<const ESM4::GameSetting*, 1> settings{&chance};
    for (const float value : {-.5f, 0.f, .35f, .5f, 1.f, 1.5f})
    {
        chance.mData = value;
        EXPECT_FLOAT_EQ(ESM4::buildMeleeInputSettings(settings).mPowerAttackSpeechChance, value);
    }
    for (const float value : {std::numeric_limits<float>::infinity(),
             -std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()})
    {
        EXPECT_THROW(ESM4::powerAttackSpeechRoll(0, value), std::invalid_argument);
        chance.mData = value;
        EXPECT_THROW(ESM4::buildMeleeInputSettings(settings), std::invalid_argument);
    }
    chance.mData = std::int32_t{1};
    EXPECT_THROW(ESM4::buildMeleeInputSettings(settings), std::invalid_argument);
    chance.mData = .5f;
    auto duplicate = chance;
    duplicate.mEditorId = "fCombatSpeakPowerAttackChance";
    const std::array<const ESM4::GameSetting*, 2> ambiguous{&chance, &duplicate};
    EXPECT_THROW(ESM4::buildMeleeInputSettings(ambiguous), std::invalid_argument);
}

TEST(ESM4CombatSettings, NativeAirborneStartAndHeldPowerHaveDifferentMasteryGates)
{
    const auto settings = ESM4::buildMeleeInputSettings({});
    struct Expected
    {
        std::int32_t mSkill;
        bool mAirborneStart;
        bool mAirbornePower;
    };
    // Original5F48D0/56A300 prefix and65EB57 held-input observations. Grounded
    // eligibility here is only these arithmetic gates, not all attack eligibility.
    constexpr Expected cases[] = {{-1, false, false}, {0, false, false}, {24, false, false},
        {25, true, false}, {26, true, false}, {49, true, false}, {50, true, true}, {51, true, true},
        {100, true, true}};
    for (const auto& value : cases)
    {
        EXPECT_EQ(ESM4::airborneMeleeStartAllowed(value.mSkill, true, settings), value.mAirborneStart);
        EXPECT_EQ(ESM4::heldPowerAttackAllowed(value.mSkill, false, true, settings), value.mAirbornePower);
        EXPECT_TRUE(ESM4::airborneMeleeStartAllowed(value.mSkill, false, settings));
        EXPECT_TRUE(ESM4::heldPowerAttackAllowed(value.mSkill, false, false, settings));
        EXPECT_FALSE(ESM4::heldPowerAttackAllowed(value.mSkill, true, false, settings));
        EXPECT_FALSE(ESM4::heldPowerAttackAllowed(value.mSkill, true, true, settings));
    }
    const ESM4::MeleeInputSettings overrides{.5f, {{5, 10, 20, 30}}};
    EXPECT_FALSE(ESM4::airborneMeleeStartAllowed(4, true, overrides));
    EXPECT_TRUE(ESM4::airborneMeleeStartAllowed(5, true, overrides));
    EXPECT_FALSE(ESM4::heldPowerAttackAllowed(9, false, true, overrides));
    EXPECT_TRUE(ESM4::heldPowerAttackAllowed(10, false, true, overrides));
    auto malformed = settings;
    malformed.mMastery.mMinimumSkill = {25, 20, 75, 100};
    EXPECT_THROW(ESM4::airborneMeleeStartAllowed(100, false, malformed), std::invalid_argument);
    EXPECT_THROW(ESM4::heldPowerAttackAllowed(100, true, false, malformed), std::invalid_argument);
}

#include <bit>
#include <cmath>

TEST(ESM4CombatSettings, DropExtraOwnerThresholdUsesNativeAbsentInitializerAndStrictFloatOverrides)
{
    EXPECT_EQ(ESM4::buildDropExtraOwnerThreshold({}), 45.f);
    ESM4::GameSetting value{};
    value.mEditorId = "FVALUEOFITEMFORNOOWNERSHIP";
    const std::array<const ESM4::GameSetting*, 1> settings{&value};
    for (const float threshold : {-45.f, -0.f, 0.f, 12.25f, 45.f,
             std::numeric_limits<float>::denorm_min(), std::numeric_limits<float>::max()})
    {
        value.mData = threshold;
        EXPECT_EQ(std::bit_cast<std::uint32_t>(ESM4::buildDropExtraOwnerThreshold(settings)),
            std::bit_cast<std::uint32_t>(threshold));
    }
    for (const float invalid : {std::numeric_limits<float>::quiet_NaN(),
             std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity()})
    {
        value.mData = invalid;
        EXPECT_THROW(ESM4::buildDropExtraOwnerThreshold(settings), std::invalid_argument);
    }
    value.mData = std::int32_t{45};
    EXPECT_THROW(ESM4::buildDropExtraOwnerThreshold(settings), std::invalid_argument);
    value.mData = std::string("45");
    EXPECT_THROW(ESM4::buildDropExtraOwnerThreshold(settings), std::invalid_argument);
    value.mData = 45.f;
    auto duplicate = value;
    duplicate.mEditorId = "fValueofItemForNoOwnership";
    const std::array<const ESM4::GameSetting*, 2> ambiguous{&value, &duplicate};
    EXPECT_THROW(ESM4::buildDropExtraOwnerThreshold(ambiguous), std::invalid_argument);
    value.mEditorId = "fOtherNativeSetting";
    EXPECT_EQ(ESM4::buildDropExtraOwnerThreshold(settings), 45.f);
}

TEST(ESM4CombatSettings, FriendHitTimerPreservesFiniteOverridesAndRejectsMalformedWinningRecords)
{
    EXPECT_EQ(ESM4::buildFriendHitTimer({}), 10.f);
    ESM4::GameSetting value{};
    value.mEditorId = "FFRIENDHITTIMER";
    const std::array<const ESM4::GameSetting*, 1> settings{&value};
    for (const float threshold : {-10.f, -0.f, 0.f, 1.25f, 10.f,
             std::numeric_limits<float>::denorm_min(), std::numeric_limits<float>::max()})
    {
        value.mData = threshold;
        EXPECT_EQ(std::bit_cast<std::uint32_t>(ESM4::buildFriendHitTimer(settings)),
            std::bit_cast<std::uint32_t>(threshold));
    }
    for (const float invalid : {std::numeric_limits<float>::quiet_NaN(),
             std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity()})
    {
        value.mData = invalid;
        EXPECT_THROW(ESM4::buildFriendHitTimer(settings), std::invalid_argument);
    }
    value.mData = std::int32_t{10};
    EXPECT_THROW(ESM4::buildFriendHitTimer(settings), std::invalid_argument);
    value.mData = std::string("10");
    EXPECT_THROW(ESM4::buildFriendHitTimer(settings), std::invalid_argument);
    value.mData = 10.f;
    auto duplicate = value;
    duplicate.mEditorId = "fFriendHitTimer";
    const std::array<const ESM4::GameSetting*, 2> ambiguous{&value, &duplicate};
    EXPECT_THROW(ESM4::buildFriendHitTimer(ambiguous), std::invalid_argument);
}

TEST(ESM4CombatSettings, CombatSpellPowerSeparatesCompiledDefaultsFromWinningFloatRecords)
{
    const auto compiled = ESM4::buildCombatSpellPowerSettings({});
    EXPECT_EQ(compiled.mFatigueBase, 0.f);
    EXPECT_EQ(compiled.mFatigueMultiplier, .25f);
    EXPECT_EQ(compiled.mArmorPenaltyMinimum, .05f);
    EXPECT_EQ(compiled.mArmorPenaltyMaximum, .3f);
    EXPECT_EQ(compiled.mJourneymanMinimum, 50);
    std::array<ESM4::GameSetting, 5> records{};
    const std::array names{"FMAGICFATIGUEDRAINBASE", "fMagicFatigueDrainMult", "fMagicArmorPenaltyMin",
        "fMagicArmorPenaltyMax", "iSkillJourneymanMin"};
    std::array<const ESM4::GameSetting*, 5> settings;
    for (unsigned i = 0; i < records.size(); ++i)
    {
        records[i].mEditorId = names[i];
        settings[i] = &records[i];
    }
    records[0].mData = 1.f; records[1].mData = 0.f;
    records[2].mData = -.1f; records[3].mData = .4f; records[4].mData = std::int32_t{-10};
    const auto loaded = ESM4::buildCombatSpellPowerSettings(settings);
    EXPECT_EQ(loaded.mFatigueBase, 1.f);
    EXPECT_EQ(loaded.mFatigueMultiplier, 0.f);
    EXPECT_EQ(loaded.mArmorPenaltyMinimum, -.1f);
    EXPECT_EQ(loaded.mArmorPenaltyMaximum, .4f);
    EXPECT_EQ(loaded.mJourneymanMinimum, -10); // Raw threshold query; no unrelated rank ordering.
    EXPECT_EQ(compiled.mFatigueBase, 0.f);
}

TEST(ESM4CombatSettings, CombatSpellPowerRejectsAmbiguousMistypedAndNonfiniteWinningInputs)
{
    ESM4::GameSetting setting{};
    std::array<const ESM4::GameSetting*, 1> settings{&setting};
    for (const auto* name : {"fMagicFatigueDrainBase", "fMagicFatigueDrainMult",
             "fMagicArmorPenaltyMin", "fMagicArmorPenaltyMax"})
    {
        SCOPED_TRACE(name);
        setting.mEditorId = name; setting.mData = std::int32_t{1};
        EXPECT_THROW(ESM4::buildCombatSpellPowerSettings(settings), std::invalid_argument);
        for (const auto value : {std::numeric_limits<float>::quiet_NaN(),
                 std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity()})
        {
            setting.mData = value;
            EXPECT_THROW(ESM4::buildCombatSpellPowerSettings(settings), std::invalid_argument);
        }
    }
    setting.mEditorId = "iSkillJourneymanMin"; setting.mData = 50.f;
    EXPECT_THROW(ESM4::buildCombatSpellPowerSettings(settings), std::invalid_argument);
    setting.mEditorId = "fMagicFatigueDrainBase"; setting.mData = 1.f;
    auto duplicate = setting; duplicate.mEditorId = "FMAGICFATIGUEDRAINBASE";
    const std::array<const ESM4::GameSetting*, 2> ambiguous{&setting, &duplicate};
    EXPECT_THROW(ESM4::buildCombatSpellPowerSettings(ambiguous), std::invalid_argument);
    const std::array<const ESM4::GameSetting*, 1> missing{nullptr};
    EXPECT_THROW(ESM4::buildCombatSpellPowerSettings(missing), std::invalid_argument);
    setting.mEditorId.clear();
    EXPECT_THROW(ESM4::buildCombatSpellPowerSettings(settings), std::invalid_argument);
    setting.mEditorId = "unrelatedSetting"; setting.mData = std::string("ignored");
    EXPECT_EQ(ESM4::buildCombatSpellPowerSettings(settings).mFatigueBase, 0.f);
}

TEST(ESM4CombatSettings, SidePowerAdmissionUsesBaseMasteryAndPureLocalStrafe)
{
    const auto mastery = ESM4::buildCombatMasterySettings({});
    for (const float strafe : {-1.f, -.35f, .35f, 1.f})
    {
        EXPECT_FALSE(ESM4::sidePowerAttackDirection(49, strafe, 0, mastery));
        EXPECT_EQ(ESM4::sidePowerAttackDirection(50, strafe, 0, mastery),
            strafe < 0 ? ESM4::PowerAttackDirection::Left : ESM4::PowerAttackDirection::Right);
        for (const float forward : {-1.f, -.35f, .35f, 1.f})
            EXPECT_FALSE(ESM4::sidePowerAttackDirection(100, strafe, forward, mastery));
    }
    EXPECT_FALSE(ESM4::sidePowerAttackDirection(100, 0, 0, mastery));
    const ESM4::CombatMasterySettings custom{{10, 30, 60, 90}};
    EXPECT_FALSE(ESM4::sidePowerAttackDirection(29, 1, 0, custom));
    EXPECT_EQ(ESM4::sidePowerAttackDirection(30, 1, 0, custom), ESM4::PowerAttackDirection::Right);
    EXPECT_THROW(ESM4::sidePowerAttackDirection(100, std::numeric_limits<float>::quiet_NaN(), 0, mastery),
        std::invalid_argument);
    EXPECT_THROW(ESM4::sidePowerAttackDirection(100, 1, std::numeric_limits<float>::infinity(), mastery),
        std::invalid_argument);
}

TEST(ESM4CombatSettings, PhysicalMasteryForceUsesWinningDeathForceCurve)
{
    EXPECT_NEAR(ESM4::masteryPhysicalKnockdownForce(ESM4::buildMasteryKnockdownForceSettings({})), 85.f, .001f);
    ESM4::GameSetting maximum{}; maximum.mEditorId = "fDeathForceForceMax"; maximum.mData = 120.f;
    ESM4::GameSetting damage{}; damage.mEditorId = "fDeathForceDamageMax"; damage.mData = 100.f;
    std::array<const ESM4::GameSetting*, 2> settings{&maximum, &damage};
    EXPECT_NEAR(ESM4::masteryPhysicalKnockdownForce(ESM4::buildMasteryKnockdownForceSettings(settings)), 77.5f, .001f);
    damage.mData = 0.f;
    EXPECT_THROW(ESM4::buildMasteryKnockdownForceSettings(settings), std::invalid_argument);
}

TEST(ESM4CombatSettings, WinningNameViewsPreserveUnrelatedRecordsAndObserveChangesBetweenCalls)
{
    std::vector<ESM4::GameSetting> records(258);
    std::vector<const ESM4::GameSetting*> settings;
    std::vector<std::string> names;
    for (std::size_t i = 0; i < records.size(); ++i)
    {
        auto& record = records[i];
        record.mEditorId = "sUnrelatedSettingWithALongMixedCaseName" + std::to_string(i);
        record.mData = std::string("unrelated display text");
        settings.push_back(&record);
    }
    records.back().mEditorId = "FFRIENDhitTIMER";
    records.back().mData = 17.5f;
    for (const auto& record : records) names.push_back(record.mEditorId);
    EXPECT_EQ(ESM4::buildFriendHitTimer(settings), 17.5f);
    for (std::size_t i = 0; i < records.size(); ++i) EXPECT_EQ(records[i].mEditorId, names[i]);
    records.back().mData = -3.f;
    EXPECT_EQ(ESM4::buildFriendHitTimer(settings), -3.f);
    records.back().mData = std::int32_t{3};
    EXPECT_THROW(ESM4::buildFriendHitTimer(settings), std::invalid_argument);
    records.back().mEditorId = "sRenamedUnrelatedSetting";
    records.back().mData = std::string("not a numeric setting");
    EXPECT_EQ(ESM4::buildFriendHitTimer(settings), 10.f);
    records[1].mEditorId = records[0].mEditorId;
    // Ambiguity in an unrelated record must still reject the whole input.
    EXPECT_THROW(ESM4::buildFriendHitTimer(settings), std::invalid_argument);
}

TEST(ESM4CombatSettings, WinningNameViewsRetainAsciiOnlyFoldingAndFirstInvalidInput)
{
    ESM4::GameSetting first{}, second{}, timer{};
    first.mEditorId = std::string("sUnrelated") + char(0xc4);
    second.mEditorId = std::string("sUnrelated") + char(0xe4);
    first.mData = second.mData = std::string("text");
    timer.mEditorId = "fFriendHitTimer"; timer.mData = 12.f;
    std::array<const ESM4::GameSetting*, 3> settings{&first, &second, &timer};
    EXPECT_EQ(ESM4::buildFriendHitTimer(settings), 12.f);
    second.mEditorId = first.mEditorId;
    settings[2] = nullptr;
    try
    {
        (void)ESM4::buildFriendHitTimer(settings);
        FAIL() << "Expected the earlier duplicate to reject before the null record";
    }
    catch (const std::invalid_argument& error)
    {
        EXPECT_EQ(std::string(error.what()), "ambiguous winning native setting: " + second.mEditorId);
    }
}

TEST(ESM4CombatSettings, DiseaseTransferUsesNativeDefaultsAndTypedWinningOverrides)
{
    const auto defaults = ESM4::buildDiseaseTransferSettings({});
    EXPECT_EQ(defaults.mBase, 0); EXPECT_EQ(defaults.mMultiplier, .25f);
    ESM4::GameSetting base{}, multiplier{};
    base.mEditorId = "fMagicDiseaseTransferBase"; base.mData = 10.f;
    multiplier.mEditorId = "fMagicDiseaseTransferMult"; multiplier.mData = .5f;
    const std::array<const ESM4::GameSetting*, 2> settings{&base, &multiplier};
    const auto overridden = ESM4::buildDiseaseTransferSettings(settings);
    EXPECT_EQ(overridden.mBase, 10); EXPECT_EQ(overridden.mMultiplier, .5f);
    base.mData = std::int32_t{10};
    EXPECT_THROW(ESM4::buildDiseaseTransferSettings(settings), std::invalid_argument);
}

TEST(ESM4CombatSettings, MagicProjectileSpeedAndRangeRequireUnambiguousPositiveWinners)
{
    const auto defaults = ESM4::magicProjectileSettings({});
    EXPECT_FLOAT_EQ(defaults.mBaseSpeed, 1000.f);
    EXPECT_FLOAT_EQ(defaults.mMaximumDistance, 10000.f);
    ESM4::GameSetting speed{}, range{};
    speed.mEditorId = "fMagicProjectileBaseSpeed";
    range.mEditorId = "fMagicProjectileMaxDistance";
    speed.mData = 800.f;
    range.mData = 9000.f;
    const std::array winners{ &range, &speed };
    const auto overridden = ESM4::magicProjectileSettings(winners);
    EXPECT_FLOAT_EQ(overridden.mBaseSpeed, 800.f);
    EXPECT_FLOAT_EQ(overridden.mMaximumDistance, 9000.f);
    EXPECT_THROW(ESM4::magicProjectileSettings(std::array{ &speed, &speed }), std::invalid_argument);
    speed.mData = 0.f;
    EXPECT_THROW(ESM4::magicProjectileSettings(winners), std::invalid_argument);
    speed.mData = 800;
    EXPECT_THROW(ESM4::magicProjectileSettings(winners), std::invalid_argument);
}

TEST(ESM4CombatSettings, RestorationProfileRejectsDifferentEffectDefinitions)
{
    ESM4::EffectSettingData data;
    data.mFlags = 0x01000870;
    data.mSchool = 5;
    data.mResistanceActorValue = -1;
    data.mAssociatedData = 8;
    const auto matches = [&] {
        return ESM4::EffectProfile::matchesRestoration(data, ESM4::EffectProfile::RestoreResource, 8);
    };
    ASSERT_TRUE(matches());
    for (unsigned bit = 0; bit < 32; ++bit)
    {
        data.mFlags ^= 1u << bit;
        EXPECT_FALSE(matches());
        data.mFlags ^= 1u << bit;
    }
    data.mAssociatedData = 9;
    EXPECT_FALSE(matches());
    data.mAssociatedData = 8;
    data.mSchool = 2;
    EXPECT_FALSE(matches());
    data.mSchool = 5;
    data.mResistanceActorValue = 64;
    EXPECT_FALSE(matches());
    data.mResistanceActorValue = -1;
    data.mAssociatedForm = ESM::FormKey::content("mod.esp", 8);
    EXPECT_FALSE(matches());
}
