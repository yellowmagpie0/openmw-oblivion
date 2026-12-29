#pragma once

#include "menuview.hpp"
#include "mode.hpp"
#include "../mwrender/inventorycamera.hpp"

#include <components/vfs/pathutil.hpp>
#include <osg/Vec3f>
#include <span>

namespace Gui
{
    struct BitmapFont;
}

namespace MWWorld
{
    class Cell;
    class ESMStore;
}

namespace MWGui
{
    class GameDialog;
    class CountDialog;
    class GameWindow;
    class WindowBase;
    enum class DialogId;
    class GamePlayerMenu;
    class InventoryWindow;
    class MapWindow;
    class SpellWindow;

    struct LoadingImage
    {
        std::string mTexture;
        std::string mCaption;
    };

    struct MenuCursor
    {
        VFS::Path::NormalizedView mTexture;
        float (*mScale)(int width, int height) = nullptr;
    };

    // Selected before WindowManager creates its first loading screen.
    struct MenuAssets
    {
        VFS::Path::NormalizedView mAlternateVideo;
        VFS::Path::NormalizedView mFallbackScreens;
        void (*mReportScreens)(std::size_t count);
        std::span<const Gui::BitmapFont> mFonts{};
        CreateMenuView mCreateView = nullptr;
        std::unique_ptr<GamePlayerMenu> (*mCreatePlayerMenu)(
            MenuFactory, InventoryWindow&, SpellWindow&, MapWindow&) = nullptr;
        std::unique_ptr<GameDialog> (*mCreateDialog)(MenuFactory, DialogId) = nullptr;
        std::unique_ptr<GameWindow> (*mCreateWindow)(
            MenuFactory, GuiMode, std::span<WindowBase* const>, InventoryWindow&) = nullptr;
        std::unique_ptr<CountDialog> (*mCreateCountDialog)(MenuFactory) = nullptr;
        LoadingImage (*mLoadingImage)(
            const MWWorld::ESMStore&, const VFS::Manager&, const MWWorld::Cell*) = nullptr;
        osg::Vec3f (*mMenuTint)(GuiMode, bool blocking, bool inDialogue, bool confirming) = nullptr;
        MWRender::InventoryCamera mInventoryCamera{};
        // Escape suspends these pages behind Pause. Their exit buttons and
        // normal inventory bindings still close the underlying menu.
        bool (*mPauseOverMenu)(GuiMode) = nullptr;
        bool (*mPauseOverChoice)(GuiMode, std::size_t buttons) = nullptr;
        MenuCursor mCursor{};
    };
}
