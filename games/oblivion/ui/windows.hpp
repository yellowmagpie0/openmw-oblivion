#ifndef OPENMW_OBLIVION_UI_WINDOWS_H
#define OPENMW_OBLIVION_UI_WINDOWS_H

#include <components/vfs/pathutil.hpp>

namespace MWGui { class WindowManager; }
namespace MWWorld { class World; }

namespace Oblivion
{
    inline constexpr VFS::Path::NormalizedView sItemFrameFallback("textures/omw_menu_icon_active.dds");
    void connectWindows(MWWorld::World& world, MWGui::WindowManager& windows);
}

#endif
