#pragma once

#include <games/oblivion/rules/inventorymechanics.hpp>

#include <optional>
#include <string>

namespace MWBase
{
    class World;
}

namespace MWWorld
{
    class Ptr;
    class ConstPtr;
}

namespace Oblivion::Ui
{
    // Shared by the crosshair readout and the inventory columns. Values
    // absent for this kind of record should leave the corresponding icon hidden.
    struct ItemDetails
    {
        ESM4::InventoryItemType mType;
        int mValue;
        float mWeight;
        std::optional<int> mCondition;
        std::optional<int> mDamage;
        std::optional<int> mArmor;
        std::optional<float> mQuality;
    };

    struct ItemRatings;
    std::optional<ItemDetails> itemDetails(
        const MWBase::World& world, const MWWorld::Ptr& ptr, const ItemRatings* ratings = nullptr);

    struct ItemStatus
    {
        int mFlags = 0;
        std::string mIcon;
    };

    ItemStatus itemStatus(const MWBase::World& world, const MWWorld::ConstPtr& item, bool broken, bool carried);
}
