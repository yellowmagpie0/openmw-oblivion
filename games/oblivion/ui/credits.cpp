#include "creditlist.hpp"
#include "dialogs.hpp"
#include "paneldialog.hpp"
#include "tileview.hpp"

#include <components/vfs/manager.hpp>
#include <MyGUI_FontManager.h>
#include <MyGUI_Gui.h>
#include <MyGUI_IFont.h>
#include <MyGUI_ImageBox.h>
#include <MyGUI_TextBox.h>
#include <MyGUI_TextIterator.h>

#include <algorithm>
#include <cmath>
#include <iterator>

namespace Oblivion::Ui
{
    namespace
    {
        class CreditPage final : public Panel
        {
            std::vector<CreditLine> mLines;
            Command mBack;
            MyGUI::Widget* mFrame = nullptr;
            MyGUI::Widget* mRoll = nullptr;
            float mOffset = 0;
            float mStart = 0;
            float mVisible = 0;
            float mHeight = 0;
            bool mPaused = false;
            bool mMovie;

            void position()
            {
                mRoll->setPosition(0, -static_cast<int>(std::round(mOffset * mView->scale())));
            }

            void seek(float to)
            {
                mOffset = std::clamp(to, mStart, std::max(mStart, mHeight - mVisible * .75f));
                position();
            }

            void scroll(int delta) override { seek(mOffset + delta * 96); }

        public:
            CreditPage(MyGUI::Widget& parent, MWGui::MenuFactory menus, std::vector<CreditLine> lines, Command back)
                : Panel(parent, menus, "menus/options/credits_menu.xml")
                , mLines(std::move(lines))
                , mBack(std::move(back))
                , mMovie(menus.mVfs->exists(VFS::Path::NormalizedView("video/creditsmenu.bik")))
            {
                // The XML declares the origin of the roll. Its contents come from Credits.txt.
                bind("background", mBack);
                mView->set("credits_rect", "visible", 1);
                mFrame = mHost->createWidget<MyGUI::Widget>({}, {}, MyGUI::Align::Default);
                mFrame->setNeedMouseFocus(false);
                // The stock movie already includes this fixed heading.
                if (mMovie && mLines.front().mImage == "textures/menus/credits/tes_oblivion_logo.dds"
                    && mLines.size() > 1)
                    mLines.erase(mLines.begin());
            }

            void redraw() override
            {
                Panel::redraw();
                const float scale = mView->scale();
                const auto px = [scale](float n) { return static_cast<int>(std::round(n * scale)); };
                // Keep scrolling names between the logo and the lower frame
                // in the movie. Without the movie use the whole screen.
                const auto screen = mHost->getSize();
                const int top = mMovie ? screen.height * 36 / 100 : 0;
                const int bottom = mMovie ? screen.height * 82 / 100 : screen.height;
                mFrame->setCoord(0, top, screen.width, bottom - top);
                mVisible = mFrame->getHeight() / scale;
                mStart = mLines.front().mY - mVisible * .62f;
                if (mRoll)
                    MyGUI::Gui::getInstance().destroyWidget(mRoll);
                else
                    mOffset = mStart;
                mHeight = 0;
                for (const auto& row : mLines)
                    mHeight = std::max(mHeight, static_cast<float>(row.mY + row.mHeight));
                mRoll = mFrame->createWidget<MyGUI::Widget>({}, { 0, 0, mHost->getWidth(), px(mHeight + 64) },
                    MyGUI::Align::Default);
                mRoll->setNeedMouseFocus(false);
                const int centre = mHost->getWidth() / 2;
                for (const auto& row : mLines)
                {
                    const int height = std::max(1, px(row.mHeight));
                    const int anchor = centre + px(row.mX);
                    int width = px(row.mWidth);
                    MyGUI::Widget* widget;
                    if (row.mImage.empty())
                    {
                        auto* label = mRoll->createWidget<MyGUI::TextBox>(
                            "NormalText", { 0, 0, 16384, height * 2 }, MyGUI::Align::Default);
                        label->setFontName(sMenuFonts[row.mFont - 1]);
                        label->setFontHeight(height);
                        label->setTextAlign(MyGUI::Align::Left | MyGUI::Align::Top);
                        label->setCaption(MyGUI::TextIterator::toTagsString(row.mText));
                        const auto& c = row.mColour;
                        label->setTextColour({ c[0] / 255.f, c[1] / 255.f, c[2] / 255.f });
                        const auto maxWidth = mHost->getWidth() - px(40);
                        if (label->getTextSize().width > maxWidth && maxWidth > 0)
                            label->setFontHeight(std::max(1, height * maxWidth / label->getTextSize().width));
                        width = label->getTextSize().width + 2;
                        widget = label;
                    }
                    else
                    {
                        const VFS::Path::Normalized path(row.mImage);
                        if (!mMenus.mVfs->exists(path))
                            continue;
                        auto* logo = mRoll->createWidget<MyGUI::ImageBox>("ImageBox", {}, MyGUI::Align::Default);
                        logo->setImageTexture(path.value());
                        widget = logo;
                    }
                    const int left = row.mAlignment == CreditLine::Alignment::Left ? anchor
                        : row.mAlignment == CreditLine::Alignment::Right          ? anchor - width
                                                                                : anchor - width / 2;
                    widget->setNeedMouseFocus(false);
                    widget->setCoord(left, px(row.mY), width, row.mImage.empty() ? height * 2 : height);
                    widget->setAlpha(row.mColour[3] / 255.f);
                }
                position();
            }

