#include "characterdata.hpp"
#include "dialogue.hpp"
#include "effectpopup.hpp"
#include "inventorypage.hpp"
#include "modewindow.hpp"
#include "service.hpp"

#include <apps/openmw/mwgui/referenceinterface.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <games/oblivion/world/maintenance.hpp>

#include <SDL_gamecontroller.h>
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace Oblivion::Ui
{
    namespace
    {
        using namespace MWGui;
        using MWBase::Environment;
        using MWWorld::Maintenance;
        using MWWorld::Ptr;
        using MWWorld::ServiceItem;

        class EquipmentService final : public ListPanel, public ReferenceInterface
        {
            struct Entry
            {
                ServiceItem mOffer;
                ItemRow mRow;
                bool mEquipped;
            };
            GuiMode mMode;
            Maintenance mType;
            std::vector<Entry> mEntries;
            EffectPopup mPopup;
            std::vector<ServiceItem> mPending;
            int mFunds = 0;
            int mAll = 0;

            static MWWorld::World& world()
            {
                return dynamic_cast<MWWorld::World&>(*Environment::get().getWorld());
            }

            bool isRepair() const { return mMode != GM_Recharge; }
            bool merchant() const { return mType == Maintenance::Repair || mType == Maintenance::Recharge; }

            void populate() override
            {
                leave();
                mEntries.clear();
                mAll = mCount = 0;
                const auto offers = MWWorld::serviceItems(world(), mType, mPtr);
                if (!offers)
                    return onReferenceUnavailable();
                const auto player = world().getPlayerPtr();
                auto& inventory = player.getClass().getInventoryStore(player);
                mFunds = offers->mFunds;
                std::int64_t all = 0;
                for (const auto& offer : offers->mItems)
                {
                    const auto& ptr = offer.mItem;
                    auto row = describeItem(ItemStack(ptr, nullptr, offer.mCount), 0, *mMenus.mVfs);
                    mEntries.push_back({ offer, std::move(row), inventory.isEquipped(ptr) });
                    all += offer.mPrice;
                }
                if (all <= std::numeric_limits<int>::max())
                    mAll = static_cast<int>(all);
                std::ranges::stable_sort(mEntries, [](const Entry& a, const Entry& b) {
                    if (a.mEquipped != b.mEquipped)
                        return a.mEquipped;
                    return Misc::StringUtils::ciLess(a.mRow.mName, b.mRow.mName);
                });
                mCount = static_cast<int>(mEntries.size());
                if (isRepair())
                {
                    mView->set("hammer_number_text", "user0", mFunds);
                    mView->set("rep_button_repair_all", "user1", mAll > 0 && mAll <= mFunds ? 2 : 1);
                }
                else
                {
                    mView->set("rechargemenu", "user0", merchant() ? 1 : 0);
                    // Each use opens a single gem, even when it came from a stack.
                    mView->set("rechargemenu", "user6", 1);
                    if (merchant())
                    {
                        mView->set("rechargemenu", "user2", std::to_string(mFunds));
                        mView->set("rechargemenu", "user4", mCount ? mEntries.front().mOffer.mPrice : 0);
                    }
                    else
                    {
                        const auto gem = describeItem(ItemStack(mPtr, nullptr, mFunds), 0, *mMenus.mVfs);
                        mView->set("rechargemenu", "user1", gem.mIcon);
                        mView->set("rechargemenu", "user2", gem.mName);
                        auto points = std::to_string(offers->mSoul);
                        if (const auto& unit = mPopup.pointsUnit(offers->mSoul); !unit.empty())
                            points += " " + unit;
                        mView->set("rechargemenu", "user4", points);
                    }
                }
            }

            void display(int index, const std::string& tile, MyGUI::Button*) override
            {
                const auto& entry = mEntries[index];
                const auto& row = entry.mRow;
                const auto& offer = entry.mOffer;
                mView->set(tile, "user1", row.mName);
                if (isRepair())
                {
                    mView->set(tile, "user0", offer.mEnabled ? 1 : 2);
                    mView->set(tile, "user2", offer.mPrice);
                    mView->set(tile, "user5", std::to_string(std::lround(100 * offer.mCurrent / offer.mMaximum)));
                    mView->set(tile, "user6", row.mIcon);
                    mView->set(tile, "user7", itemAmount(offer.mCount));
                    mView->set(tile, "user10", entry.mEquipped ? 2 : 1);
                    // Both stock templates start the icon visibility
                    // expression with a subtraction and no left operand.
                    mView->set(tile + "/rep_item_icon", "visible", entry.mEquipped ? 1 : 2);
                    mView->set(tile + "/rep_item_over_icon", "visible", entry.mEquipped ? 2 : 1);
                    mView->set(tile + "/rep_item_icon", "filename", row.mIcon);
                    mView->set(tile + "/rep_item_cost", "red", offer.mPrice > mFunds ? 220 : 117);
                }
                else
                {
                    mView->set(tile, "user2", std::format("{:.0f}/{:.0f}", std::floor(offer.mCurrent), offer.mMaximum));
                    mView->set(tile, "user3", row.mIcon);
                    mView->set(tile + "/item_charge", "red", merchant() && offer.mPrice > mFunds ? 220 : 117);
                }
            }

            void hover(int index) override
            {
                if (index < 0 || index >= mCount)
                    return;
                const auto& offer = mEntries[index].mOffer;
                if (mType == Maintenance::Recharge)
                {
                    mView->set("rechargemenu", "user4", offer.mPrice);
                    Panel::redraw();
                }
                mPopup.showItem(*mView, isRepair() ? "rep_background_repair" : "recharge_background",
                    rowName(index - mTop), offer.mItem);
            }

            void leave() override { mPopup.hide(); }

            void apply()
            {
                const auto orders = std::exchange(mPending, {});
                if (orders.empty() || mPtr.isEmpty() || !mHost->getInheritedVisible())
                    return;
                const bool accepted = MWWorld::serviceInventory(world(), mType, mPtr, orders);
                if (mPtr.isEmpty())
                    return;
                if (accepted && merchant())
                    playMenuResponse(mPtr, isRepair() ? "Repair" : "Recharge");
                if ((accepted && mType == Maintenance::Soul) || mPtr.getCellRef().getCount() == 0)
                {
                    if (isRepair())
                        Environment::get().getWindowManager()->messageBox(textSetting(world().getStore(), "sNoHammer"));
                    return onReferenceUnavailable();
                }
                populate();
                redraw();
                if (mCount)
                    selectRow(mSelected);
                else
                    setFocus(isRepair() ? "rep_button_exit" : "recharge_button_exit");
            }

            void confirm(std::string_view name, int price)
            {
                const auto& store = world().getStore();
                if (price <= 0 || price > mFunds)
                {
                    mPending.clear();
                    if (price > mFunds)
                        Environment::get().getWindowManager()->messageBox(
                            std::format("{} / {}", currency(store, mFunds), currency(store, price)),
                            ShowInDialogueMode_Never);
                    return;
                }
                confirmService(std::format("{}\n{}?", name, currency(store, price)), this, &EquipmentService::apply);
            }

            void repairAll()
            {
                if (mType != Maintenance::Repair || !mCount || !mAll)
                    return;
                leave();
                mPending.clear();
                for (const auto& entry : mEntries)
                    mPending.push_back(entry.mOffer);
                confirm(mView->string("_repairall"), mAll);
            }

            void activate(int index) override
            {
                if (index < 0 || index >= mCount)
                    return;
                leave();
                const auto& entry = mEntries[index];
                if (!entry.mOffer.mEnabled)
                {
                    // Script-owned stacks can be unavailable independently of Armorer.
                    if (mType == Maintenance::Hammer && entry.mOffer.mItem.getCellRef().getNativeScriptOwner().isNull())
                    {
                        const auto windows = Environment::get().getWindowManager();
                        const auto text = windows->getGameSettingString("Interface:RepairMagicItems", {});
                        if (!text.empty())
                            windows->interactiveMessageBox(std::string(text), { mView->string("_ok") }, true, 0);
                    }
                    return;
                }
                mPending = { entry.mOffer };
                if (merchant())
                    confirm(entry.mRow.mName, entry.mOffer.mPrice);
                else
                    apply();
            }

            void onReferenceUnavailable() override
            {
                Environment::get().getWindowManager()->removeGuiMode(mMode);
            }

        public:
            EquipmentService(MyGUI::Widget& parent, MenuFactory menus, GuiMode mode)
                : ListPanel(parent, menus, mode == GM_Recharge ? "menus/recharge_menu.xml" : "menus/repair_menu.xml")
                , mMode(mode)
                , mType(mode == GM_MerchantRepair ? Maintenance::Repair : Maintenance::Hammer)
                , mPopup(*mHost, menus)
            {
                if (isRepair())
                {
                    mView->set("repairmenu", "user0", merchant() ? 2 : 1);
                    // The price and condition headings sit above the scroll
                    // pane. Only visible rows are instantiated here.
                    mView->set("rep_contents", "clipwindow", 1);
                    makeList(merchant() ? "rep_buy_item_template" : "rep_item_template", "rep_list_pane", 5, "rep_scroll_bar");
                    mView->set("rep_button_filter", "visible", 1);
                    mView->set("rep_button_repair_all", "visible", merchant() ? 2 : 1);
                    mView->set("rep_button_repair_all", "user3", merchant() ? 2 : 1);
                    bind("rep_button_repair_all", [this] { repairAll(); });
                    bind("rep_button_exit", [this] { onReferenceUnavailable(); });
                }
                else
                {
                    makeList("recharge_item_template", "recharge_list_pane", 6, "recharge_scroll_bar");
                    bind("recharge_button_exit", [this] { onReferenceUnavailable(); });
                }
            }

            void prepare(const Ptr& provider)
            {
                clear();
                mPtr = provider;
                if (mPtr.isEmpty())
                    return onReferenceUnavailable();
                if (!isRepair())
                    mType = mPtr.getClass().isActor() ? Maintenance::Recharge : Maintenance::Soul;
                populate();
                redraw();
            }

            void update(float) override { checkReferenceAvailable(); }

            void clear() override
            {
                ListPanel::clear();
                mPtr = {};
                mEntries.clear();
                mPending.clear();
                mPopup.hide();
            }

            bool key(MyGUI::KeyCode code, bool repeat) override
            {
                if (code != MyGUI::KeyCode::A || mType != Maintenance::Repair)
                    return ListPanel::key(code, repeat);
                if (!repeat)
                    repairAll();
                return true;
            }

            bool controller(int button) override
            {
                if (button != SDL_CONTROLLER_BUTTON_Y || mType != Maintenance::Repair)
                    return ListPanel::controller(button);
                repairAll();
                return true;
            }
        };

        class EquipmentWindow final : public ModeWindow
        {
            GuiMode mMode;

            std::unique_ptr<Panel> makePanel() override
            {
                return std::make_unique<EquipmentService>(*mMainWidget, mMenus, mMode);
            }

        public:
            EquipmentWindow(MenuFactory menus, GuiMode mode)
                : ModeWindow(menus)
                , mMode(mode)
            {
            }

            void setPtr(const Ptr& ptr) override { static_cast<EquipmentService&>(*mPanel).prepare(ptr); }

            std::string_view getWindowIdForLua() const override
            {
                return mMode == GM_Repair ? "Repair" : mMode == GM_Recharge ? "Recharge" : "MerchantRepair";
            }
        };
    }

    std::unique_ptr<MWGui::GameWindow> createMaintenanceWindow(MWGui::MenuFactory menus, MWGui::GuiMode mode)
    {
        return std::make_unique<EquipmentWindow>(menus, mode);
    }
}
