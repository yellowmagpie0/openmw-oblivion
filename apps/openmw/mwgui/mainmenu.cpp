#include "mainmenu.hpp"
#include "menuassets.hpp"

#include <MyGUI_Gui.h>
#include <MyGUI_InputManager.h>
#include <MyGUI_Button.h>
#include <MyGUI_RenderManager.h>
#include <MyGUI_TextBox.h>

#include <components/misc/frameratelimiter.hpp>
#include <components/settings/values.hpp>
#include <components/vfs/manager.hpp>
#include <components/vfs/pathutil.hpp>
#include <components/widgets/imagebutton.hpp>

#include "../mwbase/environment.hpp"
#include "../mwbase/statemanager.hpp"
#include "../mwbase/windowmanager.hpp"
#include "../mwbase/world.hpp"

#include "../mwmechanics/creaturestats.hpp"
#include "../mwworld/class.hpp"

#include "../mwstate/character.hpp"
#include "../mwstate/statemanagerimp.hpp"

#include "backgroundimage.hpp"
#include "confirmationdialog.hpp"
#include "savegamedialog.hpp"
#include "settingswindow.hpp"
#include "videowidget.hpp"

namespace MWGui
{
    bool MainMenu::canResumeGame(bool gameMenu)
    {
        auto& environment = MWBase::Environment::get();
        if (environment.getStateManager()->getState() != MWBase::StateManager::State_Running)
            return false;
        if (!gameMenu)
            return true;
        // A lethal scripted item may leave its message and inventory open
        // before gameplay can advance to State_Ended.
        const auto player = environment.getWorld()->getPlayerPtr();
        return !player.isEmpty() && !player.getClass().getCreatureStats(player).isDead();
    }

    void MenuVideo::run()
    {
        Misc::FrameRateLimiter frameRateLimiter
            = Misc::makeFrameRateLimiter(MWBase::Environment::get().getFrameRateLimit());
        const MWBase::WindowManager& windowManager = *MWBase::Environment::get().getWindowManager();
        bool paused = false;
        while (mRunning)
        {
            if (mRestart)
            {
                frameRateLimiter.limit();
                continue;
            }
            if (windowManager.isWindowVisible())
            {
                if (paused)
                {
                    mVideo->resume();
                    paused = false;
                }
                // Replacing the texture touches MyGUI widgets. Leave this
                // to the UI thread, also when a resize coincides with EOF.
                if (!mVideo->update())
                    mRestart = true;
            }
            else if (!paused)
            {
                paused = true;
                mVideo->pause();
            }
            frameRateLimiter.limit();
        }
    }

    MenuVideo::MenuVideo(const VFS::Manager* vfs, VFS::Path::Normalized video)
        : mVideoPath(std::move(video))
        , mRunning(true)
    {
        // Use black background to correct aspect ratio
        mVideoBackground = MyGUI::Gui::getInstance().createWidgetReal<MyGUI::ImageBox>(
            "ImageBox", 0, 0, 1, 1, MyGUI::Align::Default, "MainMenuBackground");
        mVideoBackground->setImageTexture("black");

        mVideo = mVideoBackground->createWidget<VideoWidget>(
            "ImageBox", 0, 0, 1, 1, MyGUI::Align::Stretch, "MainMenuBackground");
        mVideo->setVFS(vfs);

        mVideo->playVideo(mVideoPath.value());
        mThread = std::thread([this] { run(); });
    }

    void MenuVideo::resize(int screenWidth, int screenHeight, bool fillMap)
    {
        const bool stretch = Settings::gui().mStretchMenuBackground;
        mVideoBackground->setSize(screenWidth, screenHeight);
        // The title buttons sit just inside the decorative borders of
        // the map movie. Keep both borders aligned with the viewport.
        const int height = mVideo->getVideoHeight();
        if (fillMap && !stretch && height > 0)
        {
            const int width = std::max(screenWidth, mVideo->getVideoWidth() * screenHeight / height);
            mVideo->setCoord((screenWidth - width) / 2, 0, width, screenHeight);
        }
        else
            mVideo->autoResize(stretch);
        mVideo->setVisible(true);
    }

    void MenuVideo::commitFrame()
    {
        if (mRestart)
        {
            mVideo->playVideo(mVideoPath.value());
            mRestart = false;
        }
        mVideo->commitFrame();
    }

