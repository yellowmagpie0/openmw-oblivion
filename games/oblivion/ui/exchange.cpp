#include "exchange.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwgui/container.hpp>
#include <apps/openmw/mwgui/inventorywindow.hpp>

#include <SDL_gamecontroller.h>

namespace Oblivion::Ui
{
    using namespace MWGui;

    ExchangeWindow::ExchangeWindow(MenuFactory menus, InventoryWindow& inventory, WindowBase& controller)
        : ModeWindow(menus)
        , mInventory(inventory)
        , mController(controller)
    {
    }

    std::unique_ptr<Panel> ExchangeWindow::makePanel()
    {
        return createInventoryPage(*mMainWidget, mMenus, mInventory, this);
    }

    bool ExchangeWindow::onControllerButtonEvent(const SDL_ControllerButtonEvent& event)
    {
        if (event.button != SDL_CONTROLLER_BUTTON_START)
            return ModeWindow::onControllerButtonEvent(event);
        MWBase::Environment::get().getWindowManager()->pushGuiMode(GM_MainMenu);
        return true;
    }

    void ExchangeWindow::onOpen()
    {
        mInventory.onOpen();
        mController.onOpen();
        ModeWindow::onOpen();
    }

    void ExchangeWindow::onClose()
    {
        ModeWindow::onClose();
        mController.onClose();
        mInventory.onClose();
    }

    void ExchangeWindow::cycle(bool next)
    {
        if (mPanel)
            mPanel->controller(next ? SDL_CONTROLLER_BUTTON_RIGHTSHOULDER : SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
    }

    void ExchangeWindow::setPtr(const MWWorld::Ptr& ptr)
    {
        mController.setPtr(ptr);
        mPanel->clear();
        mPanel->open();
    }

    std::string_view ExchangeWindow::getWindowIdForLua() const
    {
        return mController.getWindowIdForLua();
    }

    void ExchangeWindow::updateOther(float dt)
    {
        if (otherModel())
            mController.onFrame(dt);
    }

    namespace
    {
        class LootWindow final : public ExchangeWindow
        {
            ContainerWindow& mContainer;

        public:
            LootWindow(MenuFactory menus, InventoryWindow& inventory, ContainerWindow& container)
                : ExchangeWindow(menus, inventory, container)
                , mContainer(container)
            {
            }

            ItemModel* otherModel() override { return mContainer.getModel(); }
            bool pending() const override { return mContainer.hasPendingUpdate(); }
            bool canTakeAll() const override { return mContainer.canTakeAll(); }
            void takeAll() override { mContainer.takeAll(); }

            void transfer(int index, bool fromOther) override
            {
                if (fromOther)
                    mContainer.selectItem(index);
                else
                    mInventory.selectItem(index, InventoryWindow::ControllerAction::Transfer);
            }
        };
    }

    std::unique_ptr<GameWindow> createLootWindow(MenuFactory menus, WindowBase& controller, InventoryWindow& inventory)
    {
        return std::make_unique<LootWindow>(menus, inventory, dynamic_cast<ContainerWindow&>(controller));
    }
}
