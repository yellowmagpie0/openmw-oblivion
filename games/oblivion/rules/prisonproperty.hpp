#pragma once

#include "crimerules.hpp"
#include "inventorymechanics.hpp"

#include <optional>
#include <set>
#include <utility>

namespace ESM4
{
    enum class PrisonTransfer { Fine, Admission, Release };

    struct PrisonProperty
    {
        std::vector<RuntimeInventoryItem> mPlayer;
        std::vector<RuntimeInventoryItem> mEvidence;
        bool mRemovedEquipment = false;
    };

    // Work on detached inventories. A failed charge or merge must leave both
    // live owners unchanged. Individual stacks carry their own ownership.
    inline std::optional<PrisonProperty> preparePrisonProperty(PrisonProperty items, PrisonTransfer transfer,
        const ESM::FormKey& playerBase, const std::set<ESM::FormKey>& questItems,
        const ESM::FormKey& gold, int fine, const ESM::FormKey& lockpick)
    {
        if (transfer == PrisonTransfer::Fine
            && (fine < 0 || removeInventoryItem(items.mPlayer, gold, fine) != fine))
            return std::nullopt;

        const bool release = transfer == PrisonTransfer::Release;
        auto& source = release ? items.mEvidence : items.mPlayer;
        auto& destination = release ? items.mPlayer : items.mEvidence;
        std::vector<RuntimeInventoryItem> kept;
        bool keptPick = false;
        for (auto& item : source)
        {
            const bool protectedItem = item.mBoundSource || questItems.contains(item.mBase);
            const bool transferItem = release
                ? servedReleaseReturnsInstance({ item.mCount, true, item.mOwner, playerBase })
                : !protectedItem && (transfer == PrisonTransfer::Admission
                      || fineConfiscatesInstance({ item.mCount, false, true, item.mOwner, playerBase, {} }));
            if (!transferItem)
            {
                kept.push_back(std::move(item));
                continue;
            }
            if (transfer == PrisonTransfer::Admission && !keptPick && item.mBase == lockpick)
            {
                keptPick = true;
                kept.push_back(item);
                kept.back().mCount = 1;
                if (--item.mCount == 0)
                    continue;
            }
            items.mRemovedEquipment |= item.mEquippedSlots != 0;
            item.mEquippedSlots = 0;
            item.mHotkey = Oblivion::UnassignedHotkey;
            item.mNegativeCount = false;
            if (!addInventoryItem(destination, std::move(item)))
                return std::nullopt;
        }
        source.swap(kept);
        return items;
    }
}
