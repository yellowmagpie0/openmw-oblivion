#pragma once

#include "actions.hpp"

#include <SDL_gamecontroller.h>
#include <SDL_scancode.h>
#include <array>
#include <string_view>

namespace MWInput
{
    // Installed once with the bindings. An immediate action owns its edge even
    // when controls are disabled, so no duplicate Lua event can escape later.
    struct InputRules
    {
        std::string_view mBindingsFile = "input_v3.xml";
        std::string_view mPreviousBindingsFile = "input_v2.xml";
        SDL_Scancode mSpell = SDL_SCANCODE_R;
        SDL_Scancode mView = SDL_SCANCODE_TAB;
        SDL_Scancode mInventory = SDL_SCANCODE_UNKNOWN;
        SDL_Scancode mBlock = SDL_SCANCODE_UNKNOWN;
        Actions mRightButton = A_Inventory;
        Actions mLeftTrigger = A_Jump;
        SDL_GameControllerButton mJumpButton = SDL_CONTROLLER_BUTTON_INVALID;
        SDL_GameControllerButton mSpellButton = SDL_CONTROLLER_BUTTON_Y;
        SDL_GameControllerButton mRestButton = SDL_CONTROLLER_BUTTON_RIGHTSHOULDER;
        bool mBoundTriggers = false;
        bool mPlayerMenuShortcuts = false;
        bool mControllerMenus = false;
        bool mToggleSneak = false;
        std::string_view mBlockLabel;
        std::array<void (*)(), A_Last> mImmediate{};
        std::array<void (*)(float, float), A_Last> mTrace{};
        bool (*mSwapSticks)() = nullptr;
        void (*mAdjustStickLook)(float& horizontal, float& vertical, bool& invertY) = nullptr;

        // Read the opposite pair of channels without rebinding the device.
        // A change while a stick is held must also redirect its release.
        int stickAction(int action) const
        {
            if (!mSwapSticks || !mSwapSticks())
                return action;
            switch (action)
            {
                case A_LookLeftRight: return A_MoveLeftRight;
                case A_LookUpDown: return A_MoveForwardBackward;
                case A_MoveLeftRight: return A_LookLeftRight;
                case A_MoveForwardBackward: return A_LookUpDown;
                default: return action;
            }
        }
    };
}
