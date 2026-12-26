#pragma once

#include "panel.hpp"

#include <apps/openmw/mwgui/gamewindow.hpp>
#include <apps/openmw/mwgui/menuassets.hpp>

namespace Oblivion::Ui
{
    class ModeWindow : public MWGui::GameWindow
    {
    public:
        explicit ModeWindow(MWGui::MenuFactory menus);
        void onOpen() override;
        void onClose() override;
        void clear() override;
        void onResChange(int width, int height) override;
        void onFrame(float dt) override;
        bool keyPress(MyGUI::KeyCode key, bool repeat) override;
        bool onControllerButtonEvent(const SDL_ControllerButtonEvent& event) override;

    protected:
        MWGui::MenuFactory mMenus;
        std::unique_ptr<Panel> mPanel;
        virtual std::unique_ptr<Panel> makePanel() = 0;
        static void back();
    };

    std::unique_ptr<MWGui::GameWindow> createWindow(MWGui::MenuFactory menus, MWGui::GuiMode mode,
        std::span<MWGui::WindowBase* const> controllers, MWGui::InventoryWindow& inventory);
    std::unique_ptr<MWGui::GameWindow> createReadingWindow(
        MWGui::MenuFactory menus, MWGui::WindowBase& controller, bool scroll);
    std::unique_ptr<MWGui::GameWindow> createClassWindow(MWGui::MenuFactory menus, bool custom);
    std::unique_ptr<MWGui::GameWindow> createRaceWindow(MWGui::MenuFactory menus, bool review);
    std::unique_ptr<MWGui::GameWindow> createNameWindow(MWGui::MenuFactory menus);
    std::unique_ptr<MWGui::GameWindow> createBirthWindow(MWGui::MenuFactory menus);
    std::unique_ptr<MWGui::GameWindow> createPersuasionWindow(MWGui::MenuFactory menus);
    std::unique_ptr<MWGui::GameWindow> createSpellmakingWindow(MWGui::MenuFactory menus);
    std::unique_ptr<MWGui::GameWindow> createEnchantingWindow(MWGui::MenuFactory menus);
    std::unique_ptr<MWGui::GameWindow> createAlchemyWindow(MWGui::MenuFactory menus);
    std::unique_ptr<MWGui::GameWindow> createMaintenanceWindow(MWGui::MenuFactory menus, MWGui::GuiMode mode);
    std::unique_ptr<MWGui::GameWindow> createSpellShopWindow(MWGui::MenuFactory menus);
    std::unique_ptr<MWGui::GameWindow> createTrainingWindow(MWGui::MenuFactory menus);
    std::unique_ptr<MWGui::GameWindow> createDialogueWindow(MWGui::MenuFactory menus);
    std::unique_ptr<MWGui::GameWindow> createLevelWindow(MWGui::MenuFactory menus, MWGui::WindowBase& controller);
    std::unique_ptr<MWGui::GameWindow> createWaitWindow(MWGui::MenuFactory menus, MWGui::WindowBase& controller);
}
