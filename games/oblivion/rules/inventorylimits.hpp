#pragma once

#include <cstdint>

namespace Oblivion
{
    inline constexpr int InventoryHotkeyCount = 8;
    inline constexpr std::int8_t UnassignedHotkey = -1;

    constexpr bool validHotkey(int slot)
    {
        return slot >= UnassignedHotkey && slot < InventoryHotkeyCount;
    }

    // Negative wire sentinels distinguish absent instance data from a depleted item.
    inline constexpr float NoItemCondition = -1.f;
    inline constexpr float NoItemCharge = -1.f;
    inline constexpr float NoUsageTime = -1.f;
}
