#include "dialogs.hpp"
#include "paneldialog.hpp"
#include "characterdata.hpp"
#include "recordlabels.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/statemanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwgui/mainmenu.hpp>
#include <apps/openmw/mwgui/savegamedialog.hpp>
#include <apps/openmw/mwstate/character.hpp>
#include <apps/openmw/mwworld/datetimemanager.hpp>
#include <components/misc/timeconvert.hpp>

#include <MyGUI_ImageBox.h>
#include <MyGUI_InputManager.h>
#include <MyGUI_ITexture.h>

#include <algorithm>
#include <format>
#include <set>
#include <vector>

namespace Oblivion::Ui
{
    namespace
    {
        using namespace MWGui;
        using MWBase::Environment;

        struct Row
        {
            const MWState::Character* mOwner;
            const MWState::Slot* mSlot;
        };

        std::string dateTime(const ESM::EpochTimeStamp& date)
        {
            const auto minutes = static_cast<int>(date.mGameHour * 60);
            return std::format("{}/{}/{}   {:02}:{:02}", date.mMonth + 1, date.mDay, date.mYear,
                minutes / 60, minutes % 60);
        }

        class SaveList final : public ListPanel
        {
            GameDialog& mDialog;
            bool mLoad;
            std::string mPrefixName;
            std::string mPlayTime;
            std::string mDay;
            std::vector<Row> mSlots;
            const MWState::Slot* mShown = nullptr;
            MyGUI::ImageBox* mImage;
            std::unique_ptr<MyGUI::ITexture> mTexture;

            std::string newSave() const
            {
                return mView->string("_new") + " " + mView->string("_save");
            }

            std::string slotName(const Row& row) const
            {
                if (row.mSlot && !row.mSlot->mProfile.mDescription.empty())
                    return row.mSlot->mProfile.mDescription;

                std::set<std::string_view> used;
                for (const auto& current : mSlots)
                    if (current.mSlot)
                        used.insert(current.mSlot->mProfile.mDescription);
                const auto prefix = mView->string("_save");
                for (std::size_t i = 1;; ++i)
                {
                    auto name = std::format("{} {}", prefix, i);
                    if (!used.contains(name))
                        return name;
                }
            }

            void populate() override
            {
                auto state = Environment::get().getStateManager();
                mSlots.clear();
                mShown = nullptr;
                // Save into the active character only. Loading lists all
                // characters and retains the owner of each individual slot.
                auto* current = mLoad ? nullptr : state->getCurrentCharacter();
                for (auto it = state->characterBegin(); it != state->characterEnd(); ++it)
                    if (mLoad || &*it == current)
                        for (const auto& slot : *it)
                            if (slot.mProfile.mGameProfile == ESM::GameProfile::Oblivion)
                                mSlots.push_back({ &*it, &slot });
                std::stable_sort(mSlots.begin(), mSlots.end(), [](const Row& left, const Row& right) {
                    return left.mSlot->mTimeStamp > right.mSlot->mTimeStamp;
                });
                // A null slot is the New Save command on the save page
                // and a read-only status row on an empty load page.
                if (!mLoad || mSlots.empty())
                    mSlots.insert(mSlots.begin(), { current, nullptr });
                mCount = static_cast<int>(mSlots.size());
                mView->set(mPrefixName + "_list_pane", "childcount", mCount);
                mView->set(mPrefixName + "_list_pane", "child_count", mCount);
            }

            void display(int index, const std::string& tile, MyGUI::Button*) override
            {
                const auto* slot = mSlots[index].mSlot;
                std::string label;
                int zoom = 100;
                if (slot)
                {
                    const auto& profile = slot->mProfile;
                    const auto& description = profile.mDescription.empty() ? profile.mPlayerCellName : profile.mDescription;
                    // Keep the list's two lines separate from the selected
                    // character and save date in the screenshot pane.
                    const int seconds = static_cast<int>(std::clamp(profile.mTimePlayed, 0., 1.e9));
                    label = std::format("{} - {} {}", description, mView->string("_level"), profile.mPlayerLevel);
                    if (label.size() > 24)
                        zoom = 76;
                    label += std::format("\n{}{:02}:{:02}:{:02}", mPlayTime,
                        seconds / 3600, (seconds / 60) % 60, seconds % 60);
                }
                else if (mLoad)
                    label = Environment::get().getWindowManager()->getGameSettingString(
                        "Interface:NoSavedGames", mView->string("_none"));
                else
                    label = newSave();
                mView->set(tile, "user0", index);
                mView->set(tile + "/save_game_name", "zoom", zoom);
                mView->set(tile, "user3", std::move(label));
                mView->set(tile, "user10", !slot ? 2 : 1);
                mView->set(tile, "focusinset", 2);
                mView->set(tile, "clipwindow", 2);
            }

