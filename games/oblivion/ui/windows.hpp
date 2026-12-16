#ifndef OPENMW_OBLIVION_UI_WINDOWS_H
#define OPENMW_OBLIVION_UI_WINDOWS_H

namespace MWGui { class WindowManager; }
namespace MWWorld { class World; }

namespace Oblivion
{
    void connectWindows(MWWorld::World& world, MWGui::WindowManager& windows);
}

#endif
