#pragma once

#include <apps/openmw/mwgui/menuassets.hpp>

namespace Oblivion::Ui
{
    std::unique_ptr<MWGui::GamePlayerMenu> createPlayerMenu(MWGui::MenuFactory menus,
        MWGui::InventoryWindow& inventory, MWGui::SpellWindow& spells, MWGui::GameJournal& journal, MWGui::MapWindow& map);
}
