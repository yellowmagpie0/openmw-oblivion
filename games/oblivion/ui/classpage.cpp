#include "choices.hpp"
#include "modewindow.hpp"
#include "textentry.hpp"

#include <games/oblivion/world/classprojection.hpp>
#include <games/oblivion/world/playerstate.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/mechanicsmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <components/esm/attr.hpp>
#include <components/esm3/loadnpc.hpp>

#include <SDL_gamecontroller.h>

#include <algorithm>
#include <array>

namespace Oblivion::Ui
{
    namespace
    {
        using MWBase::Environment;
        using namespace MWGui;

        constexpr std::array<std::string_view, 3> sSpecialization{ "_combat", "_magic", "_stealth" };
        constexpr std::array<std::string_view, 8> sAttribute{
            "strength", "intelligence", "willpower", "agility", "speed", "endurance", "personality", "luck"
        };

        MWWorld::World& world()
        {
            return dynamic_cast<MWWorld::World&>(*Environment::get().getWorld());
        }

        class Classes final : public ListPanel
        {
            std::vector<const ESM4::Class*> mClasses;
            std::vector<CharacterSkill> mSkills;
            int mChoice = 0;

            void display(int index, const std::string& tile, MyGUI::Button*) override
            {
                mView->set(tile, "user1", mClasses[index]->mFullName);
                mView->set(tile, "user2", mChoice == index ? 2 : 1);
            }

            void hover(int index) override
            {
                const auto& cls = *mClasses[index];
                const auto& data = cls.mData;
                const auto field = [&](int i, unsigned id, const std::string& name) {
                    mView->set("ClassMenu", "user" + std::to_string(i), name);
                    mView->set("ClassMenu", "user" + std::to_string(i + 10), id);
                };
                for (std::size_t i = 0; i < data.mMajorSkills.size(); ++i)
                {
                    const auto id = data.mMajorSkills[i];
                    const auto skill = std::ranges::find(mSkills, id, &CharacterSkill::mId);
                    field(i + 1, id, skill == mSkills.end() ? std::string() : skill->mName);
                }
                field(8, data.mSpecialization, mView->string(sSpecialization.at(data.mSpecialization)));
                for (std::size_t i = 0; i < data.mFavoredAttributes.size(); ++i)
                {
                    const auto id = data.mFavoredAttributes[i];
                    field(i + 9, id, mView->string("_" + std::string(sAttribute.at(id))));
                }
                mView->set("ClassMenu", "user21", cls.mIcon);
                redraw();
            }

            void activate(int index) override
            {
                mChoice = index;
                hover(index);
            }

            static void create()
            {
                Environment::get().getWindowManager()->pushGuiMode(GM_ClassCreate);
            }

            void accept()
            {
                if (!mCount)
                    return;
                auto& env = Environment::get();
                env.getMechanicsManager()->setPlayerClass(ESM::RefId(mClasses.at(mChoice)->mId));
                env.getWindowManager()->popGuiMode();
            }

        public:
            Classes(MyGUI::Widget& parent, MenuFactory menus)
                : ListPanel(parent, menus, "menus/chargen/class_menu.xml")
            {
                makeList("class_template", "class_list_pane", 12, "class_list_scroll_bar");
                bind("class_button_create", &create);
                bind("class_button_done", [this] { accept(); });
            }

            void populate() override
            {
                clear();
                mClasses.clear();
                mSkills = characterSkills(world());
                const auto& classes = world().getStore().get<ESM4::Class>();
                for (const auto& cls : classes)
                {
                    const auto& data = cls.mData;
                    if ((data.mFlags & 1) && !cls.mFullName.empty() && classes.search(cls.mId) == &cls
                        && data.mSpecialization < sSpecialization.size()
                        && std::ranges::all_of(data.mFavoredAttributes, ESM4::AV::isAttribute)
                        && std::ranges::all_of(data.mMajorSkills, ESM4::AV::isSkill))
                        mClasses.push_back(&cls);
                }
                std::ranges::sort(mClasses, {}, &ESM4::Class::mFullName);
                mCount = static_cast<int>(mClasses.size());
                const auto player = world().getPlayerPtr();
                const auto current = player.get<ESM::NPC>()->mBase->mClass;
                const auto& history = playerState(world().getPlayer()).getCharacterGenerationState();
                const auto* preferred = classes.search(current);
                if ((!preferred || !(preferred->mData.mFlags & 1)) && history && !history->mRecommendedClass.isNull())
                    preferred = world().getStore().search<ESM4::Class>(history->mRecommendedClass);
                const auto it = std::ranges::find(mClasses, preferred);
                mChoice = mSelected = it == mClasses.end() ? 0 : static_cast<int>(it - mClasses.begin());
                mTop = firstFor(mChoice);
                mView->set("class_button_done", "user1", mCount ? 2 : 1);
                if (mCount)
                    selectRow(mChoice);
            }

            void redraw() override
            {
                ListPanel::redraw();
                // The XML subtracts eight pixels of line padding here. Our
                // bitmap font returns the ink height without that padding.
                mView->set("class_attribute_label_2", "y", mView->number("class_attribute_label_1", "y")
                    + mView->number("class_attribute_label_1", "height"));
                Panel::redraw();
            }

            bool key(MyGUI::KeyCode code, bool repeat) override
            {
                using Key = MyGUI::KeyCode;
                if (code == Key::C || code == Key::ArrowLeft)
                {
                    if (!repeat)
                        create();
                    return true;
                }
                if (code == Key::Return || code == Key::NumpadEnter || code == Key::ArrowRight || code == Key::Space)
                {
                    if (!repeat && mCount)
                    {
                        if (code != Key::ArrowRight)
                            activate(mSelected);
                        if (code != Key::Space)
                            accept();
                    }
                    return true;
                }
                return ListPanel::key(code, repeat);
            }

