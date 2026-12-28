#include "options.hpp"
#include "tileview.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwgui/confirmationdialog.hpp>
#include <apps/openmw/mwgui/settingswindow.hpp>

#include <MyGUI_FontManager.h>
#include <MyGUI_InputManager.h>
#include <SDL_gamecontroller.h>

#include <algorithm>
#include <cmath>

namespace Oblivion::Ui
{
    void OptionPanel::sizeRowLabel(std::string_view name)
    {
        // The XML stacks these rows using the first label's height. The
        // bitmap font's tallest glyph (38 for Kingthings) extends beyond
        // its baseline (28). Reserve that cell without stretching the text.
        const auto* face = MyGUI::FontManager::getInstance().getByName(sMenuFonts[0]);
        float height = face->getDefaultHeight();
        for (unsigned code = 32; code < 256; ++code)
            if (const auto* glyph = face->getGlyphInfo(code))
                height = std::max(height, glyph->height);
        mView->set(name, "height", height);
    }

    void OptionPanel::open()
    {
        Panel::open();
        focus(mSelected);
    }

    void OptionPanel::close()
    {
        apply();
        Panel::close();
    }

    void OptionPanel::redraw()
    {
        for (auto& entry : mEntries)
            if (entry.mDisplay)
                entry.mDisplay();
        Panel::redraw();
    }

    void OptionPanel::apply()
    {
        if (mChanged)
        {
            mChanged = false;
            MWGui::SettingsWindow::applyPendingSettings();
        }
    }

    void OptionPanel::update(float)
    {
        apply();
    }

    std::string optionState(const MWGui::MenuView& menu, bool value)
    {
        const auto both = menu.string("_onoff");
        const auto split = both.find('/');
        if (split == std::string::npos)
            return std::to_string(value);
        return value ? both.substr(0, split) : both.substr(split + 1);
    }

    std::string OptionPanel::onOff(bool value) const
    {
        return optionState(*mView, value);
    }

    void OptionPanel::command(std::string tile, Command click)
    {
        const int index = static_cast<int>(mEntries.size());
        bind(tile, click, [this, index] { mSelected = index; });
        mEntries.push_back({ std::move(tile), {}, {}, {}, std::move(click) });
    }

    void OptionPanel::button(std::string tile, std::function<std::string()> display,
        std::function<void(int)> step, Command reset)
    {
        const int index = static_cast<int>(mEntries.size());
        command(tile, [this, index] { change(index, 1); });
        auto& entry = mEntries.back();
        entry.mDisplay = [this, tile, display] { mView->set(tile, "string", display()); };
        entry.mChange = std::move(step);
        entry.mReset = std::move(reset);
    }

    void OptionPanel::toggle(std::string tile, Settings::SettingValue<bool>& value)
    {
        toggle(std::move(tile), [&value] { return value.get(); }, [&value](bool enabled) { value.set(enabled); },
            [&value] { value.reset(); });
    }

    void OptionPanel::toggle(std::string tile, std::function<bool()> get, std::function<void(bool)> set, Command reset)
    {
        button(std::move(tile), [this, get] { return onOff(get()); }, [get, set](int) { set(!get()); }, std::move(reset));
    }

    void OptionPanel::slider(std::string tile, int limit, Get get, Set set, Command reset)
    {
        const int index = static_cast<int>(mEntries.size());
        const auto adjust = [this, limit, set](int value) {
            set(std::clamp(value, 0, limit));
            mChanged = true;
        };
        const auto move = [this, tile, limit, adjust](int x) {
            const auto bar = mView->bounds(tile);
            const int thumb = mView->bounds(tile + "/horizontal_scroll_marker").width;
            const float fraction = float(x - bar.left - thumb / 2) / std::max(1, bar.width - thumb);
            adjust(static_cast<int>(std::lround(fraction * limit)));
            redraw();
        };
        const auto press = [move] { move(MyGUI::InputManager::getInstance().getMousePosition().left); };
        const auto hover = [this, index] { mSelected = index; };
        mView->set(tile, "user1", 0);
        mView->set(tile, "user2", limit);
        mView->set(tile, "user8", 1);
        mView->set(tile, "target", 2);
        for (const auto& name : { tile, tile + "/horizontal_scroll_leftside", tile + "/horizontal_scroll_rightside",
                 tile + "/horizontal_scroll_marker" })
            if (auto* hit = bind(name, press, hover))
                mDrags[hit] = move;
        bind(tile + "/horizontal_scroll_left", [this, index] { change(index, -1); }, hover);
        bind(tile + "/horizontal_scroll_right", [this, index] { change(index, 1); }, hover);
        mEntries.push_back({ tile + "/horizontal_scroll_marker",
            [this, get, tile] {
                const int value = get();
                mView->set(tile, "user5", value);
                mView->set(tile, "user7", value);
                mView->set(tile + "/horizontal_scroll_marker", "_value_scrolled_to", value);
            },
            [adjust, get](int step) { adjust(get() + step); }, std::move(reset), {} });
    }

