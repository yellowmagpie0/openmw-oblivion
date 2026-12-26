#pragma once

#include <apps/openmw/mwgui/gamedialog.hpp>

namespace MWGui
{
    class CountDialog;
}

namespace Oblivion::Ui
{
    std::unique_ptr<MWGui::CountDialog> createCountDialog(MWGui::MenuFactory menus);
    std::unique_ptr<MWGui::GameDialog> createDialog(MWGui::MenuFactory menus, MWGui::DialogId id);
    std::unique_ptr<MWGui::GameDialog> createSavePage(MWGui::MenuFactory menus, bool load);
    std::unique_ptr<MWGui::GameDialog> createCredits(MWGui::MenuFactory menus);
}
