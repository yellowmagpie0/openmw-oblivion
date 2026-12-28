#include <components/esm4/alchemy.hpp>
#include <games/oblivion/rules/inventorylimits.hpp>
#include <games/oblivion/ui/lockpickrules.hpp>
#include <games/oblivion/ui/persuasionrules.hpp>
#include <games/oblivion/rules/inventorymechanics.hpp>
#include <games/oblivion/rules/itemvalue.hpp>
#include <games/oblivion/rules/weaponenchantment.hpp>
#include <games/oblivion/rules/maintenance.hpp>
#include <games/oblivion/rules/prisonproperty.hpp>
#include <games/oblivion/rules/training.hpp>
#include <components/esm4/inventory.hpp>
#include <components/esm4/repair.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <bit>
#include <limits>

namespace
{
    TEST(ESM4InventoryMechanics, EnchantedWeaponsUseCapacityAndStrikeCost)
    {
        // Inventory prices from the original game. The last two are
        // arrows whose stored enchantment cost predates auto-calculation.
        EXPECT_EQ(ESM4::chargedItemValue(20, 300, 6), 142);
        EXPECT_EQ(ESM4::chargedItemValue(100, 300, 21), 228);
        EXPECT_EQ(ESM4::chargedItemValue(100, 3600, 166), 1606);
        EXPECT_EQ(ESM4::chargedItemValue(140, 1050, 14), 565);
        EXPECT_EQ(ESM4::chargedItemValue(12, 8, 235), 109);
        EXPECT_EQ(ESM4::chargedItemValue(8, 250, 209), 191);
        EXPECT_EQ(ESM4::chargedItemValue(std::numeric_limits<int>::max(), 1, 5), std::numeric_limits<int>::max());
    }

    TEST(ESM4InventoryMechanics, ApparelUsesEachMagicEffectsBarterFactor)
    {
        using namespace ESM4;
        EXPECT_EQ(magicItemValue(600, apparelEffectValue(100, 9, false)), 1500);
        EXPECT_EQ(magicItemValue(50, apparelEffectValue(400, 0, true)), 2050);
        EXPECT_EQ(magicItemValue(60, apparelEffectValue(20, 0, true)), 160);
        EXPECT_EQ(magicItemValue(40, apparelEffectValue(12.5f, 50, false)), 665);
        EXPECT_EQ(magicItemValue(2, apparelEffectValue(65, 20, false)), 1302);
        EXPECT_EQ(magicItemValue(100, apparelEffectValue(-1, 7, false)), 100);
        EXPECT_EQ(magicItemValue(100, apparelEffectValue(std::numeric_limits<float>::infinity(), 2, false)), 100);
    }

    TEST(ESM4InventoryMechanics, AutoCalculatedPotionValuesUseTheInstalledCostScale)
    {
        ESM4::WeaponEnchantmentCostSettings settings;
        settings.mMagnitudeExponent = 1.28f;
        const auto value = [&](ESM4::WeaponEnchantmentCostEffect effect) {
            return ESM4::magicItemValue(0, ESM4::weaponEnchantmentCost({}, { &effect, 1 }, settings));
        };
        EXPECT_EQ(value({ 10, 35, 0, 0, 0 }), 94);
        EXPECT_EQ(value({ 12, 5, 0, 0, 0 }), 9);
        EXPECT_EQ(value({ 12, 30, 0, 0, 0 }), 93);
        EXPECT_EQ(value({ 475, 0, 0, 5, 0, true }), 237);
        EXPECT_EQ(value({ 40, 0, 0, 30, 0, true }), 120);
    }

    TEST(ESM4InventoryMechanics, AutoAttemptUsesEachRemainingTumbler)
    {
        EXPECT_NEAR(ESM4::lockpickAutoChance(36, 4, 45.f, 0.3f, -4.f), 5.695f, 0.01f);
        EXPECT_NEAR(ESM4::lockpickAutoChance(36, 1, 45.f, 0.3f, -4.f), 51.8f, 0.01f);
    }

    TEST(ESM4Repair, OriginalAmountUsesWinningMasterInsteadOfCompiledMultiplier)
    {
        ESM4::RepairSettings settings;
        EXPECT_EQ(ESM4::repairAmount(5, 40, settings), 19);
        settings.mArmorerMultiplier = 1.f;
        const std::array rows{std::array{5, 40, 9}, std::array{5, 55, 10},
            std::array{30, 40, 34}, std::array{30, 55, 35}, std::array{74, 40, 78},
            std::array{74, 55, 79}, std::array{100, 40, 104}, std::array{100, 55, 105}};
        for (const auto& row : rows) EXPECT_EQ(ESM4::repairAmount(row[0], row[1], settings), row[2]);
    }

    TEST(ESM4Repair, OriginalRepairResamplesIntegerConditionAndStopsAtNormalMaximum)
    {
        // Truncate the current condition before applying the repair.
        EXPECT_EQ(ESM4::repairedCondition(43.584934f, 250, 9), 52.f);
        EXPECT_EQ(ESM4::repairedCondition(249.75f, 250, 9), 250.f);
        EXPECT_EQ(ESM4::repairedCondition(0.f, 250, 9), 9.f);
        EXPECT_FALSE(ESM4::repairedCondition(250.f, 250, 9));
        EXPECT_FALSE(ESM4::repairedCondition(43.f, 250, 0));
    }

    TEST(ESM4Repair, OriginalHammerChanceHasApprenticeReductionAndMasterImmunity)
    {
        const ESM4::RepairSettings settings;
        EXPECT_FLOAT_EQ(ESM4::repairHammerBreakChance(5, 50, settings), 29.f);
        EXPECT_FLOAT_EQ(ESM4::repairHammerBreakChance(25, 50, settings), 12.5f);
        EXPECT_FLOAT_EQ(ESM4::repairHammerBreakChance(50, 50, settings), 10.f);
        EXPECT_FLOAT_EQ(ESM4::repairHammerBreakChance(75, 50, settings), 7.5f);
        EXPECT_FLOAT_EQ(ESM4::repairHammerBreakChance(100, 50, settings), 0.f);
    }

    TEST(ESM4Repair, InvalidSettingsAndConditionsRejectBeforePublication)
    {
        ESM4::RepairSettings settings;
        settings.mArmorerMultiplier = std::numeric_limits<float>::infinity();
        EXPECT_THROW(ESM4::repairAmount(5, 40, settings), std::invalid_argument);
        settings = {};
        settings.mMasterMinimum = 10;
        EXPECT_THROW(ESM4::repairHammerBreakChance(5, 50, settings), std::invalid_argument);
        EXPECT_THROW(ESM4::repairedCondition(-1.f, 250, 9), std::invalid_argument);
        EXPECT_THROW(ESM4::repairedCondition(43.f, 0, 9), std::invalid_argument);
        EXPECT_THROW(ESM4::repairedCondition(std::numeric_limits<float>::quiet_NaN(), 250, 9), std::invalid_argument);
    }

