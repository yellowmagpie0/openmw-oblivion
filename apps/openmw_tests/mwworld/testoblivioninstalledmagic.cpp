#include <apps/openmw/mwworld/esmstore.hpp>

#include <components/esm3/loadnpc.hpp>
#include <components/esm4/common.hpp>
#include <components/esm4/loadbook.hpp>
#include <components/esm4/loadbsgn.hpp>
#include <components/esm4/loadench.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadrace.hpp>
#include <components/esm4/loadspel.hpp>
#include <components/esm4/reader.hpp>

#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <games/oblivion/mechanics/oblivionmagiccaster.hpp>
#include <games/oblivion/world/altarcasting.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <set>
#include <vector>

namespace
{
    // Opt into the same installed Data directory as the archive layout tests.
    std::vector<std::filesystem::path> installedMagicFiles()
    {
        if (const char* data = std::getenv("OBLIVION_UI_DATA"); data && *data)
            return { std::filesystem::path(data) / "Oblivion.esm" };
        return {};
    }

    class InstalledOblivionMagic : public testing::TestWithParam<std::filesystem::path>
    {
    protected:
        MWWorld::ESMStore store;

        void SetUp() override
        {
            auto file = std::make_unique<std::ifstream>(GetParam(), std::ios::binary);
            ASSERT_TRUE(*file);
            ESM4::Reader reader(std::move(file), GetParam().filename(), nullptr, nullptr, true);
            reader.setModIndex(0);
            reader.updateModIndices({ { "oblivion.esm", 0 } });
            store.loadESM4(reader, nullptr);
        }
    };

    GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(InstalledOblivionMagic);
    INSTANTIATE_TEST_SUITE_P(Stock, InstalledOblivionMagic, testing::ValuesIn(installedMagicFiles()));

    TEST_P(InstalledOblivionMagic, AllNamedOrdinarySpellsOfferedByMerchantsHaveDelivery)
    {
        std::set<ESM::FormId> offered;
        for (const auto& npc : store.get<ESM4::Npc>())
            if (!(npc.mFlags & ESM4::Rec_Deleted) && (npc.mAIData.aiFlags & ESM::NPC::Spells))
                offered.insert(npc.mSpell.begin(), npc.mSpell.end());

        int total = 0;
        const auto& spells = store.get<ESM4::Spell>();
        for (const auto& spell : spells)
        {
            if (!offered.contains(spell.mId) || (spell.mFlags & ESM4::Rec_Deleted) || !spell.mData
                || spell.mData->mType != ESM4::SpellData::Spell || spell.mEffects.empty() || spell.mFullName.empty())
                continue;
            SCOPED_TRACE(spell.mEditorId);
            ++total;
            const auto key = spells.findFormKey(ESM::RefId(spell.mId));
            ASSERT_TRUE(key);
            const auto delivery = MWWorld::resolveAltarDelivery(store, *key, true);
            EXPECT_TRUE(delivery);
            if (delivery)
            {
                EXPECT_EQ(delivery->mRange,
                    std::ranges::max_element(spell.mEffects, {}, &ESM4::SpellEffect::mRange)->mRange);
                EXPECT_FALSE(delivery->mDailyPower);
                EXPECT_FALSE(delivery->mScroll);
            }
        }
        RecordProperty("merchant_spells", total);
        EXPECT_EQ(total, 311);
    }

