#pragma once

#include <apps/openmw/mwgui/mode.hpp>

#include <osg/Vec3f>
#include <cstddef>

namespace Oblivion::Ui
{
    constexpr bool pauseOverMenu(MWGui::GuiMode mode)
    {
        switch (mode)
        {
            case MWGui::GM_Inventory:
            case MWGui::GM_Journal:
            case MWGui::GM_QuickKeysMenu:
            case MWGui::GM_Barter:
            case MWGui::GM_Container:
            case MWGui::GM_Rest:
            case MWGui::GM_Dialogue:
            case MWGui::GM_Persuasion:
            case MWGui::GM_Book:
            case MWGui::GM_Scroll:
            case MWGui::GM_Training:
            case MWGui::GM_MerchantRepair:
            case MWGui::GM_SpellBuying:
            case MWGui::GM_Repair:
            case MWGui::GM_Recharge:
            case MWGui::GM_SpellCreation:
            case MWGui::GM_Enchanting:
            case MWGui::GM_Alchemy:
            case MWGui::GM_Race:
            case MWGui::GM_Birth:
            case MWGui::GM_Class:
            case MWGui::GM_ClassGenerate:
            case MWGui::GM_ClassPick:
            case MWGui::GM_ClassCreate:
            case MWGui::GM_Review:
            case MWGui::GM_Levelup:
                return true;
            default:
                return false;
        }
    }

    constexpr bool pauseOverChoice(MWGui::GuiMode mode, std::size_t buttons)
    {
        // A rejected placement leaves both inventory lists and the
        // warning in place while the player opens Pause.
        if (mode == MWGui::GM_SpellBuying || mode == MWGui::GM_Container)
            return buttons == 1;
        // The player book stays open under the waypoint question,
        // including the three-way Move, Leave and Remove prompt.
        if (mode == MWGui::GM_Inventory || mode == MWGui::GM_Journal)
            return buttons == 2 || buttons == 3;
        if (buttons != 2)
            return false;
        switch (mode)
        {
            // The prison bed's Yes/No question runs directly over the
            // world. Escape suspends it without deciding the sentence.
            case MWGui::GM_None:
            case MWGui::GM_Race:
            case MWGui::GM_Birth:
            case MWGui::GM_Class:
            case MWGui::GM_ClassGenerate:
            case MWGui::GM_ClassPick:
            case MWGui::GM_ClassCreate:
            case MWGui::GM_Review:
                return true;
            default:
                return false;
        }
    }

    inline osg::Vec3f menuTint(MWGui::GuiMode mode, bool blocking, bool inDialogue = false, bool confirming = false)
    {
        // The lockpick dialog runs as a blocking modal without a new
        // GuiMode. Quest messages alone leave the world in full colour.
        switch (mode)
        {
            case MWGui::GM_None:
                if (!blocking)
                    return {};
                break;
            case MWGui::GM_Recharge:
                // The merchant service shares its mode with using a soul gem.
                if (!inDialogue)
                    break;
                return {};
            case MWGui::GM_Class:
            case MWGui::GM_ClassGenerate:
            case MWGui::GM_ClassPick:
            case MWGui::GM_ClassCreate:
                if (confirming)
                    break;
                return {};
            case MWGui::GM_Dialogue:
            case MWGui::GM_Persuasion:
            case MWGui::GM_Barter:
            case MWGui::GM_Container:
            case MWGui::GM_Training:
            case MWGui::GM_MerchantRepair:
            case MWGui::GM_SpellBuying:
            case MWGui::GM_SpellCreation:
            case MWGui::GM_Name:
            case MWGui::GM_Race:
            case MWGui::GM_Birth:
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
