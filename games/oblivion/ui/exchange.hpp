#pragma once

#include "modewindow.hpp"
#include "inventorypage.hpp"

namespace Oblivion::Ui
{
    // Both looting and trading use ContainerMenu. The window owns the
    // interaction and inventory lifetimes. The page only owns the visible
    // side, filters, selected row and sorting.
    class ExchangeWindow : public ModeWindow
    {
    public:
        ExchangeWindow(MWGui::MenuFactory menus, MWGui::InventoryWindow& inventory, MWGui::WindowBase& controller);
        void onOpen() override;
        void onClose() override;
        bool onControllerButtonEvent(const SDL_ControllerButtonEvent& event) override;
        void cycle(bool next) override;
        void setPtr(const MWWorld::Ptr& ptr) override;
        std::string_view getWindowIdForLua() const override;

        virtual MWGui::ItemModel* otherModel() = 0;
        virtual bool canTakeAll() const { return false; }
        virtual void takeAll() {}
        virtual void haggle() {}
        virtual void configure(MWGui::MenuView& view) {}
        virtual bool offer(ItemRow& item, bool fromOther) { return true; }
        virtual void transfer(int index, bool fromOther) = 0;
        virtual bool pending() const = 0;
        void updateOther(float dt);
        void exitMenu() { back(); }

    protected:
        MWGui::InventoryWindow& mInventory;
        MWGui::WindowBase& mController;
        std::unique_ptr<Panel> makePanel() override;
    };

    std::unique_ptr<MWGui::GameWindow> createBarterWindow(MWGui::MenuFactory menus,
        MWGui::WindowBase& controller, MWGui::InventoryWindow& inventory);
    std::unique_ptr<MWGui::GameWindow> createLootWindow(MWGui::MenuFactory menus,
        MWGui::WindowBase& controller, MWGui::InventoryWindow& inventory);
}
