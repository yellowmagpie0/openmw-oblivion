#ifndef MWGUI_CONFIRMATIONDIALOG_H
#define MWGUI_CONFIRMATIONDIALOG_H

#include "gamedialog.hpp"

namespace MWGui
{
    class ConfirmationDialog : public GameDialog
    {
    public:
        explicit ConfirmationDialog(MenuFactory menus = {});
        void onResChange(int width, int height) override;
        void askForConfirmation(const std::string& message);
        void askForConfirmation(const std::string& message, std::string accept, std::string cancel);
        bool exit() override;
        bool keyPress(MyGUI::KeyCode code, bool repeat) override;
        MyGUI::Widget* getDefaultKeyFocus() override;

        typedef MyGUI::delegates::MultiDelegate<> EventHandle_Void;

        /** Event : Ok button was clicked.\n
            signature : void method()\n
        */
        EventHandle_Void eventOkClicked;
        EventHandle_Void eventCancelClicked;

    private:
        std::unique_ptr<MenuView> mView;
        MyGUI::EditBox* mMessage = nullptr;
        MyGUI::Button* mOkButton;
        MyGUI::Button* mCancelButton;

        void onCancelButtonClicked(MyGUI::Widget* sender);
        void onOkButtonClicked(MyGUI::Widget* sender);

        bool onControllerButtonEvent(const SDL_ControllerButtonEvent& arg) override;
        bool mOkButtonFocus = true;
    };

}

#endif
