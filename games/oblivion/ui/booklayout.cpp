#include "booklayout.hpp"
#include "bookmarkup.hpp"
#include "tileview.hpp"

#include <apps/openmw/mwgui/bookrules.hpp>
#include <apps/openmw/mwgui/formatting.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <components/vfs/manager.hpp>

#include <MyGUI_FontManager.h>
#include <MyGUI_Gui.h>
#include <MyGUI_IFont.h>
#include <MyGUI_ImageBox.h>
#include <MyGUI_TextBox.h>
#include <MyGUI_TextIterator.h>
#include <MyGUI_TextureUtility.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <span>

namespace Oblivion::Ui
{
    namespace
    {
        using Parser = MWGui::Formatting::BookTextParser;

        std::string attribute(const Parser::Attributes& attributes, const char* name)
        {
            const auto it = attributes.find(name);
            return it == attributes.end() ? std::string{} : it->second;
        }

        int number(std::string_view s, int fallback = 0, int base = 10)
        {
            int value;
            const auto result = std::from_chars(s.data(), s.data() + s.size(), value, base);
            return result.ec == std::errc{} ? value : fallback;
        }

        class Typesetter
        {
            BookLayout mBook;
            const VFS::Manager& mVfs;
            MyGUI::IntSize mPaper;
            int mLineHeight;
            bool mScroll;
            std::string mAlign;
            int mFace = 1;
            int mPreviousFace = 1;
            MyGUI::Colour mInk;
            MyGUI::Colour mColour;
            std::vector<BookLayout::Run> mLine;
            float mWidth = 0;
            int mHeight = 0;
            int mHeadingHeight = 0;
            int mLeadingBreaks = 0;
            int mBlankHeight = 0;
            int mFlexibleSpace = 0;
            std::size_t mParagraphStart = 0;

            void page()
            {
                if (!mScroll && mBook.mHeight)
                {
                    mBook.mHeight = 0;
                    mHeadingHeight = 0;
                    mLeadingBreaks = 0;
                    mBlankHeight = 0;
                    mFlexibleSpace = 0;
                    mBook.mPages.emplace_back();
                }
            }

            static int fontHeight(int face)
            {
                return MyGUI::FontManager::getInstance().getByName(sMenuFonts[face - 1])->getDefaultHeight();
            }

            void flush(bool newline = false, int nextFace = 0)
            {
                // A full-page illustration is often surrounded by a line
                // containing just a space. Do not paginate those spaces as
                // text between an image and the following explicit break.
                if (!mLine.empty() && std::all_of(mLine.begin(), mLine.end(), [](const auto& run) {
                        return run.mImage.empty()
                            && std::all_of(run.mText.begin(), run.mText.end(), [](auto c) { return c <= ' '; });
                    }))
                {
                    mLine.clear();
                    mWidth = 0;
                    mHeight = 0;
                }
                if (mLine.empty() && !newline)
                    return;
                int lineHeight = mLineHeight;
                const bool small = mLine.empty() ? mPreviousFace == 3 || (mFace == 1 && nextFace == 3) : mFace == 3;
                if (small)
                {
                    // The XML line height is for the regular book font.
                    // Use the smaller font's height below headings and in
                    // tables. An empty row inside a table needs no leading.
                    const int leading = std::max(0, mLineHeight - fontHeight(1));
                    lineHeight = fontHeight(3) + (mLine.empty() && mFace == 3 && nextFace != 3 ? 0 : leading);
                }
                const int height = std::max(mHeight, lineHeight);
                const int overflow = mBook.mHeight + height - mPaper.height;
                if (overflow > 0 && !mLine.empty() && overflow <= mFlexibleSpace
                    && mBook.mPages.back().size() > mParagraphStart)
                {
                    // A decorated paragraph can use half-line spacing to
                    // fit another complete row. Move the initial and the
                    // preceding rows of this paragraph together.
                    for (auto& run : std::span(mBook.mPages.back()).subspan(mParagraphStart))
                        run.mBounds.top -= mFlexibleSpace;
                    mBook.mHeight -= mFlexibleSpace;
                    mFlexibleSpace = 0;
                }
                else if (overflow > 0)
                    page();
                const int extra = std::max(0, mPaper.width - static_cast<int>(std::ceil(mWidth)));
                const int offset = mAlign == "center" ? extra / 2 : mAlign == "right" ? extra : 0;
                if (!mLine.empty())
                {
                    mBlankHeight = 0;
                    mPreviousFace = mLine.back().mFace;
                    mHeadingHeight = mAlign == "center" ? mLine.back().mBounds.height : 0;
                }
                else if (mBook.mHeight)
                {
                    mBlankHeight += height + 3;
                    mFlexibleSpace = 0;
                }
                for (auto& run : mLine)
                {
                    run.mBounds.left += offset;
                    run.mBounds.top = mBook.mHeight + height - run.mBounds.height;
                    mBook.mPages.back().push_back(std::move(run));
                }
                // Desktop books leave three logical pixels of leading after
                // each row, including lines set in the larger script face.
                if (!mLine.empty() || mBook.mHeight)
                    mBook.mHeight += height + 3;
                mLine.clear();
                mHeight = 0;
                mWidth = 0;
            }

