#include <games/oblivion/ui/creditlist.hpp>
#include <gtest/gtest.h>

namespace
{
    using Oblivion::Ui::CreditLine;
    using Oblivion::Ui::readCredits;
    constexpr std::array heights{ 12, 24, 30, 16, 20 };
}

TEST(OblivionCredits, CommentsBlankLinesFontAndLogoAdvance)
{
    const auto rows = readCredits("* comment\r\n<X:0><Y:0><F:2><J:C>\r\n\r\n"
        "<I:0512,0128,190,logo.dds>\r\n\r\nHeading\r\nName", heights);
    ASSERT_EQ(rows.size(), 3);
    EXPECT_EQ(rows[0].mImage, "textures/menus/credits/logo.dds");
    EXPECT_EQ(rows[0].mWidth, 512);
    EXPECT_EQ(rows[0].mHeight, 128);
    EXPECT_EQ(rows[0].mY, 24);
    EXPECT_EQ(rows[0].mColour[3], 190);
    EXPECT_EQ(rows[1].mY, 176);
    EXPECT_EQ(rows[1].mFont, 2);
    EXPECT_EQ(rows[1].mHeight, 24);
    EXPECT_EQ(rows[2].mY, 200);
    EXPECT_EQ(rows[2].mText, "Name");
}

TEST(OblivionCredits, ClosingColourChangesOnlySubsequentNames)
{
    const auto rows = readCredits("<C:206,158,102,255>Title<C:235,213,174,255>\nAndr\xe9", heights);
    ASSERT_EQ(rows.size(), 2);
    EXPECT_EQ(rows[0].mText, "Title");
    EXPECT_EQ(rows[0].mColour, (std::array{ 206, 158, 102, 255 }));
    EXPECT_EQ(rows[1].mText, "Andr\xc3\xa9");
    EXPECT_EQ(rows[1].mColour, (std::array{ 235, 213, 174, 255 }));
}

TEST(OblivionCredits, RelativePositionsAndAlignmentPersist)
{
    const auto rows = readCredits("<X:10><Y:100><J:R>Right\n<X:-20><Y:+5><J:L>Left\nMore", heights);
    ASSERT_EQ(rows.size(), 3);
    EXPECT_EQ(rows[0].mAlignment, CreditLine::Alignment::Right);
    EXPECT_EQ(rows[1].mAlignment, CreditLine::Alignment::Left);
    EXPECT_EQ(rows[1].mX, -10);
    EXPECT_EQ(rows[1].mY, 117);
    EXPECT_EQ(rows[2].mY, 129);
}

TEST(OblivionCredits, InvalidCommandsDoNotEscapeOrHideFollowingText)
{
    const auto rows = readCredits("<I:0010,0010,255,../other.dds>\n<F:0><C:9,8,999,7>"
        "<Y:50000000000><I:0000,0000,1,bad.dds>Text < end", heights);
    ASSERT_EQ(rows.size(), 1);
    EXPECT_EQ(rows.front().mText, "Text < end");
    EXPECT_EQ(rows.front().mFont, 1);
    EXPECT_EQ(rows.front().mY, 0);
    EXPECT_EQ(rows.front().mColour[2], 255);
}
