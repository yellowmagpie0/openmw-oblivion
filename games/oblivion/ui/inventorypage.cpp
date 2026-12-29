#include "inventorypage.hpp"
#include "effectpopup.hpp"
#include "exchange.hpp"
#include "hotkeywheel.hpp"
#include "itemratings.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwgui/inventorywindow.hpp>
#include <apps/openmw/mwgui/quickkeyresources.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/containerstore.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <games/oblivion/classes/oblivionmiscconsumables.hpp>

#include <MyGUI_InputManager.h>
#include <SDL_gamecontroller.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <vector>

namespace Oblivion::Ui
{
    using namespace MWGui;

    ItemRow describeItem(const ItemStack& item, int sourceIndex, const VFS::Manager& vfs, const ItemRatings* ratings)
    {
        const auto& ptr = item.mBase;
        const auto& cls = ptr.getClass();
        const auto& world = *MWBase::Environment::get().getWorld();
        ItemRow row{};
        row.mStack = item;
        row.mSourceIndex = sourceIndex;
        row.mName = cls.getName(ptr);
        if (const auto icon = cls.getInventoryIcon(ptr); !icon.empty())
            row.mIcon = QuickKeyResources::inventoryIcon(icon, vfs).value();

        using Type = ESM4::InventoryItemType;
        if (auto details = itemDetails(world, ptr, ratings))
            row.mDetails = *details;
        else
        {
            row.mDetails.mValue = cls.getValue(ptr);
            row.mDetails.mType = Type::Miscellaneous;
        }
        row.mDetails.mWeight = cls.getWeight(ptr);
        switch (row.mDetails.mType)
        {
            case Type::Weapon:
            case Type::Ammunition: row.mGroup = 1; break;
            case Type::Armor:
            case Type::Clothing: row.mGroup = 2; break;
            case Type::Apparatus: row.mGroup = 3; break;
            case Type::Potion: row.mGroup = 4; break;
            case Type::Ingredient: row.mGroup = 5; break;
            case Type::Scroll:
            case Type::Book: row.mGroup = 6; break;
            case Type::Key: row.mGroup = 7; break;
            case Type::SigilStone:
            case Type::SoulGem: row.mGroup = 8; break;
            case Type::Miscellaneous:
                row.mGroup = MWWorld::ayleidStone(world, ptr) == MWWorld::AyleidStone::Other ? 9 : 8;
                break;
            default: row.mGroup = 9; break;
        }
        row.mTab = row.mGroup <= 2 ? row.mGroup + 1 : row.mGroup <= 5 ? 4 : 5;
        return row;
    }

    std::string itemAmount(std::size_t count)
    {
        return count > 1 ? std::to_string(count) : std::string{};
    }

    namespace
    {
        constexpr std::array<std::string_view, 9> sHeaders{
            "inv_weapon_header", "inv_apparel_header", "inv_apparatus_header", "inv_potions_header",
            "inv_ingr_header", "inv_book_header", "inv_keys_header", "inv_stones_header", "inv_misc_header"
        };

        constexpr std::array<std::string_view, 9> sContainerHeaders{
            "cont_weapon_header", "cont_apparel_header", "cont_apparatus_header", "cont_potions_header",
            "cont_ingr_header", "cont_book_header", "cont_keys_header", "cont_stones_header", "cont_misc_header"
        };

        class InventoryPage final : public ListPanel
        {
            InventoryWindow& mInventory;
            ExchangeWindow* mExchange;
            bool mOther = false;
            EffectPopup mPopup;
            std::vector<ItemRow> mItems;
            int mSort = 0;
            bool mDescending = false;
            bool mRefresh = false;

            ItemModel* currentModel() const
            {
                return mOther ? mExchange->otherModel() : mInventory.getModel();
            }

            const auto& headers() const { return mExchange ? sContainerHeaders : sHeaders; }

            void switchSide(bool other)
            {
                if (mOther == other)
                    return;
                mOther = other;
                changeTab(mTab);
            }

            void sortBy(int column)
            {
                mDescending = mSort == column ? !mDescending : column != 0;
                mSort = column;
                mSelected = mTop = 0;
                populate();
                redraw();
            }

