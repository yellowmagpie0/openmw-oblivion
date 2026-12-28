#include "modewindow.hpp"
#include "numberpanel.hpp"
#include "characterdata.hpp"
#include "calendartext.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwgui/waitdialog.hpp>
#include <apps/openmw/mwworld/datetimemanager.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwworld/timestamp.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <components/esm4/loadbook.hpp>
#include <games/oblivion/world/oblivionownership.hpp>
#include <games/oblivion/world/obliviontrespass.hpp>

#include <SDL_gamecontroller.h>

#include <algorithm>
#include <array>
#include <format>

namespace Oblivion::Ui
{
    namespace
    {
        using MWBase::Environment;
        using namespace MWGui;

        const ESM4::Book* findBook(const MWWorld::ESMStore& store, std::uint32_t id)
        {
            const auto record = store.resolveEsm4RuntimeFormId(id);
            return record ? store.get<ESM4::Book>().search(*record) : nullptr;
        }

        std::string monthName(const MWWorld::ESMStore& store, int month)
        {
            // Only three month names are supplied as GMST overrides.
            // Each volume of 2920 is titled for its month in the calendar.
            constexpr std::array<std::string_view, 12> names{ "", "", "", "sMonthRainsHand", "", "sMonthMidYear",
                "", "", "sMonthHeartFire", "", "", "" };
            constexpr std::array<std::uint32_t, 12> volumes{ 0x243e4, 0x24538, 0x243d7, 0x2453f, 0x2454d, 0x24402,
                0x24534, 0x24547, 0x243f4, 0x243f5, 0x243d3, 0x243db };
            if (month < 0 || month >= static_cast<int>(volumes.size()))
                return {};
            if (!names[month].empty())
                if (auto name = textSetting(store, names[month]); !name.empty())
                    return name;
            if (const auto* book = findBook(store, volumes[month]))
            {
                const auto& title = book->mFullName;
                const auto start = title.find(", ");
                const auto end = title.rfind(" (");
                if (start != title.npos && end != title.npos && start + 2 < end)
                    return title.substr(start + 2, end - start - 2);
            }
            return {};
        }

        std::string weekday(const MWWorld::ESMStore& store, int day)
        {
            // Alval Uvani's Schedule lists the six weekdays in pairs,
            // followed by the first day of the next week.
            const auto* book = findBook(store, 0x66200);
            if (!book)
                return {};
            std::string_view text = book->mText;
            for (int i = 0; i < 4; ++i)
            {
                auto end = text.find(" -- ");
                if (end == text.npos)
                    return {};
                const auto start = text.substr(0, end).find_last_of("\n>");
                if (start == text.npos || start + 1 >= end)
                    return {};
                auto days = text.substr(start + 1, end - start - 1);
                if (days.size() > 64 || days.find('<') != days.npos)
                    return {};
                if (i == 3 && day == 0)
                    return std::string(days);
                const auto slash = days.find('/');
                if (slash == days.npos)
                    return {};
                if (i * 2 + 1 == day)
                    return std::string(days.substr(0, slash));
                if (i * 2 + 2 == day)
                    return std::string(days.substr(slash + 1));
                const auto next = text.find('\n', end);
                if (next == text.npos)
                    return {};
                text.remove_prefix(next + 1);
            }
            return {};
        }

        class WaitPage final : public NumberPanel
        {
            WaitDialog& mWait;

            void accept()
            {
                mBusy = true;
                redraw();
                mWait.startWaiting(value());
            }

        public:
            WaitPage(MyGUI::Widget& parent, MenuFactory menus, WaitDialog& wait, Command cancel)
                : NumberPanel(parent, menus, "menus/sleep_wait_menu.xml", "sleep", "sleep_wait",
                    [this] { accept(); }, std::move(cancel))
                , mWait(wait)
            {
                mWait.mReportProgress = [this](int cur, int total) {
                    mValue = total - cur;
                    redraw();
                };
            }

            void redraw() override
            {
                const auto world = Environment::get().getWorld();
                const auto& store = world->getStore();
                const auto date = world->getTimeManager()->getEpochTimeStamp();
                // Use the same day counter as the game's GetDayOfWeek command.
                const auto day = static_cast<unsigned>(world->getTimeStamp().getDay()) % 7;
                mView->set("sleepwaitmenu", "user0", mWait.usesBed() ? 2 : 1);
                // This panel survives closing. Release the Wait override so
                // the bed action uses the installed Rest button again.
                if (mWait.usesBed())
                    mView->reset("sleep_button_sleep_wait", "user0");
                else
                    mView->set("sleep_button_sleep_wait", "user0",
                        waitLabel(mView->string("_rest"), mView->string("_saveonrest"), mView->string("_saveonwait")));
                mView->set("sleep_scroll_disable", "target", mBusy ? 2 : 1);
                mView->set("game_info_1", "string", std::format("{} {}", weekday(store, day), gameTime(store, date)));
                mView->set("game_info_2", "string", calendarDate(store, date));
                NumberPanel::redraw();
            }
        };