            void update(float dt) override
            {
                if (mPaused)
                    return;
                mOffset += std::min(dt, .1f) * 60;
                if (mOffset > mHeight + 32)
                    mBack();
                else
                    position();
            }

            bool key(MyGUI::KeyCode code, bool repeat) override
            {
                using K = MyGUI::KeyCode;
                if (code == K::Space)
                {
                    if (!repeat)
                        mPaused = !mPaused;
                }
                else if (code == K::ArrowUp || code == K::ArrowDown)
                    seek(mOffset + (code == K::ArrowUp ? -96 : 96));
                else if (code == K::PageUp || code == K::PageDown)
                    seek(mOffset + (code == K::PageUp ? -.85f : .85f) * mVisible);
                else if (code == K::Home || code == K::End)
                    seek(code == K::Home ? mStart : mHeight);
                else if (code == K::Escape || code == K::Return || code == K::Backspace)
                    mBack();
                else
                    return false;
                return true;
            }

            bool controller(int button) override
            {
                switch (button)
                {
                    case SDL_CONTROLLER_BUTTON_A: return key(MyGUI::KeyCode::Space, false);
                    case SDL_CONTROLLER_BUTTON_DPAD_UP: return key(MyGUI::KeyCode::ArrowUp, false);
                    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return key(MyGUI::KeyCode::ArrowDown, false);
                    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return key(MyGUI::KeyCode::PageUp, false);
                    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return key(MyGUI::KeyCode::PageDown, false);
                    case SDL_CONTROLLER_BUTTON_START: return key(MyGUI::KeyCode::Return, false);
                    default: return false;
                }
            }
        };

        class CreditDialog final : public PanelDialog
        {
        public:
            CreditDialog(MWGui::MenuFactory menus, std::vector<CreditLine> rows)
            {
                mPanel = std::make_unique<CreditPage>(*mMainWidget, menus, std::move(rows), [this] { setVisible(false); });
            }
            bool exit() override { return true; }
        };
    }

    std::unique_ptr<MWGui::GameDialog> createCredits(MWGui::MenuFactory menus)
    {
        constexpr VFS::Path::NormalizedView path("credits.txt");
        if (!menus.mVfs->exists(path))
            return nullptr;
        const auto input = menus.mVfs->get(path);
        const std::string source(std::istreambuf_iterator<char>(*input), {});
        std::array<int, 5> heights{};
        for (std::size_t i = 0; i < heights.size(); ++i)
            heights[i] = MyGUI::FontManager::getInstance().getByName(sMenuFonts[i])->getDefaultHeight();
        auto rows = readCredits(source, heights);
        if (rows.empty())
            return nullptr;
        return std::make_unique<CreditDialog>(menus, std::move(rows));
    }
}