            void text(const std::string& source, int nextFace)
            {
                auto* font = MyGUI::FontManager::getInstance().getByName(sMenuFonts[mFace - 1]);
                const int height = std::max(1, font->getDefaultHeight());
                const auto advance = [&](MyGUI::Char c) {
                    const auto* glyph = font->getGlyphInfo(c);
                    // MyGUI's TextView adds the left bearing to the advance.
                    // In particular the handwritten script has negative bearings.
                    return glyph ? glyph->bearingX + glyph->advance : 0.f;
                };
                const auto content = MyGUI::UString(source).asUTF32();
                const auto limit = mPaper.width;
                for (std::size_t i = 0; i < content.size(); ++i)
                {
                    const auto c = content[i];
                    if (c == '\n')
                    {
                        flush(true, i + 1 == content.size() ? nextFace : 0);
                        continue;
                    }
                    if (c > ' ' && (i == 0 || content[i - 1] <= ' '))
                    {
                        float width = 0;
                        for (std::size_t j = i; j < content.size() && content[j] > ' '; ++j)
                            width += advance(content[j]);
                        if (mWidth + width > limit)
                            flush();
                    }
                    const float width = advance(c);
                    if (mWidth + width > limit)
                    {
                        flush();
                        if (c <= ' ')
                            continue;
                    }
                    if (mLine.empty() || !mLine.back().mImage.empty() || mLine.back().mFace != mFace
                        || mLine.back().mColour != mColour)
                    {
                        auto& run = mLine.emplace_back();
                        run.mBounds.left = std::lround(mWidth);
                        run.mBounds.height = height;
                        run.mFace = mFace;
                        run.mColour = mColour;
                    }
                    auto& run = mLine.back();
                    run.mText.push_back(c);
                    mWidth += width;
                    run.mBounds.width = std::ceil(mWidth) - run.mBounds.left;
                    mHeight = std::max(mHeight, height);
                }
            }

