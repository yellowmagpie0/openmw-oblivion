#include <games/oblivion/rules/fall.hpp>
#include <games/oblivion/rules/movementdefaults.hpp>
#include <games/oblivion/world/classprojection.hpp>
#include <components/esm4/effectprofiles.hpp>
#include <gtest/gtest.h>

#include <set>

#include <components/esm4/loadbsgn.hpp>
#include <components/esm4/loadclas.hpp>
#include <components/esm4/loadrace.hpp>
#include <games/oblivion/rules/playermechanics.hpp>
#include <games/oblivion/rules/skilltraining.hpp>
#include <limits>

namespace
{
    ESM4::Race makeRace()
    {
        ESM4::Race race;
        race.mAttribMale = { 40, 40, 30, 30, 40, 40, 50, 50 };
        race.mAttribFemale = { 30, 50, 40, 40, 40, 30, 50, 50 };
        race.mSkillBonus[ESM4::Race::Skill_Blade] = 10;
        return race;
    }

    ESM4::Class makeClass()
    {
        ESM4::Class value;
        value.mData.mFavoredAttributes = { 0, 5 };
        value.mData.mSpecialization = 0;
        value.mData.mMajorSkills = { 0x0c, 0x0d, 0x0e, 0x0f, 0x10, 0x11, 0x12 };
        return value;
    }
}

TEST(ESM4PlayerMechanics, BuildsOfficialStartingStats)
{
    ESM4::BirthSign warrior;
    warrior.mEditorId = "Warrior";
    const ESM4::PlayerCharacterStats stats = ESM4::buildPlayerCharacterStats(makeRace(), makeClass(), &warrior, false);
    EXPECT_FLOAT_EQ(stats.mAttributes[0], 55.f);
    EXPECT_FLOAT_EQ(stats.mAttributes[5], 55.f);
    EXPECT_FLOAT_EQ(stats.mSkills[2], 40.f); // 5 base + 10 race + 5 specialization + 20 major
    EXPECT_FLOAT_EQ(stats.mHealth, 110.f);
    EXPECT_FLOAT_EQ(stats.mMagicka, 80.f);
    EXPECT_FLOAT_EQ(stats.mFatigue, 170.f);
    EXPECT_FLOAT_EQ(stats.mCapacity, 275.f);
    EXPECT_FLOAT_EQ(stats.mBreathTime, 20.5f);
}

TEST(ESM4PlayerMechanics, AppliesSexAndBirthsignMagic)
{
    ESM4::BirthSign atronach;
    atronach.mEditorId = "Atronach";
    const ESM4::PlayerCharacterStats stats = ESM4::buildPlayerCharacterStats(makeRace(), makeClass(), &atronach, true);
    EXPECT_FLOAT_EQ(stats.mAttributes[0], 35.f);
    EXPECT_FLOAT_EQ(stats.mAttributes[5], 35.f);
    EXPECT_FLOAT_EQ(stats.mHealth, 70.f);
    EXPECT_FLOAT_EQ(stats.mMagicka, 250.f);
    EXPECT_TRUE(stats.mStuntedMagicka);
}

TEST(ESM4PlayerMechanics, MovementFormulaBoundariesAndMonotonicity)
{
    EXPECT_FLOAT_EQ(ESM4::playerWalkSpeed(0.f, 0.f, 200.f, false), 90.f);
    EXPECT_FLOAT_EQ(ESM4::playerWalkSpeed(100.f, 0.f, 200.f, false), 130.f);
    EXPECT_FLOAT_EQ(ESM4::playerRunSpeed(50.f, 0.f, 200.f), 330.f);
    EXPECT_FLOAT_EQ(ESM4::playerWalkSpeed(50.f, 200.f, 200.f, true), 39.6f);
    EXPECT_FLOAT_EQ(ESM4::playerWalkSpeed(50.f, 201.f, 200.f, false), 0.f);
    EXPECT_FLOAT_EQ(ESM4::playerRunSpeed(50.f, 201.f, 200.f), 0.f);
    EXPECT_FLOAT_EQ(ESM4::playerJumpHeight(50.f, 201.f, 200.f), 0.f);
    EXPECT_GT(ESM4::playerJumpVelocity(5.f, 4.f, 225.f), 0.f);
    EXPECT_FLOAT_EQ(ESM4::playerJumpVelocity(50.f, 201.f, 200.f), 0.f);
    for (int encumbrance = 0; encumbrance < 200; ++encumbrance)
    {
        EXPECT_GE(ESM4::playerWalkSpeed(50.f, encumbrance, 200.f, false),
            ESM4::playerWalkSpeed(50.f, encumbrance + 1.f, 200.f, false));
        EXPECT_GE(ESM4::playerJumpHeight(50.f, encumbrance, 200.f),
            ESM4::playerJumpHeight(50.f, encumbrance + 1.f, 200.f));
    }
    EXPECT_FLOAT_EQ(ESM4::playerRunFatigueCost(2.f), 16.f);
    EXPECT_FLOAT_EQ(ESM4::playerJumpFatigueCost(), 30.f);
    EXPECT_FLOAT_EQ(ESM4::playerFatigueRecovery(2.f), 20.f);
}

