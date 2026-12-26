#pragma once

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace Oblivion::Ui
{
    struct CreditLine
    {
        enum class Alignment { Left, Centre, Right };

        std::string mText;
        std::string mImage;
        std::array<int, 4> mColour{ 255, 255, 255, 255 };
        Alignment mAlignment = Alignment::Centre;
        int mFont = 1;
        int mX = 0;
        int mY = 0;
        int mWidth = 0;
        int mHeight = 0;
    };

    // The format is documented in the header of Data/Credits.txt. Positions
    // are in menu units relative to the credits rectangle's centre line.
    std::vector<CreditLine> readCredits(std::string_view bytes, const std::array<int, 5>& fontHeights);
}
