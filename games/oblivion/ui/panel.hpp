#pragma once

#include <apps/openmw/mwgui/menuview.hpp>

#include <MyGUI_Button.h>
#include <MyGUI_KeyCode.h>

#include <functional>
#include <map>

namespace Oblivion::Ui
{
    class HotkeyWheel;

    // Own the generated widgets as one unit. Tools such as the character
    // preview can also attach children to this page's host.
    class Panel
    {
    public:
        using Command = std::function<void()>;

        Panel(MyGUI::Widget& parent, MWGui::MenuFactory menus, std::string_view path);
        virtual ~Panel();
        Panel(const Panel&) = delete;
        Panel& operator=(const Panel&) = delete;

        virtual void open();
        virtual void close();
        virtual void update(float dt) {}
        virtual void redraw();
        virtual bool key(MyGUI::KeyCode code, bool repeat) { return false; }
        virtual bool controller(int button) { return false; }
        virtual void clear() {}

        void setWheel(HotkeyWheel* wheel) { mWheel = wheel; }
        virtual void assignFocused() {}

        MyGUI::Button* bind(std::string_view tile, Command action, Command hover = {});
        void setFocus(std::string_view tile);
        void refreshFocus();
        MWGui::MenuView& view() { return *mView; }
        MyGUI::Widget& host() { return *mHost; }

    protected:
        virtual void scroll(int delta) {}
        virtual void drag(MyGUI::Widget* sender, int x, int y) {}
        HotkeyWheel* mWheel = nullptr;
        MyGUI::Widget* mHost;
        MWGui::MenuFactory mMenus;
        std::unique_ptr<MWGui::MenuView> mView;

    private:
        struct Events
        {
            Command mClick;
            Command mHover;
        };
        std::map<MyGUI::Widget*, Events> mBindings;
        void clicked(MyGUI::Widget* sender);
        void focused(MyGUI::Widget* sender, MyGUI::Widget*);
        void wheel(MyGUI::Widget*, int delta);
        void dragged(MyGUI::Widget* sender, int x, int y, MyGUI::MouseButton button);
    };

    // Only visible rows are materialized. The underlying model retains the
    // complete ordered list and the absolute index of the selected object.
    class ListPanel : public Panel
    {
    public:
        using Panel::Panel;
        void assignFocused() override;

        bool key(MyGUI::KeyCode code, bool repeat) override;
        bool controller(int button) override;
        void clear() override;
        void redraw() override;

    protected:
        void makeList(std::string_view rowTemplate, std::string_view owner, int rows, std::string_view scrollbar,
            std::string_view prefix = "entry");
        void useList(int rows, std::string_view scrollbar, std::string_view prefix);
        std::string rowName(int i) const { return mPrefix + std::to_string(i); }
        void makeTabs(std::string_view prefix, int count);
        void changeTab(int tab);
        void selectRow(int index);
        virtual void populate() = 0;
        virtual void display(int index, const std::string& tile, MyGUI::Button* button) = 0;
        virtual void activate(int index) = 0;
        virtual void hover(int index) {}
        bool hasFocusedRow() const;
        virtual void leave() {}
        void focusLost(MyGUI::Widget*, MyGUI::Widget*) { leave(); }
        // A section heading takes the same space as a row, but is never a
        // selectable record. The first visible row uses the fixed header.
        virtual std::string_view header(int index) const { return {}; }
        int firstFor(int last) const;
        void scroll(int delta) override;
        void drag(MyGUI::Widget* sender, int x, int y) override;
        void scrollTo(int y);

        std::string mScrollbar;
        std::string mPrefix = "entry";
        int mTab = 1;
        int mTabs = 1;
        int mTop = 0;
        int mSelected = 0;
        int mCount = 0;
        int mRows = 0;
        int mHeaderStep = 0;
    };
}