TEST(ESM4PlayerMechanics, FallDamageAllowsOrdinaryJumpsAndScalesLongDrops)
{
    const ESM4::FallSettings settings{ .mTimeMult = 80.f };
    EXPECT_EQ(ESM4::fallDamage(0.f, 0.f, settings), 0.f);
    EXPECT_EQ(ESM4::fallDamage(ESM4::playerJumpHeight(100.f, 0.f, 200.f), 0.f, settings), 0.f);
    EXPECT_EQ(ESM4::fallDamage(400.f, 0.f, settings), 0.f);
    EXPECT_GT(ESM4::fallDamage(450.f, 0.f, settings), 0.f);
    const float drop = ESM4::fallDamage(1200.f, 25.f, settings);
    EXPECT_NEAR(drop, 80.f, 1.f);
    EXPECT_NEAR(ESM4::fallDamage(1200.f, 25.f, {}), drop / 4.f, .01f);
    EXPECT_LT(ESM4::fallDamage(1200.f, 100.f, settings), drop);
    EXPECT_EQ(ESM4::fallDamage(1200.f, 150.f, settings), 0.f);
    EXPECT_GT(ESM4::fallDamage(2000.f, 25.f, settings), drop);
}

TEST(ESM4PlayerMechanics, MapsExactlyTheTwentyOneNativeSkills)
{
    std::set<std::string_view> names;
    for (std::uint32_t nativeSkill = ESM4::Race::Skill_Armorer;
         nativeSkill <= ESM4::Race::Skill_Speechcraft; ++nativeSkill)
    {
        const int index = ESM4::playerSkillIndex(nativeSkill);
        ASSERT_GE(index, 0);
        EXPECT_EQ(index, static_cast<int>(nativeSkill - ESM4::Race::Skill_Armorer));
        EXPECT_FALSE(ESM4::playerSkillName(index).empty());
        names.insert(ESM4::playerSkillName(index));
    }
    EXPECT_EQ(names.size(), 21u);
    EXPECT_EQ(ESM4::playerSkillIndex(ESM4::Race::Skill_Armorer - 1), -1);
    EXPECT_EQ(ESM4::playerSkillIndex(ESM4::Race::Skill_Speechcraft + 1), -1);
    EXPECT_TRUE(ESM4::playerSkillName(21).empty());
}

TEST(ESM4PlayerMechanics, SkillExperienceRequirementsMatchOriginalInstructionsAndPositiveSubunitCache)
{
    struct Case { int mBase; bool mMajor, mSpecialized; float mFactor, mExponent, mExpected; };
    const Case cases[] = {
#include "skill_training_threshold_expected.inc"
    };
    for (const auto& test : cases)
    {
        SCOPED_TRACE(test.mBase);
        ESM4::SkillTrainingSettings settings;
        settings.mFactor = test.mFactor;
        settings.mExponent = test.mExponent;
        EXPECT_NEAR(ESM4::skillExperienceRequirement(test.mBase, test.mMajor, test.mSpecialized, settings),
            test.mExpected, std::max(1e-5f, test.mExpected * 2e-6f));
    }
}

TEST(ESM4PlayerMechanics, ScriptedTrainingMatchesOriginalLevelAndExperienceLoopWithoutSkill100Cap)
{
    struct Case { int mBase; float mExperience; int mCount; bool mMajor; int mAfter; float mRemaining; };
    const Case cases[] = {
#include "scripted_skill_training_expected.inc"
    };
    ESM4::SkillTrainingSettings settings;
    settings.mExponent = 0;
    settings.mMajorMultiplier = settings.mMinorMultiplier = 100;
    settings.mSpecializationMultiplier = 1;
    for (const auto& test : cases)
    {
        SCOPED_TRACE(test.mBase);
        const auto result = ESM4::trainScriptedSkill(test.mBase, test.mExperience, test.mCount,
            test.mMajor, false, settings);
        EXPECT_EQ(result.mBase, test.mAfter);
        EXPECT_FLOAT_EQ(result.mExperience, test.mRemaining);
    }
    settings.mFactor = .35f; settings.mExponent = 1.5f;
    settings.mMinorMultiplier = 1.25f;
    const auto result = ESM4::trainScriptedSkill(20, 30, 5, false, false, settings);
    EXPECT_EQ(result.mBase, 25);
    EXPECT_EQ(result.mExperience, 0);
    EXPECT_THROW(ESM4::trainScriptedSkill(20, 0, -1, false, false, settings), std::invalid_argument);
    EXPECT_THROW(ESM4::trainScriptedSkill(std::numeric_limits<int>::max(), 0, 1, false, false, settings),
        std::invalid_argument);
    EXPECT_THROW(ESM4::trainScriptedSkill(20, std::numeric_limits<float>::quiet_NaN(), 1,
        false, false, settings), std::invalid_argument);
}

