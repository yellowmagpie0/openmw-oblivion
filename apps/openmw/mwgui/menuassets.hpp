#pragma once

#include <components/vfs/pathutil.hpp>

namespace MWGui
{
    // Selected before WindowManager creates its first loading screen.
    struct MenuAssets
    {
        VFS::Path::NormalizedView mAlternateVideo;
        VFS::Path::NormalizedView mFallbackScreens;
        void (*mReportScreens)(std::size_t count);
    };
}
