#include <games/oblivion/rules/crafting.hpp>

#include <components/esm3/loadmgef.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <components/esm4/effectprofiles.hpp>

#include <gtest/gtest.h>

#include <limits>

namespace
{
    using namespace ESM4;
    const IngredientEffect sDamage{ ESM::fourCC("DGHE"), AV::Health,
        EffectProfile::StaticActorValue | EffectProfile::Hostile, 12.f };
    const IngredientEffect sHeal{ ESM::fourCC("REHE"), AV::Health, EffectProfile::StaticActorValue, 10.f };
    const IngredientEffect sFortify{ ESM::fourCC("FOAT"), AV::Strength, 0x100000, 0.6f };

    struct AlchemyMix : testing::Test
    {
        AlchemyBench mBench{ 5, 50, { 25, 50, 75, 100 }, { 10, 0, 0, 0 } };
        std::array<AlchemyIngredient, 2> mIngredients{ {
            { ESM::RefId::stringRefId("a"), 0.5f, { sDamage, sHeal, sFortify } },
            { ESM::RefId::stringRefId("b"), 1.5f, { sDamage, sHeal, sFortify } },
        } };
    };

    TEST_F(AlchemyMix, WortcraftUsesAlchemyAndTheFirstEffectCostWithoutTools)
    {
        // Compare the Active Effects totals of a single dose at each skill.
        const auto check = [&](float skill, unsigned personality, unsigned resist, unsigned fire, unsigned light) {
            mBench.mSkill = skill;
            const auto inspect = [&](IngredientEffect first, unsigned amount) {
                const auto effect = wortcraftEffect(mBench, first);
                ASSERT_TRUE(effect);
                EXPECT_EQ(effect->mId, first.mCode);
                EXPECT_EQ(effect->mActorValue, first.mActorValue);
                EXPECT_EQ(effect->mMagnitude, amount);
                EXPECT_EQ(effect->mRange, SpellEffect::Self);
                EXPECT_EQ(effect->mArea, 0);
                EXPECT_GT(effect->mDuration, 0);
            };
            inspect({ ESM::fourCC("FOAT"), AV::Personality, 0x101c72, .6f }, personality);
            inspect({ ESM::fourCC("RSDI"), AV::ResistDisease, 0x100187a, .5f }, resist);
            inspect({ ESM::fourCC("FIDG"), AV::Health, 0x21001c75, 7.5f }, fire);
            inspect({ ESM::fourCC("LGHT"), AV::Health, 0x80001872, .051f }, light);
        };
        check(5, 2, 2, 1, 6);
        mBench.mQuality.fill(0);
        check(25, 4, 4, 1, 11);
        mBench.mQuality.fill(100);
        check(100, 7, 8, 2, 21);
    }

    TEST_F(AlchemyMix, WortcraftRoundsDurationAndMagnitudeIndependently)
    {
        const IngredientEffect restore{ ESM::fourCC("REAT"), AV::Intelligence, 0x100870, 38.f };
        const IngredientEffect eye{ ESM::fourCC("NEYE"), AV::NightEyeBonus, 0x1001912, 22.f };
        const auto novice = wortcraftEffect(mBench, restore);
        ASSERT_TRUE(novice);
        EXPECT_EQ(novice->mMagnitude, 0);
        EXPECT_EQ(novice->mDuration, 1);
        ASSERT_TRUE(wortcraftEffect(mBench, eye));
        EXPECT_EQ(wortcraftEffect(mBench, eye)->mDuration, 0);
        mBench.mSkill = 100;
        const auto master = wortcraftEffect(mBench, eye);
        ASSERT_TRUE(master);
        EXPECT_EQ(master->mMagnitude, 0);
        EXPECT_EQ(master->mDuration, 9);
        mBench.mCostScale = 0;
        EXPECT_FALSE(wortcraftEffect(mBench, restore));
        mBench.mCostScale = std::numeric_limits<float>::quiet_NaN();
        EXPECT_FALSE(wortcraftEffect(mBench, eye));
    }

    TEST_F(AlchemyMix, TutorialCalibrationAndPrerequisites)
    {
        const auto result = mixIngredients(mBench, mIngredients);
        ASSERT_EQ(result.mEffects.size(), 1);
        EXPECT_TRUE(result.mPoison);
        EXPECT_EQ(result.mEffects[0].mId, sDamage.mCode);
        EXPECT_EQ(result.mEffects[0].mMagnitude, 1);
        EXPECT_EQ(result.mEffects[0].mDuration, 5);
        EXPECT_EQ(result.mValue, 3);
        EXPECT_FLOAT_EQ(result.mWeight, 1.f);
        mBench.mQuality[0] = 0;
        EXPECT_TRUE(mixIngredients(mBench, mIngredients).mEffects.empty());
        mBench.mQuality[0] = 10;
        mIngredients[1].mId = mIngredients[0].mId;
        EXPECT_TRUE(mixIngredients(mBench, mIngredients).mEffects.empty());
    }

