#pragma once

#include <components/sdlutil/sdlmappings.hpp>

#include <SDL_gamecontroller.h>

#include <array>
#include <string_view>

namespace Oblivion::Ui
{
    // The PC and Xbox panels read the same bindings. The XML's crop
    // table indexes the atlas by the original button order.
    inline int controllerIcon(std::string_view binding)
    {
        constexpr std::array buttons{ SDL_CONTROLLER_BUTTON_START, SDL_CONTROLLER_BUTTON_BACK,
            SDL_CONTROLLER_BUTTON_LEFTSTICK, SDL_CONTROLLER_BUTTON_RIGHTSTICK, SDL_CONTROLLER_BUTTON_A,
            SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y,
            SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_CONTROLLER_BUTTON_LEFTSHOULDER };
        for (std::size_t i = 0; i < buttons.size(); ++i)
            if (binding == SDLUtil::sdlControllerButtonToString(buttons[i]))
                return static_cast<int>(i);
        if (binding == SDLUtil::sdlControllerAxisToString(SDL_CONTROLLER_AXIS_TRIGGERLEFT))
            return 10;
        if (binding == SDLUtil::sdlControllerAxisToString(SDL_CONTROLLER_AXIS_TRIGGERRIGHT))
            return 11;
        return -1;
    }
}
