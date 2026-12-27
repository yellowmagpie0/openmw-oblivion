#pragma once

#include "runtimestate.hpp"

#include <games/oblivion/rules/playermiscstats.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace ESM4
{
    // Gameplay, conditions and ModPCMiscStat all address the same saved value.
    // Staged inventory/skill transactions can prepare counters in their copy.
    inline void incrementPlayerStat(std::map<std::string, double, std::less<>>& values,
        MiscStat::Index index, std::int32_t amount = 1)
    {
        if (amount != 0)
        {
            auto& slot = values[playerMiscStatKey(index)];
            slot = addPlayerMiscStat(playerMiscStatValue(slot), amount);
        }
    }

    inline void incrementPlayerStat(RuntimeState* state, MiscStat::Index index, std::int32_t amount = 1)
    {
        if (state)
            incrementPlayerStat(state->mPlayer.mActorValues, index, amount);
    }

    inline void recordLargestBounty(RuntimeState* state, double amount)
    {
        if (!state || !(amount >= 1))
            return;
        auto& slot = state->mPlayer.mActorValues[playerMiscStatKey(MiscStat::LargestBounty)];
        slot = std::max(slot, std::min<double>(std::trunc(amount), std::numeric_limits<std::uint32_t>::max()));
    }
}
