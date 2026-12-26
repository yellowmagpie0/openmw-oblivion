#include "dialogs.hpp"
#include "options.hpp"

namespace Oblivion::Ui
{
    std::unique_ptr<MWGui::GameDialog> createDialog(MWGui::MenuFactory menus, MWGui::DialogId id)
    {
        switch (id)
        {
            case MWGui::DialogId::Load: return createSavePage(menus, true);
            case MWGui::DialogId::Save: return createSavePage(menus, false);
            case MWGui::DialogId::Options: return createOptions(menus);
            case MWGui::DialogId::Credits: return createCredits(menus);
        }
        return nullptr;
    }
}
