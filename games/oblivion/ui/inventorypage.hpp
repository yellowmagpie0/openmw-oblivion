#pragma once

#include "panel.hpp"
#include "itemdetails.hpp"

#include <apps/openmw/mwgui/itemmodel.hpp>

namespace MWGui
{
    class InventoryWindow;
}

namespace Oblivion::Ui
{
    class ExchangeWindow;

    struct ItemRow
    {
        MWGui::ItemStack mStack;
        ItemDetails mDetails{};
        int mSourceIndex;
        int mGroup;
        int mTab;
        std::string mName;
        std::string mIcon;
    };

    ItemRow describeItem(const MWGui::ItemStack& item, int sourceIndex, const VFS::Manager& vfs,
        const ItemRatings* ratings = nullptr);
    std::string itemAmount(std::size_t count);
    std::unique_ptr<Panel> createInventoryPage(MyGUI::Widget& parent, MWGui::MenuFactory menus,
        MWGui::InventoryWindow& inventory, ExchangeWindow* exchange = nullptr);
}
