#pragma once

#include <SDL_gamecontroller.h>

namespace MWInput
{
    // The eight places on a quick-key wheel run clockwise from the top.
    // A diagonal arrives as two button events. Commit once on final release
    // so the leading cardinal direction cannot use an item by itself.
    class DirectionalQuickKeys
    {
    public:
        static constexpr bool accepts(unsigned button)
        {
            return button >= SDL_CONTROLLER_BUTTON_DPAD_UP && button <= SDL_CONTROLLER_BUTTON_DPAD_RIGHT;
        }

    private:
        static constexpr unsigned bit(unsigned button)
        {
            return accepts(button) ? 1u << (button - SDL_CONTROLLER_BUTTON_DPAD_UP) : 0;
        }

    public:
        void press(unsigned button)
        {
            const unsigned mask = bit(button);
            if (mask && !(mHeld & mask))
            {
                mHeld |= mask;
                mDirection = mHeld;
            }
        }

        int release(unsigned button)
        {
            const unsigned mask = bit(button);
            if (!(mHeld & mask))
                return 0;
            mHeld &= ~mask;
            if (mHeld)
                return 0;

            constexpr unsigned up = bit(SDL_CONTROLLER_BUTTON_DPAD_UP);
            constexpr unsigned down = bit(SDL_CONTROLLER_BUTTON_DPAD_DOWN);
            constexpr unsigned left = bit(SDL_CONTROLLER_BUTTON_DPAD_LEFT);
            constexpr unsigned right = bit(SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
            switch (mDirection)
            {
                case up: return 1;
                case up | right: return 2;
                case right: return 3;
                case right | down: return 4;
                case down: return 5;
                case down | left: return 6;
                case left: return 7;
                case left | up: return 8;
                default: return 0;
            }
        }

    private:
        unsigned mHeld = 0;
        unsigned mDirection = 0;
    };
}
