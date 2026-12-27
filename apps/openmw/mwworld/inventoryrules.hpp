#pragma once

#include "../mwclass/itemrules.hpp"
#include "containerstore.hpp"
#include "equipmentnotification.hpp"

namespace MWWorld
{
    struct InventoryRules
    {
        ContainerStore::WeightAdjustment mWeight;
        bool (*mStacks)(const ConstPtr&, const ConstPtr&);
        void (*mChanged)(const ContainerStore&, const ConstPtr&, int);
        void (*mEquipped)(const Ptr&, const Ptr&);
        std::unique_ptr<EquipmentNotification> (*mPrepareUnequip)(const Ptr&, const Ptr&);
        void (*mReleaseRightHand)(const Ptr&);
        std::uint32_t (*mSlots)(const Ptr&, int slot);
        std::pair<ESM::RefId, int> (*mProject)(const ESMStore&, const ESMStore* incoming, const ESM::RefId&);
        bool mKeepOwnership;
        // The transferred reference may be a split copy. Keep the original
        // container available when deciding ownership before stack merging.
        Ptr (*mReceive)(const Ptr& receiver, const Ptr& source, const Ptr& transferred, int count,
            bool allowAutoEquip) = nullptr;
    };

    inline void notifyInventoryChange(const ContainerStore& store, const ConstPtr& item, int delta)
    {
        if (const auto* rules = MWClass::itemRules().mInventory)
            rules->mChanged(store, item, delta);
    }
}