            bool controller(int button) override
            {
                switch (button)
                {
                    case SDL_CONTROLLER_BUTTON_A: return key(MyGUI::KeyCode::Space, false);
                    case SDL_CONTROLLER_BUTTON_X: create(); return true;
                    case SDL_CONTROLLER_BUTTON_B: accept(); return true;
                    default: return ListPanel::controller(button);
                }
            }
        };

        class ClassWindow final : public ModeWindow
        {
            std::unique_ptr<Panel> makePanel() override
            {
                return std::make_unique<Classes>(*mMainWidget, mMenus);
            }

        public:
            using ModeWindow::ModeWindow;
            bool exit() override { return false; }
            void setPtr(const MWWorld::Ptr&) override { static_cast<Classes&>(*mPanel).populate(); }
        };

        class CustomClassWindow final : public ModeWindow
        {
            int mStep = 0;
            std::array<std::vector<int>, 3> mSelections;
            std::vector<CharacterSkill> mSkills;
            std::unique_ptr<NameDialog> mName;

            std::unique_ptr<Panel> makePanel() override
            {
                return std::make_unique<Choices>(*mMainWidget, mMenus,
                    [this] { advance(); }, [this] { previous(); });
            }

            Choices& choices() { return static_cast<Choices&>(*mPanel); }

            void showStep()
            {
                auto& view = mPanel->view();
                auto& selection = mSelections[mStep];
                const auto& store = world().getStore();
                std::vector<CharacterField> options;
                if (mStep == 0)
                {
                    // Each specialization page shows the skills that receive
                    // that bonus, in the order given by the actor values.
                    constexpr std::array artwork{ "warrior", "mage", "thief" };
                    for (std::size_t i = 0; i < sSpecialization.size(); ++i)
                    {
                        std::string skills;
                        for (const auto& skill : mSkills)
                            if (skill.mSpecialization == i)
                            {
                                if (!skills.empty())
                                    skills += ", ";
                                skills += skill.mName;
                            }
                        options.push_back({ view.string(sSpecialization[i]), std::move(skills),
                            "menus/level_up/class_creation/class_creation_" + std::string(artwork[i]) + ".dds" });
                    }
                    choices().configure(ChoiceType::Specialization, std::move(options),
                        view.string("_specialization"), selection);
                }
                else if (mStep == 1)
                {
                    for (const auto name : sAttribute)
                    {
                        const auto id = std::string(name);
                        options.push_back({ view.string("_" + id), textSetting(store, "sAttributeDesc" + id),
                            "menus/level_up/attributes_icons/attributes_icon_large_" + id + ".dds" });
                    }
                    choices().configure(ChoiceType::Attributes, std::move(options),
                        view.string("_favored") + " " + view.string("_attributes"), selection, 2);
                }
                else
                {
                    for (const auto& skill : mSkills)
                        options.push_back(skill);
                    choices().configure(ChoiceType::Skills, std::move(options), view.string("_majorskills"),
                        selection, 7);
                }
            }

            void previous()
            {
                mSelections[mStep] = choices().checked();
                if (mStep == 0)
                    return Environment::get().getWindowManager()->popGuiMode();
                --mStep;
                showStep();
            }

            void advance()
            {
                mSelections[mStep] = choices().checked();
                if (mStep < 2)
                {
                    ++mStep;
                    showStep();
                    return;
                }
                if (!mName)
                    mName = std::make_unique<NameDialog>(mMenus);
                mName->show(mPanel->view().string("_name"), mPanel->view().string("_customclass"),
                    [this](std::string name) { finish(std::move(name)); });
            }

            void finish(std::string name)
            {
                ESM::Class cls;
                cls.blank();
                cls.mData.mIsPlayable = 1;
                cls.mName = std::move(name);
                cls.mData.mSpecialization = mSelections[0].at(0);
                for (std::size_t i = 0; i < cls.mData.mAttribute.size(); ++i)
                    cls.mData.mAttribute[i] = ESM::Attribute::indexToRefId(mSelections[1].at(i));
                const auto& ids = MWWorld::oblivionSkillIds();
                MWWorld::visitOblivionMajors(cls.mData.mSkills, [&](std::size_t i, ESM::RefId& id) {
                    const auto& skill = mSkills.at(mSelections[2].at(i));
                    id = ids.at(ESM4::AV::skillIndex(skill.mId));
                });
                auto& env = Environment::get();
                env.getMechanicsManager()->setPlayerClass(cls);
                const auto windows = env.getWindowManager();
                for (auto mode : { GM_ClassPick, GM_ClassGenerate, GM_Class })
                    windows->removeGuiMode(mode);
                windows->popGuiMode();
            }

        public:
            using ModeWindow::ModeWindow;

            void setPtr(const MWWorld::Ptr&) override
            {
                mStep = 0;
                mSkills = characterSkills(world());
                std::ranges::sort(mSkills, {}, &CharacterSkill::mId);
                mSelections = {};
                showStep();
            }

            bool exit() override { return true; }

            void onClose() override
            {
                if (mName)
                    mName->setVisible(false);
                ModeWindow::onClose();
            }

            void onResChange(int width, int height) override
            {
                ModeWindow::onResChange(width, height);
                if (mName)
                    mName->onResChange(width, height);
            }
        };
    }

    std::unique_ptr<MWGui::GameWindow> createClassWindow(MWGui::MenuFactory menus, bool custom)
    {
        if (custom)
            return std::make_unique<CustomClassWindow>(menus);
        return std::make_unique<ClassWindow>(menus);
    }
}
