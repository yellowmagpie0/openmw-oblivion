#include <games/oblivion/rules/magicapplication.hpp>
#include <games/oblivion/state/runtimestate.hpp>

#include <gtest/gtest.h>

namespace
{
    using namespace ESM4;
    struct TimedApplications : testing::Test
    {
        RuntimeActorValues mActor;
        ESM::FormKey mSource = ESM::FormKey::dynamic("shared-item", 2);
        TimedApplications()
        {
            mActor.mActor = ESM::FormKey::dynamic("player", 1);
            mActor.mOwner = ActorValueOwner::Player;
        }

        float maximum(unsigned i) const { return mActor.mValues.at(i).mModifiers[0].value_or(0.f); }
    };

    TEST(ApparelMagic, SumsOnlyConstantSelfModifiersAndSplitsElementalShields)
    {
        std::array<float, AV::Count> modifiers{};
        const std::array<SpellEffect, 7> effects{ {
            { ESM::fourCC("FOAT"), 7, 0, 0, 0, AV::Strength, {} },
            { ESM::fourCC("FOAT"), 2, 0, 0, 0, AV::Strength, {} },
            { ESM::fourCC("FISH"), 15, 0, 0, 0, 0, {} },
            { ESM::fourCC("FTHR"), 10, 0, 0, 0, 0, {} },
            { ESM::fourCC("NEYE"), 0, 0, 0, 0, 0, {} },
            { ESM::fourCC("FOSP"), 12, 0, 1, 0, 0, {} },
            { ESM::fourCC("FOSP"), 23, 0, 0, 1, 0, {} },
        } };
        addApparelModifiers(modifiers, effects);
        EXPECT_EQ(modifiers[AV::Strength], 9.f);
        EXPECT_EQ(modifiers[AV::ResistFire], 15.f);
        EXPECT_EQ(modifiers[AV::DefendBonus], 15.f);
        EXPECT_EQ(modifiers[AV::Encumbrance], -10.f);
        EXPECT_EQ(modifiers[AV::NightEyeBonus], 1.f);
        EXPECT_EQ(modifiers[AV::Magicka], 0.f);
    }

    TEST(StrikeMagic, DisintegrationIsAnInstantHitOnWornEquipment)
    {
        for (const auto code : { ESM::fourCC("DIWE"), ESM::fourCC("DIAR") })
        {
            SpellEffect effect{ code, 50, 0, 0, SpellEffect::Touch, AV::Health, {} };
            EXPECT_TRUE(harmfulMagic(code));
            EXPECT_TRUE(isInstantEquipmentDamage(effect));
            EXPECT_FALSE(supportsTimedMagic(effect));
            effect.mRange = SpellEffect::Target;
            EXPECT_TRUE(isInstantEquipmentDamage(effect));
            EXPECT_FALSE(supportsTimedMagic(effect));
            effect.mDuration = 1;
            EXPECT_FALSE(isInstantEquipmentDamage(effect));
            effect.mDuration = 0;
            effect.mRange = 3;
            EXPECT_FALSE(isInstantEquipmentDamage(effect));
            effect.mRange = SpellEffect::Self;
            EXPECT_FALSE(isInstantEquipmentDamage(effect));
            effect.mRange = SpellEffect::Touch;
            effect.mArea = 10;
            EXPECT_FALSE(isInstantEquipmentDamage(effect));
        }
    }

