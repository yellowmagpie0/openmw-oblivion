#pragma once

#include "paneldialog.hpp"

namespace ESM4
{
    struct BarterTerms;
}

namespace Oblivion::Ui
{
    class HaggleDialog final : public PanelDialog
    {
    public:
        HaggleDialog(MWGui::MenuFactory menus, std::function<void(int)> changed);
        void show(const ESM4::BarterTerms& terms, int position);
    };
}
