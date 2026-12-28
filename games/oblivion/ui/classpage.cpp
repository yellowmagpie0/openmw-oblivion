#include "choices.hpp"
#include "modewindow.hpp"
#include "recordlabels.hpp"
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
#include <components/misc/strings/algorithm.hpp>

#include <SDL_gamecontroller.h>

#include <algorithm>
#include <array>
#include <optional>

namespace Oblivion::Ui
{
    namespace
    {
        using MWBase::Environment;
        using namespace MWGui;

        constexpr std::array<std::string_view, 3> sSpecialization{ "_combat", "_magic", "_stealth" };

        MWWorld::World& world()
        {
            return dynamic_cast<MWWorld::World&>(*Environment::get().getWorld());
        }

        struct ClassDraft
        {
            std::array<std::vector<int>, 3> mSelections;
            std::string mName;
        };

        class Classes final : public ListPanel
        {
            std::vector<const ESM4::Class*> mClasses;
            std::vector<CharacterSkill> mSkills;
            int mChoice = 0;
            std::optional<ESM::Class> mCustom;
            ESM4::Class mPreview{};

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
                    field(i + 9, id, mView->string("_" + std::string(sAttributeNames.at(id))));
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
                const auto& cls = *mClasses.at(mChoice);
                if (!confirmChoice(world().getStore(), *mView, CharacterChoice::Class, cls.mFullName))
                    return;
                auto& env = Environment::get();
                if (&cls == &mPreview)
                    env.getMechanicsManager()->setPlayerClass(mCustom.value());
                else
                    env.getMechanicsManager()->setPlayerClass(ESM::RefId(cls.mId));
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

            ClassDraft mDraft;

            void begin()
            {
                mDraft = {};
                mCustom.reset();
                mPreview = {};
                const auto current = world().getPlayerPtr().get<ESM::NPC>()->mBase->mClass;
                const auto& store = world().getStore();
                if (!store.get<ESM4::Class>().search(current))
                {
                    if (const auto* custom = store.get<ESM::Class>().search(current))
                    {
                        mCustom = *custom;
                        mDraft.mName = custom->mName;
                    }
                }
                populate();
            }

            void preview(ESM::Class cls)
            {
                // A new custom entry keeps the artwork shown when the
                // player opened the editor. It has no class ICON of its own.
                if (mCount)
                    mPreview.mIcon = mClasses[mChoice]->mIcon;
                mCustom = std::move(cls);
                populate();
            }

            ClassDraft draft(const std::vector<CharacterSkill>& skills) const
            {
                if (!mCustom || !mDraft.mSelections[0].empty())
                    return mDraft;
                auto result = mDraft;
                const auto& data = mPreview.mData;
                result.mSelections[0].push_back(static_cast<int>(data.mSpecialization));
                for (const auto id : data.mFavoredAttributes)
                    result.mSelections[1].push_back(static_cast<int>(id));
                for (const auto id : data.mMajorSkills)
                {
                    const auto it = std::ranges::find(skills, id, &CharacterSkill::mId);
                    if (it != skills.end())
                        result.mSelections[2].push_back(static_cast<int>(it - skills.begin()));
                }
                return result;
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
                if (mCustom)
                {
                    mPreview.mData = MWWorld::projectOblivionClassData(*mCustom);
                    mPreview.mFullName = mCustom->mName;
                    if (mPreview.mIcon.empty())
                        mPreview.mIcon = specializationIcon(mPreview.mData.mSpecialization);
                    mClasses.push_back(&mPreview);
                }
                std::ranges::sort(mClasses, [](const auto* a, const auto* b) {
                    return Misc::StringUtils::ciLess(a->mFullName, b->mFullName);
                });
                mCount = static_cast<int>(mClasses.size());
                const auto player = world().getPlayerPtr();
                const auto current = player.get<ESM::NPC>()->mBase->mClass;
                const auto& history = playerState(world().getPlayer()).getCharacterGenerationState();
                const auto* preferred = classes.search(current);
                if ((!preferred || !(preferred->mData.mFlags & 1)) && history && !history->mRecommendedClass.isNull())
                    preferred = world().getStore().search<ESM4::Class>(history->mRecommendedClass);
                if (mCustom)
                    preferred = &mPreview;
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
            Classes& list() { return static_cast<Classes&>(*mPanel); }
            void setPtr(const MWWorld::Ptr&) override { list().begin(); }
        };

        class CustomClassWindow final : public ModeWindow
        {
            int mStep = 0;
            ClassDraft mDraft;
            std::vector<CharacterSkill> mSkills;
            std::unique_ptr<NameDialog> mName;

            static Classes* parent()
            {
                const auto windows = Environment::get().getWindowManager();
                for (auto mode : { GM_ClassPick, GM_ClassGenerate, GM_Class })
                    if (windows->containsMode(mode))
                        for (auto* window : windows->getGuiModeWindows(mode))
                            if (auto* page = dynamic_cast<ClassWindow*>(window))
                                return &page->list();
                return nullptr;
            }

