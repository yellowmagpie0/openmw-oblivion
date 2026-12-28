#include "choices.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>

#include <SDL_gamecontroller.h>

#include <algorithm>

namespace Oblivion::Ui
{
    Choices::Choices(MyGUI::Widget& parent, MWGui::MenuFactory menus, Command done, Command back)
        : ListPanel(parent, menus, "menus/chargen/skills_menu.xml")
        , mDone(std::move(done))
        , mBack(std::move(back))
    {
        makeList("skills_template", "skills_list_pane", 10, "skills_list_scroll_bar");
        bind("skills_button_done", [this] { accept(); });
        bind("skills_button_back", mBack);
    }

    void Choices::configure(ChoiceType type, std::vector<CharacterField> entries, std::string heading,
        std::vector<int> checked, int required)
    {
        clear();
        mEntries = std::move(entries);
        mChecked = std::move(checked);
        mRequired = required;
        mCount = static_cast<int>(mEntries.size());
        mView->set("SkillsMenu", "user3", static_cast<int>(type));
        mHeading = std::move(heading);
        mView->set("SkillsMenu", "user4", mHeading.empty() ? 1 : 2);
        mView->set("SkillsMenu", "user8", mBack ? 2 : 1);
        mView->set("SkillsMenu", "user9", mBack ? 2 : 1);
        mView->set("skills_button_done", "user0", mView->string(mBack ? "_ok" : "_done"));
        if (type == ChoiceType::BirthSign && mCount && mChecked.empty())
            mChecked.push_back(0);
        mSelected = mChecked.empty() ? 0 : mChecked.front();
        mTop = firstFor(mSelected);
        populate();
        if (mCount)
            selectRow(mSelected);
        else
            redraw();
    }

    void Choices::populate()
    {
        mView->set("SkillsMenu", "user5", mHeading);
        mView->set("skills_button_done", "user1", static_cast<int>(mChecked.size()) == mRequired ? 2 : 1);
    }

    void Choices::display(int index, const std::string& tile, MyGUI::Button*)
    {
        mView->set(tile, "user0", index);
        mView->set(tile, "user1", mEntries[index].mName);
        mView->set(tile, "user3", std::ranges::find(mChecked, index) == mChecked.end() ? 1 : 2);
    }

    void Choices::hover(int index)
    {
        const auto& field = mEntries[index];
        mView->set("SkillsMenu", "user1", field.mDescription);
        mView->set("SkillsMenu", "user2", field.mIcon);
        redraw();
    }

    void Choices::activate(int index)
    {
        if (mRequired == 1)
            mChecked.assign(1, index);
        else if (std::erase(mChecked, index) == 0)
        {
            if (static_cast<int>(mChecked.size()) == mRequired)
            {
                const auto windows = MWBase::Environment::get().getWindowManager();
                const auto prompt = windows->getGameSettingString("Interface:MaxSelections", {});
                if (!prompt.empty())
                    windows->interactiveMessageBox(std::string(prompt), { mView->string("_ok") }, true, 0);
                return;
            }
            mChecked.push_back(index);
        }
        populate();
        hover(index);
    }

    void Choices::accept()
    {
        if (static_cast<int>(mChecked.size()) == mRequired)
            mDone();
    }

    bool Choices::key(MyGUI::KeyCode code, bool repeat)
    {
        using Key = MyGUI::KeyCode;
        if (code == Key::ArrowRight || code == Key::ArrowLeft)
        {
            if (!repeat && code == Key::ArrowRight)
                accept();
            else if (!repeat && mBack)
                mBack();
            return true;
        }
        if (code == Key::Space || code == Key::Return || code == Key::NumpadEnter)
        {
            if (!repeat && mCount)
            {
                if (code == Key::Space || mRequired == 1 || static_cast<int>(mChecked.size()) != mRequired)
                    activate(mSelected);
                if (code != Key::Space)
                    accept();
            }
            return true;
        }
        return ListPanel::key(code, repeat);
    }

    bool Choices::controller(int button)
    {
        switch (button)
        {
            case SDL_CONTROLLER_BUTTON_A: return key(MyGUI::KeyCode::Space, false);
            case SDL_CONTROLLER_BUTTON_B:
                if (mBack)
                    mBack();
                else
                    accept();
                return true;
            case SDL_CONTROLLER_BUTTON_X: accept(); return true;
            default: return ListPanel::controller(button);
        }
    }
}