    TEST_F(TimedApplications, BreakingInvisibilityPreservesOtherEffectsAndTheirClocks)
    {
        std::array<SpellEffect, 2> effects{ {
            { ESM::fourCC("INVI"), 0, 0, 120, SpellEffect::Self, AV::Invisibility, {} },
            { ESM::fourCC("FOSK"), 30, 0, 120, SpellEffect::Self, AV::Sneak, {} },
        } };
        const SpellEffect conceal{ ESM::fourCC("CHML"), 25, 0, 30, SpellEffect::Self, AV::Chameleon, {} };
        ASSERT_TRUE(applyTimedMagic(mActor, mSource, MagicOrigin::Spell, effects));
        const auto potion = ESM::FormKey::content("Oblivion.esm", 2);
        ASSERT_TRUE(applyTimedMagic(mActor, potion, MagicOrigin::Potion, std::span(effects).first(1)));
        ASSERT_TRUE(applyTimedMagic(mActor, potion, MagicOrigin::Potion, { &conceal, 1 }));
        advanceTimedMagic(mActor, 5.f, false);
        ASSERT_EQ(maximum(AV::Invisibility), 2.f);
        removeTimedInvisibility(mActor);
        removeTimedInvisibility(mActor);
        ASSERT_EQ(mActor.mTimedMagic.size(), 2u);
        EXPECT_EQ(maximum(AV::Invisibility), 0.f);
        EXPECT_EQ(maximum(AV::Sneak), 30.f);
        EXPECT_EQ(maximum(AV::Chameleon), 25.f);
        advanceTimedMagic(mActor, 25.f, false);
        EXPECT_EQ(maximum(AV::Chameleon), 0.f);
        EXPECT_EQ(maximum(AV::Sneak), 30.f);
        advanceTimedMagic(mActor, 90.f, false);
        EXPECT_EQ(maximum(AV::Sneak), 0.f);
        EXPECT_TRUE(mActor.mTimedMagic.empty());

        const auto invisibility = std::span(effects).first(1);
        ASSERT_TRUE(applyTimedMagic(mActor, mSource, MagicOrigin::Apparel, invisibility));
        ASSERT_TRUE(applyTimedMagic(mActor, potion, MagicOrigin::Potion, invisibility));
        removeTimedInvisibility(mActor);
        EXPECT_EQ(maximum(AV::Invisibility), 1.f);
        ASSERT_EQ(mActor.mTimedMagic.size(), 1u);
        EXPECT_EQ(mActor.mTimedMagic.front().mOrigin, MagicOrigin::Apparel);
    }

    TEST_F(TimedApplications, ElementalSoulWeaponsApplyOneTouchSequence)
    {
        std::array<SpellEffect, 2> effects{ {
            { ESM::fourCC("SHDG"), 5, 0, 0, SpellEffect::Touch, AV::Health, {} },
            { ESM::fourCC("STRP"), 0, 0, 5, SpellEffect::Touch, AV::Health, {} },
        } };
        ASSERT_TRUE(soulTrapStrike(effects));
        EXPECT_FALSE(soulTrapStrike(std::span(effects).first(1)));
        EXPECT_TRUE(soulTrapStrike(std::span(effects).last(1)));
        ASSERT_TRUE(applyTimedMagic(mActor, mSource, MagicOrigin::Strike, effects));
        EXPECT_TRUE(hasSoulTrap(mActor));
        EXPECT_FLOAT_EQ(advanceTimedMagic(mActor, 1.f, false), 5.f);
        EXPECT_TRUE(hasSoulTrap(mActor));
        EXPECT_FLOAT_EQ(advanceTimedMagic(mActor, 4.f, false), 0.f);
        EXPECT_FALSE(hasSoulTrap(mActor));
        effects.back().mRange = SpellEffect::Target;
        EXPECT_FALSE(soulTrapStrike(effects));
        effects.back().mRange = SpellEffect::Touch;
        effects.front().mId = ESM::fourCC("SEFF");
        EXPECT_FALSE(soulTrapStrike(effects));
    }

    TEST_F(TimedApplications, SoulTrapUsesDurationWithoutRequiringMagnitude)
    {
        const std::array<SpellEffect, 1> effects{ {
            { ESM::fourCC("STRP"), 0, 0, 5, SpellEffect::Touch, AV::Health, {} },
        } };
        EXPECT_TRUE(harmfulMagic(effects.front().mId));
        ASSERT_TRUE(applyTimedMagic(mActor, mSource, MagicOrigin::Strike, effects, 0.f));
        EXPECT_FALSE(hasSoulTrap(mActor));
        for (auto origin : { MagicOrigin::Strike, MagicOrigin::Spell, MagicOrigin::Scroll })
        {
            ASSERT_TRUE(applyTimedMagic(mActor, mSource, origin, effects, 1.f));
            EXPECT_TRUE(hasSoulTrap(mActor));
            EXPECT_EQ(advanceTimedMagic(mActor, 4.5f, false), 0);
            EXPECT_TRUE(hasSoulTrap(mActor));
            EXPECT_EQ(advanceTimedMagic(mActor, .5f, false), 0);
            EXPECT_FALSE(hasSoulTrap(mActor));
        }
    }

