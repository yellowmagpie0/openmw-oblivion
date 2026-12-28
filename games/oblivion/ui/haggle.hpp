#pragma once

#include "paneldialog.hpp"

#include <string_view>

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
        void show(std::string_view name, const ESM4::BarterTerms& terms, int position);
    };
}
