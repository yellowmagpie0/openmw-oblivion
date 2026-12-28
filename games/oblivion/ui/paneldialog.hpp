#pragma once

#include "panel.hpp"

#include <apps/openmw/mwgui/gamedialog.hpp>
#include <MyGUI_RenderManager.h>
#include <SDL_gamecontroller.h>
#include <SDL_events.h>

namespace Oblivion::Ui
{
    template <class Base>
    class BasicPanelDialog : public Base
    {
    public:
        void onOpen() override
        {
            Base::onOpen();
            const auto size = MyGUI::RenderManager::getInstance().getViewSize();
            this->setCoord(0, 0, size.width, size.height);
            mPanel->open();
        }

        void onClose() override
        {
            mPanel->close();
            Base::onClose();
        }

        void onResChange(int width, int height) override
        {
            this->setCoord(0, 0, width, height);
            if (this->isVisible())
                mPanel->redraw();
        }

        bool keyPress(MyGUI::KeyCode code, bool repeat) override
        {
            return mPanel->key(code, repeat) || Base::keyPress(code, repeat);
        }

        bool onControllerButtonEvent(const SDL_ControllerButtonEvent& event) override
        {
            if (this->pauseOnStart(event))
                return true;
            if (event.button == SDL_CONTROLLER_BUTTON_B)
            {
                if (this->exit())
                    this->setVisible(false);
                return true;
            }
            return mPanel->controller(event.button);
        }

        void onFrame(float dt) override { mPanel->update(dt); }

    protected:
        std::unique_ptr<Panel> mPanel;
    };

    using PanelDialog = BasicPanelDialog<MWGui::GameDialog>;
}
