#include "inventorypage.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/mechanicsmanager.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwgui/inventorywindow.hpp>
#include <apps/openmw/mwgui/quickkeyresources.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/containerstore.hpp>
#include <components/misc/strings/algorithm.hpp>

#include <MyGUI_ImageBox.h>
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

    ItemRow describeItem(const ItemStack& item, int sourceIndex, const VFS::Manager& vfs)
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
        if (auto details = itemDetails(world, ptr))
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

        class InventoryPage final : public ListPanel
        {
            InventoryWindow& mInventory;
            MyGUI::ImageBox* mPreview;
            std::vector<ItemRow> mItems;
            int mSort = 0;
            bool mDescending = false;
            bool mRefresh = false;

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
                mRefresh = false;
                mItems.clear();
                auto* model = mInventory.getModel();
                if (!model)
                {
                    mCount = 0;
                    return;
                }
                model->update();
                for (std::size_t i = 0; i < model->getItemCount(); ++i)
                {
                    const auto stack = model->getItem(static_cast<int>(i));
                    if (!stack.mCount || stack.mBase.isEmpty() || stack.mBase.getCellRef().getRefId() == MWWorld::ContainerStore::sGoldId)
                        continue;
                    auto item = describeItem(stack, static_cast<int>(i), *mMenus.mVfs);
                    if (mTab == 1 || item.mTab == mTab)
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
                mView->set("inventorymenu", "user0", mTab);
                mView->set("inventorymenu", "user5", mCount);
                mView->set("inv_list_contents", "user0", mCount);
                const auto player = MWBase::Environment::get().getWorld()->getPlayerPtr();
                const auto& cls = player.getClass();
                mView->set("inventorymenu", "user6", std::floor(cls.getEncumbrance(player)));
                mView->set("inventorymenu", "user7", std::floor(cls.getCapacity(player)));
                mView->set("inventorymenu", "user8", std::floor(cls.getArmorRating(player, true)));
                mView->set("inventorymenu", "user9", cls.getContainerStore(player).count(MWWorld::ContainerStore::sGoldId));
            }

            std::string_view header(int index) const override
            {
                if (mItems[index].mGroup != mItems[index - 1].mGroup)
                    return sHeaders[mItems[index].mGroup - 1];
                return {};
            }

            void display(int index, const std::string& tile, MyGUI::Button* button) override
            {
                const auto& item = mItems[index];
                const auto& data = item.mDetails;
                const auto& stack = item.mStack;
                mView->set(tile, "user1", item.mName);
                mView->set(tile, "user2", data.mValue);
                mView->set(tile, "user3", std::format("{:.3g}", data.mWeight));
                mView->set(tile, "user4", data.mDamage ? std::to_string(*data.mDamage)
                    : data.mArmor ? std::to_string(*data.mArmor) : data.mQuality ? std::format("{:.3g}", *data.mQuality) : "");
                mView->set(tile, "user5", data.mCondition ? std::to_string(*data.mCondition) : "");
                mView->set(tile, "user6", item.mIcon);
                mView->set(tile, "user7", itemAmount(stack.mCount));
                mView->set(tile, "user9", item.mGroup);
                mView->set(tile, "user10", stack.mType == ItemStack::Type_Equipped ? 2 : 1);
                mView->set(tile, "user11", item.mSourceIndex);
                int status = 0;
                std::string path;
                if (data.mCondition == 0)
                {
                    status = 2;
                    path = "menus/icons/icon_broken_item.dds";
                }
                else if (!stack.mBase.getCellRef().getNativeWeaponPoison().isNull())
                {
                    status = 8;
                    path = "menus/icons/icon_poisoned_weapon.dds";
                }
                else if (!MWBase::Environment::get().getMechanicsManager()
                              ->getStolenItemOwners(stack.mBase.getCellRef().getRefId()).empty())
                {
                    status = 1;
                    path = "menus/icons/icon_small_item_pickup.dds";
                }
                else if (stack.mFlags & ItemStack::Flag_Enchanted)
                {
                    status = 4;
                    path = "menus/icons/icon_enchanted_item.dds";
                }
                mView->set(tile, "user12", status);
                mView->set(tile, "user13", std::move(path));
                button->setUserString("ToolTipType", "ItemPtr");
                button->setUserData(stack.mBase);
            }

            void act(int index, bool drop)
            {
                if (index < 0 || index >= mCount)
                    return;
                using Action = InventoryWindow::ControllerAction;
                const auto& item = mItems[index];
                auto* model = mInventory.getModel();
                if (!model)
                    return;
                // Resolve the stack again: using or unequipping an item can
                // restack it and invalidate the previous model index.
                const auto source = model->getIndex(item.mStack);
                mRefresh = true;
                if (source >= 0)
                    mInventory.selectItem(source, drop ? Action::Drop : Action::Use);
            }

            void activate(int index) override
            {
                act(index, MyGUI::InputManager::getInstance().isShiftPressed());
            }

        public:
            InventoryPage(MyGUI::Widget& parent, MenuFactory menus, InventoryWindow& inventory)
                : ListPanel(parent, menus, "menus/main/inventory_menu.xml")
                , mInventory(inventory)
                , mPreview(mHost->createWidget<MyGUI::ImageBox>("ImageBox", {}, MyGUI::Align::Default))
            {
                mPreview->setNeedMouseFocus(false);
                makeTabs("inv_tabs_p", 5);
                makeList("inv_item_template", "inv_list_contents", 6, "inv_scroll_bar");
                mHeaderStep = 81;
                for (const std::string prefix : { "inv_p123_header_", "inv_p4p5_header_" })
                {
                    bind(prefix + "text", [this] { sortBy(0); });
                    for (int i = 1; i <= 4; ++i)
                        bind(prefix + "img" + std::to_string(i), [this, i] { sortBy(i); });
                    for (auto suffix : { "img3a", "img3b", "img3c" })
                        bind(prefix + suffix, [this] { sortBy(3); });
                }
            }

            void open() override
            {
                populate();
                mInventory.showPreview(mPreview);
                Panel::open();
            }

            void close() override
            {
                mInventory.showPreview(nullptr);
                mItems.clear();
                mCount = 0;
                Panel::close();
            }

            void redraw() override
            {
                for (auto name : sHeaders)
                    mView->set(name, "visible", 1);
                const auto group = mItems.empty() ? (mTab == 1 ? 9 : mTab - 1)
                    : mItems[std::clamp(mTop, 0, firstFor(mCount - 1))].mGroup;
                mView->set("inv_p123_header_top", "_headernum", group);
                mView->set("inv_p4p5_header_top", "_headernum",
                    mItems.empty() ? (mTab == 4 ? 1 : 5) : mTab == 4 ? group - 1 : group);
                ListPanel::redraw();
                const auto size = mHost->getSize();
                const auto edge = mView->bounds("inv_background").right();
                const int height = std::min(size.height, std::max(0, size.width - edge) * 2);
                mPreview->setCoord((edge + size.width - height / 2) / 2, (size.height - height) / 2,
                    height / 2, height);
            }

            void update(float dt) override
            {
                const bool refresh = mRefresh || mInventory.hasPendingUpdate();
                mInventory.onFrame(dt);
                if (refresh)
                {
                    populate();
                    redraw();
                }
            }

            bool key(MyGUI::KeyCode key, bool repeat) override
            {
                if (key != MyGUI::KeyCode::Delete)
                    return ListPanel::key(key, repeat);
                if (!repeat)
                    act(mSelected, true);
                return true;
            }

            bool controller(int button) override
            {
                if (button != SDL_CONTROLLER_BUTTON_X)
                    return ListPanel::controller(button);
                act(mSelected, true);
                return true;
            }
        };
    }

    std::unique_ptr<Panel> createInventoryPage(
        MyGUI::Widget& parent, MenuFactory menus, InventoryWindow& inventory)
    {
        return std::make_unique<InventoryPage>(parent, menus, inventory);
    }
}