    TEST(ESM4InventoryMechanics, NativeQueryMagnitudePreservesWrappedMinimum)
    {
        const std::pair<std::int32_t, std::int32_t> rows[]{
            { -2147483648, -2147483648 }, { -999, 999 }, { -3, 3 },
            { 0, 0 }, { 1, 1 }, { 3, 3 }, { 999, 999 }, { 2147483647, 2147483647 },
        };
        for (const auto& [input, expected] : rows)
        {
            SCOPED_TRACE(input);
            EXPECT_EQ(ESM4::nativeInventoryCountMagnitude(input), expected);
        }
    }

    TEST(ESM4InventoryMechanics, NativeBaseChangeQueryMatchesOriginalSignedBoundaries)
    {
        struct Row { std::int32_t base; std::int32_t delta; bool present; std::int32_t expected; };
        const Row rows[]{
            { 0, 0, false, 0 },
            { 0, 0, true, 1 },
            { 0, 3, true, 3 },
            { 0, -3, true, 3 },
            { 3, 0, false, 3 },
            { 3, 0, true, 3 },
            { 3, -3, true, 0 },
            { 3, 3, true, 6 },
            { -3, 0, false, 3 },
            { -3, -3, true, 0 },
            { -3, 3, true, 6 },
            { 2147483647, 1, true, -2147483648 },
            { 2147483647, 3, true, 2147483646 },
            { 2147483647, 2147483647, true, 2 },
            { -2147483648, 0, false, -2147483648 },
            { -2147483648, 0, true, -2147483648 },
            { -2147483648, 1, true, 2147483647 },
            { -2147483648, -2147483648, true, 0 },
            { -2147483648, 2147483647, true, 1 },
            { 1, -2147483648, true, 2147483647 },
        };
        for (const auto& row : rows)
        {
            SCOPED_TRACE(row.base);
            SCOPED_TRACE(row.delta);
            SCOPED_TRACE(row.present);
            EXPECT_EQ(ESM4::nativeInventoryCount(row.base, row.delta, row.present), row.expected);
        }
    }

    TEST(ESM4InventoryMechanics, NativeExistingAddDeltaMatchesOriginalResetAndWrapBranches)
    {
        struct Row { std::int32_t base; std::int32_t delta; std::int32_t requested; std::int32_t expected; };
        const Row rows[]{
            { 0, -999, 1, 1 },
            { 0, -999, -1, -1 },
            { 0, -999, 0, 0 },
            { 0, 0, -999, -999 },
            { 0, 1, -999, -998 },
            { 0, 2147483647, 1, -2147483648 },
            { 0, -2147483648, -1, -1 },
            { 1, -999, 1, -998 },
            { 1, -999, -1, -1000 },
            { 1, -999, 0, -999 },
            { -1, -999, 1, 1 },
            { -1, -999, -1, -1 },
            { -2147483648, -2147483648, -2147483648, -2147483648 },
            { 2147483647, 2147483647, 2147483647, -2 },
            { 2147483647, -1, 1, 0 },
            { -2147483648, 1, -2147483648, -2147483647 },
            { 0, 2147483647, 2147483647, -2 },
            { -1, 2147483647, 2147483647, -2 },
            { 1, -2147483648, -2147483648, 0 },
            { 2147483647, -2147483648, -1, 2147483647 },
        };
        for (const auto& row : rows)
        {
            SCOPED_TRACE(row.base);
            SCOPED_TRACE(row.delta);
            SCOPED_TRACE(row.requested);
            EXPECT_EQ(ESM4::nativeAddItemChangeDelta(row.base, row.delta, row.requested), row.expected);
        }
    }

    TEST(ESM4InventoryMechanics, SignedNativeStockCountsHaveFinitePositiveQuantities)
    {
        static_assert(sizeof(ESM4::InventoryItem) == 8);
        ESM4::InventoryItem item{};
        for (const std::int32_t count : { 0, 1, 3, -1, -3, std::numeric_limits<std::int32_t>::max() })
        {
            item.count = count;
            EXPECT_EQ(ESM4::inventoryItemCount(item), count < 0 ? -count : count);
            EXPECT_EQ(item.count, count); // Do not erase authored stock intent.
        }
        item.count = std::bit_cast<std::int32_t>(std::uint32_t(0xffffffff));
        EXPECT_EQ(item.count, -1);
        EXPECT_EQ(ESM4::inventoryItemCount(item), 1);
        item.count = std::bit_cast<std::int32_t>(std::uint32_t(0xfffffffd));
        EXPECT_EQ(ESM4::inventoryItemCount(item), 3);
        item.count = std::numeric_limits<std::int32_t>::min();
        EXPECT_THROW(ESM4::inventoryItemCount(item), std::overflow_error);
    }

    ESM::FormKey key(std::uint32_t id)
    {
        return ESM::FormKey::content("Oblivion.esm", id);
    }

    TEST(ESM4InventoryMechanics, PayingFineConfiscatesOnlyEligibleInstancesAndChargesOnce)
    {
        using namespace ESM4;
        const PrisonProperty before{ {
            { key(15), 250 },
            { key(20), 2 },
            { key(20), 1, 14, 5.f, InventorySlotWeapon, 2, key(30) },
            { key(21), 1, -1, -1.f, 0, -1, key(30) },
            { key(22), 1, -1, -1.f, 0, -1, key(7) },
        }, { { key(31), 1 } } };
        EXPECT_FALSE(preparePrisonProperty(before, PrisonTransfer::Fine, key(7), { key(21) }, key(15), 251, {}));
        const auto paid = preparePrisonProperty(before, PrisonTransfer::Fine, key(7), { key(21) }, key(15), 50, {});
        ASSERT_TRUE(paid);
        EXPECT_EQ(inventoryCount(paid->mPlayer, key(15)), 200);
        EXPECT_EQ(inventoryCount(paid->mPlayer, key(20)), 2);
        EXPECT_EQ(inventoryCount(paid->mPlayer, key(21)), 1);
        EXPECT_EQ(inventoryCount(paid->mPlayer, key(22)), 1);
        EXPECT_TRUE(paid->mRemovedEquipment);
        ASSERT_EQ(paid->mEvidence.size(), 2u);
        const auto& taken = paid->mEvidence.back();
        EXPECT_EQ(taken.mBase, key(20));
        EXPECT_EQ(taken.mOwner, key(30));
        EXPECT_EQ(taken.mCondition, 14);
        EXPECT_EQ(taken.mCharge, 5.f);
        EXPECT_EQ(taken.mEquippedSlots, 0u);
        EXPECT_EQ(taken.mHotkey, Oblivion::UnassignedHotkey);
    }

