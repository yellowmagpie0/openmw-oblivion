#pragma once

#include "panel.hpp"

namespace MWGui
{
    class SpellWindow;
}

namespace Oblivion::Ui
{
    std::unique_ptr<Panel> createMagicPage(MyGUI::Widget& parent, MWGui::MenuFactory menus,
        MWGui::SpellWindow& spells);
}