            void populate() override
            {
                leave();
                mRefresh = false;
                mItems.clear();
                auto* model = currentModel();
                if (!model)
                {
                    mCount = 0;
                    return;
                }
                if (mExchange)
                    mExchange->configure(*mView);
                model->update();
                const auto ratings = playerItemRatings(*MWBase::Environment::get().getWorld());
                for (std::size_t i = 0; i < model->getItemCount(); ++i)
                {
                    const auto stack = model->getItem(static_cast<int>(i));
                    if (!stack.mCount || stack.mBase.isEmpty()
                        || (!mOther && stack.mBase.getCellRef().getRefId() == MWWorld::ContainerStore::sGoldId))
                        continue;
                    auto item = describeItem(stack, static_cast<int>(i), *mMenus.mVfs, ratings ? &*ratings : nullptr);
                    if ((mTab == 1 || item.mTab == mTab) && (!mExchange || mExchange->offer(item, mOther)))
                        mItems.push_back(std::move(item));
                }
                std::stable_sort(mItems.begin(), mItems.end(), [&](const ItemRow& a, const ItemRow& b) {
                    if (a.mGroup != b.mGroup)
                        return a.mGroup < b.mGroup;
                    const auto& left = mDescending ? b : a;
                    const auto& right = mDescending ? a : b;
                    const auto& x = left.mDetails;
                    const auto& y = right.mDetails;
                    if (mSort == 1 && x.mValue != y.mValue)
                        return x.mValue < y.mValue;
                    if (mSort == 2 && x.mWeight != y.mWeight)
                        return x.mWeight < y.mWeight;
                    if (mSort == 3)
                    {
                        const auto value = [](const ItemDetails& item) {
                            return item.mQuality.value_or(item.mDamage.value_or(item.mArmor.value_or(0)));
                        };
                        if (value(x) != value(y))
                            return value(x) < value(y);
                    }
                    if (mSort == 4 && x.mCondition != y.mCondition)
                        return x.mCondition < y.mCondition;
                    return Misc::StringUtils::ciLess(left.mName, right.mName);
                });
                mCount = static_cast<int>(mItems.size());
                const auto menu = mExchange ? "containermenu" : "inventorymenu";
                mView->set(menu, "user0", mTab);
                mView->set(menu, "user5", mCount);
                mView->set(mExchange ? "cont_list_contents" : "inv_list_contents", "user0", mCount);
                const auto player = MWBase::Environment::get().getWorld()->getPlayerPtr();
                const auto& cls = player.getClass();
                mView->set(menu, mExchange ? "user13" : "user6", std::floor(cls.getEncumbrance(player)));
                mView->set(menu, mExchange ? "user14" : "user7", std::floor(cls.getCapacity(player)));
                mView->set(menu, mExchange ? "user6" : "user9", cls.getContainerStore(player).count(MWWorld::ContainerStore::sGoldId));
                if (mExchange)
                {
                    mView->set(menu, "user7", mOther ? 2 : 1);
                    mView->set(menu, "user8", mExchange->canTakeAll() ? 2 : 1);
                }
                else
                    mView->set(menu, "user8", std::floor(cls.getArmorRating(player, true)));
            }

            std::string_view header(int index) const override
            {
                if (mItems[index].mGroup != mItems[index - 1].mGroup)
                    return headers()[mItems[index].mGroup - 1];
                return {};
            }

            void hover(int index) override
            {
                if (mWheel && mWheel->selected() >= 0)
                    return leave();
                mPopup.showItem(*mView, mExchange ? "cont_background" : "inv_background",
                    rowName(index - mTop), mItems[index].mStack.mBase);
            }

            void leave() override { mPopup.hide(); }

            void display(int index, const std::string& tile, MyGUI::Button*) override
            {
                const auto& item = mItems[index];
                const auto& data = item.mDetails;
                const auto& stack = item.mStack;
                mView->set(tile, "user1", item.mName);
                mView->set(tile, "user2", data.mValue);
                // The original columns fit two fractional digits in the desktop fonts.
                mView->set(tile, "user3", itemWeight(data.mWeight));
                mView->set(tile, "user4", data.mDamage ? std::to_string(*data.mDamage)
                    : data.mArmor ? std::to_string(*data.mArmor) : data.mQuality ? std::format("{:.3g}", *data.mQuality) : "");
                mView->set(tile, "user5", data.mCondition ? std::to_string(*data.mCondition) : "");
                mView->set(tile, "user6", item.mIcon);
                mView->set(tile, "user7", itemAmount(stack.mCount));
                mView->set(tile, "user9", item.mGroup);
                mView->set(tile, "user10", stack.mType == ItemStack::Type_Equipped ? 2 : 1);
                mView->set(tile, "user11", item.mSourceIndex);
                if (mExchange)
                {
                    mView->set(tile, "user14", mOther ? 2 : 1);
                    // ContainerMenu uses separate icon layers for equipped
                    // stacks. Both take the same native inventory icon.
                    mView->set(tile, "user0", item.mIcon);
                    const bool equipped = stack.mType == ItemStack::Type_Equipped;
                    mView->set(tile + "/cont_item_icon", "visible", equipped ? 1 : 2);
                    mView->set(tile + "/cont_item_over_icon", "visible", equipped ? 2 : 1);
                }
                auto status = itemStatus(*MWBase::Environment::get().getWorld(), stack.mBase, data.mCondition == 0, !mOther);
                mView->set(tile, "user12", status.mFlags);
                mView->set(tile, "user13", std::move(status.mIcon));
            }

