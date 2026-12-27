#include <apps/openmw/mwworld/esmstore.hpp>

#include <components/esm4/common.hpp>
#include <components/esm4/loadbook.hpp>
#include <components/esm4/loadench.hpp>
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
    };

    GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(InstalledOblivionMagic);
    INSTANTIATE_TEST_SUITE_P(Stock, InstalledOblivionMagic, testing::ValuesIn(installedMagicFiles()));

    TEST_P(InstalledOblivionMagic, ScrollReadinessAndDeliveryAgreeAcrossTheMagicMenu)
    {
        MWWorld::ESMStore store;
        auto file = std::make_unique<std::ifstream>(GetParam(), std::ios::binary);
        ASSERT_TRUE(*file);
        ESM4::Reader reader(std::move(file), GetParam().filename(), nullptr, nullptr, true);
        reader.setModIndex(0);
        reader.updateModIndices({ { "oblivion.esm", 0 } });
        store.loadESM4(reader, nullptr);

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
