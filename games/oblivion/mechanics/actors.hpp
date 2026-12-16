#pragma once

#include <memory>

namespace MWMechanics { class MechanicsManager; }

namespace Oblivion
{
    std::unique_ptr<MWMechanics::MechanicsManager> makeMechanicsManager();
}