            void act(int index, bool drop)
            {
                if (index < 0 || index >= mCount)
                    return;
                using Action = InventoryWindow::ControllerAction;
                const auto& item = mItems[index];
                auto* model = currentModel();
                if (!model)
                    return;
                // Some proxy models hide equipped or untradeable items.
                // getIndex() would return an index in their unfiltered source.
                // Resolve the exact stack in the same view used for display.
                mRefresh = true;
                int source = 0;
                const auto size = static_cast<int>(model->getItemCount());
                while (source < size && model->getItem(source).mBase != item.mStack.mBase)
                    ++source;
                if (source == size)
                    return;
                if (mExchange)
                    mExchange->transfer(source, mOther);
                else
                    mInventory.selectItem(source, drop ? Action::Drop : Action::Use);
            }

            void activate(int index) override
            {
                if (mWheel && mWheel->assign(
                        { ESM::QuickKeys::Type::Item, mItems[index].mStack.mBase.getCellRef().getRefId() }))
                    return;
                act(index, MyGUI::InputManager::getInstance().isShiftPressed());
            }

        public:
            InventoryPage(MyGUI::Widget& parent, MenuFactory menus, InventoryWindow& inventory, ExchangeWindow* exchange)
                : ListPanel(parent, menus, exchange ? "menus/container_menu.xml" : "menus/main/inventory_menu.xml")
                , mInventory(inventory)
                , mExchange(exchange)
                , mOther(exchange != nullptr)
                , mPopup(*mHost, menus)
            {
                if (exchange)
                {
                    mTabs = 5;
                    for (int i = 1; i <= mTabs; ++i)
                        bind("cont_p" + std::to_string(i) + "_tab", [this, i] { changeTab(i); });
                    bind("cont_tabs_prev", [this] { changeTab(mTab - 1); });
                    bind("cont_tabs_next", [this] { changeTab(mTab + 1); });
                    for (auto tile : { "cont_select_left", "cont_icon_inv_off" })
                        bind(tile, [this] { switchSide(false); });
                    for (auto tile : { "cont_select_right", "cont_icon_cont_off" })
                        bind(tile, [this] { switchSide(true); });
                    mView->set("containermenu", "user9", 1);
                    bind("cont_button_haggle", [this] { mExchange->haggle(); });
                    bind("cont_button_take_all", [this] { mExchange->takeAll(); });
                    bind("cont_button_exit", [this] { mExchange->exitMenu(); });
                }
                else
                    makeTabs("inv_tabs_p", 5);
                const std::string root = exchange ? "cont_" : "inv_";
                makeList(root + "item_template", root + "list_contents", 6, root + "scroll_bar");
                if (exchange)
                {
                    // The stock container column icons extend into the first
                    // row. Keep their bottom edge clear of the selection frame.
                    const float top = mView->number("cont_headers_top", "y");
                    const float frame = mView->number(rowName(0), "focusinset");
                    float list = mView->number("cont_window", "y");
                    for (const auto& prefix : { root + "p123_header_", root + "p4p5_header_" })
                        list = std::max(list, top + mView->number(prefix + "top", "y")
                            + mView->number(prefix + "img1", "height") + frame);
                    mView->set("cont_window", "y", list);
                }
                mHeaderStep = 81;
                for (const auto& prefix : { root + "p123_header_", root + "p4p5_header_" })
                {
                    bind(prefix + "text", [this] { sortBy(0); });
                    for (int i = 1; i <= 4; ++i)
                        bind(prefix + "img" + std::to_string(i), [this, i] { sortBy(i); });
                    for (auto suffix : { "img3a", "img3b", "img3c" })
                        bind(prefix + suffix, [this] { sortBy(3); });
                }
            }

            void clear() override
            {
                ListPanel::clear();
                mOther = mExchange != nullptr;
                mItems.clear();
                leave();
            }

            void open() override
            {
                populate();
                Panel::open();
            }

            void close() override
            {
                leave();
                mItems.clear();
                mCount = 0;
                Panel::close();
            }

