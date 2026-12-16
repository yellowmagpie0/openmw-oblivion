#ifndef OPENMW_OBLIVION_UI_HOTKEYS_H
#define OPENMW_OBLIVION_UI_HOTKEYS_H

#include <array>
#include <optional>
#include <apps/openmw/mwgui/quickkeybindings.hpp>

namespace Oblivion
{
    using InventoryHotkeys = std::array<ESM::RefId, 8>;

    MWGui::KeySync reconcileHotkeys(const std::optional<InventoryHotkeys>& native, ESM::QuickKeys& keys);
}

#endif
