#pragma once

#include <cstdint>

namespace Nif::Tes4Layer
{
    // Collision filter metadata occupies the bits above the layer index.
    constexpr std::uint8_t index(unsigned filter) { return filter & 0x3f; }

    enum Layer : std::uint8_t { Trigger = 12, Trap = 14, NonCollidable = 15, CloudTrap = 16, Portal = 18 };
    constexpr bool trapVolume(std::uint8_t layer) { return layer == Trap || layer == CloudTrap; }
    constexpr bool auxiliary(std::uint8_t layer) { return layer == NonCollidable || layer == Portal; }
}
