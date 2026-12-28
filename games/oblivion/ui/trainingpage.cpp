#include "characterdata.hpp"
#include "dialogue.hpp"
#include "modewindow.hpp"
#include "service.hpp"

#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwgui/referenceinterface.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <games/oblivion/world/oblivionskilltraining.hpp>

#include <SDL_gamecontroller.h>

#include <algorithm>

namespace Oblivion::Ui
{
    namespace
    {
        using namespace MWGui;
        using MWBase::Environment;

        class Lessons final : public Panel, public ReferenceInterface
        {
            std::optional<ESM4::TrainingOffer> mOffer;
            bool mExit = false;

            static MWWorld::World& world()
            {
                return dynamic_cast<MWWorld::World&>(*Environment::get().getWorld());
            }

            void focus(bool exit)
            {
                mExit = exit || !mOffer || !mOffer->available();
                setFocus(mExit ? "train_button_exit" : "train_button_train");
            }

            void refresh()
            {
                mOffer = MWWorld::trainingOffer(world(), mPtr);
                if (!mOffer)
                    return onReferenceUnavailable();
                const auto& offer = *mOffer;
                const auto skills = characterSkills(world());
                const auto skill = std::ranges::find(skills, offer.mSkill, &CharacterSkill::mId);
                if (skill == skills.end())
                    return onReferenceUnavailable();
                mView->set("skill_name_text", "string", skill->mName);
                mView->set("skill_picture", "filename", skill->mIcon);
                mView->set("skill_text", "string", skill->mDescription);
                const auto& store = world().getStore();
                const auto ranks = RecordLabels{ store }.skillRanks();
                const auto rank = [&](std::string_view tile, std::string_view label, int number) {
                    mView->set(tile, "string", std::format("{} {}", mView->string(label), serviceRank(ranks, number)));
                };
                rank("trainer_level_text", "_trainerskill", offer.mMaximum);
                rank("player_level_text", "_playerskill", offer.mBase);
                mView->set("cost_text", "string", std::format("{} {}", mView->string("_cost"), offer.price()));
                mView->set("times_trained_text", "string", std::format("{} {}/{}",
                    mView->string("_timestrained"), offer.mLessons, ESM4::LessonsPerLevel));
                const auto your = recordWord(textSetting(store, "sMajorSkills"), "Your");
                const auto gold = currencyName(store);
                mView->set("trainingmenu", "user0", your.empty() || gold.empty() ? currency(store, offer.mGold)
                    : std::format("{} {}: {}", your, gold, offer.mGold));
                mView->set("train_button_train", "user1", offer.available() ? 2 : 1);
                // Insufficient gold leaves a disabled button. A lesson or
                // skill limit replaces it with the master's explanation.
                const bool full = offer.mLessons >= ESM4::LessonsPerLevel;
                const bool limited = full || offer.mBase >= offer.mMaximum;
                mView->set("train_button_train", "visible", limited ? 1 : 2);
                mView->set("skill_warning_text", "visible", limited ? 2 : 1);
                if (limited)
                {
                    const auto message = textSetting(store, full ? "sCanNotTrainAnymore" : "sCanNotTrainHigher");
                    mView->set("skill_warning_text", "string", message.empty() ? mView->string("_warning") : message);
                }
                redraw();
                focus(false);
            }

            void train()
            {
                if (!mOffer || !mOffer->available())
                    return;
                if (!MWWorld::buyTraining(world(), mPtr, *mOffer))
                {
                    refresh();
                    return;
                }
                playMenuResponse(mPtr, "Training");
                onReferenceUnavailable();
            }

            void onReferenceUnavailable() override
            {
                Environment::get().getWindowManager()->removeGuiMode(GM_Training);
            }

        public:
            Lessons(MyGUI::Widget& parent, MenuFactory menus)
                : Panel(parent, menus, "menus/training_menu.xml")
            {
                bind("train_button_train", [this] { train(); }, [this] { mExit = false; });
                bind("train_button_exit", [this] { onReferenceUnavailable(); }, [this] { mExit = true; });
            }

            void prepare(const MWWorld::Ptr& actor)
            {
                mPtr = actor;
                refresh();
            }

            MyGUI::Widget* initialFocus() const
            {
                return mOffer ? mView->button(mExit ? "train_button_exit" : "train_button_train") : nullptr;
            }

            void update(float) override { checkReferenceAvailable(); }

            void clear() override
            {
                mOffer.reset();
                resetReference();
            }

            void close() override
            {
                Panel::close();
                if (!Environment::get().getWindowManager()->containsMode(GM_Training))
                    clear();
            }

            bool key(MyGUI::KeyCode code, bool repeat) override
            {
                using Key = MyGUI::KeyCode;
                if (code == Key::ArrowLeft || code == Key::ArrowRight || code == Key::Tab)
                    focus(!mExit);
                else if (code == Key::Return || code == Key::Space || code == Key::NumpadEnter)
                {
                    if (!repeat)
                    {
                        if (mExit)
                            onReferenceUnavailable();
                        else
                            train();
                    }
                }
                else
                    return false;
                return true;
            }

            bool controller(int button) override
            {
                switch (button)
                {
                    case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
                    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: focus(!mExit); return true;
                    case SDL_CONTROLLER_BUTTON_A: return key(MyGUI::KeyCode::Return, false);
                    default: return false;
                }
            }
        };

        class TrainingWindow final : public ModeWindow
        {
            std::unique_ptr<Panel> makePanel() override
            {
                return std::make_unique<Lessons>(*mMainWidget, mMenus);
            }

        public:
            using ModeWindow::ModeWindow;
            void setPtr(const MWWorld::Ptr& actor) override { static_cast<Lessons&>(*mPanel).prepare(actor); }
            MyGUI::Widget* getDefaultKeyFocus() override
            {
                return mPanel ? static_cast<Lessons&>(*mPanel).initialFocus() : nullptr;
            }
            std::string_view getWindowIdForLua() const override { return "Training"; }
        };
    }

    std::unique_ptr<MWGui::GameWindow> createTrainingWindow(MWGui::MenuFactory menus)
    {
        return std::make_unique<TrainingWindow>(menus);
    }
}
