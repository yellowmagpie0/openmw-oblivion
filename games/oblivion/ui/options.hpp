#pragma once

#include "panel.hpp"

#include <components/settings/settingvalue.hpp>
#include <functional>
#include <vector>

namespace MWGui
{
    class GameDialog;
}

namespace Oblivion::Ui
{
    enum class OptionsPage
    {
        Index,
        Gameplay,
        Video,
        Audio,
        Controls,
        Controller,
        Content
    };

    class OptionPanel : public Panel
    {
    public:
        using Panel::Panel;
        void open() override;
        void close() override;
        void redraw() override;
        bool key(MyGUI::KeyCode code, bool repeat) override;
        bool controller(int button) override;
        void update(float dt) override;

    protected:
        struct Entry
        {
            std::string mTile;
            Command mDisplay;
            std::function<void(int)> mChange;
            Command mReset;
            Command mClick;
        };
        using Get = std::function<int()>;
        using Set = std::function<void(int)>;

        void sizeRowLabel(std::string_view name);
        void command(std::string tile, Command click);
        void button(std::string tile, std::function<std::string()> display, std::function<void(int)> change,
            Command reset);
        void toggle(std::string tile, Settings::SettingValue<bool>& value);
        void toggle(std::string tile, std::function<bool()> get, std::function<void(bool)> set, Command reset);
        void slider(std::string tile, int limit, Get get, Set set, Command reset);
        void range(std::string tile, Settings::SettingValue<float>& value, float min, float max);
        void footer(const std::string& prefix, Command back);
        std::string onOff(bool value) const;
        virtual void focus(int index);
        virtual void defaults();
        void change(int index, int delta);
        void drag(MyGUI::Widget* sender, int x, int y) override;
        void scroll(int delta) override;
        void apply();

        int mSelected = 0;
        bool mChanged = false;
        std::vector<Entry> mEntries;

    private:
        void confirmDefaults();
        std::map<MyGUI::Widget*, std::function<void(int)>> mDrags;
    };

    std::unique_ptr<MWGui::GameDialog> createOptions(MWGui::MenuFactory menus);
    std::string optionState(const MWGui::MenuView& menu, bool enabled);
    std::vector<std::string> installedContent(const VFS::Manager& vfs);
    std::unique_ptr<Panel> createContentOptions(MyGUI::Widget& parent, MWGui::MenuFactory menus,
        Panel::Command back, const std::vector<std::string>& plugins);
    std::unique_ptr<Panel> createVideoOptions(MyGUI::Widget& parent, MWGui::MenuFactory menus, Panel::Command back);
    std::unique_ptr<Panel> createControlOptions(MyGUI::Widget& parent, MWGui::MenuFactory menus,
        MWGui::GameDialog& owner, bool controller, Panel::Command back);
}
