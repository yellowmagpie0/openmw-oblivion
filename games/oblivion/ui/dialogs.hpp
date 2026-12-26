#pragma once

#include <apps/openmw/mwgui/gamedialog.hpp>

namespace Oblivion::Ui
{
    std::unique_ptr<MWGui::GameDialog> createDialog(MWGui::MenuFactory menus, MWGui::DialogId id);
    std::unique_ptr<MWGui::GameDialog> createSavePage(MWGui::MenuFactory menus, bool load);
}
