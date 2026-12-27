#pragma once

#include <SDL_gamecontroller.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace Oblivion::Ui
{
    // A held stick navigates like a D-pad. Require a stronger deflection to
    // start than to keep moving, so small corrections don't retrigger a tap.
    class StickNavigation
    {
    public:
        SDL_GameControllerButton move(float x, float y, float dt)
        {
            const float amount = std::max(std::abs(x), std::abs(y));
            if (amount < 0.35f)
                mHeld = SDL_CONTROLLER_BUTTON_INVALID;
            if (amount < 0.55f)
                return SDL_CONTROLLER_BUTTON_INVALID;
            const auto direction = std::abs(x) > std::abs(y)
                ? (x > 0 ? SDL_CONTROLLER_BUTTON_DPAD_RIGHT : SDL_CONTROLLER_BUTTON_DPAD_LEFT)
                : (y > 0 ? SDL_CONTROLLER_BUTTON_DPAD_DOWN : SDL_CONTROLLER_BUTTON_DPAD_UP);
            if (direction != mHeld)
            {
                mHeld = direction;
                mDelay = 0.4f;
                return direction;
            }
            mDelay -= dt;
            if (mDelay > 0)
                return SDL_CONTROLLER_BUTTON_INVALID;
            mDelay = 0.13f;
            return direction;
        }

        // The first slot sits at twelve o'clock. Slot numbers increase clockwise.
        static int slot(float x, float y)
        {
            if (x * x + y * y < 0.55f * 0.55f)
                return -1;
            const int direction = std::lround(std::atan2(x, -y) * 4 / std::numbers::pi_v<float>);
            return (direction + 8) % 8;
        }

    private:
        SDL_GameControllerButton mHeld = SDL_CONTROLLER_BUTTON_INVALID;
        float mDelay = 0;
    };
}
