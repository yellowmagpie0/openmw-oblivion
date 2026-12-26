#ifndef OPENMW_COMPONENTS_ESM4_INVENTORYMECHANICS_H
#define OPENMW_COMPONENTS_ESM4_INVENTORYMECHANICS_H

#include <cstdint>
#include <vector>

#include <games/oblivion/state/runtimestate.hpp>

namespace ESM4
{
    inline constexpr std::uint32_t InventorySlotWeapon = 1u << 16;
    inline constexpr std::uint32_t InventorySlotAmmunition = 1u << 17;
    inline constexpr std::uint32_t InventorySlotLight = 1u << 18;
    inline constexpr std::uint32_t InventorySlotMask = (InventorySlotLight << 1) - 1;

    enum class InventoryItemType : std::uint8_t
    {
        Ammunition,
        Apparatus,
        Armor,
        Book,
        Clothing,
        Ingredient,
        Key,
        Light,
        Miscellaneous,
        Potion,
        Scroll,
        SigilStone,
        SoulGem,
        Weapon,
    };

    struct InventoryItemDefinition
    {
        ESM::FormKey mBase;
        InventoryItemType mType = InventoryItemType::Miscellaneous;
        std::int32_t mValue = 0;
        float mWeight = 0.f;
        std::int32_t mMaxCondition = -1;
        float mMaxCharge = -1.f;
        std::uint32_t mSlots = 0;
        bool mChooseOneSlot = false;
        bool mConsumable = false;
        float mMaxUsageTime = -1.f;
        // TES4 marks edible ALCH records with the ENIT food bit. Keep it
        // distinct from mConsumable because ordinary potions are usable but
        // are not valid Eat-package targets.
        bool mFood = false;
        // Base-record flag 0x400 is Quest Item for inventory objects.
        // This is content metadata, not additional saved instance state.
        bool mQuestItem = false;
    };

    struct BarterParameters
    {
        float mActorLuckSkillMult = 0.4f;
        float mHaggleDispositionMult = 0.5f;
        float mHaggleBase = 0.55f;
        float mBuyBase = 1.55f;
        float mBuyMult = -0.0045f;
        float mSellBase = 0.45f;
        float mSellMult = 0.0045f;
    };

    struct BarterActor
    {
        float mMercantile = 0.f;
        float mLuck = 50.f;
    };

    struct BarterTerms
    {
        static constexpr int MaxHaggle = 40;
        BarterActor mPlayer;
        BarterActor mMerchant;
        float mDisposition;
        int mBudget;

        int unitPrice(int value, bool buying, int haggle) const;
        int totalPrice(int value, int count, bool buying, int haggle) const;
        bool accepts(int haggle) const;
    };

    // Original signed base/change representation, not physical stack totals.
    // Caller resolves the base and change-entry presence before querying.
    std::int32_t nativeInventoryCountMagnitude(std::int32_t count);
    std::int32_t nativeInventoryCount(
        std::int32_t rawBaseCount, std::int32_t changeDelta, bool hasChangeEntry);
    // Update an existing native change entry. The AddItem command separately
    // excludes zero requests; entry creation and instance handling are external.
    std::int32_t nativeAddItemChangeDelta(
        std::int32_t rawBaseCount, std::int32_t changeDelta, std::int32_t requested);

    void normalizeInventory(std::vector<RuntimeInventoryItem>& inventory);
    std::int32_t inventoryCount(
        const std::vector<RuntimeInventoryItem>& inventory, const ESM::FormKey& base);
    bool addInventoryItem(std::vector<RuntimeInventoryItem>& inventory, RuntimeInventoryItem item);
    std::int32_t removeInventoryItem(
        std::vector<RuntimeInventoryItem>& inventory, const ESM::FormKey& base, std::int32_t count);
    std::int32_t transferInventoryItem(std::vector<RuntimeInventoryItem>& source,
        std::vector<RuntimeInventoryItem>& destination, const ESM::FormKey& base, std::int32_t count);

    bool equipInventoryItem(std::vector<RuntimeInventoryItem>& inventory,
        const InventoryItemDefinition& definition, std::uint32_t preferredSlot = 0);
    bool unequipInventoryItem(std::vector<RuntimeInventoryItem>& inventory, const ESM::FormKey& base);
    bool setInventoryHotkey(
        std::vector<RuntimeInventoryItem>& inventory, const ESM::FormKey& base, std::int32_t hotkey);
    bool consumeInventoryItem(std::vector<RuntimeInventoryItem>& inventory, const ESM::FormKey& base);
    bool repairInventoryItem(RuntimeInventoryItem& item, const InventoryItemDefinition& definition);
    bool rechargeInventoryItem(RuntimeInventoryItem& item, const InventoryItemDefinition& definition);

    float effectiveBarterSkill(const BarterActor& actor, const BarterParameters& parameters = {});
    std::int32_t barterOffer(std::int32_t baseValue, bool playerBuys, const BarterActor& player,
        const BarterActor& merchant, float disposition, const BarterParameters& parameters = {});
    float barterAcceptance(const BarterActor& player, const BarterActor& merchant, float disposition,
        float sliderPosition, const BarterParameters& parameters = {});
    std::int32_t repairCost(
        std::int32_t baseValue, std::int32_t condition, std::int32_t maxCondition, float costMultiplier = 0.9f);
    std::int32_t rechargeCost(float charge, float maxCharge, float costMultiplier = 1.f);
    std::int32_t trainingCost(std::int32_t currentSkill, float costMultiplier = 10.f);
    float lockpickAutoChance(std::int32_t security, std::int32_t tumblers, float autoBase,
        float difficultyMultiplier, float autoOffset);
}

#endif
