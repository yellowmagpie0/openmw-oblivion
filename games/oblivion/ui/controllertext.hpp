#pragma once

#include <SDL_gamecontroller.h>

#include <algorithm>
#include <string>
#include <string_view>

namespace Oblivion::Ui
{
    // Use code point offsets, like the EditBox. A single selected character
    // is the current slot. A longer selection is replaced on the first edit.
    struct ControllerText
    {
        std::u32string mText;
        std::size_t mStart;
        std::size_t mLength;

        bool press(int button, std::size_t limit)
        {
            mStart = std::min(mStart, mText.size());
            mLength = std::min(mLength, mText.size() - mStart);
            const bool slot = mLength == 1;
            switch (button)
            {
                case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
                    if (mLength > 1)
                        mLength = 1;
                    else if (mStart > 0)
                    {
                        --mStart;
                        mLength = 1;
                    }
                    return true;
                case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
                    mStart = std::min(mText.size(), mStart + std::max<std::size_t>(1, mLength));
                    mLength = mStart < mText.size() ? 1 : 0;
                    return true;
                case SDL_CONTROLLER_BUTTON_X:
                    if (!mLength && mStart)
                    {
                        --mStart;
                        mLength = 1;
                    }
                    mText.erase(mStart, mLength);
                    mLength = 0;
                    return true;
                case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
                    if (slot || !mLength)
                    {
                        if (mText.size() >= limit)
                            return true;
                        mStart += mLength;
                        mLength = 0;
                    }
                    mText.replace(mStart, mLength, 1, U' ');
                    ++mStart;
                    mLength = 0;
                    return true;
                case SDL_CONTROLLER_BUTTON_DPAD_UP:
                case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
                case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
                case SDL_CONTROLLER_BUTTON_Y:
                    break;
                default:
                    return false;
            }

            if (!mLength && mText.size() >= limit)
                return true;
            constexpr std::u32string_view upper = U"ABCDEFGHIJKLMNOPQRSTUVWXYZ";
            constexpr std::u32string_view lower = U"abcdefghijklmnopqrstuvwxyz";
            constexpr std::u32string_view digits = U"0123456789";
            constexpr std::u32string_view symbols = U"'-.,!";
            const char32_t current = slot ? mText[mStart] : 0;
            auto group = mStart == 0 || mText[mStart - 1] == U' ' ? upper : lower;
            for (const auto chars : { upper, lower, digits, symbols })
                if (chars.find(current) != chars.npos)
                    group = chars;

            const auto index = group.find(current);
            char32_t next;
            if (button == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)
                next = group == digits ? symbols.front() : group == symbols ? upper.front() : digits.front();
            else if (button == SDL_CONTROLLER_BUTTON_Y)
            {
                if (group != upper && group != lower)
                    return true;
                next = (group == upper ? lower : upper)[index == group.npos ? 0 : index];
            }
            else if (button == SDL_CONTROLLER_BUTTON_DPAD_UP)
                next = index == group.npos || index + 1 == group.size() ? group.front() : group[index + 1];
            else
                next = index == group.npos || index == 0 ? group.back() : group[index - 1];
            mText.replace(mStart, mLength, 1, next);
            mLength = 1;
            return true;
        }
    };
}
