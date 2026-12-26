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
    };

    class GameDialog : public WindowModal
    {
    public:
        GameDialog()
            : WindowModal("")
        {
        }

        std::function<void()> mClosed;
        std::function<void()> mBindingChanged;

        void onClose() override
        {
            WindowModal::onClose();
            if (mClosed)
                mClosed();
        }

        virtual bool keyPress(MyGUI::KeyCode code, bool repeat) = 0;
    };

    using CreateGameDialog = std::unique_ptr<GameDialog> (*)(MenuFactory, DialogId);
}
