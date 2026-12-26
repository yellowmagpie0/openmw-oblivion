#pragma once

#include "mode.hpp"
#include "windowbase.hpp"

#include <MyGUI_KeyCode.h>

namespace MWGui
{
    // A session can present a single tabbed player menu while retaining the
    // engine's inventory, spell and map models for actions and save/load.
    class GamePlayerMenu : public WindowBase
    {
    public:
        using WindowBase::WindowBase;
        virtual void setAllowed(int mask) = 0;
        virtual void select(GuiWindow page) = 0;
        virtual void cycle(bool next) = 0;
        virtual bool keyPress(MyGUI::KeyCode key, bool repeat) = 0;
    };
}