    TEST_F(AlchemyMix, KnowledgeAndActorValueDetermineMatches)
    {
        mBench.mSkill = 25;
        auto result = mixIngredients(mBench, mIngredients);
        ASSERT_EQ(result.mEffects.size(), 2);
        EXPECT_FALSE(result.mPoison);
        EXPECT_EQ(result.mPrimary, 1);
        mBench.mSkill = 50;
        ASSERT_EQ(mixIngredients(mBench, mIngredients).mEffects.size(), 3);
        mIngredients[0].mEffects.back().mActorValue = AV::Intelligence;
        EXPECT_EQ(mixIngredients(mBench, mIngredients).mEffects.size(), 2);
        mIngredients[1].mEffects = { sFortify };
        mIngredients[0].mEffects.push_back(sDamage);
        mBench.mSkill = 75;
        EXPECT_TRUE(mixIngredients(mBench, mIngredients).mEffects.empty());
    }

    TEST_F(AlchemyMix, MasterUsesOnlyTheFirstEffectFromOneIngredient)
    {
        const auto single = std::span(mIngredients).first(1);
        mBench.mSkill = 99;
        EXPECT_TRUE(mixIngredients(mBench, single).mEffects.empty());
        mBench.mSkill = 100;
        EXPECT_EQ(mixIngredients(mBench, single).mEffects.size(), 1);
        mIngredients[0].mEffects[0].mCode = ESM::fourCC("SEFF");
        EXPECT_TRUE(mixIngredients(mBench, single).mEffects.empty());
    }

    TEST_F(AlchemyMix, RestoresFatigueWithTheSameStrengthInThePreviewAndBottle)
    {
        // Restore Fatigue from fruit in the installed game at Luck 50,
        // with a novice or master mortar and no other tools.
        for (auto& item : mIngredients)
            item.mEffects = { { ESM::fourCC("REFA"), AV::Fatigue, EffectProfile::StaticActorValue, 2.f } };
        struct Sample
        {
            int mSkill;
            int mQuality;
            unsigned mPoints;
            unsigned mSeconds;
        };
        for (const auto& sample : {
                 Sample{ 5, 10, 3, 11 }, Sample{ 25, 10, 5, 19 }, Sample{ 50, 10, 6, 25 },
                 Sample{ 75, 10, 7, 30 }, Sample{ 100, 10, 8, 34 },
                 Sample{ 5, 100, 5, 20 }, Sample{ 25, 100, 6, 25 }, Sample{ 50, 100, 7, 29 },
                 Sample{ 75, 100, 8, 33 }, Sample{ 100, 100, 9, 37 },
             })
        {
            SCOPED_TRACE(testing::Message() << sample.mSkill << " with mortar " << sample.mQuality);
            mBench.mSkill = sample.mSkill;
            mBench.mQuality[0] = sample.mQuality;
            const auto result = mixIngredients(mBench, mIngredients);
            ASSERT_EQ(result.mEffects.size(), 1);
            EXPECT_EQ(result.mEffects.front().mMagnitude, sample.mPoints);
            EXPECT_EQ(result.mEffects.front().mDuration, sample.mSeconds);
            const auto effects = readCraftedEffects(storeCraftedEffects(result.mEffects));
            ASSERT_EQ(effects.size(), 1);
            EXPECT_EQ(effects.front().mMagnitude, sample.mPoints);
            EXPECT_EQ(effects.front().mDuration, sample.mSeconds);
            if (sample.mSkill == 100 && sample.mQuality == 10)
            {
                EXPECT_EQ(result.mValue, 46);
            }
        }
    }

    TEST_F(AlchemyMix, ExtraToolsAffectTheRightEffects)
    {
        mBench.mSkill = 60;
        const auto basic = mixIngredients(mBench, mIngredients);
        mBench.mQuality = { 10, 100, 50, 100 };
        const auto improved = mixIngredients(mBench, mIngredients);
        ASSERT_EQ(improved.mEffects.size(), 3);
        ASSERT_EQ(basic.mEffects.size(), 3);
        EXPECT_LT(improved.mEffects[0].mDuration, basic.mEffects[0].mDuration);
        EXPECT_GT(improved.mEffects[1].mDuration, basic.mEffects[1].mDuration);
        mIngredients[0].mEffects[0].mFlags |= EffectProfile::NoMagnitude | EffectProfile::NoDuration;
        EXPECT_EQ(mixIngredients(mBench, mIngredients).mEffects[0].mDuration, 0);
        EXPECT_EQ(mixIngredients(mBench, mIngredients).mEffects[0].mMagnitude, 0);
    }

