#pragma once

#include "panel.hpp"

#include <apps/openmw/mwgui/gamedialog.hpp>
#include <MyGUI_RenderManager.h>
#include <SDL_gamecontroller.h>
#include <SDL_events.h>

namespace Oblivion::Ui
{
    class PanelDialog : public MWGui::GameDialog
    {
    public:
        void onOpen() override
        {
            GameDialog::onOpen();
            const auto size = MyGUI::RenderManager::getInstance().getViewSize();
            setCoord(0, 0, size.width, size.height);
            mPanel->open();
        }

        void onClose() override
        {
            mPanel->close();
            GameDialog::onClose();
        }

        void onResChange(int width, int height) override
        {
            setCoord(0, 0, width, height);
            if (isVisible())
                mPanel->redraw();
        }

        bool keyPress(MyGUI::KeyCode code, bool repeat) override
        {
            return mPanel->key(code, repeat);
        }

        bool onControllerButtonEvent(const SDL_ControllerButtonEvent& event) override
        {
            if (event.button == SDL_CONTROLLER_BUTTON_B)
            {
                if (exit())
                    setVisible(false);
                return true;
            }
            return mPanel->controller(event.button);
        }

        void onFrame(float dt) override { mPanel->update(dt); }

    protected:
        std::unique_ptr<Panel> mPanel;
    };
}
