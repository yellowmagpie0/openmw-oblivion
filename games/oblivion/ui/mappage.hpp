#pragma once

#include "panel.hpp"

namespace MWGui
{
    class MapWindow;
    class OblivionJournalWindow;
}

namespace Oblivion::Ui
{
    std::unique_ptr<Panel> createMapPage(MyGUI::Widget& parent, MWGui::MenuFactory menus,
        MWGui::MapWindow& map, MWGui::OblivionJournalWindow& journal);
}