            std::unique_ptr<Panel> makePanel() override
            {
                return std::make_unique<Choices>(*mMainWidget, mMenus,
                    [this] { advance(); }, [this] { previous(); });
            }

            Choices& choices() { return static_cast<Choices&>(*mPanel); }

            void showStep()
            {
                auto& view = mPanel->view();
                auto& selection = mDraft.mSelections[mStep];
                const auto& store = world().getStore();
                std::vector<CharacterField> options;
                if (mStep == 0)
                {
                    constexpr std::array descriptions{ "sCombatDescription", "sMagicDescription", "sStealthDescription" };
                    for (std::size_t i = 0; i < sSpecialization.size(); ++i)
                        options.push_back({ view.string(sSpecialization[i]), textSetting(store, descriptions[i]),
                            specializationIcon(i) });
                    choices().configure(ChoiceType::Specialization, std::move(options),
                        textSetting(store, "sSpecialization"), selection);
                }
                else if (mStep == 1)
                {
                    for (const auto name : sAttributeNames)
                    {
                        const auto id = std::string(name);
                        options.push_back({ view.string("_" + id), textSetting(store, "sAttributeDesc" + id),
                            "menus/level_up/attributes_icons/attributes_icon_large_" + id + ".dds" });
                    }
                    choices().configure(ChoiceType::Attributes, std::move(options),
                        textSetting(store, "sFavoredAttributes"), selection, 2);
                }
                else
                {
                    for (const auto& skill : mSkills)
                        options.push_back(skill);
                    choices().configure(ChoiceType::Skills, std::move(options), textSetting(store, "sMajorSkills"),
                        selection, 7);
                }
            }

            void previous()
            {
                mDraft.mSelections[mStep] = choices().checked();
                if (mStep == 0)
                {
                    if (auto* list = parent())
                        list->mDraft = mDraft;
                    return Environment::get().getWindowManager()->popGuiMode();
                }
                --mStep;
                showStep();
            }

            void advance()
            {
                mDraft.mSelections[mStep] = choices().checked();
                if (mStep < 2)
                {
                    ++mStep;
                    showStep();
                    return;
                }
                if (!mName)
                    mName = std::make_unique<NameDialog>(mMenus);
                const RecordLabels words{ world().getStore() };
                const auto& view = mPanel->view();
                auto prompt = view.string("_name");
                const auto enter = words.hint(0x5258f, "enter");
                const auto name = words.book(0x1fb53, "a name");
                const auto forYour = words.hint(0xcad04, "for your");
                const auto custom = recordWord(view.string("_selectclass"), "custom class");
                if (!enter.empty() && !name.empty() && !forYour.empty() && !custom.empty())
                    prompt = enter + " " + Misc::StringUtils::lowerCase(name + " " + forYour + " " + custom) + ":";
                if (mDraft.mName.empty())
                    mDraft.mName = words.book(0x6a7fe, "Adventurer");
                mPanel->close();
                mName->show(std::move(prompt), mDraft.mName,
                    [this](std::string value) { finish(std::move(value)); }, [this] { mPanel->open(); });
            }

            void finish(std::string name)
            {
                mDraft.mName = std::move(name);
                const auto& view = mPanel->view();
                const auto prompt = view.string("_create") + " " + mDraft.mName + " "
                    + Misc::StringUtils::lowerCase(view.string("_class")) + "?";
                const bool create = confirmCharacter(prompt, true);
                auto* list = parent();
                if (list)
                    list->mDraft = mDraft;
                const auto windows = Environment::get().getWindowManager();
                if (!create)
                    return windows->popGuiMode();
                const auto& selections = mDraft.mSelections;
                ESM::Class cls;
                cls.blank();
                cls.mData.mIsPlayable = 1;
                cls.mName = mDraft.mName;
                cls.mData.mSpecialization = selections[0].at(0);
                for (std::size_t i = 0; i < cls.mData.mAttribute.size(); ++i)
                    cls.mData.mAttribute[i] = ESM::Attribute::indexToRefId(selections[1].at(i));
                const auto& ids = MWWorld::oblivionSkillIds();
                MWWorld::visitOblivionMajors(cls.mData.mSkills, [&](std::size_t i, ESM::RefId& id) {
                    const auto& skill = mSkills.at(selections[2].at(i));
                    id = ids.at(ESM4::AV::skillIndex(skill.mId));
                });
                // Keep the draft local until the class list itself is
                // accepted. Scripted standalone editors have no parent.
                if (!list)
                    Environment::get().getMechanicsManager()->setPlayerClass(cls);
                windows->popGuiMode();
                // The mode change restores keyboard focus to the old row.
                // Select the newly inserted class only once that has run.
                if (list)
                    list->preview(std::move(cls));
            }

        public:
            using ModeWindow::ModeWindow;

            void setPtr(const MWWorld::Ptr&) override
            {
                mStep = 0;
                mSkills = characterSkills(world());
                std::ranges::sort(mSkills, [](const CharacterSkill& a, const CharacterSkill& b) {
                    return Misc::StringUtils::ciLess(a.mName, b.mName);
                });
                const auto* list = parent();
                mDraft = list ? list->draft(mSkills) : ClassDraft{};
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
