#include "modewindow.hpp"
#include "booklayout.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwgui/bookrules.hpp>
#include <apps/openmw/mwgui/bookwindow.hpp>
#include <apps/openmw/mwgui/scrollwindow.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <components/esm4/loadbook.hpp>

#include <MyGUI_InputManager.h>
#include <SDL_gamecontroller.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace Oblivion::Ui
{
    namespace
    {
        using namespace MWGui;
        using MWBase::Environment;

        class ReadingPage final : public Panel
        {
            const bool mScroll;
            WindowBase& mController;
            MWWorld::Ptr mBook;
            std::array<MyGUI::Widget*, 2> mSheets{};
            BookLayout mLayout;
            MyGUI::IntSize mPaperSize;
            int mPosition = 0;
            int mLast = 0;
            int mLine = 1;

            bool canTake() const
            {
                const bool permitted = mScroll ? static_cast<ScrollWindow&>(mController).isInventoryAllowed()
                                               : static_cast<BookWindow&>(mController).isInventoryAllowed();
                if (!permitted || mBook.isEmpty() || mBook.getContainerStore())
                    return false;
                const auto* book = Environment::get().getESMStore()->get<ESM4::Book>().search(mBook.getCellRef().getRefId());
                return book && !(book->mData.flags & ESM4::Book::Flag_NoTake);
            }

            void take()
            {
                if (!canTake())
                    return;
                const auto& env = Environment::get();
                auto windows = env.getWindowManager();
                windows->playSound(ESM::RefId::stringRefId("Item Book Up"));
                MWClass::itemRules().mBooks->mTake(env.getWorld()->getPlayerPtr(), mBook);
                windows->removeGuiMode(mScroll ? GM_Scroll : GM_Book);
            }

            MyGUI::IntCoord paper(int i)
            {
                const auto tile = mScroll ? "book_scroll_window" : i == 0 ? "book_page_1_window" : "book_page_2";
                const auto text = mScroll ? "book_scroll_text" : i == 0 ? "book_page_1_text" : "book_page_2_text";
                auto bounds = mView->bounds(tile);
                const auto pixels = [&](const char* trait) {
                    return static_cast<int>(std::lround(mView->number(text, trait) * mView->scale()));
                };
                bounds.left += pixels("x");
                if (!mScroll)
                    bounds.top += pixels("y");
                if (const int width = pixels("wrapwidth"); width > 0)
                    bounds.width = width;
                // The page window is shorter than the printed page. Its text
                // tile supplies the actual pagination limit below the header.
                if (const int limit = pixels("wraplimit"); limit > 0)
                    bounds.height = limit;
                if (mScroll)
                {
                    const int bottom = mView->bounds("book_scroll_roller").top;
                    if (bottom > bounds.top)
                        bounds.height = std::min(bounds.height, bottom - bounds.top);
                }
                return bounds;
            }

            void typeset(const ESM4::Book& book)
            {
                const auto ink = mScroll ? "book_scroll_text" : "book_page_1_num";
                const auto channel = [&](const char* trait) { return mView->number(ink, trait) / 255.f; };
                const MyGUI::Colour colour(channel("red"), channel("green"), channel("blue"));
                const int line = std::max(1, static_cast<int>(std::lround(mView->number("bookmenu", "user7"))));
                const auto step = mView->number("book_scroll_bar", "user3");
                mLine = std::max(1, static_cast<int>(std::lround((step > 0 ? step : line) * mView->scale())));
                const auto text = mScroll ? "book_scroll_text" : "book_page_1_text";
                const auto logical = [&](const char* trait, int fallback) {
                    const auto size = mView->number(text, trait);
                    return std::max(1, static_cast<int>(std::lround(size > 0 ? size : fallback / mView->scale())));
                };
                const MyGUI::IntSize page(
                    logical("wrapwidth", mPaperSize.width), logical("wraplimit", mPaperSize.height));
                mLayout = typesetBook(*mMenus.mVfs, book.mText, page, mView->scale(), line, mScroll, colour);
                if (mScroll)
                {
                    mLayout.draw(*mSheets[0], 0);
                    // Keep a final scroll step clear above the roller. The
                    // script font's descenders extend below its baseline.
                    mLast = std::max(0, mLayout.mHeight + mLine - mPaperSize.height);
                }
                else
                {
                    mLast = (static_cast<int>(mLayout.mPages.size()) - 1) / 2;
                    mView->set("book_page_1_text", "pagecount", mLayout.mPages.size());
                }
                mPosition = std::clamp(mPosition, 0, mLast);
            }

            void display()
            {
                if (mScroll)
                {
                    mSheets[0]->getChildAt(0)->setPosition(0, -mPosition);
                    mView->set("book_scroll_bar", "visible", mLast ? 2 : 1);
                    mView->set("book_scroll_bar", "user2", mLast);
                    mView->set("book_scroll_bar", "user5", mPosition);
                    mView->set("book_scroll_bar", "user7", mPosition);
                    mView->set("book_scroll_bar", "user8", mPaperSize.height);
                }
                else
                {
                    mView->set("book_background", "_pagenum", mPosition * 2);
                    for (int i = 0; i < 2; ++i)
                        mLayout.draw(*mSheets[i], mPosition * 2 + i);
                    if (const auto* rules = MWClass::itemRules().mBooks; rules && rules->mPage)
                        rules->mPage(mBook, mPosition * 2 + 1, mLayout.mPages.size());
                }
                Panel::redraw();
            }

            void goTo(int position)
            {
                position = std::clamp(position, 0, mLast);
                if (position == mPosition)
                    return;
                if (!mScroll)
                    Environment::get().getWindowManager()->playSound(
                        ESM::RefId::stringRefId(position > mPosition ? "book page2" : "book page"));
                mPosition = position;
                display();
            }

            void scroll(int delta) override { goTo(mPosition + delta * (mScroll ? mLine : 1)); }

            void scrollTo(int y)
            {
                const auto bar = mView->bounds("book_scroll_bar");
                if (bar.height)
                    goTo(std::lround(float(y - bar.top) * mLast / bar.height));
            }

            void drag(MyGUI::Widget* sender, int, int y) override
            {
                if (mScroll && (sender == mView->button("book_scroll_bar")
                        || sender == mView->button("book_scroll_bar/vertical_scroll_marker")))
                    scrollTo(y);
            }

        public:
            ReadingPage(MyGUI::Widget& parent, MenuFactory menus, bool scrollMode, WindowBase& controller, Command close)
                : Panel(parent, menus, "menus/book_menu.xml")
                , mScroll(scrollMode)
                , mController(controller)
            {
                mView->set("bookmenu", "user0", mScroll ? 1 : 2);
                mView->set("book_scroll_window", "clipwindow", 1);
                for (auto* text : { "book_page_1_text", "book_page_2_text", "book_scroll_text" })
                    mView->set(text, "visible", 1);
                bind(mScroll ? "book_background_scroll" : "book_background", {});
                bind(mScroll ? "book_scroll_exit" : "book_exit", std::move(close));
                bind(mScroll ? "book_scroll_take" : "book_take", [this] { take(); });
                if (mScroll)
                {
                    bind("book_scroll_bar", [this] { scrollTo(MyGUI::InputManager::getInstance().getMousePosition().top); });
                    bind("book_scroll_bar/vertical_scroll_top", [this] { scroll(-1); });
                    bind("book_scroll_bar/vertical_scroll_bottom", [this] { scroll(1); });
                    bind("book_scroll_bar/vertical_scroll_marker", {});
                }
                else
                {
                    bind("book_prev", [this] { scroll(-1); });
                    bind("book_next", [this] { scroll(1); });
                }

                for (int i = 0; i < (mScroll ? 1 : 2); ++i)
                {
                    mSheets[i] = mHost->createWidget<MyGUI::Widget>(
                        MyGUI::WidgetStyle::Overlapped, {}, {}, MyGUI::Align::Default);
                    mSheets[i]->setNeedMouseFocus(false);
                }
            }

            void clear() override
            {
                mPosition = mLast = 0;
                mBook = {};
                mPaperSize = {};
                mLayout = {};
            }

            void close() override
            {
                Panel::close();
                if (!Environment::get().getWindowManager()->containsMode(mScroll ? GM_Scroll : GM_Book))
                    clear();
            }

            void read(const MWWorld::Ptr& ptr)
            {
                clear();
                mBook = ptr;
                redraw();
                setFocus(mScroll ? "book_scroll_exit" : mLast > 0 ? "book_next" : "book_exit");
            }

            void redraw() override
            {
                if (mBook.isEmpty())
                    return;
                const auto* book = Environment::get().getESMStore()->get<ESM4::Book>().search(mBook.getCellRef().getRefId());
                if (!book)
                    throw std::runtime_error("Missing book record");
                mView->set("bookmenu", "user3", canTake() ? 2 : 1);
                Panel::redraw();
                mSheets[0]->setCoord(paper(0));
                if (!mScroll)
                    mSheets[1]->setCoord(paper(1));
                if (mSheets[0]->getSize() != mPaperSize)
                {
                    mPaperSize = mSheets[0]->getSize();
                    typeset(*book);
                }
                display();
            }

            bool key(MyGUI::KeyCode code, bool repeat) override
            {
                using Key = MyGUI::KeyCode;
                if (code == Key::Home || code == Key::End)
                    goTo(code == Key::Home ? 0 : mLast);
                else if (code == Key::ArrowLeft || code == Key::ArrowUp)
                    scroll(-1);
                else if (code == Key::ArrowRight || code == Key::ArrowDown)
                    scroll(1);
                else if (code == Key::PageUp || code == Key::PageDown || code == Key::Space)
                {
                    const int distance = mScroll ? std::max(1, mPaperSize.height - mLine) : 1;
                    goTo(mPosition + (code == Key::PageUp ? -distance : distance));
                }
                else if (code == Key::T)
                {
                    if (!repeat)
                        take();
                }
                else
                    return false;
                return true;
            }

            bool controller(int button) override
            {
                switch (button)
                {
                    case SDL_CONTROLLER_BUTTON_X:
                    case SDL_CONTROLLER_BUTTON_A: take(); return true;
                    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return key(MyGUI::KeyCode::PageUp, false);
                    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return key(MyGUI::KeyCode::PageDown, false);
                    case SDL_CONTROLLER_BUTTON_DPAD_UP:
                    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: scroll(-1); return true;
                    case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
                    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: scroll(1); return true;
                    default: return false;
                }
            }
        };

        class ReadingWindow final : public ModeWindow
        {
            WindowBase& mController;
            bool mScroll;

            std::unique_ptr<Panel> makePanel() override
            {
                return std::make_unique<ReadingPage>(*mMainWidget, mMenus, mScroll, mController, back);
            }

        public:
            ReadingWindow(MenuFactory menus, WindowBase& controller, bool scroll)
                : ModeWindow(menus)
                , mController(controller)
                , mScroll(scroll)
            {
            }
            void setPtr(const MWWorld::Ptr& ptr) override { static_cast<ReadingPage&>(*mPanel).read(ptr); }
            void cycle(bool next) override
            {
                keyPress(next ? MyGUI::KeyCode::PageDown : MyGUI::KeyCode::PageUp, false);
            }
            std::string_view getWindowIdForLua() const override { return mController.getWindowIdForLua(); }
        };
    }

    std::unique_ptr<MWGui::GameWindow> createReadingWindow(
        MWGui::MenuFactory menus, MWGui::WindowBase& controller, bool scroll)
    {
        return std::make_unique<ReadingWindow>(menus, controller, scroll);
    }
}
