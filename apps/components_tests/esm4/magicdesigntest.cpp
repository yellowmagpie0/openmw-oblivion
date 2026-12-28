#include <games/oblivion/rules/magicdesign.hpp>

#include <components/esm4/actorvalueids.hpp>

#include <gtest/gtest.h>

namespace
{
    using namespace ESM4;
    using namespace ESM4::EffectProfile;
    constexpr MagicDesign sFire{ ESM::fourCC("FIDG"), 0x21001c75, AV::Health, Destruction, 7.5f };
    constexpr MagicDesign sRestore{ ESM::fourCC("REHE"), 0x1000870, AV::Health, Restoration, 10.f };
    constexpr MagicDesign sFortify{ ESM::fourCC("FOAT"), 0x101c72, 0, Restoration, .6f };
    constexpr std::array sKnown{ sFire, sRestore, sFortify };

    TEST(MagicDesign, RangesAndSliderLimitsFollowWinningDefinition)
    {
        const auto kind = AltarKind::Spell;
        auto effect = sFire.initial(kind, 0);
        EXPECT_EQ(effect.mRange, SpellEffect::Self);
        ASSERT_TRUE(sFire.accepts(effect, kind, 0));
        effect.mArea = 100;
        EXPECT_FALSE(sFire.accepts(effect, kind, 0));
        effect.mRange = SpellEffect::Target;
        EXPECT_TRUE(sFire.accepts(effect, kind, 0));
        effect.mDuration = 121;
        EXPECT_FALSE(sFire.accepts(effect, kind, 0));
        effect.mDuration = 120;
        effect.mMagnitude = 100;
        EXPECT_TRUE(sFire.accepts(effect, kind, 0));
        effect.mRange = 3;
        EXPECT_FALSE(sFire.accepts(effect, kind, 0));
        const MagicDesign invisibility{ ESM::fourCC("INVI"), 0x1000972, AV::Invisibility, Illusion, 40.f };
        auto hidden = invisibility.initial(kind, 0);
        ASSERT_TRUE(invisibility.accepts(hidden, kind, 0));
        EXPECT_EQ(hidden.mMagnitude, 0);
        hidden.mMagnitude = 1;
        EXPECT_FALSE(invisibility.accepts(hidden, kind, 0));
    }

    TEST(MagicDesign, SpellPriceTracksSkillAreaRangeAndLargestSchool)
    {
        AltarSettings settings;
        const auto kind = AltarKind::Spell;
        std::array effects{ sRestore.initial(kind, 0), sFire.initial(kind, 0) };
        effects.back().mMagnitude = 10;
        const auto base = designQuote(kind, 0, sKnown, effects, settings).value();
        EXPECT_EQ(base.mSchool, Destruction);
        effects.back().mRange = SpellEffect::Target;
        effects.back().mArea = 25;
        const auto area = designQuote(kind, 0, sKnown, effects, settings).value();
        EXPECT_GT(area.mCost, base.mCost);
        EXPECT_GT(area.mRank, base.mRank);
        EXPECT_EQ(area.mGold, area.mCost * 3);
        settings.mSkills[Destruction] = 90;
        const auto improved = designQuote(kind, 0, sKnown, effects, settings).value();
        EXPECT_LT(improved.mGold, area.mGold);
        EXPECT_EQ(improved.mRank, area.mRank);
    }

    TEST(MagicDesign, RejectsUnknownRepeatedAndInvalidActorValues)
    {
        const auto kind = AltarKind::Spell;
        std::array effects{ sFortify.initial(kind, 0), sFortify.initial(kind, 0) };
        EXPECT_FALSE(designQuote(kind, 0, sKnown, effects, {}));
        effects.back().mActorValue = AV::Speed;
        EXPECT_TRUE(designQuote(kind, 0, sKnown, effects, {}));
        effects.back().mActorValue = AV::Sneak;
        EXPECT_FALSE(designQuote(kind, 0, sKnown, effects, {}));
        effects.back().mId = ESM::fourCC("FOSK");
        EXPECT_FALSE(designQuote(kind, 0, sKnown, effects, {}));
        EXPECT_FALSE(designQuote(kind, 0, sKnown, {}, {}));
    }

