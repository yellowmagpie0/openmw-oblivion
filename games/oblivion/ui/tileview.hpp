#pragma once

#include <apps/openmw/mwgui/menuview.hpp>

namespace Oblivion::Ui
{
    class TileMenu;

    const TileMenu& tiles(const MWGui::MenuView& view);

    float menuScale(int width, int height);

    inline const std::string sMenuFonts[]{
        "DefaultFont", "ShadowFont", "MonoFont", "ScrollFont", "HandwrittenFont"
    };

    std::unique_ptr<MWGui::MenuView> createView(
        MyGUI::Widget& parent, const VFS::Manager& vfs, std::string_view path);
}
