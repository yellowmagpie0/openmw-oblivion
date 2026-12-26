#pragma once

#include <apps/openmw/mwgui/menuassets.hpp>

namespace Oblivion::Ui
{
    MWGui::LoadingImage loadingImage(
        const MWWorld::ESMStore& store, const VFS::Manager& vfs, const MWWorld::Cell* cell);
}
