#pragma once

#include <cstdint>

namespace ESM4
{
    // The record validators and the save reader must admit the same sizes.
    inline constexpr std::uint32_t sMaximumCollectionSize = 1'000'000;
    inline constexpr std::uint32_t sMaximumStringSize = 16 * 1024 * 1024;
}
