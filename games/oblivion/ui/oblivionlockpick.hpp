#pragma once

#include "paneldialog.hpp"

#include <games/oblivion/world/oblivioninteraction.hpp>
#include <optional>

namespace MWGui
{
    class OblivionLockpickDialog final : public Oblivion::Ui::PanelDialog
    {
    public:
        explicit OblivionLockpickDialog(const MWWorld::LockpickRequest& request);
        bool exit() override;
        const auto& result() const { return mResult; }

    private:
        std::optional<MWWorld::LockpickResult> mResult;
    };
}
