#include "mappage.hpp"
#include "calendartext.hpp"
#include "oblivionjournalwindow.hpp"
#include "recordlabels.hpp"
#include "windows.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/inputmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwgui/mapwindow.hpp>
#include <apps/openmw/mwrender/localmap.hpp>
#include <apps/openmw/mwworld/datetimemanager.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <components/esm4/loadqust.hpp>
#include <components/myguiplatform/myguitexture.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/resource/scenemanager.hpp>
#include <components/shader/shadermanager.hpp>

#include <osg/StateSet>
#include <osg/Texture2D>

#include <MyGUI_ImageBox.h>
#include <MyGUI_InputManager.h>
#include <MyGUI_RenderManager.h>
#include <MyGUI_Window.h>
#include <SDL_gamecontroller.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace Oblivion::Ui
{
    namespace
    {
        using namespace MWGui;
        using Quest = MWWorld::OblivionJournalQuest;

        void setupLocalMap(MapWindow& map, MenuView& view)
        {
            // The local map slot is empty in the XML. Its own paper must
            // cover the book fold even where no map tiles have been explored.
            if (auto* slot = view.button("map_local_map_window"))
            {
                auto* paper = slot->createWidget<MyGUI::ImageBox>(
                    "ImageBox", { 0, 0, slot->getWidth(), slot->getHeight() }, MyGUI::Align::Stretch);
                paper->setImageTexture("textures/menus/map/local/mappaper01.dds");
                paper->setNeedMouseFocus(false);
            }
            auto& shaders = MWBase::Environment::get().getResourceSystem()->getSceneManager()->getShaderManager();
            auto vertex = shaders.getShader("gui.vert");
            auto fragment = shaders.getShader("oblivionlocalmap.frag");
            if (!vertex || !fragment)
                return;
            auto program = shaders.getProgram(vertex, fragment);
            const auto channel = [&](const char* name) { return view.number("map_world_icon_text", name) / 255.f; };
            const osg::Vec3f ink(channel("red"), channel("green"), channel("blue"));
            map.setTileRenderer([program, ink](osg::Texture2D& texture, osg::Texture2D* fog,
                                    const MWRender::LocalMapDepth* depth) {
                osg::ref_ptr<osg::StateSet> state = new osg::StateSet;
                state->setAttributeAndModes(program, osg::StateAttribute::ON);
                state->addUniform(new osg::Uniform("diffuseMap", 0));
                state->addUniform(new osg::Uniform("useExploration", fog != nullptr));
                state->addUniform(new osg::Uniform("exploration", 1));
                if (fog)
                    state->setTextureAttribute(1, fog);
                state->addUniform(new osg::Uniform("depthToTexels", depth ? depth->mDepthToTexels : 0.f));
                state->addUniform(new osg::Uniform("depthMap", 2));
                if (depth)
                    state->setTextureAttribute(2, depth->mTexture);
                state->addUniform(new osg::Uniform("ink", ink));
                state->addUniform(new osg::Uniform("texel",
                    osg::Vec2f(1.f / texture.getTextureWidth(), 1.f / texture.getTextureHeight())));
                return std::make_unique<MyGUIPlatform::OSGTexture>(&texture, state);
            });
        }

        struct JournalRow
        {
            const Quest* mQuest;
            std::string mText;
            std::string mDate;
            int mTop = 0;
        };

        class MapPage final : public Panel
        {
            MapWindow& mMap;
            OblivionJournalWindow& mJournal;
            std::vector<Quest> mQuests;
            std::vector<JournalRow> mRows;
            std::size_t mCreated = 0;
            int mTab = 1;
            int mSelected = 0;
            int mOffset = 0;
            int mHeight = 0;
            int mWindowHeight = 0;
            bool mLayout = false;
            float mPanX = 0;
            float mPanY = 0;
            float mZoomDelay = 0;
            const Quest* mDetail = nullptr;
            bool mFromCurrent = false;
            ESM::FormKey mCurrent;

            static std::string entry(int i) { return "quest" + std::to_string(i); }

            std::string heading() const
            {
                auto& world = *MWBase::Environment::get().getWorld();
                if (mTab <= 2)
                    return std::string(world.getCellName());
                const RecordLabels words{ world.getStore() };
                const auto title = mTab == 3 ? recordWord(mView->string("_activeeffects"), "Active")
                    : mTab == 4 ? words.book(0x831b0, "Current") : words.reply(0x2acbf, "Completed");
                const auto noun = mTab == 3 ? recordWord(mView->string("_questadded"), "Quest")
                                            : words.book(0x2456f, "Quests");
                if (title.empty() || noun.empty())
                    return mView->string("_questtitlename");
                return title + " " + noun;
            }

            void add(const Quest& quest, const MWWorld::OblivionJournalStep* step)
            {
                std::string text = step ? step->mText : std::string{};
                expandActionNames(text);
                mRows.push_back({ &quest, std::move(text), step ? mJournal.entryDate(quest.mQuest, *step) : "" });
            }

            void fillJournal()
            {
                mRows.clear();
                mOffset = mSelected = 0;
                if (mTab == 3 && !mDetail)
                {
                    const auto it = std::ranges::find(mQuests, mCurrent, &Quest::mQuest);
                    if (it != mQuests.end() && !it->mFinished)
                        mDetail = &*it;
                }
                if (mDetail)
                {
                    for (auto it = mDetail->mSteps.rbegin(); it != mDetail->mSteps.rend(); ++it)
                        if (!it->mText.empty())
                            add(*mDetail, &*it);
                    if (mRows.empty())
                        add(*mDetail, nullptr);
                }
                else if (mTab >= 4)
                {
                    for (const auto& quest : mQuests)
                        if (quest.mFinished == (mTab == 5))
                            add(quest, quest.mSteps.empty() ? nullptr : &quest.mSteps.back());
                }
                while (mCreated < mRows.size())
                {
                    const auto i = static_cast<int>(mCreated);
                    const auto tile = entry(i);
                    if (!mView->instantiate("map_item_template", "map_log_window_pane", tile))
                        throw std::runtime_error("Missing map quest entry template");
                    // History entries are read-only. Map and Back have
                    // their own targets outside the scrolling pane.
                    bind(tile, [this, i] {
                        if (!mDetail)
                            selectQuest(i);
                    }, [this, i] { mSelected = i; });
                    ++mCreated;
                }
                mView->set("map_log_window_pane", "user0", mRows.size());
                mView->set("map_log_back", "visible", mDetail && mTab > 3 ? 2 : 1);
                mView->set("map_log_mapit", "visible", mTab == 3 ? 2 : 1);
                mView->set("map_hint_a", "visible", mTab >= 4 && !mDetail && !mRows.empty() ? 2 : 1);
                mView->set("mapmenu", "user3", mDetail ? mDetail->mTitle : "");
                const auto& store = MWBase::Environment::get().getWorld()->getStore();
                for (std::size_t i = 0; i < mCreated; ++i)
                {
                    const auto tile = entry(i);
                    mView->set(tile, "visible", i < mRows.size() ? 2 : 1);
                    if (i >= mRows.size())
                        continue;
                    const auto& row = mRows[i];
                    const auto& quest = *row.mQuest;
                    const auto* record = store.search<ESM4::Quest>(quest.mQuest);
                    const auto icon = record && !record->mFileName.empty() ? record->mFileName : "quest/icon_miscellaneous.dds";
                    mView->set(tile, "user1", quest.mTitle);
                    mView->set(tile, "user2", row.mDate);
                    mView->set(tile, "user3", row.mText);
                    mView->set(tile, "user4", "menus/icons/" + icon);
                    mView->set(tile, "user6", !mDetail && quest.mQuest == mCurrent ? 2 : 1);
                    mView->set(tile, "listindex", i);
                }
                mLayout = true;
            }

            void changePage(int tab, const Quest* detail = nullptr)
            {
                const bool returning = (mTab == 5 && tab == 5) || (mFromCurrent && tab == 4);
                const auto* previous = returning && !detail ? mDetail : nullptr;
                mPanX = mPanY = mZoomDelay = 0;
                if (mTab <= 2)
                    mMap.closeMapPage();
                mTab = (tab + 4) % 5 + 1;
                mFromCurrent = mTab == 3 && detail;
                mDetail = detail;
                mView->set("mapmenu", "user1", heading());
                mView->set("map_background", "user0", mTab);
                mView->set("map_world_icon_paper", "visible", 1);
                mView->set("selected_icon", "visible", 1);
                fillJournal();
                redraw();
                if (previous)
                {
                    const auto it = std::ranges::find(mRows, previous, &JournalRow::mQuest);
                    if (it != mRows.end())
                        focusRow(static_cast<int>(it - mRows.begin()));
                }
            }

            void showObjective()
            {
                const auto objective = mJournal.refreshObjective();
                mMap.setQuestObjective(objective);
                const bool local = objective && std::ranges::any_of(objective->mDestinations,
                    [](const auto& dest) { return dest.mInCurrentInterior && dest.mNearby; });
                changePage(local ? 1 : 2);
                mMap.centerMapPage(true);
            }

            void chooseWaypoint(const ESM::CustomMarker& point)
            {
                const auto windows = MWBase::Environment::get().getWindowManager();
                const bool exists = mMap.waypoint() != nullptr;
                const auto command = mView->string("_setmarker");
                const auto question = windows->getGameSettingString(
                    exists ? "Interface:MoveMarkerQuestion" : "Interface:SetMarkerQuestion", command);
                std::vector<std::string> choices;
                if (exists)
                {
                    if (!windows->getGameSettingString("Interface:LeaveMarker", {}).empty())
                        choices = { "#{Interface:MoveMarker}", "#{Interface:LeaveMarker}", "#{Interface:RemoveMarker}" };
                    else
                        choices = { mView->string("_move"), "#{sCancel}", mView->string("_remove") };
                }
                else if (!windows->getGameSettingString("sYes", {}).empty()
                    && !windows->getGameSettingString("sNo", {}).empty())
                    choices = { "#{sYes}", "#{sNo}" };
                else
                    choices = { "#{sOK}", "#{sCancel}" };
                windows->interactiveMessageBox(std::string(question), choices, true, 0);
                const int choice = windows->readPressedButton();
                if (choice == 0)
                    mMap.setWaypoint(point);
                else if (exists && choice == 2)
                    mMap.setWaypoint(std::nullopt);
            }

            void selectQuest(int index)
            {
                if (mTab == 3)
                    return showObjective();
                if (index < 0 || index >= static_cast<int>(mRows.size()))
                    return;
                const auto* quest = mRows[index].mQuest;
                if (mTab == 4)
                {
                    mJournal.trackQuest(quest->mQuest);
                    mCurrent = quest->mQuest;
                    mMap.setQuestObjective(mJournal.refreshObjective());
                    changePage(3, quest);
                }
                else if (!mDetail)
                    changePage(mTab, quest);
                else
                    changePage(mTab);
            }

            void showLabel()
            {
                auto* marker = mMap.mapPageMarker();
                mView->set("map_world_icon_paper", "visible", marker ? 2 : 1);
                mView->set("selected_icon", "visible", marker ? 2 : 1);
                const bool travel = marker && marker->getUserString("TravelEnabled") == "true";
                mView->set("map_world_icon_paper", "user6", travel ? 2 : 1);
                mView->set("map_hint_a", "visible", travel && mTab == 2 ? 2 : 1);
                if (marker)
                {
                    const auto pos = marker->getAbsoluteCoord();
                    const float scale = mView->scale();
                    mView->set("map_world_icon_paper", "user1", pos.left / scale);
                    mView->set("map_world_icon_paper", "user2", pos.top / scale);
                    mView->set("map_world_icon_paper", "string",
                        std::string(marker->getUserString("Caption_TextOneLine")));
                    mView->set("selected_icon", "filename", std::string(marker->getUserString("MapIcon")));
                    mView->set("selected_icon", "x", pos.left / scale);
                    mView->set("selected_icon", "y", pos.top / scale);
                    mView->set("selected_icon", "width", pos.width / scale);
                    mView->set("selected_icon", "height", pos.height / scale);
                }
                mView->render(mHost->getWidth(), mHost->getHeight());
            }

            int maximumOffset() const { return std::max(0, mHeight - mWindowHeight); }

            int rowBottom(int index) const
            {
                return index + 1 < static_cast<int>(mRows.size()) ? mRows[index + 1].mTop : mHeight;
            }

            void scrollTo(int offset, bool keyboard)
            {
                if (mTab < 3 || mRows.empty())
                    return;
                mOffset = std::clamp(offset, 0, maximumOffset());
                // Never let Enter act on a quest scrolled out of the book.
                if (keyboard || rowBottom(mSelected) <= mOffset || mRows[mSelected].mTop >= mOffset + mWindowHeight)
                {
                    const int middle = mOffset + mWindowHeight / 2;
                    const auto it = std::ranges::upper_bound(mRows, middle, {}, &JournalRow::mTop);
                    mSelected = std::max(0, static_cast<int>(it - mRows.begin()) - 1);
                }
                redraw();
                if (keyboard)
                    setFocus(entry(mSelected));
            }

            void scroll(int delta) override { scrollTo(mOffset + delta * 40, false); }

            void drag(MyGUI::Widget* sender, int, int y) override
            {
                if (sender == mView->button("map_log_scroll_bar/vertical_scroll_marker")
                    || sender == mView->button("map_log_scroll_bar"))
                {
                    const auto bar = mView->bounds("map_log_scroll_bar");
                    if (bar.height > 0)
                        scrollTo(maximumOffset() * (y - bar.top) / bar.height, false);
                }
            }

            void focusRow(int index)
            {
                if (mRows.empty())
                    return;
                mSelected = std::clamp(index, 0, static_cast<int>(mRows.size()) - 1);
                // The installed row template centers short entries.
                mOffset = static_cast<int>(mView->number(entry(mSelected), "xscroll"));
                if (index >= static_cast<int>(mRows.size()))
                    mOffset = maximumOffset();
                redraw();
                setFocus(entry(mSelected));
            }

            void moveSelection(int delta)
            {
                if (mRows.empty())
                    return;
                // The D-pad must be able to read the end of a long entry,
                // even when this quest has only one journal step.
                const int top = mRows[mSelected].mTop;
                const int end = rowBottom(mSelected) - mWindowHeight;
                if (top < end && mOffset >= top && mOffset <= end
                    && (delta < 0 ? mOffset > top : mOffset < end))
                {
                    mOffset = std::clamp(mOffset + delta * 40, top, end);
                    redraw();
                    setFocus(entry(mSelected));
                }
                else
                    focusRow(mSelected + delta);
            }

        public:
            MapPage(MyGUI::Widget& parent, MenuFactory menus, MapWindow& map, OblivionJournalWindow& journal)
                : Panel(parent, menus, "menus/main/map_menu.xml")
                , mMap(map)
                , mJournal(journal)
            {
                setupLocalMap(map, *mView);
                // The XML paper sits behind its target. The interactive map
                // lives in a separate clipping widget, so draw its selected
                // image once more above the paper, without a second hit box.
                if (mView->instantiate("map_local_icon", "mapmenu", "selected_icon"))
                {
                    mView->set("selected_icon", "visible", 1);
                    mView->set("selected_icon", "zoom", -1);
                }
                for (int i = 1; i <= 5; ++i)
                    bind("map_tabs_p" + std::to_string(i), [this, i] { changePage(i); });
                bind("map_log_back", [this] { changePage(mTab); });
                bind("map_log_mapit", [this] { showObjective(); });
                bind("map_log_scroll_bar/vertical_scroll_top", [this] { scroll(-1); });
                bind("map_log_scroll_bar/vertical_scroll_bottom", [this] { scroll(1); });
                bind("map_log_scroll_bar/vertical_scroll_marker", {});
                bind("map_log_scroll_bar", [this] {
                    drag(mView->button("map_log_scroll_bar"), 0, MyGUI::InputManager::getInstance().getMousePosition().top);
                });
                mView->set("map_world_map", "visible", 2);
                mView->set("map_local_map", "visible", 2);
                mView->set("map_world_no_map", "visible", 1);
                mView->set("map_local_no_map", "visible", 1);
            }

            void open() override
            {
                auto& world = *MWBase::Environment::get().getWorld();
                const bool shortcut = MWBase::Environment::get().getWindowManager()->getMode() == GM_Journal;
                const auto date = world.getTimeManager()->getEpochTimeStamp();
                const auto& store = world.getStore();
                mView->set("mapmenu", "user2", calendarDate(store, date) + " " + gameTime(store, date));
                mQuests = MWWorld::getOblivionJournal(world);
                const auto objective = mJournal.refreshObjective();
                mCurrent = objective ? objective->mQuest : ESM::FormKey{};
                mMap.setQuestObjective(objective);
                mHost->setVisible(true);
                changePage(shortcut ? 3 : mTab);
            }

            void close() override
            {
                mMap.closeMapPage();
                mDetail = nullptr;
                mRows.clear();
                mQuests.clear();
                Panel::close();
            }

            void clear() override
            {
                close();
                mTab = 1;
                mCurrent = {};
            }

            void update(float dt) override
            {
                if (mTab < 3)
                {
                    const auto input = MWBase::Environment::get().getInputManager();
                    if (input->joystickLastUsed() && !MyGUI::InputManager::getInstance().isModalAny())
                    {
                        const auto pan = [&](SDL_GameControllerAxis axis, float& remainder) {
                            constexpr float deadZone = 0.2f;
                            const float value = input->getControllerAxisValue(axis);
                            if (std::abs(value) <= deadZone)
                                return 0;
                            const float speed = (value - std::copysign(deadZone, value)) / (1 - deadZone);
                            remainder -= speed * 600 * dt;
                            const int pixels = static_cast<int>(remainder);
                            remainder -= pixels;
                            return pixels;
                        };
                        if (input->isControllerButtonPressed(SDL_CONTROLLER_BUTTON_RIGHTSTICK))
                        {
                            const float y = input->getControllerAxisValue(SDL_CONTROLLER_AXIS_RIGHTY);
                            if (std::abs(y) < .35f)
                                mZoomDelay = 0;
                            else if ((mZoomDelay -= dt) <= 0)
                            {
                                mMap.zoomMapPage(y < 0 ? 1 : -1);
                                mZoomDelay = .12f;
                            }
                        }
                        else
                        {
                            mZoomDelay = 0;
                            const int dx = pan(SDL_CONTROLLER_AXIS_RIGHTX, mPanX);
                            const int dy = pan(SDL_CONTROLLER_AXIS_RIGHTY, mPanY);
                            if (dx || dy)
                                mMap.panMapPage(dx, dy);
                        }
                    }
                    mMap.onFrame(dt);
                    showLabel();
                }
            }

            void redraw() override
            {
                if (mTab <= 2)
                {
                    Panel::redraw();
                    auto* slot = mView->button(mTab == 2 ? "map_world_map_window" : "map_local_map_window");
                    if (slot && slot->getWidth() > 0 && slot->getHeight() > 0)
                    {
                        mMap.showMapPage(*slot, mTab == 2, { 0, 0, slot->getWidth(), slot->getHeight() },
                            "textures/menus/hud/hud_compass_goal.dds", MyGUI::Colour::Blue,
                            [this](const ESM::CustomMarker& pin) { chooseWaypoint(pin); });
                        mMap.setAtlasScale(mView->scale(), mView->number("map_world_map", "zoom"));
                    }
                    return;
                }

                if (mLayout || mHost->getSize() != MyGUI::RenderManager::getInstance().getViewSize())
                {
                    Panel::redraw();
                    mHeight = 0;
                    for (std::size_t i = 0; i < mRows.size(); ++i)
                    {
                        mRows[i].mTop = mHeight;
                        mView->set(entry(i), "user5", mHeight);
                        mHeight += static_cast<int>(std::ceil(mView->number(entry(i), "height")));
                    }
                    mView->set("map_log_window_pane", "height", mHeight);
                    mWindowHeight = static_cast<int>(mView->number("map_log_window", "height"));
                    mView->set("map_log_scroll_bar", "visible", maximumOffset() > 0 ? 2 : 1);
                    mView->set("map_log_scroll_bar", "user2", maximumOffset());
                    mLayout = false;
                }
                mOffset = std::clamp(mOffset, 0, maximumOffset());
                mView->set("map_log_scroll_bar", "user7", mOffset);
                Panel::redraw();
            }

            bool key(MyGUI::KeyCode code, bool repeat) override
            {
                using Key = MyGUI::KeyCode;
                if (code == Key::ArrowLeft || code == Key::ArrowRight)
                    changePage(mTab + (code == Key::ArrowRight ? 1 : -1));
                else if (code == Key::Backspace && mDetail && (mTab == 5 || mFromCurrent))
                    changePage(mFromCurrent ? 4 : 5);
                else if (mTab <= 2 && (code == Key::PageUp || code == Key::PageDown))
                    return mMap.browseMapPlace(code == Key::PageDown ? 1 : -1);
                else if (mTab == 2 && (code == Key::T || code == Key::Return))
                    return mMap.travelToMapSelection(repeat);
                else if (mTab <= 2 && code == Key::Home)
                    mMap.centerMapPage(false);
                else if (mTab <= 2 && code == Key::X)
                {
                    if (!repeat)
                        mMap.chooseMapPoint();
                }
                else if (mTab <= 2 && (code == Key::A || code == Key::D))
                    mMap.panMapPage(code == Key::A ? 45 : -45, 0);
                else if (mTab <= 2 && (code == Key::Minus || code == Key::Equals))
                    mMap.zoomMapPage(code == Key::Minus ? -1 : 1);
                else if (mTab <= 2 && (code == Key::ArrowUp || code == Key::ArrowDown))
                    mMap.panMapPage(0, code == Key::ArrowUp ? 45 : -45);
                else if (mTab >= 3 && (code == Key::ArrowUp || code == Key::ArrowDown))
                    moveSelection(code == Key::ArrowUp ? -1 : 1);
                else if (mTab >= 3 && (code == Key::PageUp || code == Key::PageDown))
                {
                    const int step = std::max(1, mWindowHeight - 40);
                    scrollTo(mOffset + (code == Key::PageUp ? -step : step), true);
                }
                else if (mTab >= 3 && (code == Key::Home || code == Key::End))
                    focusRow(code == Key::Home ? 0 : static_cast<int>(mRows.size()));
                else if (mTab >= 3 && (code == Key::Return || code == Key::NumpadEnter))
                {
                    if (!repeat)
                        selectQuest(mSelected);
                }
                else
                    return false;
                return true;
            }

            bool controller(int button) override
            {
                using Key = MyGUI::KeyCode;
                switch (button)
                {
                    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return key(Key::ArrowLeft, false);
                    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return key(Key::ArrowRight, false);
                    case SDL_CONTROLLER_BUTTON_DPAD_UP: return key(mTab <= 2 ? Key::PageUp : Key::ArrowUp, false);
                    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return key(mTab <= 2 ? Key::PageDown : Key::ArrowDown, false);
                    case SDL_CONTROLLER_BUTTON_A: return key(Key::Return, false);
                    case SDL_CONTROLLER_BUTTON_B: return key(Key::Backspace, false);
                    case SDL_CONTROLLER_BUTTON_X: return key(mTab <= 2 ? Key::X : Key::Backspace, false);
                    case SDL_CONTROLLER_BUTTON_Y: return key(Key::Home, false);
                    case SDL_CONTROLLER_BUTTON_RIGHTSTICK: return mTab <= 2;
                    default: return false;
                }
            }
        };
    }

    std::unique_ptr<Panel> createMapPage(MyGUI::Widget& parent, MWGui::MenuFactory menus, MWGui::MapWindow& map,
        MWGui::OblivionJournalWindow& journal)
    {
        return std::make_unique<MapPage>(parent, menus, map, journal);
    }
}
