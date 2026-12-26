#include "playermenu.hpp"
#include "panel.hpp"
#include "inventorypage.hpp"
#include "magicpage.hpp"
#include "statspage.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwgui/gameplayermenu.hpp>
#include <apps/openmw/mwgui/inventorywindow.hpp>
#include <apps/openmw/mwgui/mapwindow.hpp>
#include <apps/openmw/mwgui/spellwindow.hpp>
#include <apps/openmw/mwgui/statswindow.hpp>

#include <MyGUI_ImageBox.h>
#include <MyGUI_Window.h>
#include <MyGUI_LayerManager.h>
#include <MyGUI_RenderManager.h>

#include <array>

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
            StatsWindow& mStats;
            MapWindow& mMap;
            std::array<std::unique_ptr<Panel>, sPages.size()> mPages;
            MyGUI::ImageBox* mPreview;
            float mAngle = 0;
            int mLastX = 0;
            WindowBase* mSharedWindow = nullptr;
            Panel* mPage = nullptr;
            int mAllowed = GW_ALL;
            int mIndex = 1;

            void positionPreview()
            {
                if (!mPage || !mPreview->getVisible())
                    return;
                constexpr std::array<std::string_view, 3> names{ "stat_background", "inv_background", "magic_background" };
                const auto size = mMainWidget->getSize();
                const auto edge = mPage->view().bounds(names.at(mIndex)).right();
                const int height = std::min(size.height, std::max(0, size.width - edge) * 2);
                mPreview->setCoord((edge + size.width - height / 2) / 2, (size.height - height) / 2, height / 2, height);
            }

            void startRotate(MyGUI::Widget*, int x, int, MyGUI::MouseButton)
            {
                mLastX = x;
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

            void hidePage()
            {
                if (mPreview->getVisible())
                {
                    mPreview->setVisible(false);
                    mInventory.showPreview(nullptr);
                }
                if (mPage)
                    mPage->close();
                if (mSharedWindow)
                    mSharedWindow->setVisible(false);
                mSharedWindow = nullptr;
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
                        case GW_Map: mSharedWindow = &mMap; break;
                        default: break;
                    }
                }
                mPage = page.get();
                if (mPage)
                {
                    mPage->open();
                    if (sPages[mIndex] != GW_Map)
                    {
                        mPreview->setVisible(true);
                        positionPreview();
                        mInventory.showPreview(mPreview);
                        mInventory.rotatePreview(mAngle);
                    }
                }
                if (mSharedWindow)
                    mSharedWindow->setVisible(true);
            }

        public:
            PlayerMenu(MenuFactory menus, InventoryWindow& inventory, SpellWindow& spells, StatsWindow& stats,
                MapWindow& map)
                : GamePlayerMenu("")
                , mMenus(menus)
                , mInventory(inventory)
                , mSpells(spells)
                , mStats(stats)
                , mMap(map)
                , mPreview(mMainWidget->createWidget<MyGUI::ImageBox>("ImageBox", {}, MyGUI::Align::Default))
            {
                mPreview->setVisible(false);
                mPreview->eventMouseButtonPressed += MyGUI::newDelegate(this, &PlayerMenu::startRotate);
                mPreview->eventMouseDrag += MyGUI::newDelegate(this, &PlayerMenu::rotate);
                MyGUI::LayerManager::getInstance().attachToLayerNode("PlayerMenu", mMainWidget);
                mMainWidget->setInheritsPick(true);
            }

            void setAllowed(int mask) override
            {
                mAllowed = mask;
                if (!(mask & sPages[mIndex]))
                    cycle(true);
                else if (!mPage && !mSharedWindow)
                    showPage();
            }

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
                if (key >= MyGUI::KeyCode::F1 && key <= MyGUI::KeyCode::F4)
                {
                    if (!repeat)
                        select(sPages[key.getValue() - MyGUI::KeyCode::F1]);
                    return true;
                }
                return mPage && mPage->key(key, repeat);
            }

            void onOpen() override
            {
                const auto size = MyGUI::RenderManager::getInstance().getViewSize();
                onResChange(size.width, size.height);
                showPage();
            }

            void onClose() override
            {
                hidePage();
                mAngle = 0;
            }

            void onResChange(int width, int height) override
            {
                setCoord(0, 0, width, height);
                if (mPage)
                    mPage->redraw();
                positionPreview();
            }

            void onFrame(float dt) override
            {
                if (mPage)
                    mPage->update(dt);
                if (mSharedWindow)
                    mSharedWindow->onFrame(dt);
            }

            bool onControllerButtonEvent(const SDL_ControllerButtonEvent& arg) override
            {
                if (arg.button == SDL_CONTROLLER_BUTTON_LEFTSHOULDER || arg.button == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)
                    cycle(arg.button == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
                else if (arg.button == SDL_CONTROLLER_BUTTON_B)
                    MWBase::Environment::get().getWindowManager()->removeGuiMode(GM_Inventory);
                else if (mSharedWindow)
                    return mSharedWindow->onControllerButtonEvent(arg);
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
                mIndex = 1;
            }
        };
    }

    std::unique_ptr<MWGui::GamePlayerMenu> createPlayerMenu(MWGui::MenuFactory menus, MWGui::InventoryWindow& inventory,
        MWGui::SpellWindow& spells, MWGui::StatsWindow& stats, MWGui::MapWindow& map)
    {
        return std::make_unique<PlayerMenu>(menus, inventory, spells, stats, map);
    }
}