    TEST(ESM4InventoryMechanics, JailLeavesOnePickAndQuestItemsThenReturnsOnlyLegalProperty)
    {
        using namespace ESM4;
        PrisonProperty items{ {
            { key(10), 4 }, { key(15), 6 }, { key(20), 3 }, { key(21), 1 },
            { key(20), 1, 22, -1.f, 0, -1, key(30) },
        }, {} };
        auto admission = preparePrisonProperty(
            std::move(items), PrisonTransfer::Admission, key(7), { key(21) }, {}, 0, key(10));
        ASSERT_TRUE(admission);
        EXPECT_EQ(inventoryCount(admission->mPlayer, key(10)), 1);
        EXPECT_EQ(inventoryCount(admission->mPlayer, key(21)), 1);
        EXPECT_EQ(inventoryCount(admission->mPlayer, key(15)), 0);
        EXPECT_EQ(inventoryCount(admission->mEvidence, key(20)), 4);
        const auto released = preparePrisonProperty(std::move(*admission), PrisonTransfer::Release, key(7), {}, {}, 0, {});
        ASSERT_TRUE(released);
        EXPECT_EQ(inventoryCount(released->mPlayer, key(10)), 4);
        EXPECT_EQ(inventoryCount(released->mPlayer, key(15)), 6);
        EXPECT_EQ(inventoryCount(released->mPlayer, key(20)), 3);
        ASSERT_EQ(released->mEvidence.size(), 1u);
        EXPECT_EQ(released->mEvidence.front().mOwner, key(30));
        EXPECT_EQ(released->mEvidence.front().mCondition, 22);
    }

    TEST(ESM4InventoryMechanics, capturedSoulsStackOnlyAtTheSameLevel)
    {
        std::vector<ESM4::RuntimeInventoryItem> inventory;
        ESM4::RuntimeInventoryItem gem{ key(1), 1 };
        for (const auto level : { 0, 1, 2, 1, 0 })
        {
            gem.mSoulLevel = level;
            ASSERT_TRUE(ESM4::addInventoryItem(inventory, gem));
        }
        ASSERT_EQ(inventory.size(), 3u);
        EXPECT_EQ(inventory[0].mCount, 2);
        EXPECT_EQ(inventory[1].mCount, 2);
        EXPECT_EQ(inventory[2].mCount, 1);
        gem.mSoulLevel = 6;
        EXPECT_FALSE(ESM4::addInventoryItem(inventory, gem));
    }

    TEST(ESM4InventoryMechanics, stacksOnlyIdenticalInstancesAndSaturatesCounts)
    {
        std::vector<ESM4::RuntimeInventoryItem> inventory;
        EXPECT_TRUE(ESM4::addInventoryItem(inventory, { key(1), 2 }));
        EXPECT_TRUE(ESM4::addInventoryItem(inventory, { key(1), 3 }));
        EXPECT_TRUE(ESM4::addInventoryItem(inventory, { key(1), 1, 50 }));
        ASSERT_EQ(inventory.size(), 2u);
        EXPECT_EQ(ESM4::inventoryCount(inventory, key(1)), 6);
        EXPECT_TRUE(ESM4::addInventoryItem(
            inventory, { key(1), std::numeric_limits<std::int32_t>::max() }));
        EXPECT_EQ(ESM4::inventoryCount(inventory, key(1)), std::numeric_limits<std::int32_t>::max());
        EXPECT_FALSE(ESM4::addInventoryItem(inventory, { {}, 1 }));
        EXPECT_FALSE(ESM4::addInventoryItem(inventory, { key(2), 0 }));
    }

    TEST(ESM4InventoryMechanics, removalPreservesEquipmentUntilRequired)
    {
        std::vector<ESM4::RuntimeInventoryItem> inventory{
            { key(1), 1, 100, -1.f, ESM4::InventorySlotWeapon }, { key(1), 3 }, { key(1), 2, -1, -1.f, 0, 4 }
        };
        EXPECT_EQ(ESM4::removeInventoryItem(inventory, key(1), 4), 4);
        EXPECT_EQ(ESM4::inventoryCount(inventory, key(1)), 2);
        EXPECT_TRUE(std::any_of(inventory.begin(), inventory.end(),
            [](const auto& item) { return item.mEquippedSlots == ESM4::InventorySlotWeapon; }));
        EXPECT_EQ(ESM4::removeInventoryItem(inventory, key(1), 99), 2);
        EXPECT_TRUE(inventory.empty());
    }

    TEST(ESM4InventoryMechanics, transfersAreBoundedAndPreserveInstanceState)
    {
        const ESM::FormKey owner = key(99);
        std::vector<ESM4::RuntimeInventoryItem> source{ { key(1), 2, 40, 5.f, 0, -1, owner }, { key(2), 7 } };
        std::vector<ESM4::RuntimeInventoryItem> destination{ { key(1), 1, 40, 5.f, 0, -1, owner } };
        EXPECT_EQ(ESM4::transferInventoryItem(source, destination, key(1), 5), 2);
        EXPECT_EQ(ESM4::inventoryCount(source, key(1)), 0);
        EXPECT_EQ(ESM4::inventoryCount(destination, key(1)), 3);
        ASSERT_EQ(destination.size(), 1u);
        EXPECT_EQ(destination[0].mOwner, owner);
        EXPECT_EQ(ESM4::transferInventoryItem(source, destination, key(3), 1), 0);
    }

    TEST(ESM4InventoryMechanics, transferPreservesBoundItemsAndKeepsRestockingOnTheSource)
    {
        ESM4::RuntimeInventoryItem bound{ key(1), 1 };
        bound.mBoundSource.emplace();
        ESM4::RuntimeInventoryItem stock{ key(1), 3 };
        stock.mNegativeCount = true;
        std::vector<ESM4::RuntimeInventoryItem> source{bound, stock}, destination;
        EXPECT_EQ(ESM4::transferInventoryItem(source, destination, key(1), 2), 2);
        stock.mCount = 1;
        EXPECT_EQ(source, (std::vector{bound, stock}));
        stock.mCount = 2;
        stock.mNegativeCount = false;
        EXPECT_EQ(destination, (std::vector{stock}));
    }

    TEST(ESM4InventoryMechanics, equipmentSplitsStacksAndResolvesSlotConflicts)
    {
        constexpr std::uint32_t upper = 1u << 2;
        constexpr std::uint32_t lower = 1u << 3;
        std::vector<ESM4::RuntimeInventoryItem> inventory{ { key(1), 2 }, { key(2), 1 }, { key(3), 20 } };
        ESM4::InventoryItemDefinition robe{ key(1), ESM4::InventoryItemType::Clothing, 10, 1.f, -1, -1.f,
            upper | lower };
        ESM4::InventoryItemDefinition cuirass{ key(2), ESM4::InventoryItemType::Armor, 20, 4.f, 100, -1.f, upper };
        ESM4::InventoryItemDefinition arrows{ key(3), ESM4::InventoryItemType::Ammunition, 1, 0.1f, -1, -1.f,
            ESM4::InventorySlotAmmunition };
        ASSERT_TRUE(ESM4::equipInventoryItem(inventory, robe));
        EXPECT_EQ(inventory.size(), 4u);
        ASSERT_TRUE(ESM4::equipInventoryItem(inventory, cuirass));
        EXPECT_FALSE(std::any_of(inventory.begin(), inventory.end(), [&](const auto& item) {
            return item.mBase == key(1) && item.mEquippedSlots != 0;
        }));
        ASSERT_TRUE(ESM4::equipInventoryItem(inventory, arrows));
        const auto arrow = std::find_if(inventory.begin(), inventory.end(),
            [&](const auto& item) { return item.mBase == key(3); });
        ASSERT_NE(arrow, inventory.end());
        EXPECT_EQ(arrow->mCount, 20);
        EXPECT_EQ(arrow->mEquippedSlots, ESM4::InventorySlotAmmunition);
        EXPECT_TRUE(ESM4::unequipInventoryItem(inventory, key(2)));
        EXPECT_FALSE(ESM4::unequipInventoryItem(inventory, key(2)));
    }