    MenuVideo::~MenuVideo()
    {
        mRunning = false;
        mThread.join();
        try
        {
            MyGUI::Gui::getInstance().destroyWidget(mVideoBackground);
        }
        catch (const MyGUI::Exception& e)
        {
            Log(Debug::Error) << "Error in the destructor: " << e.what();
        }
    }

    MainMenu::MainMenu(int w, int h, const VFS::Manager* vfs, const std::string& versionDescription,
        const MenuAssets* assets)
        : WindowBase("openmw_mainmenu.layout")
        , mWidth(w)
        , mHeight(h)
        , mVFS(vfs)
        , mButtonBox(nullptr)
        , mBackground(nullptr)
    {
        getWidget(mVersionText, "VersionText");
        mVersionText->setCaption(versionDescription);

        constexpr VFS::Path::NormalizedView menuBackgroundVideo("video/menu_background.bik");
        mUseTextButtons = assets != nullptr;
        if (assets && assets->mCreateView)
        {
            mCreateDialog = assets->mCreateDialog;
            mMenus = { assets->mCreateView, vfs };
            mTitle = assets->mCreateView(*mMainWidget, *vfs, "menus/options/main_menu.xml");
            mPause = assets->mCreateView(*mMainWidget, *vfs, "menus/options/pause_menu.xml");
            if (!mTitle || !mPause)
            {
                mTitle.reset();
                mPause.reset();
            }
        }
        if (assets && mVFS->exists(assets->mAlternateVideo))
            mVideoPath = assets->mAlternateVideo;
        else if (mVFS->exists(menuBackgroundVideo))
            mVideoPath = menuBackgroundVideo;

        mDisableGamepadCursor = mTitle || Settings::gui().mControllerMenus;

        updateMenu();
    }

    void MainMenu::onResChange(int w, int h)
    {
        mWidth = w;
        mHeight = h;

        updateMenu();
        if (mVideo)
            mVideo->resize(w, h, mTitle != nullptr);
        if (mGameDialog && mGameDialog->isVisible())
            mGameDialog->onResChange(w, h);
    }

    void MainMenu::setVisible(bool visible)
    {
        if (visible)
            updateMenu();

        const auto state = MWBase::Environment::get().getStateManager()->getState();
        const bool isMainMenu = MWBase::Environment::get().getWindowManager()->containsMode(MWGui::GM_MainMenu)
            && state == MWBase::StateManager::State_NoGame;

        showBackground(isMainMenu);

        if (visible)
        {
            if (isMainMenu)
            {
                if (mTitle && mButtons["continue"]->getVisible())
                    MWBase::Environment::get().getWindowManager()->setKeyFocusWidget(mButtons["continue"]);
                else if (!mTitle && mButtons["loadgame"]->getVisible())
                    MWBase::Environment::get().getWindowManager()->setKeyFocusWidget(mButtons["loadgame"]);
                else
                    MWBase::Environment::get().getWindowManager()->setKeyFocusWidget(mButtons["newgame"]);
            }
            else if (mPause && mButtons.contains("return") && !mButtons["return"]->getEnabled())
            {
                const auto action = mButtons["loadgame"]->getEnabled() ? "loadgame" : "options";
                MWBase::Environment::get().getWindowManager()->setKeyFocusWidget(mButtons[action]);
            }
            else
                MWBase::Environment::get().getWindowManager()->setKeyFocusWidget(mButtons["return"]);
        }

        Layout::setVisible(visible);
    }

    namespace
    {
        std::pair<const MWState::Character*, const MWState::Slot*> latestSave(MWBase::StateManager& state)
        {
            const MWState::Character* owner = nullptr;
            const MWState::Slot* latest = nullptr;
            for (auto it = state.characterBegin(); it != state.characterEnd(); ++it)
                if (it->begin() != it->end() && (!latest || it->begin()->mTimeStamp > latest->mTimeStamp))
                {
                    latest = &*it->begin();
                    owner = &*it;
                }
            return { owner, latest };
        }
    }

    void MainMenu::onContinueConfirmed()
    {
        auto state = MWBase::Environment::get().getStateManager();
        const auto [owner, slot] = latestSave(*state);
        if (slot)
            state->requestLoad(owner, slot->mPath);
    }