    TEST_F(TimedApplications, WeaponParalysisAndDrainUseIndependentResistanceAndExpiry)
    {
        std::array<SpellEffect, 2> effects{ {
            { ESM::fourCC("PARA"), 0, 0, 8, SpellEffect::Touch, AV::Paralysis, {} },
            { ESM::fourCC("DRHE"), 10, 0, 20, SpellEffect::Touch, AV::Health, {} },
        } };
        const auto applied = prepareTimedWeaponMagic(effects, 50.f, 50.f);
        ASSERT_TRUE(applied);
        ASSERT_EQ(applied->size(), 2u);
        EXPECT_EQ((*applied)[0].mDuration, 2u);
        EXPECT_EQ((*applied)[1].mMagnitude, 5u);
        EXPECT_EQ((*applied)[1].mDuration, 20u);
        ASSERT_TRUE(applyTimedMagic(mActor, mSource, MagicOrigin::Strike, *applied));
        EXPECT_EQ(maximum(AV::Paralysis), 1.f);
        EXPECT_EQ(maximum(AV::Health), -5.f);
        EXPECT_EQ(advanceTimedMagic(mActor, 2.f, false), 0.f);
        EXPECT_EQ(maximum(AV::Paralysis), 0.f);
        EXPECT_EQ(maximum(AV::Health), -5.f);
        EXPECT_EQ(advanceTimedMagic(mActor, 18.f, false), 0.f);
        EXPECT_EQ(maximum(AV::Health), 0.f);
        const auto immune = prepareTimedWeaponMagic(effects, 100.f, 0.f);
        ASSERT_TRUE(immune);
        EXPECT_TRUE(immune->empty());
        effects[0].mRange = SpellEffect::Target;
        EXPECT_FALSE(prepareTimedWeaponMagic(effects, 0.f, 0.f));
    }

    TEST_F(TimedApplications, CalmFrenzyAndRallyModifyOnlyTheirOwnAiValuesUntilExpiry)
    {
        mActor.mOwner = ActorValueOwner::NonPlayer;
        const SpellEffect calm{ ESM::fourCC("CALM"), 20, 0, 15, SpellEffect::Touch, AV::Aggression, {} };
        const SpellEffect frenzy{ ESM::fourCC("FRNZ"), 40, 0, 40, SpellEffect::Target, AV::Aggression, {} };
        const SpellEffect rally{ ESM::fourCC("RALY"), 25, 0, 20, SpellEffect::Target, AV::Confidence, {} };
        for (const auto& effect : { calm, frenzy, rally })
        {
            EXPECT_FALSE(harmfulMagic(effect.mId));
            ASSERT_TRUE(applyTimedMagic(mActor, ESM::FormKey::content("Oblivion.esm", effect.mDuration),
                MagicOrigin::Scroll, { &effect, 1 }));
            ASSERT_TRUE(matchesScrollEffect(mActor.mTimedMagic.back(), effect));
        }
        EXPECT_EQ(maximum(AV::Aggression), 20);
        EXPECT_EQ(maximum(AV::Confidence), 25);
        advanceTimedMagic(mActor, 15.f, false);
        EXPECT_EQ(maximum(AV::Aggression), 40);
        advanceTimedMagic(mActor, 5.f, false);
        EXPECT_EQ(maximum(AV::Confidence), 0);
        EXPECT_EQ(maximum(AV::Aggression), 40);
        advanceTimedMagic(mActor, 20.f, false);
        EXPECT_EQ(maximum(AV::Aggression), 0);
        EXPECT_TRUE(mActor.mTimedMagic.empty());
    }

    TEST_F(TimedApplications, CommandUsesTheResolvedLevelAndRecipientKindAndDoesNotOwnTheActor)
    {
        mActor.mOwner = ActorValueOwner::NonPlayer;
        for (bool humanoid : { true, false })
        {
            const auto code = humanoid ? ESM::fourCC("COHU") : ESM::fourCC("COCR");
            const SpellEffect effect{ code, 24, 0, 30, SpellEffect::Target, AV::Health, {} };
            EXPECT_FALSE(harmfulMagic(code));
            ASSERT_TRUE(applyTimedMagic(mActor, mSource, MagicOrigin::Scroll, { &effect, 1 }));
            ASSERT_EQ(mActor.mTimedMagic.size(), 1u);
            EXPECT_TRUE(matchesScrollEffect(mActor.mTimedMagic.front(), effect));
            EXPECT_TRUE(commandedByPlayerMagic(mActor, humanoid, 6));
            EXPECT_FALSE(commandedByPlayerMagic(mActor, !humanoid, 6));
            EXPECT_FALSE(commandedByPlayerMagic(mActor, humanoid, 7));
            EXPECT_EQ(maximum(AV::Health), 0.f);
            advanceTimedMagic(mActor, 30.f, false);
            EXPECT_FALSE(commandedByPlayerMagic(mActor, humanoid, 1));
            ASSERT_TRUE(applyTimedMagic(mActor, mSource, MagicOrigin::Spell, { &effect, 1 }, .5f));
            EXPECT_TRUE(commandedByPlayerMagic(mActor, humanoid, 3));
            EXPECT_FALSE(commandedByPlayerMagic(mActor, humanoid, 4));
            removeTimedMagic(mActor, mSource, MagicOrigin::Spell);
            EXPECT_FALSE(commandedByPlayerMagic(mActor, humanoid, 3));
        }
    }