    TEST(ESM4InventoryMechanics, ringsAndHotkeysUseOblivionSemantics)
    {
        constexpr std::uint32_t rightRing = 1u << 6;
        constexpr std::uint32_t leftRing = 1u << 7;
        std::vector<ESM4::RuntimeInventoryItem> inventory{ { key(1), 1 }, { key(2), 1 } };
        ESM4::InventoryItemDefinition ring{ key(1), ESM4::InventoryItemType::Clothing, 10, 0.1f, -1, -1.f,
            rightRing | leftRing, true };
        ASSERT_TRUE(ESM4::equipInventoryItem(inventory, ring, leftRing));
        EXPECT_EQ(inventory[0].mEquippedSlots, leftRing);
        EXPECT_TRUE(ESM4::setInventoryHotkey(inventory, key(1), 3));
        EXPECT_TRUE(ESM4::setInventoryHotkey(inventory, key(2), 3));
        EXPECT_EQ(inventory[0].mHotkey, -1);
        EXPECT_EQ(inventory[1].mHotkey, 3);
        EXPECT_FALSE(ESM4::setInventoryHotkey(inventory, key(2), 8));
    }

    TEST(ESM4InventoryMechanics, BoundItemsNeverOwnShortcutsOrClearExistingSlots)
    {
        ESM4::RuntimeInventoryItem ordinary;
        ordinary.mBase = key(1);
        ordinary.mCount = 1;
        std::vector<ESM4::RuntimeInventoryItem> inventory(2, ordinary);
        inventory.front().mBoundSource = ESM4::BoundItemSource{ key(3), 0 };
        inventory.back().mBase = key(2);
        inventory.back().mHotkey = 4;
        const auto initial = inventory;
        EXPECT_FALSE(ESM4::setInventoryHotkey(inventory, key(1), 4));
        EXPECT_EQ(inventory, initial);
        inventory.push_back(ordinary);
        ASSERT_TRUE(ESM4::setInventoryHotkey(inventory, key(1), 4));
        ASSERT_EQ(inventory.size(), 3);
        for (const auto& item : inventory)
            EXPECT_EQ(item.mHotkey, item.mBase == key(1) && !item.mBoundSource ? 4 : -1);
    }

    TEST(ESM4InventoryMechanics, twoRingsChooseDifferentSlotsAndIdenticalCopiesCanBothEquip)
    {
        constexpr std::uint32_t rightRing = 1u << 6;
        constexpr std::uint32_t leftRing = 1u << 7;
        ESM4::InventoryItemDefinition first{ key(1), ESM4::InventoryItemType::Clothing, 10, 0.1f, -1,
            -1.f, rightRing | leftRing, true };
        ESM4::InventoryItemDefinition second{ key(2), ESM4::InventoryItemType::Clothing, 10, 0.1f, -1,
            -1.f, rightRing | leftRing, true };
        std::vector<ESM4::RuntimeInventoryItem> inventory{ { key(1), 1 }, { key(2), 1 } };
        ASSERT_TRUE(ESM4::equipInventoryItem(inventory, first));
        ASSERT_TRUE(ESM4::equipInventoryItem(inventory, second));
        EXPECT_EQ(inventory[0].mEquippedSlots | inventory[1].mEquippedSlots, rightRing | leftRing);

        std::vector<ESM4::RuntimeInventoryItem> copies{ { key(1), 2 } };
        ASSERT_TRUE(ESM4::equipInventoryItem(copies, first));
        ASSERT_TRUE(ESM4::equipInventoryItem(copies, first));
        ASSERT_EQ(copies.size(), 2u);
        EXPECT_EQ(copies[0].mEquippedSlots | copies[1].mEquippedSlots, rightRing | leftRing);
        EXPECT_EQ(ESM4::inventoryCount(copies, key(1)), 2);
    }

    TEST(ESM4InventoryMechanics, transfersConserveCountsAndKeepDistinctItemMetadata)
    {
        const ESM::FormKey owner = key(99);
        for (std::int32_t count = 1; count <= 32; ++count)
        {
            std::vector<ESM4::RuntimeInventoryItem> source{
                { key(1), count, 80, 20.f, 0, -1, owner, 125.f },
                { key(1), count + 1, 40, 5.f, 0, -1, {}, 75.f },
            };
            std::vector<ESM4::RuntimeInventoryItem> destination{
                { key(1), 2, 80, 20.f, 0, -1, owner, 125.f },
            };
            const std::int32_t before
                = ESM4::inventoryCount(source, key(1)) + ESM4::inventoryCount(destination, key(1));
            const std::int32_t moved = ESM4::transferInventoryItem(source, destination, key(1), count + 3);
            EXPECT_EQ(moved, std::min(count + 3, count * 2 + 1));
            EXPECT_EQ(ESM4::inventoryCount(source, key(1)) + ESM4::inventoryCount(destination, key(1)), before);
            EXPECT_TRUE(std::any_of(destination.begin(), destination.end(), [&](const auto& item) {
                return item.mOwner == owner && item.mCondition == 80 && item.mRemainingUsageTime == 125.f;
            }));
            EXPECT_TRUE(std::any_of(destination.begin(), destination.end(), [](const auto& item) {
                return item.mOwner.isNull() && item.mCondition == 40 && item.mRemainingUsageTime == 75.f;
            }));
        }
    }

    TEST(ESM4InventoryMechanics, conditionChargeConsumablesAndCostsTransitionExplicitly)
    {
        ESM4::RuntimeInventoryItem weapon{ key(1), 1, 25, 12.f };
        ESM4::InventoryItemDefinition definition{
            key(1), ESM4::InventoryItemType::Weapon, 100, 8.f, 100, 50.f, ESM4::InventorySlotWeapon };
        EXPECT_EQ(ESM4::repairCost(100, 25, 100), 68);
        EXPECT_EQ(ESM4::rechargeCost(12.f, 50.f), 38);
        EXPECT_TRUE(ESM4::repairInventoryItem(weapon, definition));
        EXPECT_TRUE(ESM4::rechargeInventoryItem(weapon, definition));
        EXPECT_EQ(weapon.mCondition, 100);
        EXPECT_EQ(weapon.mCharge, 50.f);
        EXPECT_FALSE(ESM4::repairInventoryItem(weapon, definition));
        std::vector<ESM4::RuntimeInventoryItem> potions{ { key(2), 2 } };
        EXPECT_TRUE(ESM4::consumeInventoryItem(potions, key(2)));
        EXPECT_EQ(ESM4::inventoryCount(potions, key(2)), 1);
    }