        std::string_view accessError(MWWorld::World& world, const MWWorld::Ptr& bed)
        {
            const auto player = world.getPlayerPtr();
            // A public guild hall can contain a private bed. Conversely,
            // trespassing in the quarters also prevents waiting on foot.
            if (!player.isEmpty() && player.isInCell())
            {
                const auto* cell = player.getCell()->getCell();
                if (cell->isEsm4()
                    && MWWorld::oblivionActorTrespassing(world, player, {}, cell->getEsm4().mFormKey).value_or(false))
                    return bed.isEmpty() ? "Interface:WaitTrespass" : "Interface:SleepTrespass";
            }
            // Match the red sleep icon even when no one witnesses the attempt.
            if (!bed.isEmpty() && MWWorld::oblivionTakingIsTheft(world, bed))
                return "sNoSleepInOwnedBed";
            return {};
        }

        class WaitWindow final : public ModeWindow
        {
            WaitDialog& mWait;

            std::unique_ptr<Panel> makePanel() override
            {
                return std::make_unique<WaitPage>(*mMainWidget, mMenus, mWait, back);
            }

        public:
            WaitWindow(MenuFactory menus, WaitDialog& wait)
                : ModeWindow(menus)
                , mWait(wait)
            {
            }

            void setPtr(const MWWorld::Ptr& ptr) override
            {
                auto windows = Environment::get().getWindowManager();
                auto& world = dynamic_cast<MWWorld::World&>(*Environment::get().getWorld());
                if (!windows->getRestEnabled() || world.isPlayerInJail())
                {
                    windows->popGuiMode();
                    return;
                }
                if (const auto key = accessError(world, ptr); !key.empty())
                {
                    windows->popGuiMode();
                    if (const auto message = windows->getGameSettingString(key, {}); !message.empty())
                        windows->interactiveMessageBox(message, { "#{sOK}" });
                    return;
                }
                if (mWait.prepareRest(ptr))
                    static_cast<WaitPage&>(*mPanel).range(1, 24, 1);
            }

            void onFrame(float dt) override
            {
                // One full hour of package simulation can take longer than a frame.
                // Render its new clock and handle Cancel before advancing again.
                mWait.onFrame(mWait.isResting() ? std::min(dt, TimeAdvancer::sProgressStepDelay) : dt);
            }

            bool keyPress(MyGUI::KeyCode key, bool repeat) override
            {
                if (key != MyGUI::KeyCode::T)
                    return ModeWindow::keyPress(key, repeat);
                if (!repeat)
                    back();
                return true;
            }

            bool onControllerButtonEvent(const SDL_ControllerButtonEvent& event) override
            {
                if (event.button != SDL_CONTROLLER_BUTTON_START)
                    return ModeWindow::onControllerButtonEvent(event);
                Environment::get().getWindowManager()->pushGuiMode(GM_MainMenu);
                return true;
            }

            bool exit() override
            {
                mWait.clear();
                Environment::get().getWindowManager()->fadeScreenIn(.2f);
                return true;
            }

            std::string_view getWindowIdForLua() const override { return mWait.getWindowIdForLua(); }
        };
    }

    std::string gameTime(const MWWorld::ESMStore& store, const ESM::EpochTimeStamp& date)
    {
        const auto* orders = findBook(store, 0x301ad);
        return clockTime(static_cast<int>(date.mGameHour * 60),
            orders ? std::string_view(orders->mText) : std::string_view());
    }

    std::string calendarDate(const MWWorld::ESMStore& store, const ESM::EpochTimeStamp& date)
    {
        const auto month = monthName(store, date.mMonth);
        if (month.empty())
            return std::format("{}/{}/{}", date.mDay, date.mMonth + 1, date.mYear);
        const auto* journal = findBook(store, 0x7f3e7);
        const auto era = journal ? eraPrefix(journal->mText) : std::string_view{};
        return std::format("{} {}, {}{}", month, date.mDay, era, date.mYear);
    }

    std::string journalDate(const MWWorld::ESMStore& store, const ESM::EpochTimeStamp& date)
    {
        const auto month = monthName(store, date.mMonth);
        if (month.empty())
            return std::format("{}/{}/{}", date.mMonth + 1, date.mDay, date.mYear);

        const auto* journal = findBook(store, 0x7f3e7);
        const auto era = journal ? eraPrefix(journal->mText) : std::string_view{};
        // The Old Ways has the first and second, Rislav the Righteous
        // the twenty-third, and The Madness of Pelagius the eighth.
        const int example = ordinalExample(date.mDay);
        const auto* book = findBook(store, example == 23 ? 0x2440f : example == 8 ? 0x43f76 : 0x2458e);
        if (book)
            if (const auto ending = dayEnding(book->mText, example); !ending.empty())
                return std::format("{}{}{}, {}{}", date.mDay, ending, month, era, date.mYear);
        return std::format("{} {}, {}{}", month, date.mDay, era, date.mYear);
    }

    std::unique_ptr<MWGui::GameWindow> createWaitWindow(MWGui::MenuFactory menus, MWGui::WindowBase& controller)
    {
        return std::make_unique<WaitWindow>(menus, dynamic_cast<MWGui::WaitDialog&>(controller));
    }
}