    TEST_F(TimedApplications, SigilFearUsesTheTargetTypeAndResolvedLevelAndExpires)
    {
        for (bool undead : { true, false })
        {
            const auto code = undead ? ESM::fourCC("TURN") : ESM::fourCC("DEMO");
            const SpellEffect effect{ code, 80, 0, 30, SpellEffect::Touch, AV::Health, {} };
            EXPECT_TRUE(harmfulMagic(code));
            ASSERT_TRUE(applyTimedMagic(mActor, mSource, MagicOrigin::Strike, { &effect, 1 }, .5f));
            ASSERT_EQ(mActor.mTimedMagic.size(), 1u);
            mActor.mTimedMagic.front().validate();
            EXPECT_TRUE(retreatsFromPlayerMagic(mActor, undead, 10));
            EXPECT_FALSE(retreatsFromPlayerMagic(mActor, !undead, 10));
            EXPECT_FALSE(retreatsFromPlayerMagic(mActor, undead, 11));
            EXPECT_EQ(advanceTimedMagic(mActor, 29.f, false), 0.f);
            EXPECT_TRUE(retreatsFromPlayerMagic(mActor, undead, 10));
            advanceTimedMagic(mActor, 1.f, false);
            EXPECT_FALSE(retreatsFromPlayerMagic(mActor, undead, 1));
        }
    }

    TEST_F(TimedApplications, RecastingAScrollRefreshesOnlyThatBookAndKeepsBothAttributes)
    {
        const auto book = ESM::FormKey::content("Oblivion.esm", 0x790b3);
        const SpellEffect burst[] = {
            { ESM::fourCC("FOAT"), 100, 0, 5, SpellEffect::Self, AV::Strength, {} },
            { ESM::fourCC("FOAT"), 100, 0, 5, SpellEffect::Self, AV::Endurance, {} },
            { ESM::fourCC("SHLD"), 100, 0, 5, SpellEffect::Self, AV::Health, {} },
        };
        const SpellEffect potion[] = { { ESM::fourCC("FOAT"), 3, 0, 12, 0, AV::Strength, {} } };
        ASSERT_TRUE(applyTimedMagic(mActor, mSource, MagicOrigin::Potion, potion));
        ASSERT_TRUE(applyTimedMagic(mActor, book, MagicOrigin::Scroll, burst));
        advanceTimedMagic(mActor, 3.f, false);
        ASSERT_TRUE(applyTimedMagic(mActor, book, MagicOrigin::Scroll, burst));
        ASSERT_EQ(mActor.mTimedMagic.size(), 4u);
        for (std::size_t i = 0; i < std::size(burst); ++i)
        {
            const auto& effect = mActor.mTimedMagic[i + 1];
            EXPECT_EQ(effect.mSource, book);
            EXPECT_EQ(effect.mElapsed, 0.f);
            EXPECT_TRUE(matchesScrollEffect(effect, burst[i]));
        }
        EXPECT_FALSE(matchesScrollEffect(mActor.mTimedMagic[1], burst[1]));
        EXPECT_EQ(maximum(AV::Strength), 103);
        EXPECT_EQ(maximum(AV::Endurance), 100);
        EXPECT_EQ(maximum(AV::DefendBonus), 100);
        advanceTimedMagic(mActor, 4.f, false);
        EXPECT_EQ(maximum(AV::Strength), 103);
        advanceTimedMagic(mActor, 1.f, false);
        EXPECT_EQ(maximum(AV::Strength), 3);
        EXPECT_EQ(maximum(AV::Endurance), 0);
        EXPECT_EQ(maximum(AV::DefendBonus), 0);
        EXPECT_EQ(activePotionCount(mActor), 1);
    }

    TEST_F(TimedApplications, ScrollValidationDistinguishesBinaryEffectsFromInstantCures)
    {
        const SpellEffect effects[] = {
            { ESM::fourCC("WABR"), 0, 0, 15, SpellEffect::Self, AV::WaterBreathing, {} },
            { ESM::fourCC("CUPO"), 0, 0, 0, SpellEffect::Self, AV::Health, {} },
        };
        const auto book = ESM::FormKey::content("Oblivion.esm", 0x888ef);
        ASSERT_TRUE(applyTimedMagic(mActor, book, MagicOrigin::Scroll, effects));
        ASSERT_EQ(mActor.mTimedMagic.size(), 1u);
        auto saved = mActor.mTimedMagic.front();
        EXPECT_TRUE(matchesScrollEffect(saved, effects[0]));
        saved.mMagnitude = 2;
        EXPECT_FALSE(matchesScrollEffect(saved, effects[0]));
        saved.mCode = effects[1].mId;
        saved.mActorValue = 0;
        saved.mDuration = 1;
        saved.mMagnitude = 1;
        EXPECT_FALSE(matchesScrollEffect(saved, effects[1]));
    }