    TEST_P(InstalledOblivionMagic, PlayableRaceBirthsignVampireAndDoomstonePowers)
    {
        std::set<ESM::FormId> granted;
        for (const auto& race : store.get<ESM4::Race>())
            if (!(race.mFlags & ESM4::Rec_Deleted) && (race.mRaceFlags & 1))
                granted.insert(race.mBonusSpells.begin(), race.mBonusSpells.end());
        for (const auto& sign : store.get<ESM4::BirthSign>())
            if (!(sign.mFlags & ESM4::Rec_Deleted))
                granted.insert(sign.mSpells.begin(), sign.mSpells.end());

        const auto& spells = store.get<ESM4::Spell>();
        int grantedPowers = 0;
        int otherPowers = 0;
        for (const auto& spell : spells)
        {
            if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData
                || (spell.mData->mType != ESM4::SpellData::Power && spell.mData->mType != ESM4::SpellData::LesserPower))
                continue;
            if (granted.contains(spell.mId))
                ++grantedPowers;
            else if (spell.mEditorId.starts_with("Vampire") || spell.mEditorId.starts_with("Doomstone"))
                ++otherPowers;
            else
                continue;

            SCOPED_TRACE(spell.mEditorId);
            const auto key = spells.findFormKey(ESM::RefId(spell.mId));
            ASSERT_TRUE(key);
            const auto delivery = MWWorld::resolveAltarDelivery(store, *key, true);
            EXPECT_TRUE(delivery);
            if (!delivery)
                continue;
            EXPECT_EQ(delivery->mRange,
                std::ranges::max_element(spell.mEffects, {}, &ESM4::SpellEffect::mRange)->mRange);
            EXPECT_EQ(delivery->mDailyPower, spell.mData->mType == ESM4::SpellData::Power);
            EXPECT_EQ(delivery->mCost, spell.mData->mCost);
            EXPECT_EQ(MWWorld::describeOblivionSpell(store, spell, {}, 50).mCost, delivery->mCost);
        }
        RecordProperty("race_birthsign_powers", grantedPowers);
        RecordProperty("vampire_doomstone_powers", otherPowers);
        EXPECT_EQ(grantedPowers, 19);
        EXPECT_EQ(otherPowers, 27);
    }

    TEST_P(InstalledOblivionMagic, ScrollReadinessAndDeliveryAgreeAcrossTheMagicMenu)
    {
        // Count the raw BOOK flags independently so an admission failure
        // cannot silently shrink the inventory under test.
        int total = 0;
        std::array<int, 3> available{};
        for (const auto& book : store.get<ESM4::Book>())
        {
            if ((book.mFlags & ESM4::Rec_Deleted) || !(book.mData.flags & ESM4::Book::Flag_Scroll)
                || book.mEnchantment.isZeroOrUnset())
                continue;
            SCOPED_TRACE(book.mFullName);
            ++total;
            const auto* enchantment = MWWorld::resolveOblivionScrollEnchantment(store, book);
            ASSERT_TRUE(enchantment);
            const auto cast = MWMechanics::resolvePlayerScrollCast(store, book);
            EXPECT_TRUE(MWWorld::supportsOblivionScrollCast(store, book));
            EXPECT_TRUE(cast);
            if (!cast)
                continue;
            const auto delivery = std::ranges::max_element(
                enchantment->mEffects, {}, &ESM4::SpellEffect::mRange)->mRange;
            ASSERT_LT(delivery, available.size());
            ++available[delivery];
            EXPECT_EQ(cast->mCost, 0);
            EXPECT_EQ(cast->mAimed, delivery == ESM4::SpellEffect::Target);
            EXPECT_EQ(cast->mTouch, delivery == ESM4::SpellEffect::Touch);
            if (cast->mAimed && !MWWorld::resolveOblivionScrollProjectile(store, book))
            {
                const bool telekinesis = enchantment->mEffects.size() == 1
                    && enchantment->mEffects.front().mId == ESM::fourCC("TELE");
                const auto key = ESM::FormKey::content("Oblivion.esm", book.mId.mIndex);
                EXPECT_EQ(bool(MWWorld::altarProjectile(store, key)), !telekinesis);
            }
        }
        RecordProperty("scrolls", total);
        RecordProperty("self", available[ESM4::SpellEffect::Self]);
        RecordProperty("touch", available[ESM4::SpellEffect::Touch]);
        RecordProperty("target", available[ESM4::SpellEffect::Target]);
        EXPECT_EQ(total, 307);
        EXPECT_EQ(available[ESM4::SpellEffect::Self], 112);
        EXPECT_EQ(available[ESM4::SpellEffect::Touch], 91);
        EXPECT_EQ(available[ESM4::SpellEffect::Target], 104);
    }
}