            void image(const Parser::Attributes& attr)
            {
                const auto src = VFS::Path::toNormalized(attribute(attr, "src"));
                const auto path = MWClass::itemRules().mBooks->mImageRoot / src;
                const int width = number(attribute(attr, "width"));
                const int height = number(attribute(attr, "height"));
                if (width <= 0 || height <= 0 || !mVfs.exists(path))
                    return;
                // School and effect icons in spell tomes share the baseline
                // of the first line of their caption, just like initials.
                // Full-page illustrations still occupy a block of their own.
                const bool initial = src.view().starts_with("book/fancy_font/");
                const bool inlineImage = initial || src.view().starts_with("class/attributes/")
                    || src.view().starts_with("icons/magic/");
                if (!inlineImage)
                    flush();
                else if (initial && mLine.empty() && mHeadingHeight)
                {
                    // Leave a body line beneath a centered heading, allowing
                    // for the larger ascenders and descenders of script. A
                    // second initial within the body needs no extra blank line.
                    const auto* font = MyGUI::FontManager::getInstance().getByName(sMenuFonts[mFace - 1]);
                    const int body = font->getDefaultHeight();
                    mBook.mHeight += std::max(0, body - std::max(0, mHeadingHeight - body) / 2);
                }
                else if (initial && mLine.empty() && mBlankHeight && !mScroll)
                {
                    // Leading between illuminated paragraphs is measured
                    // in body type, including breaks split across DIVs.
                    const int gap = std::min(mBlankHeight, fontHeight(mFace));
                    mBook.mHeight -= std::min(mBlankHeight, mLineHeight + 3) - gap;
                    const auto& pageRuns = mBook.mPages.back();
                    // Only a single paragraph break is flexible. Preserve
                    // explicit blank rows and spacing between illustrations.
                    if (mBlankHeight <= mLineHeight + 3
                        && std::ranges::none_of(pageRuns, [](const auto& run) { return !run.mImage.empty(); }))
                    {
                        mParagraphStart = pageRuns.size();
                        mFlexibleSpace = std::max(0, gap - mLineHeight / 2);
                    }
                }
                const float factor = std::min({ 1.f, float(mPaper.width) / width, float(mPaper.height) / height });
                auto& run = mLine.emplace_back();
                run.mImage = path.value();
                run.mSource = { width, height };
                run.mBounds = { static_cast<int>(std::lround(mWidth)), 0, int(std::lround(width * factor)),
                    int(std::lround(height * factor)) };
                mWidth += run.mBounds.width;
                mHeight = std::max(mHeight, run.mBounds.height);
                // Leading breaks on an illustration page position the plate.
                // Stop at the center of the printable area and keep a large
                // illustration on the intended side of its explicit break.
                if (!inlineImage && !mScroll && mLeadingBreaks && mBook.mPages.back().empty())
                {
                    const int room = std::max(0, mPaper.height - mHeight);
                    // A centered DIV starts its own row before the image.
                    const int rows = mLeadingBreaks + (mAlign == "center" ? 2 : 1);
                    mBook.mHeight = std::min({ room, (room + mLineHeight) / 2, rows * mLineHeight });
                }
                if (!inlineImage)
                    flush();
            }

        public:
            Typesetter(const VFS::Manager& vfs, MyGUI::IntSize paper, int lineHeight, bool scroll, MyGUI::Colour ink)
                : mVfs(vfs)
                , mPaper(paper)
                , mLineHeight(lineHeight)
                , mScroll(scroll)
                , mInk(ink)
                , mColour(ink)
            {
                mBook.mPages.emplace_back();
            }

