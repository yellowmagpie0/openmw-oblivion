#ifndef OPENMW_COMPONENTS_ESM4_PLAYERFENCING_H
#define OPENMW_COMPONENTS_ESM4_PLAYERFENCING_H

#include "runtimestate.hpp"

#include <bit>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace ESM4
{
    inline constexpr char PlayerAmountSoldStolenKey[] = "pc_amount_sold_stolen";

    inline std::int32_t playerAmountSoldStolen(const RuntimeState* state)
    {
        if (state == nullptr)
            return 0;
        const auto& counters = state->mPlayer.mActorValues;
        const auto found = counters.find(PlayerAmountSoldStolenKey);
        if (found == counters.end())
            return 0;
        const double value = found->second;
        if (!std::isfinite(value) || std::trunc(value) != value || value < std::numeric_limits<std::int32_t>::min()
            || value > std::numeric_limits<std::int32_t>::max())
            throw std::invalid_argument("Native Player fenced amount requires an int32 value");
        return static_cast<std::int32_t>(value);
    }

    inline std::int32_t addPlayerAmountSoldStolen(std::int32_t value, std::int32_t delta) noexcept
    {
        // Original 50BB66 and 59AB0C update the same 32-bit field.
        return std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(value) + static_cast<std::uint32_t>(delta));
    }
}

#endif