            void preview()
            {
                const auto* slot = mCount ? mSlots[mSelected].mSlot : nullptr;
                if (mShown != slot)
                {
                    mShown = slot;
                    if (slot)
                        showSaveScreenshot(*slot, *mImage, mTexture);
                }
                mImage->setVisible(slot && mTexture);
                if (!mLoad)
                    mView->set("savemenu", "user0", slot ? 2 : 1);
                std::string info;
                if (slot)
                {
                    const auto& p = slot->mProfile;
                    info = std::format("{}\n{} {}\n{}\n{}\n{}",
                        p.mPlayerName, mView->string("_level"), p.mPlayerLevel, p.mPlayerCellName,
                        p.mCurrentDay > 0 ? std::format("{} {}", mDay, p.mCurrentDay) : dateTime(p.mInGameTime),
                        Misc::fileTimeToString(slot->mTimeStamp, "%m/%d/%Y %H:%M"));
                }
                mView->set(mPrefixName + "_text", "string", std::move(info));
            }

            void hover(int) override
            {
                preview();
                Panel::redraw();
            }

            void saveOrLoad(int index)
            {
                const auto row = mSlots[index];
                auto& env = Environment::get();
                auto state = env.getStateManager();
                if (mLoad && !row.mSlot)
                    return;
                mDialog.setVisible(false);
                if (mLoad)
                {
                    env.getWindowManager()->removeGuiMode(GM_MainMenu);
                    state->requestLoad(row.mOwner, row.mSlot->mPath);
                }
                else
                {
                    // Keep Pause open after saving. Copy the name before
                    // the state manager updates or reallocates the slots.
                    const auto description = slotName(row);
                    state->saveGame(description, row.mSlot);
                }
            }

            std::string question(int index, bool deleting, bool running) const
            {
                auto text = textSetting(*Environment::get().getESMStore(), "sLoadWhilePlaying");
                if (mLoad && !deleting && running && !text.empty())
                    return text;
                // The title asks the same question without the in-game
                // warning. The instructions supply the other two verbs.
                if (const auto end = text.find('?'); end != std::string::npos)
                {
                    text.resize(end + 1);
                    if (mLoad && !deleting)
                        return text;
                    const auto action = recordWord(mView->string("_savemenuinstructions"),
                        deleting ? "Delete" : "Overwrite");
                    const auto object = recordWord(mView->string("_loadmenuinstructions"), "Save game");
                    constexpr std::string_view phrase = "load this game";
                    const auto at = text.find(phrase);
                    if (!action.empty() && !object.empty() && at != std::string::npos)
                    {
                        const auto start = at + phrase.find(' ');
                        const auto middle = text.substr(start, at + phrase.rfind(' ') + 1 - start);
                        text.replace(at, phrase.size(), Misc::StringUtils::lowerCase(action) + middle
                            + Misc::StringUtils::lowerCase(object));
                        return text;
                    }
                }
                const auto verb = mView->string(deleting ? "_delete" : mLoad ? "_load" : "_save");
                return std::format("{} {}?", verb, mSlots[index].mSlot->mProfile.mDescription);
            }

            bool confirm(int index, bool deleting)
            {
                const auto& env = Environment::get();
                // A lethal script can still have its message open over
                // inventory. Use Pause's live-player check so Load offers
                // the same confirmation as after a death in the world.
                const bool running = MainMenu::canResumeGame(true);
                const bool yesFirst = !deleting && mLoad && !running;
                auto windows = env.getWindowManager();
                windows->interactiveMessageBox(question(index, deleting, running),
                    { yesFirst ? "#{sYes}" : "#{sNo}", yesFirst ? "#{sNo}" : "#{sYes}" }, true, 0);
                return windows->readPressedButton() == (yesFirst ? 0 : 1);
            }