    TEST_F(TimedApplications, WortcraftIncludesOnlyEffectsWithTimeRemaining)
    {
        SpellEffect eyes{ ESM::fourCC("NEYE"), 0, 0, 0, SpellEffect::Self, AV::NightEyeBonus, {} };
        const auto consume = [&](const SpellEffect& dose) {
            return applyTimedMagic(mActor, mSource, MagicOrigin::Ingredient, { &dose, 1 });
        };
        ASSERT_TRUE(consume(eyes));
        EXPECT_TRUE(mActor.mTimedMagic.empty());
        EXPECT_EQ(maximum(AV::NightEyeBonus), 0.f);

        SpellEffect restore{ ESM::fourCC("REAT"), 0, 0, 1, SpellEffect::Self, AV::Intelligence, {} };
        ASSERT_TRUE(consume(restore));
        ASSERT_EQ(mActor.mTimedMagic.size(), 1u);
        const auto saved = mActor.mTimedMagic.front();
        EXPECT_EQ(saved.mMagnitude, 0);
        EXPECT_TRUE(matchesIngredientEffect(saved, restore));
        EXPECT_FALSE(matchesScrollEffect(saved, restore));
        restore.mActorValue = AV::Luck;
        EXPECT_FALSE(matchesIngredientEffect(saved, restore));

        eyes.mDuration = 3;
        ASSERT_TRUE(consume(eyes));
        ASSERT_EQ(mActor.mTimedMagic.size(), 2u);
        EXPECT_EQ(maximum(AV::NightEyeBonus), 1.f);
        EXPECT_TRUE(matchesIngredientEffect(mActor.mTimedMagic.back(), eyes));
        advanceTimedMagic(mActor, 1, false);
        ASSERT_EQ(mActor.mTimedMagic.size(), 1u);
        eyes.mDuration = 0;
        EXPECT_FALSE(matchesIngredientEffect(mActor.mTimedMagic.front(), eyes));
        advanceTimedMagic(mActor, 2, false);
        EXPECT_TRUE(mActor.mTimedMagic.empty());
        EXPECT_EQ(maximum(AV::NightEyeBonus), 0.f);
    }

    TEST_F(TimedApplications, PotionLimitCountsDrinksAcrossAllNativeTimers)
    {
        mActor.mPotionAttributeEffects.push_back(
            { mSource, 60, 0, { { AV::Intelligence, -1 }, { AV::Willpower, -1 } } });
        mActor.mPotionLightEffects.push_back({ mSource, {}, 20, 60, 0 });
        EXPECT_EQ(activePotionCount(mActor), 2);
        const std::array<SpellEffect, 2> effects{ {
            { ESM::fourCC("FOHE"), 10, 0, 60, 0, AV::Health, {} },
            { ESM::fourCC("FOAT"), 4, 0, 10, 0, AV::Strength, {} },
        } };
        for (int i = 0; i < 2; ++i)
            ASSERT_TRUE(applyTimedMagic(mActor, mSource, MagicOrigin::Potion, effects));
        ASSERT_TRUE(applyTimedMagic(mActor, mSource, MagicOrigin::Ingredient, { effects.data(), 1 }));
        EXPECT_EQ(activePotionCount(mActor), 4);
        advanceTimedMagic(mActor, 10, false);
        EXPECT_EQ(activePotionCount(mActor), 4);
        advanceTimedMagic(mActor, 50, false);
        EXPECT_EQ(activePotionCount(mActor), 2);
    }

