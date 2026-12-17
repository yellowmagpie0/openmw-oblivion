#ifndef OPENMW_OBLIVION_UI_HOTKEYS_H
#define OPENMW_OBLIVION_UI_HOTKEYS_H

#include <games/oblivion/rules/inventorylimits.hpp>
#include <array>
#include <optional>
#include <apps/openmw/mwgui/quickkeybindings.hpp>

namespace Oblivion
{
    // KEYS also has a ninth slot outside the native inventory bindings.
    inline constexpr std::size_t QuickKeyCount = InventoryHotkeyCount + 1;
    using InventoryHotkeys = std::array<ESM::RefId, InventoryHotkeyCount>;

    MWGui::KeySync reconcileHotkeys(const std::optional<InventoryHotkeys>& native, ESM::QuickKeys& keys);
}

#endif