    void MainMenu::onNewGameConfirmed()
    {
        if (mTitle)
        {
            MWBase::Environment::get().getStateManager()->requestNewGame();
            return;
        }
        MWBase::Environment::get().getWindowManager()->removeGuiMode(MWGui::GM_MainMenu);
        MWBase::Environment::get().getStateManager()->newGame();
    }

    void MainMenu::onExitConfirmed()
    {
        MWBase::Environment::get().getStateManager()->requestQuit();
    }

    void MainMenu::onButtonClicked(MyGUI::Widget* sender)
    {
        if (mPause && !sender->getEnabled())
            return;
        MWBase::WindowManager* winMgr = MWBase::Environment::get().getWindowManager();

        const std::string& name = *sender->getUserData<std::string>();
        winMgr->playSound(ESM::RefId::stringRefId("Menu Click"));
        const auto label = [winMgr](std::string_view id, std::string_view fallback = {}) {
            return std::string(winMgr->getGameSettingString(id, fallback));
        };
        if (name == "continue")
        {
            const auto* latest = latestSave(*MWBase::Environment::get().getStateManager()).second;
            if (!latest)
                return;
            auto* dialog = winMgr->getConfirmationDialog();
            dialog->askForConfirmation(label("Interface:ContinueQuestion", mTitle->string("_continue") + "?"),
                label("sYes"), label("sNo"));
            dialog->eventOkClicked.clear();
            dialog->eventOkClicked += MyGUI::newDelegate(this, &MainMenu::onContinueConfirmed);
            dialog->eventCancelClicked.clear();
        }
        else if (name == "return")
        {
            if (canResumeGame(mPause != nullptr))
                winMgr->removeGuiMode(GM_MainMenu);
        }
        else if (name == "credits")
        {
            if (showDialog(DialogId::Credits))
                return;
            if (mMenus)
            {
                if (mVFS->exists(VFS::Path::NormalizedView("video/creditsmenu.bik")))
                    winMgr->playVideo("CreditsMenu.bik", true);
            }
            else
                winMgr->playVideo("mw_credits.bik", true);
        }
        else if (name == "exitgame")
        {
            MWBase::StateManager* state = MWBase::Environment::get().getStateManager();
            if (mPause && state->getState() != MWBase::StateManager::State_NoGame)
            {
                if (auto* session = dynamic_cast<MWState::StateManager*>(state))
                {
                    const auto prompt = mPause->string("_quit") + "?";
                    session->askLeaveGame(winMgr->getGameSettingString("sReturnToMainMenu", prompt),
                        label("Interface:MainMenu", mPause->string("_return")),
                        label("Interface:ExitGame", mPause->string("_exit")));
                    return;
                }
            }
            if (!mTitle && state->getState() == MWBase::StateManager::State_NoGame)
                onExitConfirmed();
            else
            {
                ConfirmationDialog* dialog = winMgr->getConfirmationDialog();
                if (mTitle)
                    dialog->askForConfirmation(label("Interface:ExitQuestion", mTitle->string("_exit") + "?"),
                        label("Interface:ExitGame", mTitle->string("_exit")), mTitle->string("_cancel"));
                else
                    dialog->askForConfirmation("#{OMWEngine:QuitGameConfirmation}");
                dialog->eventOkClicked.clear();
                dialog->eventOkClicked += MyGUI::newDelegate(this, &MainMenu::onExitConfirmed);
                dialog->eventCancelClicked.clear();
            }
        }
        else if (name == "newgame")
        {
            if (!mTitle && MWBase::Environment::get().getStateManager()->getState() == MWBase::StateManager::State_NoGame)
                onNewGameConfirmed();
            else
            {
                ConfirmationDialog* dialog = winMgr->getConfirmationDialog();
                if (mTitle)
                    dialog->askForConfirmation(label("Interface:StartQuestion", mTitle->string("_new") + "?"),
                        label("sYes"), label("sNo"));
                else
                    dialog->askForConfirmation("#{OMWEngine:NewGameConfirmation}");
                dialog->eventOkClicked.clear();
                dialog->eventOkClicked += MyGUI::newDelegate(this, &MainMenu::onNewGameConfirmed);
                dialog->eventCancelClicked.clear();
            }
        }
        else if (name == "loadgame" || name == "savegame")
            showSaveGameDialog(name == "loadgame");

        if (name == "options" && showDialog(DialogId::Options))
            return;
        if (winMgr->isSettingsWindowVisible() || name == "options")
        {
            winMgr->toggleSettingsWindow();
        }
    }