    TEST_F(TimedApplications, PendingDrinksAndSurvivingEffectsUseDifferentSlots)
    {
        const auto mead = ESM::FormKey::content("oblivion.esm", 0x7fc0f);
        const auto health = ESM::FormKey::content("oblivion.esm", 0x92ef);
        const auto size = [&](const ESM::FormKey& source) -> std::size_t { return source == mead ? 3 : 1; };
        const std::array<SpellEffect, 2> drains{ {
            { ESM::fourCC("DRAT"), 1, 0, 60, 0, AV::Intelligence, {} },
            { ESM::fourCC("DRAT"), 1, 0, 60, 0, AV::Willpower, {} },
        } };
        std::vector<ESM::FormKey> pending;
        for (unsigned i = 1; i <= 4; ++i)
        {
            ASSERT_TRUE(applyTimedMagic(mActor, mead, MagicOrigin::Potion, drains));
            pending.push_back(mead);
            EXPECT_EQ(activePotionCount(mActor, { pending, {}, size }), i);
        }
        advanceTimedMagic(mActor, 1, false);
        pending.clear();
        EXPECT_EQ(activePotionCount(mActor, { pending, {}, size }), 3);
        // A fifth, unrelated potion fills the last slot. A pending drink
        // of the same type replaces that source in the active count.
        pending.push_back(health);
        EXPECT_EQ(activePotionCount(mActor, { pending, {}, size }), 4);
        pending.front() = mead;
        EXPECT_EQ(activePotionCount(mActor, { pending, {}, size }), 1);
        pending.clear();
        advanceTimedMagic(mActor, 59, false);
        EXPECT_EQ(activePotionCount(mActor, { pending, {}, size }), 0);
    }

    TEST_F(TimedApplications, CountGroupsLegacySharedAndScriptEffectsByPotion)
    {
        const auto other = ESM::FormKey::dynamic("shared-item", 3);
        const auto size = [](const ESM::FormKey&) -> std::size_t { return 3; };
        mActor.mPotionAttributeEffects.push_back(
            { mSource, 60, 0, { { AV::Intelligence, -1 }, { AV::Willpower, -1 } } });
        mActor.mPotionLightEffects.push_back({ other, {}, 20, 60, 0 });
        std::vector<ESM::FormKey> extra{ mSource, other };
        EXPECT_EQ(activePotionCount(mActor, { {}, extra, size }), 2);
        extra.push_back(mSource);
        EXPECT_EQ(activePotionCount(mActor, { {}, extra, size }), 3);
        const std::array pending{ mSource };
        EXPECT_EQ(activePotionCount(mActor, { pending, extra, size }), 2);
    }

    TEST_F(TimedApplications, MixtureAppliesAndExpiresEveryContributionOnce)
    {
        const std::array<SpellEffect, 3> effects{ {
            { ESM::fourCC("FOAT"), 8, 0, 6, 0, AV::Strength, {} },
            { ESM::fourCC("DRAT"), 3, 0, 3, 0, AV::Strength, {} },
            { ESM::fourCC("REHE"), 2, 0, 8, 0, AV::Health, {} },
        } };
        mActor.mValues[AV::Health].mModifiers[2] = -9;
        ASSERT_TRUE(applyTimedMagic(mActor, mSource, MagicOrigin::Potion, effects));
        EXPECT_EQ(activePotionCount(mActor), 1);
        EXPECT_EQ(maximum(AV::Strength), 5);
        EXPECT_EQ(advanceTimedMagic(mActor, 3.f, false), 0.f);
        EXPECT_EQ(maximum(AV::Strength), 8);
        EXPECT_FLOAT_EQ(*mActor.mValues[AV::Health].mModifiers[2], -3.f);
        ASSERT_TRUE(applyTimedMagic(mActor, mSource, MagicOrigin::Potion, effects));
        EXPECT_EQ(activePotionCount(mActor), 2);
        EXPECT_EQ(maximum(AV::Strength), 13);
        advanceTimedMagic(mActor, 10.f, false);
        EXPECT_EQ(activePotionCount(mActor), 0);
        EXPECT_EQ(maximum(AV::Strength), 0);
        EXPECT_FLOAT_EQ(*mActor.mValues[AV::Health].mModifiers[2], 0.f);
    }

    TEST_F(TimedApplications, RestExpiresBuffsWithoutLosingPendingDamage)
    {
        const std::array<SpellEffect, 2> effects{ {
            { ESM::fourCC("FOAT"), 8, 0, 6, 0, AV::Strength, {} },
            { ESM::fourCC("DGHE"), 2, 0, 8, 0, AV::Health, {} },
        } };
        ASSERT_TRUE(applyTimedMagic(mActor, mSource, MagicOrigin::Potion, effects));
        advanceRestingMagic(mActor, 3600.f);
        EXPECT_EQ(maximum(AV::Strength), 0);
        ASSERT_EQ(mActor.mTimedMagic.size(), 1);
        EXPECT_FLOAT_EQ(advanceTimedMagic(mActor, 8.f, false), 16.f);
        EXPECT_TRUE(mActor.mTimedMagic.empty());
    }

