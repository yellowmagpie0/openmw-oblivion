#pragma once

#include "windowbase.hpp"

#include <MyGUI_KeyCode.h>

#include <optional>

namespace MWGui
{
    // A profile can replace the presentation of a GUI mode while the
    // original controllers continue to own game actions and notifications.
    class GameWindow : public WindowBase
    {
    public:
        GameWindow()
            : WindowBase("")
        {
        }

        virtual bool keyPress(MyGUI::KeyCode key, bool repeat) = 0;
        virtual bool keyRelease(MyGUI::KeyCode key) { return false; }
        virtual void cycle(bool next) {}
        // Top of the controls that a service reply must clear, in menu units.
        virtual std::optional<float> getSubtitleBottom() const { return {}; }

        bool mKeepSceneColour = false;
    };
}
