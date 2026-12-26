#pragma once

#include <apps/openmw/mwgui/menuassets.hpp>

namespace Oblivion::Ui
{
    inline constexpr MWRender::InventoryCamera sPlayerCamera{ 1024, 1024, 295.f, 105.f };

    std::unique_ptr<MWGui::GamePlayerMenu> createPlayerMenu(MWGui::MenuFactory menus,
        MWGui::InventoryWindow& inventory, MWGui::SpellWindow& spells, MWGui::GameJournal& journal, MWGui::MapWindow& map);
}
