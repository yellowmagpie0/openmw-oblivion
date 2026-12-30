#include "dialogue.hpp"
#include "exchange.hpp"
#include "numberpanel.hpp"
#include "haggle.hpp"
#include "service.hpp"

#include <apps/openmw/mwgui/countdialog.hpp>
#include <apps/openmw/mwgui/inventorywindow.hpp>
#include <apps/openmw/mwgui/tradeitemmodel.hpp>
#include <apps/openmw/mwgui/tradewindow.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/containerstore.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/merchantterms.hpp>

#include <MyGUI_InputManager.h>

#include <algorithm>
#include <format>
#include <limits>
#include <vector>

namespace Oblivion::Ui
{
    namespace
    {
        using namespace MWGui;
        using MWBase::Environment;
        using MWWorld::Game;
        using MWWorld::Ptr;

        class Negotiation final : public NumberPanel
        {
            ESM4::BarterTerms mTerms{};
            std::string mOfValue;

        public:
            Negotiation(MyGUI::Widget& parent, MenuFactory menus, Command accept, Command cancel)
                : NumberPanel(parent, menus, "menus/negotiate_menu.xml", "negotiate", "okay",
                    std::move(accept), std::move(cancel))
            {
            }

            void prepare(std::string_view name, const ESM4::BarterTerms& terms, int position)
            {
                mTerms = terms;
                const RecordLabels labels{ Environment::get().getWorld()->getStore() };
                mOfValue = Misc::StringUtils::lowerCase(labels.reply(0x7ac75, "of value"));
                const int skill = static_cast<int>(std::clamp(terms.mMerchant.mMercantile, 0.f, 100.f));
                mView->set("negotiate_display_text", "string",
                    name.empty() ? mView->string("_haggle") : std::string(name));
                mView->set("negotiate_mercantile_text", "string",
                    std::format("{} {}", mView->string("_mercantile"), serviceRank(labels.skillRanks(), skill)));
                mView->set("negotiate_disposition_text", "string",
                    std::format("{} {:.0f}", mView->string("_disposition"), mTerms.mDisposition));
                range(0, ESM4::BarterTerms::MaxHaggle, position);
            }

            void redraw() override
            {
                mView->set("negotiate_buy_text", "string",
                    tradeRate(mView->string("_buyingitemsat"), mTerms.unitPrice(100, true, value()), mOfValue));
                mView->set("negotiate_sell_text", "string",
                    tradeRate(mView->string("_sellingitemsat"), mTerms.unitPrice(100, false, value()), mOfValue));
                NumberPanel::redraw();
            }
        };

        class BarterWindow final : public ExchangeWindow
        {
            TradeWindow& mTrade;
            Ptr mMerchant;
            std::vector<Ptr> mStock;
            std::optional<ESM4::BarterTerms> mTerms;
            std::unique_ptr<HaggleDialog> mHaggle;
            bool mRefresh = false;

            struct Order
            {
                Ptr mItem;
                bool mBuying = false;
                int mCount = 0;
                int mPrice = 0;
            };
            Order mOrder;

            static MWWorld::World& world()
            {
                return dynamic_cast<MWWorld::World&>(*Environment::get().getWorld());
            }

            bool current()
            {
                if (!isVisible() || mMerchant.isEmpty() || mOrder.mItem.isEmpty())
                    return false;
                auto* model = mOrder.mBuying ? otherModel() : mInventory.getModel();
                if (!model)
                    return false;
                for (std::size_t i = 0; i < model->getItemCount(); ++i)
                {
                    const auto stack = model->getItem(static_cast<int>(i));
                    if (stack.mBase == mOrder.mItem)
                        return stack.mCount >= static_cast<std::size_t>(mOrder.mCount);
                }
                return false;
            }

            void purchase()
            {
                if (!current())
                    return;
                const auto order = std::exchange(mOrder, {});
                mRefresh = true;
                // Item merchants ask for confirmation even if the player
                // cannot afford the stack. Recheck gold on acceptance.
                if (order.mBuying)
                {
                    const auto player = world().getPlayerPtr();
                    const auto funds = player.getClass().getContainerStore(player).count(MWWorld::ContainerStore::sGoldId);
                    if (funds < order.mPrice)
                    {
                        playMenuResponse(mMerchant, "BarterFail", true);
                        insufficientGold(world().getStore(), funds, order.mPrice);
                        return;
                    }
                }
                const bool completed = Game::tradeMerchantItem(world(), mMerchant, order.mItem, order.mCount,
                    order.mPrice, order.mBuying, mTrade.getHagglePosition());
                if (!isVisible() || mMerchant.isEmpty())
                    return;
                if (completed)
                    playMenuResponse(mMerchant, order.mBuying ? "BarterBuyItem" : "BarterSellItem");
                else
                    playMenuResponse(mMerchant, "BarterFail", true);
            }

