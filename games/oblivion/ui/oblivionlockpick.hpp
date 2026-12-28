#pragma once

#include "paneldialog.hpp"

#include <games/oblivion/world/oblivioninteraction.hpp>
#include <optional>

namespace MWGui
{
    class OblivionLockpickDialog final : public Oblivion::Ui::PanelDialog
    {
    public:
        OblivionLockpickDialog(MWWorld::World& world, const MWWorld::LockpickRequest& request);
        void onOpen() override;
        void onFrame(float dt) override;
        void onClose() override;
        bool keyPress(MyGUI::KeyCode code, bool repeat) override;
        bool onControllerButtonEvent(const SDL_ControllerButtonEvent& event) override;
        bool exit() override;
        void suspendForPause() override;
        const auto& result() const { return mResult; }

    private:
        void pause();
        MWWorld::World& mWorld;
        std::optional<MWWorld::LockpickResult> mResult;
        bool mPaused = false;
    };
}