    bool MainMenu::showDialog(DialogId id, bool keepSceneColour)
    {
        if (!mCreateDialog || !mTitle || !mPause)
            return false;
        if (mGameDialog && mGameDialog->isVisible())
            return true;
        mGameDialog = mCreateDialog(mMenus, id);
        if (!mGameDialog)
            return false;
        mGameDialog->mKeepSceneColour = keepSceneColour;
        mOpenDialog = id;
        updateMenu();
        mGameDialog->mClosed = [this, id] {
            mOpenDialog.reset();
            if (id == DialogId::Options && mSaveSettings)
                mSaveSettings();
            if (isVisible())
                setVisible(true);
        };
        mGameDialog->setVisible(true);
        return true;
    }

    void MainMenu::showSaveGameDialog(bool load, bool afterDeath)
    {
        // The automatic Load page opens directly over the death scene.
        // Reopening the list from Pause retains that menu's tint.
        if (showDialog(load ? DialogId::Load : DialogId::Save, afterDeath))
            return;
        if (!mSaveGameDialog)
            mSaveGameDialog = std::make_unique<SaveGameDialog>();
        mSaveGameDialog->setLoadOrSave(load);
        mSaveGameDialog->setVisible(true);
    }

    bool MainMenu::onControllerButtonEvent(const SDL_ControllerButtonEvent& arg)
    {
        if (arg.button == SDL_CONTROLLER_BUTTON_A)
        {
            MWBase::Environment::get().getWindowManager()->injectKeyPress(MyGUI::KeyCode::Space, 0, false);
        }
        else if (arg.button == SDL_CONTROLLER_BUTTON_B || arg.button == SDL_CONTROLLER_BUTTON_START)
        {
            if (mButtons.contains("return") && mButtons["return"]->getVisible())
                onButtonClicked(mButtons["return"]);
            else
                MWBase::Environment::get().getWindowManager()->injectKeyPress(MyGUI::KeyCode::Escape, 0, false);
        }
        else if (arg.button == SDL_CONTROLLER_BUTTON_DPAD_UP
            || (mTitle && arg.button == SDL_CONTROLLER_BUTTON_DPAD_LEFT))
        {
            MyGUI::InputManager::getInstance().injectKeyPress(MyGUI::KeyCode::LeftShift);
            MWBase::Environment::get().getWindowManager()->injectKeyPress(MyGUI::KeyCode::Tab, 0, false);
            MyGUI::InputManager::getInstance().injectKeyRelease(MyGUI::KeyCode::LeftShift);
        }
        else if (arg.button == SDL_CONTROLLER_BUTTON_DPAD_DOWN
            || (mTitle && arg.button == SDL_CONTROLLER_BUTTON_DPAD_RIGHT))
        {
            MWBase::Environment::get().getWindowManager()->injectKeyPress(MyGUI::KeyCode::Tab, 0, false);
        }
        return true;
    }

    void MainMenu::showBackground(bool show)
    {
        if (mVideo && !show)
        {
            mVideo.reset();
        }
        if (mBackground && !show)
        {
            MyGUI::Gui::getInstance().destroyWidget(mBackground);
            mBackground = nullptr;
        }

        if (!show)
            return;

        const bool stretch = Settings::gui().mStretchMenuBackground;

        if (!mVideoPath.value().empty())
        {
            if (!mVideo)
            {
                mVideo.emplace(mVFS, VFS::Path::Normalized(mVideoPath));
            }

            const auto& viewSize = MyGUI::RenderManager::getInstance().getViewSize();
            int screenWidth = viewSize.width;
            int screenHeight = viewSize.height;
            mVideo->resize(screenWidth, screenHeight, mTitle != nullptr);
        }
        else
        {
            if (!mBackground)
            {
                mBackground = MyGUI::Gui::getInstance().createWidgetReal<BackgroundImage>(
                    "ImageBox", 0, 0, 1, 1, MyGUI::Align::Stretch, "MainMenuBackground");
                mBackground->setBackgroundImage(mUseTextButtons ? "textures/menus/loading/loading_background.dds"
                                                                  : "textures/menu_morrowind.dds", true, stretch);
            }
            mBackground->setVisible(true);
        }
    }

