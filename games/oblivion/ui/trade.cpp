#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/merchantterms.hpp>
#include "dialogue.hpp"
#include "windows.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwgui/tradeitemmodel.hpp>
#include <apps/openmw/mwgui/traderules.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>

namespace Oblivion
{
    namespace
    {
        using Result = MWGui::TradeRules::Result;

        Result submit(const MWWorld::Ptr& merchant, MWGui::TradeItemModel& player, MWGui::TradeItemModel& seller,
            int balance, int offer)
        {
            const auto& bought = player.getItemsBorrowedToUs();
            const auto& sold = seller.getItemsBorrowedToUs();
            const bool buying = sold.empty() && bought.size() == 1;
            const bool selling = bought.empty() && sold.size() == 1;
            const auto& lines = buying ? bought : sold;
            if ((!buying && !selling) || lines.front().mCount != 1
                || balance == 0 || balance != offer
                || (buying ? balance > 0 : balance < 0))
                return Result::InvalidOffer;
            const MWWorld::Ptr item = lines.front().mBase;
            const int price = std::abs(balance);
            auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorldOrNull());
            // Clear UI reservations before stock publication can refresh it.
            seller.abort();
            player.abort();
            const bool completed = world && MWWorld::Game::tradeMerchantItem(*world, merchant, item, 1, price, buying);
            return completed ? Result::Completed : Result::Rejected;
        }
    }

    const MWGui::TradeRules& tradeRules()
    {
        static constexpr MWGui::TradeRules rules{
            [](const MWWorld::Ptr& merchant) { return merchant.getType() == ESM::REC_NPC_4; },
            [](const MWWorld::Ptr& merchant) {
                auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorldOrNull());
                return world ? MWWorld::merchantBudget(*world, merchant) : 0;
            },
            submit,
            true,
            [](const MWWorld::Ptr& merchant) { playMenuResponse(merchant, "BarterFail", true); },
        };
        return rules;
    }
}
