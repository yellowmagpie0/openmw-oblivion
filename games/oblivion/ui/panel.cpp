#include "panel.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>

#include <MyGUI_Gui.h>
#include <MyGUI_InputManager.h>
#include <MyGUI_RenderManager.h>
#include <SDL_gamecontroller.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace Oblivion::Ui
{
    Panel::Panel(MyGUI::Widget& parent, MWGui::MenuFactory menus, std::string_view path)
        : mHost(parent.createWidget<MyGUI::Widget>({}, {}, MyGUI::Align::Default))
        , mMenus(menus)
        , mView(menus(*mHost, path))
    {
        if (!mView)
            throw std::runtime_error("Missing menu " + std::string(path));
        mHost->setInheritsPick(true);
        mHost->setVisible(false);
    }

    Panel::~Panel()
    {
        mView.reset();
        MyGUI::Gui::getInstance().destroyWidget(mHost);
    }

    void Panel::open()
    {
        mHost->setVisible(true);
        redraw();
    }

    void Panel::close()
    {
        mHost->setVisible(false);
    }

    void Panel::redraw()
    {
        const auto size = MyGUI::RenderManager::getInstance().getViewSize();
        const auto old = mHost->getSize();
        mHost->setSize(size);
        mView->render(size.width, size.height);
        // A popup can have its own XML canvas. Re-anchor it to the new
        // row bounds even when the focused widget hasn't changed.
        if (old.width > 0 && old != size && mHost->getInheritedVisible())
            refreshFocus();
    }

    void Panel::refreshFocus()
    {
        auto& input = MyGUI::InputManager::getInstance();
        for (auto* widget : { input.getMouseFocusWidget(), input.getKeyFocusWidget() })
        {
            const auto it = mBindings.find(widget);
            if (it != mBindings.end() && it->second.mHover && widget->getInheritedVisible())
            {
                focused(widget, nullptr);
                break;
            }
        }
    }

    MyGUI::Button* Panel::bind(std::string_view tile, Command action, Command hover)
    {
        auto* button = mView->button(tile);
        if (!button)
            return nullptr;
        auto [it, added] = mBindings.try_emplace(button);
        if (added)
        {
            button->eventMouseButtonClick += MyGUI::newDelegate(this, &Panel::clicked);
            button->eventMouseSetFocus += MyGUI::newDelegate(this, &Panel::focused);
            button->eventKeySetFocus += MyGUI::newDelegate(this, &Panel::focused);
            button->eventMouseWheel += MyGUI::newDelegate(this, &Panel::wheel);
            button->eventMouseDrag += MyGUI::newDelegate(this, &Panel::dragged);
        }
        it->second = { std::move(action), std::move(hover) };
        return button;
    }

    void Panel::setFocus(std::string_view tile)
    {
        if (auto* button = mView->button(tile); button && button->getInheritedVisible())
            MWBase::Environment::get().getWindowManager()->setKeyFocusWidget(button);
    }

    void Panel::clicked(MyGUI::Widget* sender)
    {
        if (auto action = mBindings.at(sender).mClick)
            action();
    }

    void Panel::focused(MyGUI::Widget* sender, MyGUI::Widget*)
    {
        if (auto action = mBindings.at(sender).mHover)
            action();
    }

    void Panel::wheel(MyGUI::Widget*, int delta)
    {
        if (delta != 0)
            scroll(delta < 0 ? 1 : -1);
    }

    void Panel::dragged(MyGUI::Widget* sender, int x, int y, MyGUI::MouseButton button)
    {
        if (button == MyGUI::MouseButton::Left)
            drag(sender, x, y);
    }

    void ListPanel::useList(int rows, std::string_view scrollbar, std::string_view prefix)
    {
        mScrollbar = scrollbar;
        mRows = rows;
        mPrefix = prefix;
    }

    void ListPanel::makeList(std::string_view rowTemplate, std::string_view owner, int rows,
        std::string_view scrollbar, std::string_view prefix)
    {
        useList(rows, scrollbar, prefix);
        for (int i = 0; i < rows; ++i)
        {
            const auto tile = rowName(i);
            if (!mView->instantiate(rowTemplate, owner, tile))
                throw std::runtime_error("Invalid row template " + std::string(rowTemplate));
            auto* row = bind(tile, [this, i] {
                const int index = mTop + i;
                if (index < mCount)
                    activate(index);
            }, [this, i] {
                const int index = mTop + i;
                if (index < mCount)
                {
                    mSelected = index;
                    hover(index);
                }
            });
            if (row)
                row->eventMouseLostFocus += MyGUI::newDelegate(this, &ListPanel::focusLost);
        }
        if (!mScrollbar.empty())
        {
            bind(mScrollbar, [this] { scrollTo(MyGUI::InputManager::getInstance().getMousePosition().top); });
            bind(mScrollbar + "/vertical_scroll_top", [this] { scroll(-1); });
            bind(mScrollbar + "/vertical_scroll_bottom", [this] { scroll(1); });
            bind(mScrollbar + "/vertical_scroll_marker", {});
        }
    }

    void ListPanel::makeTabs(std::string_view prefix, int count)
    {
        mTabs = count;
        for (int i = 1; i <= count; ++i)
            bind(std::string(prefix) + std::to_string(i), [this, i] { changeTab(i); });
    }

    void ListPanel::clear()
    {
        mTop = mSelected = mCount = 0;
        mTab = 1;
    }

    void ListPanel::changeTab(int tab)
    {
        leave();
        mTab = 1 + ((tab - 1 + mTabs) % mTabs);
        mTop = mSelected = 0;
        populate();
        redraw();
    }

    int ListPanel::firstFor(int last) const
    {
        int i = std::max(0, last);
        int remaining = mRows - 1;
        while (i > 0 && remaining > 0)
        {
            remaining -= header(i).empty() ? 1 : 2;
            if (remaining >= 0)
                --i;
        }
        return i;
    }

    void ListPanel::redraw()
    {
        const int last = firstFor(mCount - 1);
        mTop = std::clamp(mTop, 0, last);
        if (!mScrollbar.empty())
        {
            mView->set(mScrollbar, "user2", last);
            mView->set(mScrollbar, "user5", mTop);
            mView->set(mScrollbar, "user7", mTop);
            mView->set(mScrollbar, "user8", mRows);
            // The floating scrollbar prefab lets a menu keep the arrows on
            // a short list. Dialogue sets user10 to &false; (1). An unset
            // trait on the regular scrollbar reads as zero.
            const bool keep = mView->number(mScrollbar, "user10") == 1;
            mView->set(mScrollbar, "visible", last > 0 || keep ? 2 : 1);
            if (keep)
                mView->set(mScrollbar + "/vertical_scroll_marker", "visible", last > 0 ? 2 : 1);
        }
        int headings = 0;
        int end = mTop;
        for (int i = 0; i < mRows; ++i)
        {
            const auto tile = rowName(i);
            const int index = mTop + i;
            if (i && index < mCount && i + headings < mRows)
            {
                if (const auto name = header(index); !name.empty())
                {
                    mView->set(name, "visible", i + headings + 1 < mRows ? 2 : 1);
                    mView->set(name, "y", (index + headings) * mHeaderStep);
                    ++headings;
                }
            }
            const bool visible = index < mCount && i + headings < mRows;
            mView->set(tile, "visible", visible ? 2 : 1);
            mView->set(tile, "listindex", index + headings);
            if (visible)
            {
                display(index, tile, mView->button(tile));
                end = index + 1;
            }
        }
        mSelected = std::clamp(mSelected, mTop, std::max(mTop, end - 1));
        Panel::redraw();
    }

    bool ListPanel::hasFocusedRow() const
    {
        if (mSelected < mTop || mSelected >= mCount || mSelected >= mTop + mRows)
            return false;
        auto* row = mView->button(rowName(mSelected - mTop));
        auto& input = MyGUI::InputManager::getInstance();
        return row && (input.getMouseFocusWidget() == row || input.getKeyFocusWidget() == row);
    }

    void ListPanel::assignFocused()
    {
        if (hasFocusedRow())
            activate(mSelected);
    }

    void ListPanel::selectRow(int index)
    {
        if (!mCount || !mRows)
            return;
        mSelected = std::clamp(index, 0, mCount - 1);
        mTop = std::clamp(mTop, firstFor(mSelected), mSelected);
        redraw();
        setFocus(rowName(mSelected - mTop));
        hover(mSelected);
    }

    void ListPanel::scroll(int delta)
    {
        mTop += delta;
        redraw();
        if (mCount)
            hover(mSelected);
    }

    void ListPanel::scrollTo(int y)
    {
        const auto bar = mView->bounds(mScrollbar);
        if (bar.height > 0)
        {
            mTop = std::lround(firstFor(mCount - 1) * (y - bar.top) / static_cast<float>(bar.height));
            redraw();
        }
    }

    void ListPanel::drag(MyGUI::Widget* sender, int, int y)
    {
        if (!mScrollbar.empty() && (sender == mView->button(mScrollbar)
                || sender == mView->button(mScrollbar + "/vertical_scroll_marker")))
            scrollTo(y);
    }

    bool ListPanel::key(MyGUI::KeyCode code, bool repeat)
    {
        using Key = MyGUI::KeyCode;
        if (code == Key::ArrowUp)
            selectRow(mSelected - 1);
        else if (code == Key::ArrowDown)
            selectRow(mSelected + 1);
        else if (code == Key::PageUp)
            selectRow(mSelected - mRows);
        else if (code == Key::PageDown)
            selectRow(mSelected + mRows);
        else if (code == Key::Home)
            selectRow(0);
        else if (code == Key::End)
            selectRow(mCount - 1);
        else if (code == Key::ArrowLeft || code == Key::ArrowRight)
            changeTab(mTab + (code == Key::ArrowRight ? 1 : -1));
        else if (code == Key::Return || code == Key::NumpadEnter)
        {
            if (mCount && !repeat)
                activate(mSelected);
        }
        else
            return false;
        return true;
    }

    bool ListPanel::controller(int button)
    {
        using Key = MyGUI::KeyCode;
        switch (button)
        {
            case SDL_CONTROLLER_BUTTON_DPAD_UP: return key(Key::ArrowUp, false);
            case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return key(Key::ArrowDown, false);
            case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return key(Key::ArrowLeft, false);
            case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return key(Key::ArrowRight, false);
            case SDL_CONTROLLER_BUTTON_A: return key(Key::Return, false);
            default: return false;
        }
    }
}
