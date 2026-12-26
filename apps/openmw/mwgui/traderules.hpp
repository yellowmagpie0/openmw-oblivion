#pragma once

#include "../mwclass/itemrules.hpp"

namespace MWGui
{
    class TradeItemModel;

    struct TradeRules
    {
        enum class Result { InvalidOffer, Rejected, Completed };
        bool (*mFixedPrice)(const MWWorld::Ptr&);
        int (*mBudget)(const MWWorld::Ptr&);
        Result (*mSubmit)(const MWWorld::Ptr&, TradeItemModel& player, TradeItemModel& seller, int balance, int offer);
        bool mSeparatePurse;
        void (*mReportRejection)(const MWWorld::Ptr& merchant);
    };

    inline const TradeRules* fixedPriceTrade(const MWWorld::Ptr& merchant)
    {
        const auto* rules = MWClass::itemRules().mTrade;
        return rules && rules->mFixedPrice(merchant) ? rules : nullptr;
    }
}