TEST(ESM4PlayerMechanics, SkillBookAwardPreservesPartialExperienceAndDoesNotExhaustAtCap)
{
    const auto reward = ESM4::trainBookSkill(37, .6f);
    EXPECT_EQ(reward.mBase, 38);
    EXPECT_NEAR(reward.mExperience, .6f, .001f);
    const auto cap = ESM4::trainBookSkill(100, .6f);
    EXPECT_EQ(cap.mBase, 100);
    EXPECT_NEAR(cap.mExperience, .6f, .001f);
    EXPECT_EQ(ESM4::trainBookSkill(99, .6f).mBase, 100);
    EXPECT_THROW(ESM4::trainBookSkill(-1, 0.f), std::invalid_argument);
    EXPECT_THROW(ESM4::trainBookSkill(35, -1.f), std::invalid_argument);
    EXPECT_THROW(ESM4::trainBookSkill(35, std::numeric_limits<float>::quiet_NaN()), std::invalid_argument);
}

TEST(ESM4PlayerMechanics, BirthSignBonusesAffectOnlyTheirAuthoredStats)
{
    const auto baseline = ESM4::buildPlayerCharacterStats(makeRace(), makeClass(), nullptr, false);
    const auto check = [&](const char* id, float magicka, std::initializer_list<unsigned> attributes, float bonus) {
        SCOPED_TRACE(id);
        ESM4::BirthSign sign;
        sign.mEditorId = id;
        const auto actual = ESM4::buildPlayerCharacterStats(makeRace(), makeClass(), &sign, false);
        auto expected = baseline.mAttributes;
        for (auto index : attributes)
            expected.at(index) += bonus;
        EXPECT_EQ(actual.mAttributes, expected);
        EXPECT_FLOAT_EQ(actual.mMagicka, baseline.mMagicka + magicka);
        EXPECT_EQ(actual.mSkills, baseline.mSkills);
        EXPECT_FLOAT_EQ(actual.mHealth, expected[5] * 2);
        EXPECT_FLOAT_EQ(actual.mFatigue, expected[0] + expected[2] + expected[3] + expected[5]);
    };
    check("BirthSignSteed", 0, { 4 }, 20);
    check("thief", 0, { 3, 4, 7 }, 10);
    check("Lady", 0, { 2, 5 }, 10);
    check("mage", 50, {}, 0);
    check("apprentice", 100, {}, 0);
}

TEST(ESM4PlayerMechanics, ProjectsSevenMajorsWithoutReadingSpareMinorSkills)
{
    ESM::Class projected;
    MWWorld::visitOblivionMajors(projected.mData.mSkills, [](std::size_t i, ESM::RefId& id) {
        id = ESM::RefId::stringRefId("skill" + std::to_string(i));
    });
    for (unsigned i = 0; i < 5; ++i)
    {
        EXPECT_EQ(projected.mData.mSkills[i][1], ESM::RefId::stringRefId("skill" + std::to_string(i)));
        if (i < 2)
            EXPECT_EQ(projected.mData.mSkills[i][0], ESM::RefId::stringRefId("skill" + std::to_string(i + 5)));
        else
            EXPECT_TRUE(projected.mData.mSkills[i][0].empty());
    }
}

TEST(ESM4PlayerMechanics, ItemProfilesIgnorePaddingOnly)
{
    EXPECT_EQ(ESM4::EffectProfile::itemFlags(0xabcdef01u), ESM4::EffectProfile::ManualValue);
    EXPECT_EQ(ESM4::EffectProfile::itemFlags(0xffff0003u), ESM4::EffectProfile::ManualFood);
    EXPECT_NE(ESM4::EffectProfile::itemFlags(0x83u), ESM4::EffectProfile::ManualFood);
}

TEST(ESM4Movement, StrengthEnduranceAndLoadUseSeparateScales)
{
    EXPECT_FLOAT_EQ(ESM4::Movement::carryingCapacity(40.f), 200.f);
    EXPECT_FLOAT_EQ(ESM4::Movement::breathSeconds(40.f), 16.f);
    EXPECT_FLOAT_EQ(ESM4::Movement::breathSeconds(0.f), 4.f);
    EXPECT_FLOAT_EQ(ESM4::playerRunSpeed(150.f, 200.f, 200.f), 234.f);
    EXPECT_FLOAT_EQ(ESM4::playerJumpHeight(101.f, 100.f, 200.f), 131.2f);
    EXPECT_FLOAT_EQ(ESM4::playerRunFatigueCost(-1.f), 0.f);
    EXPECT_FLOAT_EQ(ESM4::playerFatigueRecovery(2.5f), 25.f);
}