    TEST_F(AlchemyMix, MixedPotionAndPurePoisonUseDifferentApparatusBonuses)
    {
        // Observed with Apple and Pear in the original game. Allow one
        // unit for rounding the interpolated apparatus bonus.
        mBench.mSkill = 100;
        for (auto& item : mIngredients)
            item.mEffects = { { ESM::fourCC("REFA"), AV::Fatigue, EffectProfile::StaticActorValue, 2.f }, sDamage };
        const auto check = [&](std::array<float, 4> quality, int points, int seconds, int damage, int time) {
            mBench.mQuality = quality;
            const auto result = mixIngredients(mBench, mIngredients);
            ASSERT_EQ(result.mEffects.size(), 2);
            EXPECT_FALSE(result.mPoison);
            EXPECT_NEAR(result.mEffects[0].mMagnitude, points, 1);
            EXPECT_NEAR(result.mEffects[0].mDuration, seconds, 1);
            EXPECT_NEAR(result.mEffects[1].mMagnitude, damage, 1);
            EXPECT_NEAR(result.mEffects[1].mDuration, time, 1);
        };
        check({ 100, 0, 0, 100 }, 14, 73, 4, 17);
        check({ 100, 0, 100, 0 }, 12, 49, 6, 23);
        check({ 100, 100, 0, 0 }, 9, 37, 1, 1);
        check({ 100, 100, 100, 100 }, 27, 86, 1, 1);
        for (auto& item : mIngredients)
            item.mEffects = { sDamage,
                { ESM::fourCC("PARA"), 0, EffectProfile::NoMagnitude | EffectProfile::Hostile, 475.f } };
        const auto poison = mixIngredients(mBench, mIngredients);
        ASSERT_EQ(poison.mEffects.size(), 2);
        EXPECT_TRUE(poison.mPoison);
        EXPECT_NEAR(poison.mEffects[0].mMagnitude, 8, 1);
        EXPECT_NEAR(poison.mEffects[0].mDuration, 30, 1);
        EXPECT_EQ(poison.mEffects[1].mMagnitude, 0);
        EXPECT_EQ(poison.mEffects[1].mDuration, 3);
        for (auto& item : mIngredients)
            item.mEffects = { { ESM::fourCC("INVI"), 0, EffectProfile::NoMagnitude, 40.f } };
        const auto potion = mixIngredients(mBench, mIngredients);
        ASSERT_EQ(potion.mEffects.size(), 1);
        EXPECT_EQ(potion.mEffects[0].mMagnitude, 0);
        EXPECT_NEAR(potion.mEffects[0].mDuration, 50, 1);
    }

    TEST_F(AlchemyMix, FourSlotsPreserveFirstOccurrenceOrderAndMergeDuplicates)
    {
        const std::array<AlchemyIngredient, 4> ingredients{ { mIngredients[0],
            { ESM::RefId::stringRefId("c"), 1.f, { sHeal } }, mIngredients[1],
            { ESM::RefId::stringRefId("d"), 1.f, { sHeal } } } };
        const auto result = mixIngredients(mBench, ingredients);
        ASSERT_EQ(result.mEffects.size(), 2);
        EXPECT_EQ(result.mEffects.front().mId, sDamage.mCode);
        EXPECT_EQ(result.mEffects.back().mId, sHeal.mCode);
        EXPECT_FALSE(result.mPoison);
    }

    TEST(CraftedMagic, PreservesNativeEffectIdentityAndParameters)
    {
        std::array<SpellEffect, 1> input{ { { sFortify.mCode, 12, 15, 25, SpellEffect::Touch, AV::Endurance, {} } } };
        auto stored = storeCraftedEffects(input);
        auto decoded = readCraftedEffects(stored);
        ASSERT_EQ(decoded.size(), 1);
        EXPECT_EQ(decoded[0].mId, sFortify.mCode);
        EXPECT_EQ(decoded[0].mActorValue, AV::Endurance);
        EXPECT_EQ(decoded[0].mArea, 15);
        EXPECT_EQ(decoded[0].mDuration, 25);
        EXPECT_EQ(decoded[0].mRange, SpellEffect::Touch);
        EXPECT_EQ(decoded[0].mMagnitude, 12);
        stored.mList[0].mData.mMagnMax = -1;
        EXPECT_TRUE(readCraftedEffects(stored).empty());
        input[0].mScriptEffect.emplace();
        EXPECT_THROW(storeCraftedEffects(input), std::invalid_argument);
    }
}