    TEST(ESM4InventoryMechanics, marketWorkflowCoversEveryOfficialCategoryAndPersistsEveryOperation)
    {
        ESM4::RuntimeState state;
        state.mPlayer.mReference = ESM::FormKey::dynamic("player", 1);
        state.mPlayer.mCell = key(1000);
        state.mPlayer.mRace = key(1001);
        state.mPlayer.mClass = key(1002);
        ESM4::RuntimeReferenceState merchant;
        merchant.mKey = key(2000);
        merchant.mBase = key(2001);
        merchant.mCell = state.mPlayer.mCell;
        state.mReferences.push_back(std::move(merchant));

        const std::vector<ESM4::InventoryItemDefinition> definitions{
            { key(1), ESM4::InventoryItemType::Ammunition, 1, 0.1f, -1, -1.f,
                ESM4::InventorySlotAmmunition },
            { key(2), ESM4::InventoryItemType::Apparatus, 40, 3.f },
            { key(3), ESM4::InventoryItemType::Armor, 50, 12.f, 100, -1.f, 1u << 2 },
            { key(4), ESM4::InventoryItemType::Book, 25, 1.f },
            { key(5), ESM4::InventoryItemType::Clothing, 10, 1.f, -1, -1.f, 1u << 3 },
            { key(6), ESM4::InventoryItemType::Ingredient, 3, 0.2f, -1, -1.f, 0, false, true },
            { key(7), ESM4::InventoryItemType::Key, 0, 0.f },
            { key(8), ESM4::InventoryItemType::Light, 1, 0.f, -1, -1.f, ESM4::InventorySlotLight,
                false, false, 1000.f },
            { key(9), ESM4::InventoryItemType::Miscellaneous, 5, 0.5f },
            { key(10), ESM4::InventoryItemType::Potion, 30, 0.5f, -1, -1.f, 0, false, true },
            { key(11), ESM4::InventoryItemType::Scroll, 20, 0.2f, -1, -1.f, 0, false, true },
            { key(12), ESM4::InventoryItemType::SigilStone, 500, 1.f, -1, -1.f, 0, false, true },
            { key(13), ESM4::InventoryItemType::SoulGem, 150, 0.4f, -1, -1.f, 0, false, true },
            { key(14), ESM4::InventoryItemType::Weapon, 100, 8.f, 100, 50.f,
                ESM4::InventorySlotWeapon },
        };
        for (const ESM4::InventoryItemDefinition& definition : definitions)
        {
            ESM4::RuntimeInventoryItem item;
            item.mBase = definition.mBase;
            item.mCount = definition.mType == ESM4::InventoryItemType::Ammunition ? 20 : 1;
            item.mCondition = definition.mMaxCondition < 0 ? -1 : 25;
            item.mCharge = definition.mMaxCharge < 0.f ? -1.f : 10.f;
            item.mRemainingUsageTime = definition.mMaxUsageTime;
            ASSERT_TRUE(ESM4::addInventoryItem(state.mPlayer.mInventory, std::move(item)));
        }

        const auto persist = [&] {
            state = ESM4::RuntimeState::deserializeBinary(state.serializeBinary());
            state.validate();
        };
        persist();
        const ESM4::BarterActor player{ 55.f, 60.f };
        const ESM4::BarterActor seller{ 40.f, 50.f };
        std::int32_t proceeds = 0;
        for (const ESM4::InventoryItemDefinition& definition : definitions)
        {
            const std::int32_t before = ESM4::inventoryCount(state.mPlayer.mInventory, definition.mBase)
                + ESM4::inventoryCount(state.mReferences[0].mInventory, definition.mBase);
            ASSERT_EQ(ESM4::transferInventoryItem(state.mPlayer.mInventory,
                          state.mReferences[0].mInventory, definition.mBase, 1),
                1);
            proceeds += ESM4::barterOffer(definition.mValue, false, player, seller, 65.f);
            persist();
            EXPECT_EQ(ESM4::inventoryCount(state.mPlayer.mInventory, definition.mBase)
                    + ESM4::inventoryCount(state.mReferences[0].mInventory, definition.mBase),
                before);
            ASSERT_EQ(ESM4::transferInventoryItem(state.mReferences[0].mInventory,
                          state.mPlayer.mInventory, definition.mBase, 1),
                1);
            persist();
            EXPECT_EQ(ESM4::inventoryCount(state.mPlayer.mInventory, definition.mBase)
                    + ESM4::inventoryCount(state.mReferences[0].mInventory, definition.mBase),
                before);
        }
        EXPECT_GT(proceeds, 0);
        EXPECT_TRUE(state.mReferences[0].mInventory.empty());

        auto weapon = std::ranges::find(state.mPlayer.mInventory, key(14), &ESM4::RuntimeInventoryItem::mBase);
        ASSERT_NE(weapon, state.mPlayer.mInventory.end());
        EXPECT_TRUE(ESM4::repairInventoryItem(*weapon, definitions[13]));
        persist();
        weapon = std::ranges::find(state.mPlayer.mInventory, key(14), &ESM4::RuntimeInventoryItem::mBase);
        ASSERT_NE(weapon, state.mPlayer.mInventory.end());
        EXPECT_EQ(weapon->mCondition, 100);
        EXPECT_TRUE(ESM4::rechargeInventoryItem(*weapon, definitions[13]));
        persist();
        weapon = std::ranges::find(state.mPlayer.mInventory, key(14), &ESM4::RuntimeInventoryItem::mBase);
        ASSERT_NE(weapon, state.mPlayer.mInventory.end());
        EXPECT_EQ(weapon->mCharge, 50.f);

        EXPECT_TRUE(ESM4::consumeInventoryItem(state.mPlayer.mInventory, key(10)));
        persist();
        EXPECT_EQ(ESM4::inventoryCount(state.mPlayer.mInventory, key(10)), 0);
        EXPECT_TRUE(ESM4::setInventoryHotkey(state.mPlayer.mInventory, key(11), 7));
        persist();
        EXPECT_TRUE(ESM4::equipInventoryItem(state.mPlayer.mInventory, definitions[0]));
        persist();
        EXPECT_TRUE(ESM4::equipInventoryItem(state.mPlayer.mInventory, definitions[2]));
        persist();
        EXPECT_TRUE(ESM4::equipInventoryItem(state.mPlayer.mInventory, definitions[7]));
        persist();
        EXPECT_TRUE(ESM4::equipInventoryItem(state.mPlayer.mInventory, definitions[13]));
        persist();
        EXPECT_EQ(state.mPlayer.mInventory.size(), definitions.size() - 1);
    }

