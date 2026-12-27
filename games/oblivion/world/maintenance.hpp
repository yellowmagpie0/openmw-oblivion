#pragma once

#include <apps/openmw/mwworld/ptr.hpp>

#include <optional>
#include <span>
#include <vector>

namespace MWWorld
{
    class ESMStore;
    class World;

    enum class Maintenance { Hammer, Repair, Soul, Recharge };

    struct ServiceItem
    {
        Ptr mItem;
        float mCurrent;
        float mMaximum;
        int mCount;
        int mPrice;
        bool mEnabled;
        bool operator==(const ServiceItem&) const = default;
    };

    struct MaintenanceList
    {
        int mFunds = 0;
        int mSoul = 0;
        std::vector<ServiceItem> mItems;
    };

    int soulPoints(const ESMStore& store, const Ptr& gem);
    int soulCapacity(const ESMStore& store, const Ptr& gem);
    std::optional<MaintenanceList> serviceItems(World& world, Maintenance mode, const Ptr& provider);
    bool serviceInventory(World& world, Maintenance mode, const Ptr& provider, std::span<const ServiceItem> orders);
}