    TEST(MagicDesign, AltarChargesForOneStrikeAndShowsUsesForTheSelectedSoul)
    {
        constexpr auto weapon = AltarKind::Weapon;
        AltarSettings settings;
        settings.mEnchantments.mMagnitudeExponent = 1.28f;
        std::array effects{ sFire.initial(weapon, 300) };
        effects.front().mMagnitude = 3;
        effects.front().mDuration = 6;
        const auto lesser = designQuote(weapon, 300, sKnown, effects, settings).value();
        EXPECT_EQ(lesser.mCost, 18);
        EXPECT_EQ(lesser.mGold, 180);
        EXPECT_EQ(lesser.mUses, 16);
        EXPECT_TRUE(lesser.mAffordableCharge);
        EXPECT_EQ(lesser.mMaximumCost, 25);
        const auto petty = designQuote(weapon, 150, sKnown, effects, settings).value();
        EXPECT_EQ(petty.mUses, 8);
        EXPECT_FALSE(petty.mAffordableCharge);
        EXPECT_EQ(petty.mMaximumCost, 15);
        settings.mEnchantGold = 4.f;
        const auto grand = designQuote(weapon, 1600, sKnown, effects, settings).value();
        EXPECT_EQ(grand.mGold, 72);
        EXPECT_EQ(grand.mUses, 88);
        EXPECT_EQ(grand.mMaximumCost, 85);
        EXPECT_EQ(settings.enchantmentLimit(800), 40);
        EXPECT_EQ(settings.enchantmentLimit(1200), 60);
        settings.mSoulValues[0] = 190;
        EXPECT_EQ(settings.enchantmentLimit(190), 15);
        EXPECT_EQ(settings.enchantmentLimit(150), 0);
        EXPECT_EQ(settings.enchantmentLimit(0), 0);
    }

    TEST(MagicDesign, ApparelAndWeaponsHaveSeparateChargeAndDurationRules)
    {
        const auto kind = AltarKind::Weapon;
        ASSERT_FALSE(sRestore.allows(kind));
        std::array effects{ sFire.initial(kind, 150) };
        EXPECT_EQ(effects.front().mRange, SpellEffect::Touch);
        effects.front().mMagnitude = 15;
        const auto quote = designQuote(kind, 150, sKnown, effects, {}).value();
        EXPECT_GT(quote.mUses, 0);
        EXPECT_FALSE(quote.mAffordableCharge);
        EXPECT_EQ(quote.mUses, 150 / quote.mCost);
        EXPECT_FALSE(designQuote(kind, 1, sKnown, effects, {})->mAffordableCharge);
        const auto apparel = AltarKind::Apparel;
        EXPECT_FALSE(sFire.allows(apparel));
        std::array small{ sFortify.initial(apparel, 150) };
        const auto strong = sFortify.initial(apparel, 1600);
        EXPECT_GT(strong.mMagnitude, small.front().mMagnitude);
        EXPECT_FALSE(designQuote(apparel, 1600, sKnown, small, {}));
        const auto permanent = designQuote(apparel, 150, sKnown, small, {}).value();
        EXPECT_EQ(permanent.mCost, 0);
        EXPECT_EQ(permanent.mUses, 0);
        EXPECT_GT(permanent.mGold, 0);
    }

    TEST(MagicDesign, SigilUsesTheFixedEffectsAndChargeCountWithoutGoldOrSpellKnowledge)
    {
        auto fire = sFire.initial(AltarKind::Weapon, 0);
        fire.mMagnitude = 25;
        const auto effect = std::span(&fire, 1);
        const auto quote = stoneQuote(AltarKind::Weapon, 40, sKnown, effect, {}).value();
        EXPECT_EQ(quote.mGold, 0);
        EXPECT_EQ(quote.mUses, 40);
        EXPECT_GT(quote.mCost, 0);
        EXPECT_FALSE(stoneQuote(AltarKind::Apparel, 40, sKnown, effect, {}));
        EXPECT_FALSE(stoneQuote(AltarKind::Weapon, 0, sKnown, effect, {}));
        EXPECT_FALSE(stoneQuote(AltarKind::Weapon, 40, {}, effect, {}));
        fire.mDuration = 600;
        EXPECT_FALSE(stoneQuote(AltarKind::Weapon, 40, sKnown, effect, {}));
        std::array constant{ sFortify.initial(AltarKind::Apparel, 150) };
        constant[0].mMagnitude = 12;
        const auto free = stoneQuote(AltarKind::Apparel, 30, sKnown, constant, {}).value();
        EXPECT_EQ(free.mCost, 0);
        EXPECT_EQ(free.mGold, 0);
        EXPECT_EQ(free.mUses, 0);
    }
}
