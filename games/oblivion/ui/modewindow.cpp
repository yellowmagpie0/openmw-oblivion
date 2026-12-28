#include "modewindow.hpp"
#include "exchange.hpp"
#include "menubackground.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>

#include <MyGUI_LayerManager.h>
#include <SDL_gamecontroller.h>

namespace Oblivion::Ui
{
    ModeWindow::ModeWindow(MWGui::MenuFactory menus)
        : mMenus(menus)
    {
        MyGUI::LayerManager::getInstance().attachToLayerNode("Windows", mMainWidget);
        mMainWidget->setInheritsPick(true);
    }

    void ModeWindow::onOpen()
    {
        if (!mPanel)
            mPanel = makePanel();
        mPanel->open();
    }

    void ModeWindow::onClose()
    {
        if (mPanel)
            mPanel->close();
    }

    void ModeWindow::clear()
    {
        if (mPanel)
            mPanel->clear();
    }

    void ModeWindow::onResChange(int width, int height)
    {
        setCoord(0, 0, width, height);
        if (isVisible() && mPanel)
            mPanel->redraw();
    }

    void ModeWindow::onFrame(float dt)
    {
        if (mPanel)
            mPanel->update(dt);
    }

    bool ModeWindow::keyPress(MyGUI::KeyCode key, bool repeat)
    {
        if (mPanel && mPanel->key(key, repeat))
            return true;
        if (key != MyGUI::KeyCode::Backspace || !pauseOverMenu(MWBase::Environment::get().getWindowManager()->getMode()))
            return false;
        if (!repeat)
            back();
        return true;
    }

    void ModeWindow::back()
    {
        MWBase::Environment::get().getWindowManager()->exitCurrentGuiMode();
    }

    bool ModeWindow::onControllerButtonEvent(const SDL_ControllerButtonEvent& event)
    {
        const auto windows = MWBase::Environment::get().getWindowManager();
        if (event.button == SDL_CONTROLLER_BUTTON_START && pauseOverMenu(windows->getMode()))
        {
            windows->pushGuiMode(MWGui::GM_MainMenu);
            return true;
        }
        if (mPanel && mPanel->controller(event.button))
            return true;
        if (event.button == SDL_CONTROLLER_BUTTON_B)
        {
            back();
            return true;
        }
        return false;
    }

    std::unique_ptr<MWGui::GameWindow> createWindow(MWGui::MenuFactory menus, MWGui::GuiMode mode,
        std::span<MWGui::WindowBase* const> controllers, MWGui::InventoryWindow& inventory)
    {
        switch (mode)
        {
            case MWGui::GM_Class:
            case MWGui::GM_ClassGenerate:
            case MWGui::GM_ClassPick: return createClassWindow(menus, false);
            case MWGui::GM_ClassCreate: return createClassWindow(menus, true);
            case MWGui::GM_Race: return createRaceWindow(menus, false);
            case MWGui::GM_Review: return createRaceWindow(menus, true);
            case MWGui::GM_Name: return createNameWindow(menus);
            case MWGui::GM_Birth: return createBirthWindow(menus);
            case MWGui::GM_Persuasion: return createPersuasionWindow(menus);
            case MWGui::GM_SpellCreation: return createSpellmakingWindow(menus);
            case MWGui::GM_Enchanting: return createEnchantingWindow(menus);
            case MWGui::GM_Alchemy: return createAlchemyWindow(menus);
            case MWGui::GM_Repair:
            case MWGui::GM_MerchantRepair:
            case MWGui::GM_Recharge: return createMaintenanceWindow(menus, mode);
            case MWGui::GM_SpellBuying: return createSpellShopWindow(menus);
            case MWGui::GM_Training: return createTrainingWindow(menus);
            case MWGui::GM_Dialogue: return createDialogueWindow(menus);
            case MWGui::GM_Barter: return createBarterWindow(menus, *controllers.back(), inventory);
            case MWGui::GM_Container: return createLootWindow(menus, *controllers.front(), inventory);
            case MWGui::GM_Book:
            case MWGui::GM_Scroll: return createReadingWindow(menus, *controllers.back(), mode == MWGui::GM_Scroll);
            case MWGui::GM_Levelup: return createLevelWindow(menus, *controllers.back());
            case MWGui::GM_Rest: return createWaitWindow(menus, *controllers.back());
            default: return nullptr;
        }
    }
}
