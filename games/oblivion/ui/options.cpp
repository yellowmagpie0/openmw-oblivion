#include "options.hpp"
#include "paneldialog.hpp"
#include "preferences.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/inputmanager.hpp>
#include <apps/openmw/mwbase/statemanager.hpp>
#include <components/settings/values.hpp>
#include <components/vfs/manager.hpp>

#include <algorithm>
#include <array>

namespace Oblivion::Ui
{
    namespace
    {
        using namespace MWGui;

        class OptionsIndex final : public OptionPanel
        {
            bool mShowContent;

        public:
            OptionsIndex(MyGUI::Widget& parent, MenuFactory menus, std::function<void(OptionsPage)> select, bool content)
                : OptionPanel(parent, menus, "menus/options/options_menu.xml")
                , mShowContent(content)
            {
                const auto state = MWBase::Environment::get().getStateManager()->getState();
                mView->set("optionsmenu", "user0", state == MWBase::StateManager::State_Running ? 2 : 1);
                command("options_return_button", [select] { select(OptionsPage::Index); });
                command("options_gameplay_button", [select] { select(OptionsPage::Gameplay); });
                command("options_video_button", [select] { select(OptionsPage::Video); });
                command("options_audio_button", [select] { select(OptionsPage::Audio); });
                command("options_controls_button", [select] { select(OptionsPage::Controls); });
                if (mShowContent)
                {
                    // On PC this is a local catalogue. There is no marketplace.
                    auto label = mView->string("_downloaded_content");
                    if (label.ends_with(':'))
                        label.pop_back();
                    mView->set("options_downloads_button", "visible", 2);
                    mView->set("options_downloads_button", "string", label);
                    mView->set("options_background", "user0", 430);
                    mView->set("options_background", "user1", state == MWBase::StateManager::State_Running ? 460 : 420);
                    command("options_downloads_button", [select] { select(OptionsPage::Content); });
                }
                mSelected = 1;
            }

            void redraw() override
            {
                mView->reset("optionsmenu", "_top_button_y");
                OptionPanel::redraw();
                if (!mShowContent)
                    return;
                // The XML reserves five rows on PC. Center all six using its measured row height.
                mView->set("optionsmenu", "_top_button_y",
                    mView->number("optionsmenu", "_top_button_y") - mView->number("optionsmenu", "_button_rect_height") / 2);
                Panel::redraw();
            }

            bool controller(int button) override
            {
                return button != SDL_CONTROLLER_BUTTON_Y && OptionPanel::controller(button);
            }
        };

        class GameplayPage final : public OptionPanel
        {
        public:
            GameplayPage(MyGUI::Widget& parent, MenuFactory menus, Command back)
                : OptionPanel(parent, menus, "menus/options/gameplay_menu.xml")
            {
                sizeRowLabel("gameplay_difficulty_label");
                auto& difficulty = Settings::game().mDifficulty;
                slider("gameplay_difficulty_slider", 200,
                    [&difficulty] { return std::clamp(difficulty.get(), -100, 100) + 100; },
                    [&difficulty](int value) { difficulty.set(value - 100); }, [&difficulty] { difficulty.reset(); });
                toggle("gameplay_general_subtitles_button", Settings::gui().mSubtitles);
                const auto subtitles = [](bool value) {
                    Settings::Manager::setBool("dialogue subtitles", "Oblivion", value);
                };
                toggle("gameplay_dialogue_subtitles_button", dialogueSubtitles, subtitles,
                    [subtitles] { subtitles(true); });
                toggle("gameplay_crosshair_button", Settings::hud().mCrosshair);
                for (const auto& [name, type] : std::array{
                         std::pair{ "gameplay_rest_save_button", SaveEvent::Sleep },
                         std::pair{ "gameplay_wait_save_button", SaveEvent::Wait },
                         std::pair{ "gameplay_travel_save_button", SaveEvent::Travel } })
                {
                    const auto set = [event = type](bool value) {
                        Settings::Manager::setBool(savePreference(event), "Oblivion", value);
                    };
                    toggle(name, [event = type] { return autosaveEnabled(event); }, set,
                        [set] { set(Settings::saves().mAutosave.get()); });
                }
                footer("gameplay", std::move(back));
            }
        };

        class AudioPage final : public OptionPanel
        {
        public:
            AudioPage(MyGUI::Widget& parent, MenuFactory menus, Command back)
                : OptionPanel(parent, menus, "menus/options/audio_menu.xml")
            {
                sizeRowLabel("audio_master_label");
                auto& sound = Settings::sound();
                range("audio_master_slider", sound.mMasterVolume, 0, 1);
                range("audio_voice_slider", sound.mVoiceVolume, 0, 1);
                range("audio_effect_slider", sound.mSfxVolume, 0, 1);
                range("audio_foot_slider", sound.mFootstepsVolume, 0, 1);
                range("audio_music_slider", sound.mMusicVolume, 0, 1);
                footer("audio", std::move(back));
            }
        };

        class OptionsDialog final : public PanelDialog
        {
            MenuFactory mMenus;
            std::vector<std::string> mPlugins;
            OptionsPage mCurrent = OptionsPage::Index;
            std::map<OptionsPage, std::unique_ptr<Panel>> mHidden;

            void select(OptionsPage page)
            {
                if (page == OptionsPage::Controls
                    && MWBase::Environment::get().getInputManager()->joystickLastUsed()
                    && mMenus.mVfs->exists(VFS::Path::NormalizedView("menus/options/xcontrols_menu.xml")))
                    page = OptionsPage::Controller;
                if (mCurrent == page)
                {
                    if (page == OptionsPage::Index)
                        setVisible(false);
                    return;
                }
                auto& next = mHidden[page];
                if (!next)
                {
                    const auto back = [this] { select(OptionsPage::Index); };
                    switch (page)
                    {
                        case OptionsPage::Gameplay:
                            next = std::make_unique<GameplayPage>(*mMainWidget, mMenus, back);
                            break;
                        case OptionsPage::Audio:
                            next = std::make_unique<AudioPage>(*mMainWidget, mMenus, back);
                            break;
                        case OptionsPage::Video: next = createVideoOptions(*mMainWidget, mMenus, back); break;
                        case OptionsPage::Controls:
                        case OptionsPage::Controller:
                            next = createControlOptions(*mMainWidget, mMenus, *this, page == OptionsPage::Controller, back);
                            break;
                        case OptionsPage::Content:
                            next = createContentOptions(*mMainWidget, mMenus, back, mPlugins);
                            break;
                        case OptionsPage::Index: break;
                    }
                }
                if (!next)
                    return;
                mPanel->close();
                mHidden[mCurrent] = std::move(mPanel);
                mPanel = std::move(next);
                mCurrent = page;
                mPanel->open();
            }

        public:
            explicit OptionsDialog(MenuFactory menus)
                : mMenus(menus)
                , mPlugins(installedContent(*menus.mVfs))
            {
                mPanel = std::make_unique<OptionsIndex>(*mMainWidget, menus,
                    [this](OptionsPage page) { select(page); }, !mPlugins.empty());
            }

            bool exit() override
            {
                if (mCurrent == OptionsPage::Index)
                    return true;
                if (!mPanel->key(MyGUI::KeyCode::Backspace, false))
                    select(OptionsPage::Index);
                return false;
            }
        };
    }

    std::unique_ptr<MWGui::GameDialog> createOptions(MWGui::MenuFactory menus)
    {
        return std::make_unique<OptionsDialog>(menus);
    }
}
