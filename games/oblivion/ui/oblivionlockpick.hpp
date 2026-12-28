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
        bool exit() override;
        const auto& result() const { return mResult; }

    private:
        MWWorld::World& mWorld;
        std::optional<MWWorld::LockpickResult> mResult;
    };
}
