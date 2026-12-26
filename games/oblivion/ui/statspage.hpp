#pragma once

#include "panel.hpp"

namespace Oblivion::Ui
{
    std::unique_ptr<Panel> createStatsPage(MyGUI::Widget& parent, MWGui::MenuFactory menus);
}
