#pragma once

#include <apps/openmw/mwgui/mode.hpp>

#include <osg/Vec3f>

namespace Oblivion::Ui
{
    inline osg::Vec3f menuTint(MWGui::GuiMode mode, bool blocking)
    {
        // The lockpick dialog runs as a blocking modal without a new
        // GuiMode. Quest messages alone leave the world in full colour.
        switch (mode)
        {
            case MWGui::GM_None:
                if (!blocking)
                    return {};
                break;
            case MWGui::GM_Dialogue:
            case MWGui::GM_Persuasion:
            case MWGui::GM_Barter:
            case MWGui::GM_Name:
            case MWGui::GM_Race:
            case MWGui::GM_Birth:
            case MWGui::GM_Class:
            case MWGui::GM_ClassGenerate:
            case MWGui::GM_ClassPick:
            case MWGui::GM_ClassCreate:
            case MWGui::GM_Review:
            case MWGui::GM_Levelup:
            case MWGui::GM_Loading:
            case MWGui::GM_LoadingWallpaper:
                return {};
            default:
                break;
        }

        // MENUBG000 in the installed shader packages keeps the scene's
        // luminance and supplies fixed YIQ offsets. Convert the constant
        // part to RGB here so the renderer only needs a luminance tint.
        constexpr float y = 0.14f, i = 0.11f, q = -0.04f;
        return { y + 0.95569f * i + 0.61986f * q, y - 0.27158f * i - 0.64687f * q,
            y - 1.10818f * i + 1.70506f * q };
    }
}
