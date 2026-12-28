#pragma once

#include "panel.hpp"

namespace MWGui
{
    class MapWindow;
}

namespace Oblivion::Ui
{
    class QuestJournal;

    std::unique_ptr<Panel> createMapPage(MyGUI::Widget& parent, MWGui::MenuFactory menus,
        MWGui::MapWindow& map, QuestJournal& journal);
}
