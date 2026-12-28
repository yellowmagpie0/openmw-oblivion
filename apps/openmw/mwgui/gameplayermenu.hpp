#pragma once

#include "mode.hpp"
#include "windowbase.hpp"

#include <MyGUI_KeyCode.h>

namespace MWGui
{
    class GameJournal;
    class QuickKeysMenu;

    // A session can present a single tabbed player menu while retaining the
    // engine's inventory, spell and map models for actions and save/load.
    class GamePlayerMenu : public WindowBase
    {
    public:
        using WindowBase::WindowBase;
        virtual GameJournal& journal() = 0;
        virtual void setAllowed(int mask) = 0;
        virtual GuiWindow currentPage() const = 0;
        virtual void select(GuiWindow page) = 0;
        virtual void cycle(bool next) = 0;
        virtual bool keyPress(MyGUI::KeyCode key, bool repeat) = 0;
        virtual bool keyRelease(MyGUI::KeyCode key) = 0;
        virtual void connectShortcuts(QuickKeysMenu& keys) = 0;
    };
}
