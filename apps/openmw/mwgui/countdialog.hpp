#ifndef MWGUI_COUNTDIALOG_H
#define MWGUI_COUNTDIALOG_H

#include "gamedialog.hpp"

namespace Gui
{
    class NumericEditBox;
}

namespace MWGui
{
    class CountDialog : public GameDialog
    {
    public:
        using GameDialog::GameDialog;
        virtual void openCountDialog(const std::string& item, const std::string& message, int maxCount) = 0;
        virtual void setCount(int count) = 0;

        /** Event : Ok button was clicked.\n
            signature : void method(MyGUI::Widget* sender, std::size_t count)\n
        */
        MyGUI::delegates::MultiDelegate<MyGUI::Widget*, std::size_t> eventOkClicked;
    };

    class ClassicCountDialog final : public CountDialog
    {
    public:
        ClassicCountDialog();
        void openCountDialog(const std::string& item, const std::string& message, int maxCount) override;
        void setCount(int count) override;
        bool keyPress(MyGUI::KeyCode, bool) override { return false; }

    private:
        MyGUI::ScrollBar* mSlider;
        Gui::NumericEditBox* mItemEdit;
        MyGUI::TextBox* mItemText;
        MyGUI::TextBox* mLabelText;
        MyGUI::Button* mOkButton;
        MyGUI::Button* mCancelButton;

        void onCancelButtonClicked(MyGUI::Widget* sender);
        void onOkButtonClicked(MyGUI::Widget* sender);
        void onEditValueChanged(int value);
        void onSliderMoved(MyGUI::ScrollBar* sender, size_t position);
        void onEnterKeyPressed(MyGUI::EditBox* sender);
        bool onControllerButtonEvent(const SDL_ControllerButtonEvent& arg) override;
    };

}

#endif