            void redraw() override
            {
                if (!mExchange)
                {
                    const bool selected = mSelected >= 0 && mSelected < mCount;
                    const bool choosing = mWheel && mWheel->selected() >= 0;
                    if (choosing)
                        leave();
                    mView->set("inventorymenu", "user18", selected ? 2 : 1);
                    mView->set("inv_hint_drop", "visible", selected || choosing ? 2 : 1);
                    mView->set("inv_hint_drop", "user0", mView->string(choosing ? "_remove" : "_drop"));
                    mView->set("inv_hint_quickkey", "visible", selected || choosing ? 2 : 1);
                    mView->set("inv_hint_quickkey", "user0", mView->string(choosing ? "_done" : "_quickkey"));
                    mView->set("inv_hint_left_stick", "user0", mView->string(choosing ? "_move" : "_move_tab"));
                    if (selected)
                    {
                        const auto& item = mItems[mSelected];
                        const bool equipped = item.mStack.mType == ItemStack::Type_Equipped;
                        const bool wearable = item.mGroup <= 2 || item.mDetails.mType == ESM4::InventoryItemType::Light;
                        const auto verb = equipped ? "_unequip" : wearable ? "_equip" : "_activate";
                        mView->set("inventorymenu", "user11", mView->string(choosing ? "_quickkey" : verb));
                    }
                }
                for (auto name : headers())
                    mView->set(name, "visible", 1);
                const auto group = mItems.empty() ? (mTab == 1 ? 9 : mTab - 1)
                    : mItems[std::clamp(mTop, 0, firstFor(mCount - 1))].mGroup;
                mView->set(mExchange ? "cont_p123_header_top" : "inv_p123_header_top", "_headernum", group);
                mView->set(mExchange ? "cont_p4p5_header_top" : "inv_p4p5_header_top", "_headernum",
                    mItems.empty() ? (mTab == 4 ? 1 : 5) : mTab == 4 ? group - 1 : group);
                ListPanel::redraw();
            }

            void update(float dt) override
            {
                const bool refresh = mRefresh || mInventory.hasPendingUpdate() || (mExchange && mExchange->pending());
                if (mExchange)
                {
                    mExchange->updateOther(dt);
                    if (!mExchange->isVisible())
                        return;
                }
                mInventory.onFrame(dt);
                if (refresh)
                {
                    populate();
                    redraw();
                    // A stack can change without moving the cursor or
                    // keyboard focus. MyGUI won't emit a new focus event.
                    if (hasFocusedRow())
                        hover(mSelected);
                }
            }

            bool key(MyGUI::KeyCode key, bool repeat) override
            {
                if (mExchange)
                {
                    if (key == MyGUI::KeyCode::Tab || key == MyGUI::KeyCode::Space)
                    {
                        if (!repeat)
                            mExchange->exitMenu();
                        return true;
                    }
                    // Keyboard equivalents for the two side selectors. Leave
                    // the arrow keys available for navigating the item tabs.
                    if (key == MyGUI::KeyCode::Q || key == MyGUI::KeyCode::E)
                    {
                        if (!repeat)
                            switchSide(key == MyGUI::KeyCode::E);
                        return true;
                    }
                    if (key == MyGUI::KeyCode::H)
                    {
                        if (!repeat)
                            mExchange->haggle();
                        return true;
                    }
                    if (key == MyGUI::KeyCode::A && MyGUI::InputManager::getInstance().isShiftPressed())
                    {
                        if (!repeat)
                            takeAll();
                        return true;
                    }
                    return ListPanel::key(key, repeat);
                }
                if (key != MyGUI::KeyCode::Delete)
                    return ListPanel::key(key, repeat);
                if (!repeat)
                    act(mSelected, true);
                return true;
            }

            void takeAll()
            {
                if (mOther && mExchange->canTakeAll())
                    mExchange->takeAll();
            }

            bool controller(int button) override
            {
                if (mExchange)
                {
                    if (button == SDL_CONTROLLER_BUTTON_LEFTSHOULDER || button == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)
                    {
                        switchSide(button == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
                        return true;
                    }
                    if (button == SDL_CONTROLLER_BUTTON_Y)
                        return key(MyGUI::KeyCode::H, false);
                    if (button == SDL_CONTROLLER_BUTTON_X)
                    {
                        takeAll();
                        return true;
                    }
                    return ListPanel::controller(button);
                }
                if (button != SDL_CONTROLLER_BUTTON_X)
                    return ListPanel::controller(button);
                act(mSelected, true);
                return true;
            }
        };
    }

    std::unique_ptr<Panel> createInventoryPage(
        MyGUI::Widget& parent, MenuFactory menus, InventoryWindow& inventory, ExchangeWindow* exchange)
    {
        return std::make_unique<InventoryPage>(parent, menus, inventory, exchange);
    }
}
