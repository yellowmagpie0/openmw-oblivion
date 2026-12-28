#include "dialogs.hpp"
#include "paneldialog.hpp"
#include "characterdata.hpp"
#include "recordlabels.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/statemanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwgui/confirmationdialog.hpp>
#include <apps/openmw/mwgui/savegamedialog.hpp>
#include <apps/openmw/mwstate/character.hpp>
#include <apps/openmw/mwworld/datetimemanager.hpp>
#include <components/misc/timeconvert.hpp>

#include <MyGUI_ImageBox.h>
#include <MyGUI_InputManager.h>
#include <MyGUI_ITexture.h>

#include <algorithm>
#include <format>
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
            int mPending = -1;

            std::string newSave() const
            {
                return mView->string("_new") + " " + mView->string("_save");
            }

            void populate() override
            {
                auto state = Environment::get().getStateManager();
                mSlots.clear();
                mShown = nullptr;
                mPending = -1;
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
                if (!mLoad)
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
                else if (!mLoad)
                {
                    auto& world = *Environment::get().getWorld();
                    info = std::format("{}\n{}", world.getCellName(), dateTime(world.getTimeManager()->getEpochTimeStamp()));
                }
                mView->set(mPrefixName + "_text", "string", std::move(info));
            }

            void hover(int) override
            {
                preview();
                Panel::redraw();
            }

            void saveOrLoad()
            {
                if (mPending < 0 || mPending >= mCount)
                    return;
                const auto row = mSlots[mPending];
                auto& env = Environment::get();
                auto state = env.getStateManager();
                if (mLoad && !row.mSlot)
                    return;
                mDialog.setVisible(false);
                env.getWindowManager()->removeGuiMode(GM_MainMenu);
                if (mLoad)
                    state->requestLoad(row.mOwner, row.mSlot->mPath);
                else
                {
                    auto& world = *env.getWorld();
                    const auto description = std::format("{}  {}", world.getCellName(),
                        dateTime(world.getTimeManager()->getEpochTimeStamp()));
                    state->saveGame(description, row.mSlot);
                }
            }

            void erase()
            {
                if (mPending < 0 || mPending >= mCount)
                    return;
                const auto row = mSlots[mPending];
                if (!row.mSlot)
                    return;
                // Erasing a slot invalidates iterators and may remove its
                // character. Do not reuse any cached slot or character.
                mSlots.clear();
                mShown = nullptr;
                Environment::get().getStateManager()->deleteGame(row.mOwner, row.mSlot);
                populate();
                redraw();
                if (mCount)
                    selectRow(mSelected);
                else
                    mDialog.setVisible(false);
            }

            void confirm(std::string text, void (SaveList::*action)())
            {
                auto* box = Environment::get().getWindowManager()->getConfirmationDialog();
                box->askForConfirmation(text);
                box->eventOkClicked.clear();
                box->eventCancelClicked.clear();
                box->eventOkClicked += MyGUI::newDelegate(this, action);
            }

            void requestDelete(int index)
            {
                if (index < 0 || index >= mCount || !mSlots[index].mSlot)
                    return;
                mPending = index;
                confirm(std::format("{} {}?", mView->string("_delete"), mSlots[index].mSlot->mProfile.mDescription),
                    &SaveList::erase);
            }

            void activate(int index) override
            {
                if (MyGUI::InputManager::getInstance().isShiftPressed())
                    return requestDelete(index);
                auto& env = Environment::get();
                mPending = index;
                if (mLoad && env.getStateManager()->getState() == MWBase::StateManager::State_Running)
                    confirm(textSetting(env.getWorld()->getStore(), "sLoadWhilePlaying"), &SaveList::saveOrLoad);
                else if (!mLoad && mSlots[index].mSlot)
                    confirm(std::format("{} {}?", mView->string("_save"), mSlots[index].mSlot->mProfile.mDescription),
                        &SaveList::saveOrLoad);
                else
                    saveOrLoad();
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