            BookLayout layout(const std::string& markup)
            {
                Parser parser(normalizeBookMarkup(markup, mScroll), false, true);
                for (;;)
                {
                    const auto event = parser.next();
                    const auto& attr = parser.getAttributes();
                    if (event == Parser::Event_BrTag && mBook.mPages.back().empty())
                        ++mLeadingBreaks;
                    if (event == Parser::Event_BrTag || (event == Parser::Event_PTag && attr.empty()))
                        continue;
                    const int nextFace = event == Parser::Event_FontTag ? number(attribute(attr, "face")) : 0;
                    text(parser.getReadyText(), nextFace);
                    if (event == Parser::Event_EOF)
                        break;
                    if (event == Parser::Event_ImgTag)
                        image(attr);
                    else if (event == Parser::Event_FontTag)
                    {
                        if (parser.isClosingTag())
                        {
                            mFace = 1;
                            mColour = mInk;
                        }
                        mFace = std::clamp(number(attribute(attr, "face"), mFace), 1, int(std::size(sMenuFonts)));
                        if (const auto colour = attribute(attr, "color"); !colour.empty())
                        {
                            const int rgb = number(colour, 0, 16);
                            mColour = MyGUI::Colour((rgb >> 16 & 255) / 255.f, (rgb >> 8 & 255) / 255.f, (rgb & 255) / 255.f);
                        }
                    }
                    else if (event == Parser::Event_DivTag || event == Parser::Event_PTag)
                    {
                        const auto align = Misc::StringUtils::lowerCase(attribute(attr, "align"));
                        // The small centered headings in the Commentaries
                        // and spell tables leave one row before the next DIV.
                        const bool newBlock = mBlankHeight > 0 && mFace == 1 && mAlign == "left" && align == "left";
                        flush(newBlock || (mFace == 3 && mAlign == "center" && !align.empty()), mFace);
                        mAlign = align;
                    }
                    else if (event == Parser::Event_PageBreak)
                    {
                        flush();
                        page();
                    }
                }
                flush();
                if (mBook.mPages.size() > 1 && mBook.mPages.back().empty())
                    mBook.mPages.pop_back();
                return std::move(mBook);
            }
        };
    }

    BookLayout typesetBook(const VFS::Manager& vfs, const std::string& text, MyGUI::IntSize paper, float scale,
        int lineHeight, bool scroll, MyGUI::Colour ink)
    {
        // Keep page breaks independent of resolution. Rounding the line height
        // and advancing in screen pixels accumulates the rounding on every row.
        const auto pixels = [scale](int size) { return static_cast<int>(std::lround(size * scale)); };
        auto book = Typesetter(vfs, paper, lineHeight, scroll, ink).layout(text);
        book.mHeight = pixels(book.mHeight);
        for (auto& page : book.mPages)
            for (auto& run : page)
            {
                auto& bounds = run.mBounds;
                bounds = { pixels(bounds.left), pixels(bounds.top), std::max(1, pixels(bounds.width)),
                    std::max(1, pixels(bounds.height)) };
            }
        return book;
    }

    void BookLayout::draw(MyGUI::Widget& sheet, std::size_t page) const
    {
        while (sheet.getChildCount())
            MyGUI::Gui::getInstance().destroyWidget(sheet.getChildAt(0));
        if (page >= mPages.size())
            return;
        auto* group = sheet.createWidget<MyGUI::Widget>({},
            { 0, 0, sheet.getWidth(), std::max(sheet.getHeight(), mHeight) }, MyGUI::Align::Default);
        group->setNeedMouseFocus(false);
        for (const auto& run : mPages[page])
        {
            if (run.mImage.empty())
            {
                auto bounds = run.mBounds;
                bounds.width += 2;
                bounds.height += bounds.height / 2;
                auto* label = group->createWidget<MyGUI::TextBox>("NormalText", bounds, MyGUI::Align::Default);
                label->setNeedMouseFocus(false);
                label->setFontName(sMenuFonts[run.mFace - 1]);
                label->setFontHeight(run.mBounds.height);
                label->setTextColour(run.mColour);
                label->setTextAlign(MyGUI::Align::Left | MyGUI::Align::Top);
                label->setCaption(MyGUI::TextIterator::toTagsString(run.mText));
            }
            else
            {
                auto* picture = group->createWidget<MyGUI::ImageBox>("ImageBox", run.mBounds, MyGUI::Align::Default);
                picture->setNeedMouseFocus(false);
                picture->setImageTexture(run.mImage);
                const auto size = MyGUI::texture_utility::getTextureSize(run.mImage);
                picture->setImageCoord({ 0, 0, std::min(size.width, run.mSource.width),
                    std::min(size.height, run.mSource.height) });
            }
        }
    }
}
