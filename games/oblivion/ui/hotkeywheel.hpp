#pragma once

#include "menumodel.hpp"
#include "panel.hpp"

#include <components/esm3/quickkeys.hpp>

namespace MWGui
{
    class QuickKeysMenu;
}

namespace Oblivion::Ui
{
    class HotkeyWheel final : public Panel
    {
    public:
        HotkeyWheel(MyGUI::Widget& parent, MWGui::MenuFactory menus, MWGui::QuickKeysMenu& keys);
        void choose(int slot);
        void redraw() override;
        void close() override;

        int selected() const { return mSlot; }
        bool used() const { return mUsed; }
        bool assign(const ESM::QuickKeys::QuickKey& binding);
        void unassign();

    private:
        MWGui::QuickKeysMenu& mKeys;
        const MenuModel mSelector;
        int mSlot = -1;
        bool mUsed = false;

        void refresh();
    };
}