    void MainMenu::onFrame(float dt)
    {
        if (mTitle && mVideo && mLogoTime < 3)
        {
            mLogoTime = std::min(3.f, mLogoTime + dt);
            mTitle->set("mainmenu", "user3", 255 * (1 - mLogoTime / 3));
            mTitle->render(mWidth, mHeight);
        }
        if (mVideo)
            mVideo->commitFrame();
    }

    bool MainMenu::exit()
    {
        if (MWBase::Environment::get().getWindowManager()->isSettingsWindowVisible())
        {
            MWBase::Environment::get().getWindowManager()->toggleSettingsWindow();
            return false;
        }

        return canResumeGame(mPause != nullptr);
    }

    void MainMenu::updateGameMenu(bool title, bool canReturn, bool canSave, bool canLoad)
    {
        mVersionText->setVisible(false);
        // The title's Options panels cover only part of the logo and
        // button row. The modal owns input even where the title shows.
        mTitle->setVisible(title && (!mOpenDialog || mOpenDialog == DialogId::Options));
        mPause->setVisible(!title && !mOpenDialog);
        auto& view = title ? *mTitle : *mPause;
        mButtons.clear();
        const auto bind = [&](std::string_view tile, const std::string& action) {
            if (auto* button = view.button(tile))
            {
                if (!button->getUserData<std::string>(false))
                {
                    button->setUserData(action);
                    button->eventMouseButtonClick += MyGUI::newDelegate(this, &MainMenu::onButtonClicked);
                }
                mButtons[action] = button;
            }
        };
        if (title)
        {
            view.set("version", "visible", 1);
            view.set("main_continue", "visible", canLoad ? 2 : 1);
            // The title always offers the Load page. Only Continue needs a save.
            bind("main_continue", "continue");
            bind("main_new", "newgame");
            bind("main_load", "loadgame");
            bind("main_options", "options");
            bind("main_credits", "credits");
            bind("main_exit", "exitgame");
        }
        else
        {
            view.set("pause_return_button", "user1", canReturn ? 2 : 1);
            view.set("pause_save_button", "user1", canSave ? 2 : 1);
            view.set("pause_load_button", "user1", canLoad ? 2 : 1);
            bind("pause_return_button", "return");
            bind("pause_save_button", "savegame");
            bind("pause_load_button", "loadgame");
            bind("pause_options_button", "options");
            bind("pause_quit_button", "exitgame");
        }
        view.render(mWidth, mHeight);
    }