    TEST(ESM4InventoryMechanics, MerchantQuoteUsesOnePricePerUnitAndACeilingPerSale)
    {
        const ESM4::BarterTerms terms{ { 40, 50 }, { 40, 50 }, 50, 120 };
        EXPECT_EQ(terms.totalPrice(100, 1, true, 0), 155);
        EXPECT_EQ(terms.totalPrice(100, 3, true, 0), 465);
        EXPECT_EQ(terms.totalPrice(100, 2, false, 0), 90);
        EXPECT_EQ(terms.totalPrice(100, 3, false, 0), 120);
        EXPECT_EQ(terms.totalPrice(100, 0, true, 0), 0);
        EXPECT_EQ(terms.totalPrice(1, -1, false, 0), 0);
        EXPECT_EQ(terms.totalPrice(100, std::numeric_limits<int>::max(), true, 0), 0);
    }

    TEST(ESM4InventoryMechanics, BetterTermsMayBeRefusedAndNeverInvertPrices)
    {
        const ESM4::BarterTerms terms{ { 40, 50 }, { 40, 50 }, 50, 120 };
        EXPECT_TRUE(terms.accepts(0));
        EXPECT_TRUE(terms.accepts(5));
        EXPECT_FALSE(terms.accepts(40));
        EXPECT_LT(terms.unitPrice(100, true, 5), terms.unitPrice(100, true, 0));
        EXPECT_GT(terms.unitPrice(100, false, 5), terms.unitPrice(100, false, 0));
        const ESM4::BarterTerms expert{ { 100, 70 }, { 1, 10 }, 100, 1000 };
        EXPECT_TRUE(expert.accepts(40));
        EXPECT_GE(expert.unitPrice(100, true, 40), 100);
        EXPECT_LE(expert.unitPrice(100, false, 40), 100);
        EXPECT_FALSE(expert.accepts(41));
        EXPECT_FALSE(expert.accepts(-1));
        EXPECT_EQ(expert.unitPrice(100, false, -1), 0);
    }

    TEST(ESM4InventoryMechanics, economyAndLockFormulaBoundariesAreDeterministic)
    {
        const ESM4::BarterActor novice{ 10.f, 40.f };
        const ESM4::BarterActor expert{ 90.f, 60.f };
        EXPECT_LT(ESM4::barterOffer(100, true, expert, novice, 80.f),
            ESM4::barterOffer(100, true, novice, expert, 20.f));
        EXPECT_GT(ESM4::barterOffer(100, false, expert, novice, 80.f),
            ESM4::barterOffer(100, false, novice, expert, 20.f));
        EXPECT_NEAR(ESM4::barterAcceptance(expert, novice, 80.f, 40.f), 0.3f, 0.0001f);
        EXPECT_NEAR(ESM4::barterAcceptance(novice, expert, 20.f, 40.f), -20.3f, 0.0001f);
        EXPECT_NEAR(ESM4::barterAcceptance(expert, novice, 80.f, 100.f), 0.3f, 0.0001f);
        EXPECT_EQ(ESM4::trainingCost(0), 0);
        EXPECT_EQ(ESM4::trainingCost(99), 990);
        EXPECT_EQ(ESM4::trainingCost(100), 0);
        EXPECT_EQ(ESM4::lockpickAutoChance(0, 5, 45.f, 0.3f, -4.f), 0.f);
        EXPECT_EQ(ESM4::lockpickAutoChance(100, 1, 100.f, 0.3f, -4.f), 100.f);
        EXPECT_GT(ESM4::lockpickAutoChance(75, 2, 45.f, 0.3f, -4.f),
            ESM4::lockpickAutoChance(25, 4, 45.f, 0.3f, -4.f));
    }
}

TEST(ESM4InventoryMechanics, OwnershipRankPresenceAndGlobalKeepDifferentInstancesApart)
{
    ESM4::RuntimeInventoryItem item;
    item.mBase = ESM::FormKey::content("items.esm", 1);
    item.mCount = 1;
    item.mOwner = ESM::FormKey::content("items.esm", 2);
    std::vector<ESM4::RuntimeInventoryItem> inventory;
    ASSERT_TRUE(ESM4::addInventoryItem(inventory, item));
    item.mOwnershipRank = -1;
    ASSERT_TRUE(ESM4::addInventoryItem(inventory, item));
    item.mOwnershipRank = -2;
    ASSERT_TRUE(ESM4::addInventoryItem(inventory, item));
    item.mOwnershipRank = 0;
    ASSERT_TRUE(ESM4::addInventoryItem(inventory, item));
    item.mOwnershipGlobal = ESM::FormKey::content("items.esm", 3);
    ASSERT_TRUE(ESM4::addInventoryItem(inventory, item));
    item.mOwnershipGlobal = ESM::FormKey::content("items.esm", 4);
    ASSERT_TRUE(ESM4::addInventoryItem(inventory, item));
    ASSERT_EQ(inventory.size(), 6u);
    for (const auto& instance : inventory) EXPECT_EQ(instance.mCount, 1);
    ASSERT_TRUE(ESM4::addInventoryItem(inventory, item));
    EXPECT_EQ(inventory.size(), 6u);
    EXPECT_EQ(inventory.back().mCount, 2);
}

TEST(ESM4InventoryMechanics, InventoryExtraScaleSeparatesAbsentDefaultAndFiniteValues)
{
    std::vector<ESM4::RuntimeInventoryItem> items;
    ESM4::RuntimeInventoryItem item; item.mBase = ESM::FormKey::content("items.esm",1); item.mCount = 1;
    for (const auto scale : std::array<std::optional<float>,6>{std::nullopt, 1.f, .13f, -2.f, 0.f, -0.f})
    {
        item.mExtraScale = scale;
        ASSERT_TRUE(ESM4::addInventoryItem(items,item));
    }
    ASSERT_EQ(items.size(),5u);
    EXPECT_EQ(items.back().mCount,2);
    ESM4::normalizeInventory(items);
    EXPECT_EQ(items.size(),5u);
    item.mExtraScale = std::numeric_limits<float>::quiet_NaN();
    EXPECT_FALSE(ESM4::addInventoryItem(items,item));
}

