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
    // Selected before WindowManager creates its first loading screen.
    struct MenuAssets
    {
        VFS::Path::NormalizedView mAlternateVideo;
        VFS::Path::NormalizedView mFallbackScreens;
        void (*mReportScreens)(std::size_t count);
        std::span<const Gui::BitmapFont> mFonts{};
        CreateMenuView mCreateView = nullptr;
    };
}