    TEST_F(TimedApplications, PoisonOwnershipAndCureDoNotRemoveUnrelatedEffects)
    {
        const std::array<SpellEffect, 2> poison{ {
            { ESM::fourCC("DGHE"), 5, 0, 6, 0, AV::Health, {} },
            { ESM::fourCC("SLNC"), 0, 0, 8, 0, AV::Silence, {} },
        } };
        const std::array<SpellEffect, 1> cure{ { { ESM::fourCC("CUPO"), 0, 0, 0, 0, 0, {} } } };
        ASSERT_TRUE(applyTimedMagic(mActor, mSource, MagicOrigin::Poison, poison));
        ASSERT_TRUE(applyTimedMagic(mActor, mSource, MagicOrigin::Spell, poison));
        EXPECT_EQ(maximum(AV::Silence), 2);
        EXPECT_FLOAT_EQ(advanceTimedMagic(mActor, 2.f, false), 20.f);
        ASSERT_TRUE(applyTimedMagic(mActor, mSource, MagicOrigin::Potion, cure));
        EXPECT_EQ(maximum(AV::Silence), 1);
        EXPECT_FLOAT_EQ(advanceTimedMagic(mActor, 20.f, false), 20.f);
        EXPECT_TRUE(mActor.mTimedMagic.empty());
        EXPECT_EQ(maximum(AV::Silence), 0);
    }

    TEST_F(TimedApplications, RecastingAndTakingOffApparelPreserveOtherOwners)
    {
        const std::array<SpellEffect, 1> effects{ { { ESM::fourCC("FRSH"), 10, 0, 20, 0, 0, {} } } };
        ASSERT_TRUE(applyTimedMagic(mActor, mSource, MagicOrigin::Spell, effects));
        ASSERT_TRUE(applyTimedMagic(mActor, mSource, MagicOrigin::Spell, effects));
        EXPECT_EQ(maximum(AV::ResistFrost), 10);
        EXPECT_EQ(maximum(AV::DefendBonus), 10);
        ASSERT_TRUE(applyTimedMagic(mActor, mSource, MagicOrigin::Apparel, effects));
        EXPECT_EQ(maximum(AV::ResistFrost), 20);
        advanceTimedMagic(mActor, 30.f, false);
        EXPECT_EQ(maximum(AV::ResistFrost), 10);
        removeTimedMagic(mActor, mSource, MagicOrigin::Apparel);
        EXPECT_EQ(maximum(AV::ResistFrost), 0);
        EXPECT_EQ(maximum(AV::DefendBonus), 0);
    }

    TEST_F(TimedApplications, HuntersSightExpiresWithoutRemovingWornLifeDetection)
    {
        const std::array<SpellEffect, 1> worn{ { { ESM::fourCC("DTCT"), 120, 0, 0, 0, 0, {} } } };
        const std::array<SpellEffect, 2> sight{ {
            { ESM::fourCC("DTCT"), 100, 0, 30, 0, 0, {} },
            { ESM::fourCC("NEYE"), 0, 0, 30, 0, 0, {} },
        } };
        ASSERT_TRUE(applyTimedMagic(mActor, mSource, MagicOrigin::Apparel, worn));
        const auto spell = ESM::FormKey::content("Oblivion.esm", 0x3beda);
        ASSERT_TRUE(applyTimedMagic(mActor, spell, MagicOrigin::Spell, sight));
        advanceTimedMagic(mActor, 29.f, false);
        EXPECT_EQ(maximum(AV::DetectLifeRange), 220);
        EXPECT_EQ(maximum(AV::NightEyeBonus), 1);
        advanceTimedMagic(mActor, 1.f, false);
        EXPECT_EQ(maximum(AV::DetectLifeRange), 120);
        EXPECT_EQ(maximum(AV::NightEyeBonus), 0);
        removeTimedMagic(mActor, mSource, MagicOrigin::Apparel);
        EXPECT_EQ(maximum(AV::DetectLifeRange), 0);
    }