    void MainMenu::updateMenu()
    {
        setCoord(0, 0, mWidth, mHeight);

        if (!mButtonBox)
            mButtonBox
                = mMainWidget->createWidget<MyGUI::Widget>({}, MyGUI::IntCoord(0, 0, 0, 0), MyGUI::Align::Default);

        int curH = 0;

        auto stateManager = MWBase::Environment::get().getStateManager();
        const auto state = stateManager->getState();

        mVersionText->setVisible(state == MWBase::StateManager::State_NoGame);

        std::vector<std::string> buttons;

        if (state == MWBase::StateManager::State_Running)
            buttons.emplace_back("return");

        buttons.emplace_back("newgame");

        if (state == MWBase::StateManager::State_Running
            && stateManager->canQuickSave(*MWBase::Environment::get().getWorld())
            && MWBase::Environment::get().getWindowManager()->isSavingAllowed())
            buttons.emplace_back("savegame");

        if (MWBase::Environment::get().getStateManager()->characterBegin()
            != MWBase::Environment::get().getStateManager()->characterEnd())
            buttons.emplace_back("loadgame");

        buttons.emplace_back("options");

        if (state == MWBase::StateManager::State_NoGame)
            buttons.emplace_back("credits");

        buttons.emplace_back("exitgame");

        if (mTitle)
        {
            const bool resume = canResumeGame(true);
            updateGameMenu(state == MWBase::StateManager::State_NoGame, resume,
                resume && std::ranges::find(buttons, "savegame") != buttons.end(),
                latestSave(*stateManager).second != nullptr);
            return;
        }

        // Create new buttons if needed
        for (std::string_view id : { "return", "newgame", "savegame", "loadgame", "options", "credits", "exitgame" })
        {
            if (mButtons.find(id) == mButtons.end())
            {
                MyGUI::Widget* button = nullptr;
                if (mUseTextButtons)
                {
                    auto* textButton = mButtonBox->createWidget<MyGUI::Button>(
                        "SandTextButton", MyGUI::IntCoord(0, curH, 240, 34), MyGUI::Align::Default);
                    textButton->setProperty("TextAlign", "Center");
                    textButton->setProperty("TextShadow", "true");
                    textButton->setProperty("TextShadowColour", "0 0 0");
                    static const std::map<std::string_view, std::pair<std::string_view, std::string_view>, std::less<>>
                        captions{ { "return", { "sReturnToGame", "Return" } },
                            { "newgame", { "sNewGame", "New Game" } },
                            { "savegame", { "sSaveGame", "Save Game" } },
                            { "loadgame", { "sLoadGame", "Load Game" } },
                            { "options", { "sOptions", "Options" } },
                            { "credits", { "sCredits", "Credits" } },
                            { "exitgame", { "sExitGame", "Exit" } } };
                    const auto& caption = captions.find(id)->second;
                    const std::string_view captionText
                        = MWBase::Environment::get().getWindowManager()->getGameSettingString(
                            caption.first, caption.second);
                    textButton->setCaption(MyGUI::UString(std::string(captionText)));
                    button = textButton;
                }
                else
                {
                    auto* imageButton = mButtonBox->createWidget<Gui::ImageButton>(
                        "ImageBox", MyGUI::IntCoord(0, curH, 0, 0), MyGUI::Align::Default);
                    imageButton->setProperty("ImageHighlighted", "textures\\menu_" + std::string(id) + "_over.dds");
                    imageButton->setProperty("ImageNormal", "textures\\menu_" + std::string(id) + ".dds");
                    imageButton->setProperty("ImagePushed", "textures\\menu_" + std::string(id) + "_pressed.dds");
                    button = imageButton;
                }
                const std::string& buttonId = mButtons.emplace(id, button).first->first;
                button->eventMouseButtonClick += MyGUI::newDelegate(this, &MainMenu::onButtonClicked);
                button->setUserData(buttonId);
            }
        }

        // Start by hiding all buttons
        int maxwidth = 0;
        for (const auto& buttonPair : mButtons)
        {
            buttonPair.second->setVisible(false);
            MyGUI::IntSize requested = mUseTextButtons
                ? MyGUI::IntSize(240, 34)
                : static_cast<Gui::ImageButton*>(buttonPair.second)->getRequestedSize();
            if (requested.width > maxwidth)
                maxwidth = requested.width;
        }

        // Now show and position the ones we want
        for (const std::string& buttonId : buttons)
        {
            auto it = mButtons.find(buttonId);
            assert(it != mButtons.end());
            MyGUI::Widget* button = it->second;
            button->setVisible(true);

            if (mUseTextButtons)
            {
                button->setCoord(0, curH, maxwidth, 34);
                curH += 36;
                continue;
            }

            // By default, assume that all menu buttons textures should have 64 height.
            // If they have a different resolution, scale them.
            auto* imageButton = static_cast<Gui::ImageButton*>(button);
            MyGUI::IntSize requested = imageButton->getRequestedSize();
            float scale = requested.height / 64.f;

            imageButton->setImageCoord(MyGUI::IntCoord(0, 0, requested.width, requested.height));
            // Trim off some of the excessive padding
            // TODO: perhaps do this within ImageButton?
            int height = requested.height;
            imageButton->setImageTile(MyGUI::IntSize(requested.width, static_cast<int>(requested.height - 16 * scale)));
            button->setCoord(static_cast<int>((maxwidth - requested.width / scale) / 2), curH,
                static_cast<int>(requested.width / scale), static_cast<int>(height / scale - 16));
            curH += static_cast<int>(height / scale - 16);
        }

        if (state == MWBase::StateManager::State_NoGame)
        {
            // Align with the background image
            int bottomPadding = 24;
            mButtonBox->setCoord(mWidth / 2 - maxwidth / 2, mHeight - curH - bottomPadding, maxwidth, curH);
        }
        else
            mButtonBox->setCoord(mWidth / 2 - maxwidth / 2, mHeight / 2 - curH / 2, maxwidth, curH);
    }
}
