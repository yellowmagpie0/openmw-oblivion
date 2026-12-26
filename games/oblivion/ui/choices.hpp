#pragma once

#include "characterdata.hpp"
#include "panel.hpp"

namespace Oblivion::Ui
{
    // The four presentation variants of the shipped SkillsMenu.
    enum class ChoiceType { Skills, Attributes, Specialization, BirthSign };

    class Choices final : public ListPanel
    {
        std::vector<CharacterField> mEntries;
        std::vector<int> mChecked;
        std::string mHeading;
        int mRequired = 1;
        Command mDone;
        Command mBack;

        void populate() override;
        void display(int index, const std::string& tile, MyGUI::Button* button) override;
        void hover(int index) override;
        void activate(int index) override;
        void accept();

    public:
        Choices(MyGUI::Widget& parent, MWGui::MenuFactory menus, Command done, Command back = {});
        void configure(ChoiceType type, std::vector<CharacterField> entries, std::string heading,
            std::vector<int> checked = {}, int required = 1);
        const std::vector<int>& checked() const { return mChecked; }
        bool key(MyGUI::KeyCode key, bool repeat) override;
        bool controller(int button) override;
    };
}
