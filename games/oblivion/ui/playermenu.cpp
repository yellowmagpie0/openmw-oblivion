#include "playermenu.hpp"
#include "panel.hpp"
#include "hotkeywheel.hpp"
#include "inventorypage.hpp"
#include "magicpage.hpp"
#include "statspage.hpp"
#include "mappage.hpp"
#include "questjournal.hpp"
#include "sticknavigation.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/inputmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwgui/gameplayermenu.hpp>
#include <apps/openmw/mwgui/inventorywindow.hpp>
#include <apps/openmw/mwgui/mapwindow.hpp>
#include <apps/openmw/mwgui/spellwindow.hpp>

#include <MyGUI_ImageBox.h>
#include <MyGUI_InputManager.h>
#include <MyGUI_Window.h>
#include <MyGUI_LayerManager.h>
#include <MyGUI_RenderManager.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace Oblivion::Ui
{
    namespace
    {
        using namespace MWGui;
        constexpr std::array<GuiWindow, 4> sPages{ GW_Stats, GW_Inventory, GW_Magic, GW_Map };

        class PlayerMenu final : public GamePlayerMenu
        {
            MenuFactory mMenus;
            InventoryWindow& mInventory;
            SpellWindow& mSpells;
            QuestJournal mJournal;
            MapWindow& mMap;
            std::array<std::unique_ptr<Panel>, sPages.size()> mPages;
            std::unique_ptr<HotkeyWheel> mWheel;
            int mHeld = -1;
            StickNavigation mStick;
            MyGUI::ImageBox* mPreview;
            static constexpr float sInitialAngle = -0.35f;
            float mAngle = sInitialAngle;
            float mZoomOut = 0.f;
            int mLastX = 0;
            Panel* mPage = nullptr;
            int mAllowed = GW_ALL;
            int mIndex = 1;

            void positionPreview()
            {
                if (!mPage || !mPreview->getVisible())
                    return;
                constexpr std::array<std::string_view, 4> names{ "stat_background", "inv_background",
                    "magic_background", "map_background" };
                const auto size = mMainWidget->getSize();
                const auto edge = mPage->view().bounds(names.at(mIndex)).right();
                // The pose is rendered into a square, centred in the space
                // beside the parchment. Keep the cropped torso at the foot
                // of the viewport when a narrow window limits its size.
                const int space = std::max(0, size.width - edge);
                const int extent = std::min(size.height, space * 3 / 2);
                // Leave room for the forward hand beside the page at 4:3.
                const int shift = std::max(0, extent - space) / 6;
                mPreview->setCoord((edge + size.width - extent) / 2 + shift, size.height - extent, extent, extent);
            }

            void startRotate(MyGUI::Widget*, int x, int, MyGUI::MouseButton)
            {
                mLastX = x;
            }

            void framePreview()
            {
                mInventory.framePreview(std::lerp(sPlayerCamera.mDistance, 700.f, mZoomOut),
                    std::lerp(sPlayerCamera.mTargetHeight, 68.f, mZoomOut));
            }

            void zoom(float delta)
            {
                const float next = std::clamp(mZoomOut + delta, 0.f, 1.f);
                if (mZoomOut != next)
                {
                    mZoomOut = next;
                    framePreview();
                }
            }

            void wheelPreview(MyGUI::Widget*, int delta)
            {
                if (delta)
                    zoom(delta > 0 ? -0.2f : 0.2f);
            }

            void rotate(MyGUI::Widget*, int x, int, MyGUI::MouseButton button)
            {
                if (button == MyGUI::MouseButton::Left)
                {
                    mAngle += (x - mLastX) * 4.f / std::max(mPreview->getWidth(), 1);
                    mInventory.rotatePreview(mAngle);
                }
                mLastX = x;
            }

            bool canAssign() const
            {
                return mPage && mWheel && (sPages[mIndex] == GW_Inventory || sPages[mIndex] == GW_Magic);
            }

            void showWheel(int slot)
            {
                if (slot < 0)
                    mWheel->close();
                else
                    mWheel->choose(slot);
                mPage->redraw();
                if (slot < 0)
                    mPage->refreshFocus();
            }

            void hidePage()
            {
                mStick = {};
                mHeld = -1;
                if (mWheel)
                    mWheel->close();
                if (mPreview->getVisible())
                {
                    mPreview->setVisible(false);
                    mInventory.showPreview(nullptr);
                }
                if (mPage)
                    mPage->close();
                mPage = nullptr;
            }

            void showPage()
            {
                hidePage();
                if (!isVisible() || !(mAllowed & sPages[mIndex]))
                    return;
                auto& page = mPages[mIndex];
                if (!page)
                {
                    switch (sPages[mIndex])
                    {
                        case GW_Inventory: page = createInventoryPage(*mMainWidget, mMenus, mInventory); break;
                        case GW_Magic: page = createMagicPage(*mMainWidget, mMenus, mSpells); break;
                        case GW_Stats: page = createStatsPage(*mMainWidget, mMenus); break;
                        case GW_Map: page = createMapPage(*mMainWidget, mMenus, mMap, mJournal); break;
                        default: break;
                    }
                }
                mPage = page.get();
                if (mPage)
                {
                    mPage->setWheel(canAssign() ? mWheel.get() : nullptr);
                    mPage->open();
                    // The map's second sheet overlaps the character. Keep
                    // the preview behind it and give the map all pan input.
                    mPreview->setNeedMouseFocus(sPages[mIndex] != GW_Map);
                    mPreview->setVisible(true);
                    positionPreview();
                    mInventory.showPreview(mPreview);
                    framePreview();
                    mInventory.rotatePreview(mAngle);
                }
            }

        public:
            PlayerMenu(MenuFactory menus, InventoryWindow& inventory, SpellWindow& spells, MapWindow& map)
                : GamePlayerMenu("")
                , mMenus(menus)
                , mInventory(inventory)
                , mSpells(spells)
                , mMap(map)
                , mPreview(mMainWidget->createWidget<MyGUI::ImageBox>("ImageBox", {}, MyGUI::Align::Default))
            {
                mDisableGamepadCursor = true;
                mPreview->setVisible(false);
                mPreview->eventMouseButtonPressed += MyGUI::newDelegate(this, &PlayerMenu::startRotate);
                mPreview->eventMouseDrag += MyGUI::newDelegate(this, &PlayerMenu::rotate);
                mPreview->eventMouseWheel += MyGUI::newDelegate(this, &PlayerMenu::wheelPreview);
                MyGUI::LayerManager::getInstance().attachToLayerNode("PlayerMenu", mMainWidget);
                mMainWidget->setInheritsPick(true);
            }

            GameJournal& journal() override { return mJournal; }

            void connectShortcuts(QuickKeysMenu& keys) override
            {
                mWheel = std::make_unique<HotkeyWheel>(*mMainWidget, mMenus, keys);
            }

            std::string_view getWindowIdForLua() const override
            {
                if (!mPage)
                    return {};
                switch (sPages[mIndex])
                {
                    case GW_Stats: return "Stats";
                    case GW_Inventory: return mInventory.getWindowIdForLua();
                    case GW_Magic: return mSpells.getWindowIdForLua();
                    case GW_Map: return mMap.getWindowIdForLua();
                    default: return {};
                }
            }

            void setAllowed(int mask) override
            {
                mAllowed = mask;
                if (!(mask & sPages[mIndex]))
                    cycle(true);
                else if (!mPage)
                    showPage();
            }

            GuiWindow currentPage() const override { return sPages[mIndex]; }

            void select(GuiWindow page) override
            {
                if (!(mAllowed & page))
                    return;
                for (std::size_t i = 0; i < sPages.size(); ++i)
                    if (sPages[i] == page)
                    {
                        mIndex = static_cast<int>(i);
                        showPage();
                        return;
                    }
            }

            void cycle(bool next) override
            {
                constexpr int count = sPages.size();
                for (int i = 1; i <= count; ++i)
                {
                    const auto page = sPages[(mIndex + count + (next ? i : -i)) % count];
                    if (mAllowed & page)
                        return select(page);
                }
                hidePage();
            }

            bool keyPress(MyGUI::KeyCode key, bool repeat) override
            {
                if (key == MyGUI::KeyCode::Tab)
                {
                    if (!repeat)
                        MWBase::Environment::get().getWindowManager()->exitCurrentGuiMode();
                    return true;
                }
                if (key >= MyGUI::KeyCode::F1 && key <= MyGUI::KeyCode::F4)
                {
                    if (!repeat)
                        select(sPages[key.getValue() - MyGUI::KeyCode::F1]);
                    return true;
                }
                if (canAssign() && key >= MyGUI::KeyCode::One && key <= MyGUI::KeyCode::Eight)
                {
                    if (!repeat)
                    {
                        mHeld = key.getValue() - MyGUI::KeyCode::One;
                        showWheel(mHeld);
                    }
                    return true;
                }
                if (canAssign() && mWheel->selected() >= 0 && key == MyGUI::KeyCode::Delete)
                {
                    if (!repeat)
                        mWheel->unassign();
                    return true;
                }
                return mPage && mPage->key(key, repeat);
            }

            bool keyRelease(MyGUI::KeyCode key) override
            {
                if (!canAssign() || mHeld < 0 || key.getValue() != MyGUI::KeyCode::One + mHeld)
                    return false;
                auto& input = MyGUI::InputManager::getInstance();
                // A held number can be released behind an overlay. Clear the wheel
                // without assigning whichever row happened to be focused.
                const auto mode = MWBase::Environment::get().getWindowManager()->getMode();
                if (!mWheel->used() && !input.isModalAny()
                    && (mode == GM_Inventory || mode == GM_Journal || mode == GM_QuickKeysMenu))
                    mPage->assignFocused();
                mHeld = -1;
                showWheel(-1);
                return true;
            }

            void onOpen() override
            {
                const auto mode = MWBase::Environment::get().getWindowManager()->getMode();
                if (mode == GM_Journal)
                    mIndex = 3;
                else if (mode == GM_QuickKeysMenu)
                    mIndex = 1;
                const auto size = MyGUI::RenderManager::getInstance().getViewSize();
                onResChange(size.width, size.height);
                showPage();
                if (mode == GM_QuickKeysMenu && canAssign())
                    showWheel(0);
            }

            void onClose() override
            {
                hidePage();
                mAngle = sInitialAngle;
                mZoomOut = 0.f;
            }

            void onResChange(int width, int height) override
            {
                setCoord(0, 0, width, height);
                if (mPage)
                    mPage->redraw();
                if (mWheel && mWheel->selected() >= 0)
                    mWheel->redraw();
                positionPreview();
            }

            void onFrame(float dt) override
            {
                const auto input = MWBase::Environment::get().getInputManager();
                const bool controller = input->joystickLastUsed();
                if (mPage)
                    mPage->update(dt);
                if (!controller || !mPage || MyGUI::InputManager::getInstance().isModalAny())
                {
                    mStick = {};
                    return;
                }
                const float x = input->getControllerAxisValue(SDL_CONTROLLER_AXIS_LEFTX);
                const float y = input->getControllerAxisValue(SDL_CONTROLLER_AXIS_LEFTY);
                if (mWheel && mWheel->selected() >= 0)
                {
                    const int slot = StickNavigation::slot(x, y);
                    if (slot >= 0 && slot != mWheel->selected())
                        mWheel->choose(slot);
                    return;
                }
                if (const auto move = mStick.move(x, y, dt); move != SDL_CONTROLLER_BUTTON_INVALID)
                    mPage->controller(move);
                if (!mPreview->getVisible() || sPages[mIndex] == GW_Map)
                    return;
                const auto axis = [&](SDL_GameControllerAxis id) {
                    const float value = input->getControllerAxisValue(id);
                    constexpr float deadZone = 0.2f;
                    return std::abs(value) <= deadZone ? 0.f
                        : (value - std::copysign(deadZone, value)) / (1.f - deadZone);
                };
                if (const float turn = axis(SDL_CONTROLLER_AXIS_RIGHTX); turn != 0.f)
                {
                    mAngle += turn * dt * 3.f;
                    mInventory.rotatePreview(mAngle);
                }
                zoom(axis(SDL_CONTROLLER_AXIS_RIGHTY) * dt);
            }

            bool onControllerThumbstickEvent(const SDL_ControllerAxisEvent&) override
            {
                // The left stick navigates and the right stick pans or
                // rotates onFrame. Neither should scroll the mouse target.
                return true;
            }

            bool onControllerButtonEvent(const SDL_ControllerButtonEvent& arg) override
            {
                if (arg.button == SDL_CONTROLLER_BUTTON_START)
                {
                    MWBase::Environment::get().getWindowManager()->pushGuiMode(GM_MainMenu);
                    return true;
                }
                if (canAssign() && arg.button == SDL_CONTROLLER_BUTTON_Y)
                {
                    showWheel(mWheel->selected() >= 0 ? -1 : 0);
                    return true;
                }
                if (canAssign() && mWheel->selected() >= 0)
                {
                    switch (arg.button)
                    {
                        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: mWheel->choose(mWheel->selected() - 1); return true;
                        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: mWheel->choose(mWheel->selected() + 1); return true;
                        case SDL_CONTROLLER_BUTTON_X: mWheel->unassign(); return true;
                        case SDL_CONTROLLER_BUTTON_B: showWheel(-1); return true;
                        default: break;
                    }
                }
                if (arg.button == SDL_CONTROLLER_BUTTON_LEFTSHOULDER || arg.button == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)
                    cycle(arg.button == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
                else if (arg.button == SDL_CONTROLLER_BUTTON_B)
                {
                    if (!mPage || !mPage->controller(arg.button))
                        MWBase::Environment::get().getWindowManager()->exitCurrentGuiMode();
                }
                else
                    return mPage && mPage->controller(arg.button);
                return true;
            }

            void clear() override
            {
                hidePage();
                for (auto& page : mPages)
                    if (page)
                        page->clear();
                mJournal.clear();
                mIndex = 1;
            }
        };
    }

    std::unique_ptr<MWGui::GamePlayerMenu> createPlayerMenu(MWGui::MenuFactory menus, MWGui::InventoryWindow& inventory,
        MWGui::SpellWindow& spells, MWGui::MapWindow& map)
    {
        return std::make_unique<PlayerMenu>(menus, inventory, spells, map);
    }
}
