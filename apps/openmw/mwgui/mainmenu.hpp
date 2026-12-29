#ifndef OPENMW_GAME_MWGUI_MAINMENU_H
#define OPENMW_GAME_MWGUI_MAINMENU_H

#include <atomic>
#include <memory>
#include <optional>
#include <thread>

#include <components/vfs/pathutil.hpp>

#include "savegamedialog.hpp"
#include "gamedialog.hpp"
#include "menuview.hpp"
#include "windowbase.hpp"

namespace Gui
{
    class ImageButton;
}

namespace VFS
{
    class Manager;
}

namespace MWGui
{
    struct MenuAssets;

    class BackgroundImage;
    class VideoWidget;
    class MenuVideo
    {
        MyGUI::ImageBox* mVideoBackground;
        VideoWidget* mVideo;
        VFS::Path::Normalized mVideoPath;
        std::thread mThread;
        std::atomic<bool> mRunning;
        std::atomic<bool> mRestart{ false };

        void run();

    public:
        MenuVideo(const VFS::Manager* vfs, VFS::Path::Normalized video);
        void resize(int w, int h, bool fillMap);
        void commitFrame();
        ~MenuVideo();
    };

    class MainMenu : public WindowBase
    {
        int mWidth;
        int mHeight;

        VFS::Path::NormalizedView mVideoPath;
        bool mUseTextButtons = false;

    public:
        MainMenu(int w, int h, const VFS::Manager* vfs, const std::string& versionDescription,
            const MenuAssets* assets = nullptr);

        void onResChange(int w, int h) override;
        bool onControllerButtonEvent(const SDL_ControllerButtonEvent& arg) override;

        void setVisible(bool visible) override;
        void showSaveGameDialog(bool load, bool afterDeath = false);
        bool hasPauseMenu() const { return mPause && mCreateDialog; }
        static bool canResumeGame(bool gameMenu);
        std::function<void()> mSaveSettings;

        void onFrame(float) override;

        bool exit() override;

    private:
        const VFS::Manager* mVFS;

        MyGUI::Widget* mButtonBox;
        MyGUI::TextBox* mVersionText;

        BackgroundImage* mBackground;

        std::optional<MenuVideo> mVideo; // For animated main menus

        std::map<std::string, MyGUI::Widget*, std::less<>> mButtons;

        void onButtonClicked(MyGUI::Widget* sender);
        void onContinueConfirmed();
        void onNewGameConfirmed();
        void onExitConfirmed();

        void showBackground(bool show);

        void updateMenu();
        void updateGameMenu(bool title, bool canReturn, bool canSave, bool canLoad);
        std::unique_ptr<MenuView> mTitle;
        std::unique_ptr<MenuView> mPause;
        float mLogoTime = 0;

        bool showDialog(DialogId id, bool keepSceneColour = false);
        CreateGameDialog mCreateDialog = nullptr;
        MenuFactory mMenus;
        std::unique_ptr<GameDialog> mGameDialog;
        std::optional<DialogId> mOpenDialog;
        std::unique_ptr<SaveGameDialog> mSaveGameDialog;
    };

}

#endif
