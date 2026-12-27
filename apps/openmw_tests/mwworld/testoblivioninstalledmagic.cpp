#include <apps/openmw/mwworld/esmstore.hpp>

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

        // Include two sources per delivery, mixed ranges, area effects,
        // bound weapons and armor, instant cures and recoverable timers.
        std::set<unsigned> required{ 0x15acf, 0x15adb, 0x3001b, 0x790b3, 0x849d2, 0x849d8, 0x849dc, 0x849dd, 0x849f2,
            0x849f6, 0x849fe, 0x84ae2, 0x84ae7, 0x84aea, 0x84aee, 0x84af1, 0x84af3, 0x84af6, 0x84af7,
            0x87295, 0x88893, 0x888ad,
            0x888e0, 0x888e1, 0x888ef, 0x898fa, 0x898ff, 0x89900, 0x89920, 0x8ad8f, 0x9190f, 0xca11d, 0xca11f, 0xcbf7b };
        int total = 0;
        std::array<int, 3> available{};
        for (const auto& book : store.get<ESM4::Book>())
        {
            const auto* enchantment = MWWorld::resolveOblivionScrollEnchantment(store, book);
            if (!enchantment)
                continue;
            SCOPED_TRACE(book.mFullName);
            ++total;
            const auto cast = MWMechanics::resolvePlayerScrollCast(store, book);
            EXPECT_EQ(bool(cast), MWWorld::supportsOblivionScrollCast(store, book));
            if (required.erase(book.mId.mIndex))
            {
                EXPECT_TRUE(cast);
            }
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
                EXPECT_TRUE(MWWorld::altarProjectile(store, ESM::FormKey::content("Oblivion.esm", book.mId.mIndex)));
            }
        }
        RecordProperty("scrolls", total);
        RecordProperty("self", available[ESM4::SpellEffect::Self]);
        RecordProperty("touch", available[ESM4::SpellEffect::Touch]);
        RecordProperty("target", available[ESM4::SpellEffect::Target]);
        EXPECT_TRUE(required.empty()) << "Expected scrolls missing from the installed master";
    }
}