TEST(ESM4InventoryMechanics, ScriptedSingletonsPreserveIndependentOwnersBesideLegacyPlainStacks)
{
    // Actual second Nirnroot acquisition reached two live owners, but capture
    // merged them into one count-2 item and made the save invalid.
    ESM4::RuntimeInventoryItem first;
    first.mBase = ESM::FormKey::content("Oblivion.esm", 0x4e940);
    first.mCount = 1;
    first.mScriptOwner = ESM::FormKey::dynamic("inventory-script", 1);
    auto second = first;
    second.mScriptOwner = ESM::FormKey::dynamic("inventory-script", 2);
    auto plain = first;
    plain.mScriptOwner = {};
    const std::array acquired{first, second, plain, plain};
    auto stackedPlain = plain;
    stackedPlain.mCount = 2;
    for (bool normalize : {false, true})
    {
        SCOPED_TRACE(normalize);
        std::vector<ESM4::RuntimeInventoryItem> inventory;
        if (normalize)
        {
            inventory.assign(acquired.begin(), acquired.end());
            ESM4::normalizeInventory(inventory);
        }
        else
        {
            for (const auto& item : acquired) ASSERT_TRUE(ESM4::addInventoryItem(inventory, item));
        }
        EXPECT_EQ(ESM4::inventoryCount(inventory, first.mBase), 4);
        ASSERT_EQ(inventory.size(), 3u);
        EXPECT_EQ(inventory[0], first);
        EXPECT_EQ(inventory[1], second);
        EXPECT_EQ(inventory[2], stackedPlain);
    }
}

TEST(ESM4InventoryMechanics, ManualLockpickGeometryAndSkill)
{
    using namespace Oblivion::Lockpick;
    for (int n = 1; n <= static_cast<int>(MaxTumblers); ++n)
    {
        int active = 0;
        for (int slot = 0; slot < static_cast<int>(MaxTumblers); ++slot)
        {
            const int index = tumbler(n, slot);
            if (index == -1)
                continue;
            EXPECT_EQ(active++, index);
            EXPECT_EQ(column(n, index), slot);
            EXPECT_EQ(column(n, n - index - 1), static_cast<int>(MaxTumblers) - slot - 1);
        }
        EXPECT_EQ(active, n);
    }
    EXPECT_FLOAT_EQ(riseSeconds(0, 0), .48f);
    EXPECT_FLOAT_EQ(riseSeconds(3, 2), .32f);
    EXPECT_FLOAT_EQ(holdSeconds(-1), .15f);
    EXPECT_FLOAT_EQ(holdSeconds(50), .22f);
    EXPECT_FLOAT_EQ(holdSeconds(101), .29f);
    EXPECT_FLOAT_EQ(FallSeconds, .28f);
    EXPECT_EQ(droppedTumblers(24), 4);
    EXPECT_EQ(droppedTumblers(25), 3);
    EXPECT_EQ(droppedTumblers(100), 0);
}

TEST(ESM4InventoryMechanics, NativeHotkeysIncludeUnassignedAndEightInventorySlots)
{
    EXPECT_FALSE(Oblivion::validHotkey(-2));
    for (int key = -1; key <= 7; ++key)
        EXPECT_TRUE(Oblivion::validHotkey(key));
    EXPECT_FALSE(Oblivion::validHotkey(8));
}

TEST(ESM4InventoryMechanics, ImportedAndAddedItemsClearInvalidHotkeys)
{
    for (auto invalid : { -2, 8, 127 })
    {
        ESM4::RuntimeInventoryItem item;
        item.mBase = ESM::FormKey::content("mod.esp", 17);
        item.mCount = 1;
        item.mHotkey = invalid;
        std::vector<ESM4::RuntimeInventoryItem> items;
        ASSERT_TRUE(ESM4::addInventoryItem(items, item));
        ASSERT_EQ(items.size(), 1u);
        EXPECT_EQ(items.front().mHotkey, -1);
        items.front().mHotkey = invalid;
        ESM4::normalizeInventory(items);
        EXPECT_EQ(items.front().mHotkey, -1);
    }
}

TEST(ESM4InventoryMechanics, TimedModifierSentinelsAreNeverStatIndices)
{
    ESM4::RuntimeMeleeEnchantmentModifier modifier{ ESM::FormKey::content("mod.esp", 17),
        ESM::FormKey::dynamic("player", 1), 49, 1, 3 };
    for (auto target : { 49, 255 })
    {
        modifier.mActorValue = target;
        modifier.mDelta = 1;
        EXPECT_NO_THROW(modifier.validate());
        modifier.mDelta = -1;
        EXPECT_THROW(modifier.validate(), std::runtime_error);
    }
    modifier.mActorValue = 72;
    EXPECT_THROW(modifier.validate(), std::runtime_error);
}

TEST(ESM4InventoryMechanics, TutorialPoisonRequiresAllFourObservedInputs)
{
    using Recipe = ESM4::NoviceAlchemyPoison;
    EXPECT_TRUE(Recipe::supports(5, 40, 50, 10));
    EXPECT_FALSE(Recipe::supports(6, 40, 50, 10));
    EXPECT_FALSE(Recipe::supports(5, 41, 50, 10));
    EXPECT_FALSE(Recipe::supports(5, 40, 51, 10));
    EXPECT_FALSE(Recipe::supports(5, 40, 50, 11));
}

TEST(OblivionLessons, PriceSkillAndPlayerLevelLimitAreIndependent)
{
    ESM4::TrainingOffer lesson{ 29, 70, 69, 4, 690 };
    EXPECT_TRUE(lesson.available());
    EXPECT_EQ(lesson.price(), 690);
    lesson.mGold = 689;
    EXPECT_FALSE(lesson.available());
    lesson.mGold = 1000;
    lesson.mLessons = 5;
    EXPECT_FALSE(lesson.available());
    lesson.mLessons = 0;
    lesson.mBase = 70;
    EXPECT_FALSE(lesson.available());
    lesson.mBase = lesson.mMaximum = 100;
    EXPECT_FALSE(lesson.available());
}

TEST(OblivionLessons, AbsentCountAndInvalidSavedCounters)
{
    ESM4::RuntimePlayerState player;
    EXPECT_EQ(ESM4::lessonsTaken(player), 0);
    player.mActorValues[ESM4::TrainingCountKey] = 5;
    EXPECT_EQ(ESM4::lessonsTaken(player), 5);
    for (const double value : { -1., 0.5, 6., std::numeric_limits<double>::quiet_NaN() })
    {
        player.mActorValues[ESM4::TrainingCountKey] = value;
        EXPECT_THROW(ESM4::lessonsTaken(player), std::invalid_argument);
    }
}

TEST(OblivionPersuasion, WheelUsesTheAuthoredQuadrantsAndNoCentralAction)
{
    using namespace Oblivion::Persuasion;
    EXPECT_EQ(hit(0.f, -.6f), Admire);
    EXPECT_EQ(hit(.6f, .05f), Joke);
    EXPECT_EQ(hit(.05f, .6f), Coerce);
    EXPECT_EQ(hit(-.6f, 0.f), Boast);
    EXPECT_EQ(hit(0.f, 0.f), -1);
    EXPECT_EQ(hit(1.f, 1.f), -1);
}

