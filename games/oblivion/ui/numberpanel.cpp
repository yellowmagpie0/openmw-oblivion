#include "numberpanel.hpp"

#include <MyGUI_InputManager.h>
#include <SDL_gamecontroller.h>

#include <algorithm>
#include <cmath>

namespace Oblivion::Ui
{
    NumberPanel::NumberPanel(MyGUI::Widget& parent, MWGui::MenuFactory menus, std::string_view path,
        std::string prefix, std::string confirm, Command action, Command cancel)
        : Panel(parent, menus, path)
        , mSlider(prefix + "_scroll")
        , mConfirm(prefix + "_button_" + confirm)
        , mAction(std::move(action))
        , mCancel(std::move(cancel))
    {
        bind(prefix + "_background", {});
        const auto move = [this] { moveTo(MyGUI::InputManager::getInstance().getMousePosition().left); };
        for (auto* suffix : { "", "/horizontal_scroll_marker", "/horizontal_scroll_leftside",
                 "/horizontal_scroll_rightside" })
            bind(mSlider + suffix, move);
        bind(mSlider + "/horizontal_scroll_left", [this] { change(mValue - 1); });
        bind(mSlider + "/horizontal_scroll_right", [this] { change(mValue + 1); });
        bind(mConfirm, [this] {
            if (!mBusy)
                mAction();
        });
        bind(prefix + "_button_cancel", mCancel);
    }

    void NumberPanel::range(int minimum, int maximum, int value)
    {
        mMin = minimum;
        mMax = std::max(minimum, maximum);
        mValue = std::clamp(value, mMin, mMax);
        mBusy = false;
        redraw();
    }

    void NumberPanel::open()
    {
        Panel::open();
        setFocus(mConfirm);
    }

    void NumberPanel::redraw()
    {
        mView->set(mSlider, "user1", mMin);
        mView->set(mSlider, "user2", mMax);
        mView->set(mSlider, "user5", mValue);
        mView->set(mSlider, "user7", mValue);
        mView->set(mSlider, "user13", mBusy ? 1 : 2);
        mView->set(mSlider, "target", mBusy ? 1 : 2);
        mView->set(mSlider + "/horizontal_scroll_marker", "_value_scrolled_to", mValue);
        mView->set(mConfirm, "user1", mBusy ? 1 : 2);
        Panel::redraw();
    }

    void NumberPanel::change(int value)
    {
        if (!mBusy)
        {
            mValue = std::clamp(value, mMin, mMax);
            redraw();
        }
    }

    void NumberPanel::moveTo(int x)
    {
        const auto bar = mView->bounds(mSlider);
        const int thumb = mView->bounds(mSlider + "/horizontal_scroll_marker").width;
        const double ratio = double(x - bar.left - thumb / 2) / std::max(1, bar.width - thumb);
        change(mMin + static_cast<int>(std::lround(std::clamp(ratio, 0., 1.) * (mMax - mMin))));
    }

    void NumberPanel::drag(MyGUI::Widget* sender, int x, int)
    {
        for (auto* suffix : { "", "/horizontal_scroll_marker", "/horizontal_scroll_leftside",
                 "/horizontal_scroll_rightside" })
            if (sender == mView->button(mSlider + suffix))
            {
                moveTo(x);
                break;
            }
    }

    void NumberPanel::scroll(int delta)
    {
        change(mValue - delta);
    }

    bool NumberPanel::key(MyGUI::KeyCode key, bool repeat)
    {
        using Key = MyGUI::KeyCode;
        if (key == Key::ArrowLeft || key == Key::ArrowDown)
            change(mValue - 1);
        else if (key == Key::ArrowRight || key == Key::ArrowUp)
            change(mValue + 1);
        else if (key == Key::Home || key == Key::End)
            change(key == Key::Home ? mMin : mMax);
        else if (key == Key::PageUp || key == Key::PageDown)
            change(mValue + (key == Key::PageUp ? 5 : -5));
        else if (key == Key::Return || key == Key::NumpadEnter || key == Key::Space)
        {
            if (!repeat && !mBusy)
                mAction();
        }
        else
            return false;
        return true;
    }

    bool NumberPanel::controller(int button)
    {
        using Key = MyGUI::KeyCode;
        switch (button)
        {
            case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return key(Key::ArrowLeft, false);
            case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return key(Key::ArrowRight, false);
            case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return key(Key::Home, false);
            case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return key(Key::End, false);
            case SDL_CONTROLLER_BUTTON_A: return key(Key::Return, false);
            case SDL_CONTROLLER_BUTTON_B: mCancel(); return true;
            default: return false;
        }
    }
}