    TEST_F(TimedApplications, AbsorbChangesBothOwnersAndExpiresWithoutRemovingUnrelatedBuffs)
    {
        RuntimeActorValues target;
        target.mOwner = ActorValueOwner::NonPlayer;
        const auto source = ESM::FormKey::content("Oblivion.esm", 0x849f2);
        const auto modifier = [](const auto& actor, unsigned av) {
            return actor.mValues.at(av).mModifiers[0].value_or(0.f);
        };
        const std::array<SpellEffect, 2> effects{ {
            { ESM::fourCC("ABSK"), 5, 0, 10, SpellEffect::Touch, AV::Speechcraft, {} },
            { ESM::fourCC("ABAT"), 8, 0, 20, SpellEffect::Touch, AV::Endurance, {} },
        } };
        const SpellEffect fortify{ ESM::fourCC("FOAT"), 4, 0, 30, SpellEffect::Self, AV::Endurance, {} };
        ASSERT_TRUE(applyTimedMagic(mActor, mSource, MagicOrigin::Potion, { &fortify, 1 }));
        for (auto* actor : { &target, &mActor })
        {
            ASSERT_TRUE(applyTimedMagic(*actor, source, MagicOrigin::Scroll, effects, .5f));
            ASSERT_TRUE(applyTimedMagic(*actor, source, MagicOrigin::Scroll, effects, .5f));
            EXPECT_TRUE(matchesScrollEffect(actor->mTimedMagic.back(), effects.back()));
        }
        EXPECT_FLOAT_EQ(maximum(AV::Endurance), 8.f);
        EXPECT_FLOAT_EQ(modifier(target, AV::Endurance), -4.f);
        EXPECT_FLOAT_EQ(maximum(AV::Speechcraft), 2.5f);
        EXPECT_FLOAT_EQ(modifier(target, AV::Speechcraft), -2.5f);
        for (auto* actor : { &target, &mActor })
        {
            advanceTimedMagic(*actor, 10, false);
            EXPECT_FLOAT_EQ(modifier(*actor, AV::Speechcraft), 0);
            advanceRestingMagic(*actor, 10);
        }
        EXPECT_FLOAT_EQ(modifier(target, AV::Endurance), 0);
        EXPECT_FLOAT_EQ(maximum(AV::Endurance), 4);
        EXPECT_TRUE(target.mTimedMagic.empty());
        ASSERT_EQ(mActor.mTimedMagic.size(), 1u);
        EXPECT_EQ(mActor.mTimedMagic.front().mSource, mSource);
    }

    TEST_F(TimedApplications, AbsorbRestoresResourcesOnTheCasterAndAttributesHealthLossToTheAttack)
    {
        RuntimeActorValues target;
        target.mOwner = ActorValueOwner::NonPlayer;
        std::array<SpellEffect, 3> effects{ {
            { ESM::fourCC("ABHE"), 10, 0, 0, SpellEffect::Touch, AV::Health, {} },
            { ESM::fourCC("ABFA"), 4, 0, 0, SpellEffect::Touch, AV::Fatigue, {} },
            { ESM::fourCC("ABSP"), 5, 0, 2, SpellEffect::Touch, AV::Magicka, {} },
        } };
        for (auto av : { AV::Health, AV::Fatigue, AV::Magicka })
            mActor.mValues[av].mModifiers[2] = -7.f;
        for (auto* actor : { &target, &mActor })
            ASSERT_TRUE(applyTimedMagic(*actor, mSource, MagicOrigin::Spell, effects));
        EXPECT_FLOAT_EQ(advanceTimedMagic(target, 1.f, false), 10.f);
        EXPECT_FLOAT_EQ(advanceTimedMagic(mActor, 1.f, false), 0.f);
        EXPECT_FLOAT_EQ(mActor.mValues[AV::Health].mModifiers[2].value_or(0), 0);
        EXPECT_FLOAT_EQ(mActor.mValues[AV::Fatigue].mModifiers[2].value_or(0.f), -3);
        EXPECT_FLOAT_EQ(target.mValues[AV::Fatigue].mModifiers[2].value_or(0.f), -4);
        EXPECT_FLOAT_EQ(mActor.mValues[AV::Magicka].mModifiers[2].value_or(0.f), -2);
        EXPECT_FLOAT_EQ(target.mValues[AV::Magicka].mModifiers[2].value_or(0.f), -5);
        effects.front().mRange = SpellEffect::Self;
        EXPECT_FALSE(applyTimedMagic(mActor, mSource, MagicOrigin::Spell, effects));
        ASSERT_EQ(mActor.mTimedMagic.size(), 1u);
        advanceTimedMagic(mActor, 1.f, false);
        EXPECT_FLOAT_EQ(mActor.mValues[AV::Magicka].mModifiers[2].value_or(0), 0);
        EXPECT_TRUE(mActor.mTimedMagic.empty());
    }

    TEST_F(TimedApplications, UnknownAndInvalidEffectsDoNotApplyPartialMixtures)
    {
        const std::array<SpellEffect, 2> effects{ {
            { ESM::fourCC("BRDN"), 22, 0, 9, 0, AV::Encumbrance, {} },
            { ESM::fourCC("FOAT"), 2, 0, 3, 0, AV::Count, {} },
        } };
        EXPECT_FALSE(applyTimedMagic(mActor, mSource, MagicOrigin::Potion, effects));
        EXPECT_EQ(maximum(AV::Encumbrance), 0);
        EXPECT_TRUE(mActor.mTimedMagic.empty());
    }
}
