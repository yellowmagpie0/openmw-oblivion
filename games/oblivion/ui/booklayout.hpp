#pragma once

#include <MyGUI_Colour.h>
#include <MyGUI_Types.h>
#include <MyGUI_UString.h>

#include <string>
#include <vector>

namespace VFS
{
    class Manager;
}

namespace MyGUI
{
    class Widget;
}

namespace Oblivion::Ui
{
    // Keep the measured lines so a long book only needs widgets for the
    // visible spread. Scrolls have a single page with unrestricted height.
    struct BookLayout
    {
        struct Run
        {
            MyGUI::IntCoord mBounds;
            MyGUI::UString mText;
            int mFace = 1;
            MyGUI::Colour mColour = MyGUI::Colour::Black;
            std::string mImage;
            MyGUI::IntSize mSource;
        };

        std::vector<std::vector<Run>> mPages;
        int mHeight = 0;

        void draw(MyGUI::Widget& sheet, std::size_t page) const;
    };

    BookLayout typesetBook(const VFS::Manager& vfs, const std::string& text, MyGUI::IntSize paper, float scale,
        int lineHeight, bool scroll);
}
