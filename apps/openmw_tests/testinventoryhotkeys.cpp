#include <games/oblivion/ui/hotkeys.hpp>
#include <gtest/gtest.h>

namespace
{
    using Type = ESM::QuickKeys::Type;
    using MWGui::KeySync;

    TEST(InventoryHotkeys, LegacySaveKeepsItsBindingsWithoutAnInventorySnapshot)
    {
        ESM::QuickKeys keys;
        const auto id = ESM::RefId::generated(10);
        keys.mKeys.push_back({ Type::Item, id });
        EXPECT_EQ(Oblivion::reconcileHotkeys(std::nullopt, keys), KeySync::Unavailable);
        ASSERT_EQ(keys.mKeys.size(), 1u);
        EXPECT_EQ(keys.mKeys[0].mType, Type::Item);
        EXPECT_EQ(keys.mKeys[0].mId, id);
    }

    TEST(InventoryHotkeys, InventoryMovesItemsWithoutLosingTheirMagicTypeOrUnrelatedSpells)
    {
        const auto scroll = ESM::RefId::generated(10);
        const auto spell = ESM::RefId::generated(11);
        const auto potion = ESM::RefId::generated(12);
        ESM::QuickKeys keys;
        keys.mKeys.resize(9, { Type::Unassigned, {} });
        keys.mKeys[0] = { Type::MagicItem, scroll };
        keys.mKeys[2] = { Type::Magic, spell };
        keys.mKeys[8] = { Type::Item, potion };
        Oblivion::InventoryHotkeys slots{};
        slots[7] = scroll;
        slots[1] = potion;
        ASSERT_EQ(Oblivion::reconcileHotkeys(slots, keys), KeySync::Changed);
        ASSERT_EQ(keys.mKeys.size(), 9u);
        EXPECT_EQ(keys.mKeys[0].mType, Type::Unassigned);
        EXPECT_EQ(keys.mKeys[1].mType, Type::Item);
        EXPECT_EQ(keys.mKeys[1].mId, potion);
        EXPECT_EQ(keys.mKeys[2].mType, Type::Magic);
        EXPECT_EQ(keys.mKeys[2].mId, spell);
        EXPECT_EQ(keys.mKeys[7].mType, Type::MagicItem);
        EXPECT_EQ(keys.mKeys[7].mId, scroll);
        EXPECT_EQ(keys.mKeys[8].mType, Type::Unassigned);
        EXPECT_EQ(Oblivion::reconcileHotkeys(slots, keys), KeySync::Unchanged);
    }
}
