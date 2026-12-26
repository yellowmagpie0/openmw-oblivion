#pragma once

#include "menuview.hpp"

#include <components/vfs/pathutil.hpp>
#include <span>

namespace Gui
{
    struct BitmapFont;
}

namespace MWGui
{
    class GamePlayerMenu;
    class InventoryWindow;
    class MapWindow;
    class SpellWindow;
    class StatsWindow;

    // Selected before WindowManager creates its first loading screen.
    struct MenuAssets
    {
        VFS::Path::NormalizedView mAlternateVideo;
        VFS::Path::NormalizedView mFallbackScreens;
        void (*mReportScreens)(std::size_t count);
        std::span<const Gui::BitmapFont> mFonts{};
        CreateMenuView mCreateView = nullptr;
        std::unique_ptr<GamePlayerMenu> (*mCreatePlayerMenu)(
            MenuFactory, InventoryWindow&, SpellWindow&, StatsWindow&, MapWindow&) = nullptr;
    };
}