TEST(OblivionPersuasion, OneOfEachReactionAndOnlyOneUsePerRound)
{
    using namespace Oblivion::Persuasion;
    Round round;
    round.prepare(31, 25, 50, 8);
    auto attitudes = round.mReactions;
    std::sort(attitudes.begin(), attitudes.end());
    EXPECT_EQ(attitudes, (std::array{ -2, -1, 1, 2 }));
    EXPECT_FALSE(round.start(round.mLimit, 17));
    ASSERT_TRUE(round.start(10, 17));
    EXPECT_FALSE(round.start(10, 123));
    const auto sizes = round.mSizes;
    ASSERT_TRUE(round.rotate());
    EXPECT_EQ(round.mSizes[1], sizes[0]);
    EXPECT_FALSE(round.rotate());
    for (int i = 0; i < ActionCount; ++i)
    {
        ASSERT_TRUE(round.selectable(i));
        EXPECT_EQ(round.score(i) > 0, round.mReactions[i] > 0);
        const auto before = round.mSizes;
        round.choose(i, 42);
        EXPECT_FALSE(round.selectable(i));
        EXPECT_EQ(round.choose(i, 42), 0);
        EXPECT_EQ(round.mSizes[0], before[3]);
        EXPECT_EQ(round.mPlaying, i < ActionCount - 1);
    }
    EXPECT_EQ(round.decay(10), 0);
    ASSERT_TRUE(round.start(10, 18));
    EXPECT_TRUE(round.selectable(0));
    EXPECT_TRUE(round.rotate());
}

TEST(OblivionPersuasion, RankPerksDecayAndCaps)
{
    using namespace Oblivion::Persuasion;
    Round novice;
    Round master;
    novice.prepare(51, 5, 0, 1);
    master.prepare(51, 100, 0, 1);
    EXPECT_EQ(novice.mReactions, master.mReactions);
    ASSERT_TRUE(novice.start(20, 8));
    ASSERT_TRUE(master.start(20, 8));
    EXPECT_FALSE(novice.rotate());
    EXPECT_EQ(novice.decay(1.5f), 0);
    EXPECT_EQ(novice.decay(.5f), 1);
    EXPECT_EQ(master.decay(2.f), 0);
    EXPECT_EQ(master.decay(2.f), 1);
    EXPECT_LT(master.bribeCost(5), novice.bribeCost(5));
    EXPECT_EQ(master.bribeGain(99), 1);
    EXPECT_EQ(master.bribeGain(100), 0);
    for (int i = 0; i < ActionCount; ++i)
    {
        EXPECT_GE(master.score(i), novice.score(i));
        master.choose(i, 40);
        if (novice.score(i) > 0)
            EXPECT_EQ(novice.choose(i, novice.mLimit - 1), 1);
        else
            EXPECT_EQ(novice.choose(i, 0), 0);
    }
}

TEST(OblivionPersuasion, BribeQuotesFollowBothLevelsAndSpeechcraft)
{
    // Original PC quotes with a level 12 speaker at Speechcraft 36.
    Oblivion::Persuasion::Round round;
    round.prepare(1, 15, 36, 12);
    for (const auto& [level, price] : std::array{ std::pair{ 1, 14 }, std::pair{ 5, 30 }, std::pair{ 10, 57 },
             std::pair{ 20, 123 }, std::pair{ 30, 205 }, std::pair{ 40, 300 } })
        EXPECT_NEAR(round.bribeCost(level), price, 1);
    for (const auto& [disposition, gain] : std::array{ std::pair{ 20, 14 }, std::pair{ 32, 11 }, std::pair{ 48, 7 },
             std::pair{ 55, 5 }, std::pair{ 62, 2 }, std::pair{ 65, 2 } })
        EXPECT_NEAR(round.bribeGain(disposition), gain, 1);
    EXPECT_FALSE(round.start(55, 6));
    EXPECT_TRUE(round.start(54, 6));
    round.prepare(1, 15, 36, 40);
    EXPECT_EQ(round.bribeCost(1), 25);
    round.prepare(1, 15, 100, 12);
    EXPECT_NEAR(round.bribeCost(10), 68, 1);
    EXPECT_NEAR(round.bribeGain(20), 8, 1);
    round.prepare(1, 100, 36, 12);
    EXPECT_EQ(round.bribeCost(1), 2);
    EXPECT_NEAR(round.bribeCost(40), 137, 1);
    EXPECT_NEAR(round.bribeGain(20), 23, 1);
    EXPECT_EQ(round.bribeGain(95), 0);
    EXPECT_FALSE(round.start(84, 6));
    EXPECT_TRUE(round.start(82, 6));
}

TEST(ESM4Repair, JourneymanRepairsEnchantmentsAndExpertCanOverRepair)
{
    EXPECT_FALSE(ESM4::canRepairEnchantment(49));
    EXPECT_TRUE(ESM4::canRepairEnchantment(50));
    EXPECT_EQ(ESM4::repairLimit(200, 74), 200);
    EXPECT_EQ(ESM4::repairLimit(200, 75), 250);
    EXPECT_EQ(ESM4::repairLimit(200, 100), 250);
    EXPECT_EQ(ESM4::repairLimit(std::numeric_limits<int>::max(), 75), std::numeric_limits<int>::max());
    EXPECT_EQ(ESM4::repairedCondition(200, ESM4::repairLimit(200, 75), 79), 250.f);
    EXPECT_FALSE(ESM4::repairedCondition(250, ESM4::repairLimit(200, 75), 79));
}

TEST(ESM4InventoryMechanics, SoulTrapFitsTheSmallestSuitableGemAndReservesBlackGemsForNpcs)
{
    using ESM4::soulGemPriority;
    EXPECT_FALSE(soulGemPriority(0, false, 5, false, false));
    EXPECT_FALSE(soulGemPriority(3, false, 2, false, false));
    EXPECT_FALSE(soulGemPriority(5, true, 5, false, true));
    EXPECT_TRUE(soulGemPriority(5, true, 5, true, false));
    const auto petty = soulGemPriority(1, false, 1, false, false);
    const auto reusable = soulGemPriority(1, false, 5, false, true);
    const auto grand = soulGemPriority(1, false, 5, false, false);
    const auto black = soulGemPriority(1, false, 5, true, false);
    ASSERT_TRUE(petty && reusable && grand && black);
    EXPECT_LT(*petty, *reusable);
    EXPECT_LT(*reusable, *grand);
    EXPECT_LT(*grand, *black);
}

TEST(ESM4InventoryMechanics, RechargingRetainsFractionalChargeWithoutOverfillingOrWastingSouls)
{
    EXPECT_EQ(ESM4::applySoul(4.5f, 300, 150), 154.5f);
    EXPECT_EQ(ESM4::applySoul(155, 300, 150), 300.f);
    EXPECT_FALSE(ESM4::applySoul(300, 300, 150));
    EXPECT_FALSE(ESM4::applySoul(-1, 300, 150));
    EXPECT_FALSE(ESM4::applySoul(2, 300, 0));
    EXPECT_FALSE(ESM4::applySoul(2, std::numeric_limits<float>::infinity(), 150));
    EXPECT_FALSE(ESM4::applySoul(std::numeric_limits<float>::quiet_NaN(), 300, 150));
}
