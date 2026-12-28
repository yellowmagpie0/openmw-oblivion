#pragma once

#include "menuview.hpp"
#include "windowbase.hpp"

#include <MyGUI_KeyCode.h>
#include <functional>

namespace MWGui
{
    enum class DialogId
    {
        Load,
        Save,
        Options,
        Credits,
    };

    class GameDialog : public WindowModal
    {
    public:
        explicit GameDialog(const std::string& layout = {})
            : WindowModal(layout)
        {
        }

        std::function<void()> mClosed;
        std::function<void()> mBindingChanged;
        bool mKeepSceneColour = false;
        bool mPauseOverDialog = false;

        void onClose() override
        {
            WindowModal::onClose();
            if (mClosed)
                mClosed();
        }

        virtual bool keyPress(MyGUI::KeyCode code, bool repeat);
        bool pauseOnStart(const SDL_ControllerButtonEvent& event);
        // A tutorial above a blocking dialog can open Pause before the
        // dialog has received an input event of its own.
        virtual void suspendForPause() {}
    };

    using CreateGameDialog = std::unique_ptr<GameDialog> (*)(MenuFactory, DialogId);
}