            void requestDelete(int index)
            {
                if (index < 0 || index >= mCount || !mSlots[index].mSlot || !confirm(index, true))
                    return;
                const auto row = mSlots[index];
                // Erasing a slot invalidates iterators and may remove its
                // character. Do not reuse any cached slot or character.
                mSlots.clear();
                mShown = nullptr;
                Environment::get().getStateManager()->deleteGame(row.mOwner, row.mSlot);
                populate();
                redraw();
                selectRow(mSelected);
                const auto windows = Environment::get().getWindowManager();
                if (const auto message = windows->getGameSettingString("Interface:SaveDeleted", {}); !message.empty())
                    windows->messageBox(message);
            }

            void activate(int index) override
            {
                if (index < 0 || index >= mCount || (mLoad && !mSlots[index].mSlot))
                    return;
                if (MyGUI::InputManager::getInstance().isShiftPressed())
                    return requestDelete(index);
                if (!mSlots[index].mSlot || confirm(index, false))
                    saveOrLoad(index);
            }

        public:
            SaveList(GameDialog& dialog, MyGUI::Widget& parent, MenuFactory menus, bool load)
                : ListPanel(parent, menus, load ? "menus/options/load_menu.xml" : "menus/options/save_menu.xml")
                , mDialog(dialog)
                , mLoad(load)
                , mPrefixName(load ? "load" : "save")
                , mImage(mHost->createWidget<MyGUI::ImageBox>(MyGUI::WidgetStyle::Overlapped, "ImageBox", {},
                      MyGUI::Align::Default))
            {
                const RecordLabels labels{ *Environment::get().getESMStore() };
                mPlayTime = textSetting(labels.mStore, "sPlayTime");
                if (mPlayTime.empty())
                {
                    const auto play = labels.reply(0x7302f, "Play");
                    const auto time = labels.reply(0x335d9, "Time");
                    if (!play.empty() && !time.empty())
                        mPlayTime = play + " " + time;
                }
                if (!mPlayTime.empty())
                    mPlayTime += mPlayTime.back() == ':' ? " " : ": ";
                mDay = textSetting(labels.mStore, "sDay");
                if (mDay.empty())
                    mDay = labels.reply(0x1ca78, "Day");
                mImage->setNeedMouseFocus(false);
                // The scrollbar is outside the list's clip rectangle in
                // the PC files. Clip each of the six recycled rows instead.
                mView->set(mPrefixName + "_list", "clipwindow", 1);
                mView->set(mPrefixName + "_picture", "visible", 1);
                mView->set(mPrefixName + "_text", "wrapwidth", 458);
                makeList(mPrefixName + "_game_template", mPrefixName + "_list_pane", 6,
                    mPrefixName + "_scroll_bar");
                bind(load ? "load_return_button" : "save_button_return", [this] { mDialog.setVisible(false); });
            }

            ~SaveList() override { mImage->setRenderItemTexture(nullptr); }

            void open() override
            {
                mHost->setVisible(true);
                populate();
                redraw();
                if (mCount)
                    selectRow(0);
            }

            void redraw() override
            {
                ListPanel::redraw();
                const auto frame = mView->bounds(mPrefixName + "_picture_background");
                const int edge = std::max(1, static_cast<int>(5 * mView->scale()));
                mImage->setCoord(frame.left + edge, frame.top + edge, std::max(0, frame.width - edge * 2),
                    std::max(0, frame.height - edge * 2));
                preview();
                Panel::redraw();
            }

            bool key(MyGUI::KeyCode code, bool repeat) override
            {
                if (code == MyGUI::KeyCode::Delete)
                {
                    if (!repeat)
                        requestDelete(mSelected);
                    return true;
                }
                if (code == MyGUI::KeyCode::ArrowLeft || code == MyGUI::KeyCode::ArrowRight)
                    return false;
                return ListPanel::key(code, repeat);
            }

            bool controller(int button) override
            {
                if (button == SDL_CONTROLLER_BUTTON_X)
                    return key(MyGUI::KeyCode::Delete, false);
                return ListPanel::controller(button);
            }
        };

        class SaveDialog final : public PanelDialog
        {
        public:
            SaveDialog(MenuFactory menus, bool load)
            {
                mPanel = std::make_unique<SaveList>(*this, *mMainWidget, menus, load);
            }
        };
    }

    std::unique_ptr<MWGui::GameDialog> createSavePage(MWGui::MenuFactory menus, bool load)
    {
        return std::make_unique<SaveDialog>(menus, load);
    }
}