    void OptionPanel::range(std::string tile, Settings::SettingValue<float>& value, float min, float max)
    {
        slider(std::move(tile), 100,
            [&value, min, max] { return static_cast<int>(std::lround((value.get() - min) * 100 / (max - min))); },
            [&value, min, max](int n) { value.set(min + n * (max - min) / 100); },
            [&value] { value.reset(); });
    }

    void OptionPanel::drag(MyGUI::Widget* sender, int x, int)
    {
        if (auto it = mDrags.find(sender); it != mDrags.end())
            it->second(x);
    }

    void OptionPanel::footer(const std::string& prefix, Command back)
    {
        command(prefix + "_defaults_button", [this] { confirmDefaults(); });
        command(prefix + "_return_button", std::move(back));
    }

    void OptionPanel::confirmDefaults()
    {
        auto* box = MWBase::Environment::get().getWindowManager()->getConfirmationDialog();
        box->askForConfirmation(mView->string("_defaults") + "?");
        box->eventOkClicked.clear();
        box->eventCancelClicked.clear();
        box->eventOkClicked += MyGUI::newDelegate(this, &OptionPanel::defaults);
    }

    void OptionPanel::defaults()
    {
        for (auto& entry : mEntries)
            if (entry.mReset)
                entry.mReset();
        mChanged = true;
        redraw();
    }

    void OptionPanel::focus(int index)
    {
        const int count = static_cast<int>(mEntries.size());
        if (count > 0)
        {
            mSelected = (index + count) % count;
            setFocus(mEntries[mSelected].mTile);
        }
    }

    void OptionPanel::change(int index, int delta)
    {
        if (index < 0 || index >= static_cast<int>(mEntries.size()) || !mEntries[index].mChange)
            return;
        mEntries[index].mChange(delta);
        mChanged = true;
        redraw();
    }

    void OptionPanel::scroll(int delta)
    {
        change(mSelected, -delta);
    }

    bool OptionPanel::key(MyGUI::KeyCode code, bool repeat)
    {
        using Key = MyGUI::KeyCode;
        if (code == Key::ArrowUp || code == Key::ArrowDown)
            focus(mSelected + (code == Key::ArrowUp ? -1 : 1));
        else if (code == Key::ArrowLeft || code == Key::ArrowRight)
            change(mSelected, code == Key::ArrowLeft ? -1 : 1);
        else if (code == Key::PageUp || code == Key::PageDown)
            change(mSelected, code == Key::PageUp ? 10 : -10);
        else if (code == Key::Return || code == Key::Space || code == Key::NumpadEnter)
        {
            if (!repeat && mSelected >= 0 && mSelected < static_cast<int>(mEntries.size()))
                if (auto click = mEntries[mSelected].mClick)
                    click();
        }
        else
            return false;
        return true;
    }

    bool OptionPanel::controller(int button)
    {
        using Key = MyGUI::KeyCode;
        switch (button)
        {
            case SDL_CONTROLLER_BUTTON_DPAD_UP: return key(Key::ArrowUp, false);
            case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return key(Key::ArrowDown, false);
            case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return key(Key::ArrowLeft, false);
            case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return key(Key::ArrowRight, false);
            case SDL_CONTROLLER_BUTTON_A: return key(Key::Return, false);
            case SDL_CONTROLLER_BUTTON_Y: confirmDefaults(); return true;
            default: return false;
        }
    }
}
