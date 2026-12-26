#include "dialogue.hpp"
#include "exchange.hpp"
#include "numberpanel.hpp"
#include "paneldialog.hpp"
#include "service.hpp"

#include <apps/openmw/mwgui/countdialog.hpp>
#include <apps/openmw/mwgui/inventorywindow.hpp>
#include <apps/openmw/mwgui/tradeitemmodel.hpp>
#include <apps/openmw/mwgui/tradewindow.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/containerstore.hpp>
#include <apps/openmw/mwworld/tradevalue.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/merchantterms.hpp>

#include <MyGUI_InputManager.h>

#include <algorithm>
#include <format>
#include <limits>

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

        public:
            Negotiation(MyGUI::Widget& parent, MenuFactory menus, Command accept, Command cancel)
                : NumberPanel(parent, menus, "menus/negotiate_menu.xml", "negotiate", "okay",
                    std::move(accept), std::move(cancel))
            {
            }

            void prepare(const ESM4::BarterTerms& terms, int position)
            {
                mTerms = terms;
                range(0, ESM4::BarterTerms::MaxHaggle, position);
            }

            void redraw() override
            {
                mView->set("negotiate_mercantile_text", "string",
                    std::format("{} {:.0f}", mView->string("_mercantile"), mTerms.mMerchant.mMercantile));
                mView->set("negotiate_disposition_text", "string",
                    std::format("{} {:.0f}", mView->string("_disposition"), mTerms.mDisposition));
                mView->set("negotiate_buy_text", "string",
                    std::format("{} {}%", mView->string("_buyingitemsat"), mTerms.unitPrice(100, true, value())));
                mView->set("negotiate_sell_text", "string",
                    std::format("{} {}%", mView->string("_sellingitemsat"), mTerms.unitPrice(100, false, value())));
                NumberPanel::redraw();
            }
        };

        class HaggleDialog final : public PanelDialog
        {
            Negotiation& selector() { return static_cast<Negotiation&>(*mPanel); }

        public:
            HaggleDialog(MenuFactory menus, std::function<void(int)> changed)
            {
                mPanel = std::make_unique<Negotiation>(*mMainWidget, menus, [this, changed = std::move(changed)] {
                    setVisible(false);
                    changed(selector().value());
                }, [this] { setVisible(false); });
            }

            void show(const ESM4::BarterTerms& terms, int position)
            {
                selector().prepare(terms, position);
                setVisible(true);
            }
        };

        class BarterWindow final : public ExchangeWindow
        {
            TradeWindow& mTrade;
            Ptr mMerchant;
            Ptr mStock;
            bool mFence = false;
            int mPosition = 0;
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
                const bool completed = Game::tradeMerchantItem(world(), mMerchant, order.mItem, order.mCount,
                    order.mPrice, order.mBuying, mPosition);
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
                mOrder.mPrice = mTerms->totalPrice(MWWorld::getEffectiveTradeValue(item, 1),
                    mOrder.mCount, mOrder.mBuying, mPosition);
                const auto player = world().getPlayerPtr();
                const auto funds = player.getClass().getContainerStore(player).count(MWWorld::ContainerStore::sGoldId);
                if (mOrder.mPrice <= 0 || (mOrder.mBuying && funds < mOrder.mPrice))
                {
                    playMenuResponse(mMerchant, "BarterFail", true);
                    Environment::get().getWindowManager()->messageBox(std::format("{} / {}",
                        currency(world().getStore(), mOrder.mBuying ? funds : mTerms->mBudget),
                        currency(world().getStore(), mOrder.mPrice)), ShowInDialogueMode_Never);
                    return;
                }
                std::string name(item.getClass().getName(item));
                if (count > 1)
                    name += std::format(" ({})", count);
                confirmService(std::format("{}\n{} {}?", name,
                    view.string(mOrder.mBuying ? "_buyingitemsat" : "_sellingitemsat"),
                    currency(world().getStore(), mOrder.mPrice)), this, &BarterWindow::purchase);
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
                mStock = Game::getMerchantContainer(world(), merchant);
                const auto faction = world().getStore().findEsm4FormKey("Fences");
                mFence = faction && Game::getFactionRank(world(), merchant.getCellRef().getFormKey(), *faction) >= 0;
                mPosition = 0;
                ExchangeWindow::setPtr(merchant);
            }

            void clear() override
            {
                mMerchant = {};
                mStock = {};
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
                if (!mTerms || mStock.isEmpty() || (item.mStack.mFlags & ItemStack::Flag_Bound))
                    return false;
                const auto& ptr = item.mStack.mBase;
                if (buying)
                {
                    if (ptr.getContainerStore() != &mStock.getClass().getContainerStore(mStock))
                        return false;
                }
                else
                {
                    const auto& ref = ptr.getCellRef();
                    if (item.mStack.mFlags & ItemStack::Flag_Quest
                        || !ptr.getClass().canSell(ptr, mMerchant.getClass().getServices(mMerchant))
                        || (!mFence && (!ref.getOwner().empty() || !ref.getFaction().empty()
                            || ref.getNativeOwnershipRank() || !ref.getNativeOwnershipGlobal().empty())))
                        return false;
                }
                item.mDetails.mValue = mTerms->totalPrice(MWWorld::getEffectiveTradeValue(ptr, 1), 1, buying, mPosition);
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
                const int count = input.isControlPressed() ? 1 : static_cast<int>(stack.mCount);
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
                        mPosition = position;
                        mRefresh = true;
                    });
                mHaggle->show(*mTerms, mPosition);
            }
        };
    }

    std::unique_ptr<GameWindow> createBarterWindow(MenuFactory menus, WindowBase& controller, InventoryWindow& inventory)
    {
        return std::make_unique<BarterWindow>(menus, inventory, dynamic_cast<TradeWindow&>(controller));
    }
}