            void confirm(MyGUI::Widget*, std::size_t count)
            {
                if (count == 0 || count > std::numeric_limits<int>::max() || !mTerms)
                    return;
                mOrder.mCount = static_cast<int>(count);
                if (!current())
                    return;
                auto& view = mPanel->view();
                const auto& item = mOrder.mItem;
                mOrder.mPrice = mTerms->totalPrice(MWWorld::oblivionTradeValue(world(), item, mOrder.mBuying),
                    mOrder.mCount, mOrder.mBuying, mTrade.getHagglePosition());
                if (mOrder.mPrice <= 0)
                {
                    playMenuResponse(mMerchant, "BarterFail", true);
                    Environment::get().getWindowManager()->messageBox(std::format("{} / {}",
                        currency(world().getStore(), mTerms->mBudget),
                        currency(world().getStore(), mOrder.mPrice)), ShowInDialogueMode_Never);
                    return;
                }
                confirmService(offerQuestion(world().getStore(), view, mOrder.mBuying ? Offer::Buy : Offer::Sell,
                    item.getClass().getName(item), mOrder.mCount, mOrder.mPrice), this, &BarterWindow::purchase);
            }

        public:
            BarterWindow(MenuFactory menus, InventoryWindow& inventory, TradeWindow& trade)
                : ExchangeWindow(menus, inventory, trade)
                , mTrade(trade)
            {
            }

            void setPtr(const Ptr& merchant) override
            {
                mMerchant = merchant;
                mStock.clear();
                world().getContainersOwnedBy(merchant, mStock);
                ExchangeWindow::setPtr(merchant);
            }

            void clear() override
            {
                mMerchant = {};
                mStock.clear();
                mTerms.reset();
                mOrder = {};
                mRefresh = false;
                if (mHaggle && mHaggle->isVisible())
                    mHaggle->setVisible(false);
                ExchangeWindow::clear();
            }

            void onClose() override
            {
                ExchangeWindow::onClose();
                if (!Environment::get().getWindowManager()->containsMode(GM_Barter))
                    clear();
            }

            void onResChange(int width, int height) override
            {
                ExchangeWindow::onResChange(width, height);
                if (mHaggle)
                    mHaggle->onResChange(width, height);
            }

            ItemModel* otherModel() override { return mTrade.getTradeModel(); }
            bool pending() const override { return mRefresh || mTrade.hasPendingUpdate(); }

            void configure(MenuView& view) override
            {
                mRefresh = false;
                mTerms = MWWorld::merchantTerms(world(), mMerchant);
                view.set("containermenu", "user9", mTerms ? 2 : 1);
                view.set("containermenu", "user11", std::string(mMerchant.getClass().getName(mMerchant)));
                view.set("containermenu", "user12", mTerms ? mTerms->mBudget : 0);
            }

            bool offer(ItemRow& item, bool buying) override
            {
                if (!mTerms || mStock.empty() || (item.mStack.mFlags & ItemStack::Flag_Bound))
                    return false;
                const auto& ptr = item.mStack.mBase;
                if ((buying && ptr.getContainerStore() != &mMerchant.getClass().getContainerStore(mMerchant)
                        && std::ranges::none_of(mStock, [&](const Ptr& chest) {
                            return ptr.getContainerStore() == &chest.getClass().getContainerStore(chest);
                        }))
                    || (!buying && (item.mStack.mFlags & ItemStack::Flag_Quest))
                    || !MWWorld::canOfferMerchantItem(world(), mMerchant, ptr, buying))
                    return false;
                item.mDetails.mValue = mTerms->totalPrice(
                    MWWorld::oblivionTradeValue(world(), ptr, buying), 1, buying, mTrade.getHagglePosition());
                return item.mDetails.mValue > 0;
            }

            void transfer(int index, bool buying) override
            {
                auto* model = buying ? otherModel() : mInventory.getModel();
                if (!model)
                    return;
                const auto stack = model->getItem(index);
                mOrder = { stack.mBase, buying };
                const auto& input = MyGUI::InputManager::getInstance();
                // Each scripted purchase delivers a separate physical item and OnAdd.
                const bool single = input.isControlPressed() || (buying && MWWorld::startsPurchaseScript(world(), stack.mBase));
                const int count = single ? 1 : static_cast<int>(stack.mCount);
                if (count > 1 && !input.isShiftPressed())
                {
                    auto* box = Environment::get().getWindowManager()->getCountDialog();
                    box->eventOkClicked.clear();
                    box->eventOkClicked += MyGUI::newDelegate(this, &BarterWindow::confirm);
                    box->openCountDialog({}, {}, count);
                }
                else
                    confirm(nullptr, count);
            }

            void haggle() override
            {
                if (!mTerms)
                    return;
                if (!mHaggle)
                    mHaggle = std::make_unique<HaggleDialog>(mMenus, [this](int position) {
                        mTrade.setHagglePosition(position);
                        mRefresh = true;
                    });
                mHaggle->show(mMerchant.getClass().getName(mMerchant), *mTerms, mTrade.getHagglePosition());
            }
        };
    }

    HaggleDialog::HaggleDialog(MWGui::MenuFactory menus, std::function<void(int)> changed)
    {
        mPauseOverDialog = true;
        mPanel = std::make_unique<Negotiation>(*mMainWidget, menus, [this, changed = std::move(changed)] {
            setVisible(false);
            changed(static_cast<Negotiation&>(*mPanel).value());
        }, [this] { setVisible(false); });
    }

    void HaggleDialog::show(std::string_view name, const ESM4::BarterTerms& terms, int position)
    {
        static_cast<Negotiation&>(*mPanel).prepare(name, terms, position);
        setVisible(true);
    }

    std::unique_ptr<GameWindow> createBarterWindow(MenuFactory menus, WindowBase& controller, InventoryWindow& inventory)
    {
        return std::make_unique<BarterWindow>(menus, inventory, dynamic_cast<TradeWindow&>(controller));
    }
}
