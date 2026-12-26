#pragma once

#include "panel.hpp"

namespace Oblivion::Ui
{
    // The quantity, negotiation and rest menus share a horizontal slider.
    class NumberPanel : public Panel
    {
    public:
        NumberPanel(MyGUI::Widget& parent, MWGui::MenuFactory menus, std::string_view path,
            std::string prefix, std::string confirm, Command action, Command cancel);
        void range(int minimum, int maximum, int value);
        void open() override;
        void redraw() override;
        bool key(MyGUI::KeyCode key, bool repeat) override;
        bool controller(int button) override;

        int value() const { return mValue; }

    protected:
        int mValue = 1;
        bool mBusy = false;

    private:
        void scroll(int delta) override;
        void drag(MyGUI::Widget* sender, int x, int y) override;
        void change(int value);
        void moveTo(int x);

        std::string mSlider;
        std::string mConfirm;
        Command mAction;
        Command mCancel;
        int mMin = 1;
        int mMax = 1;
    };
}
