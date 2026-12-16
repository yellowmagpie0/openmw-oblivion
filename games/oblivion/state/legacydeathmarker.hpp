#pragma once

#include <games/oblivion/state/runtimestate.hpp>

#include <optional>

namespace MWWorld
{
    using LegacyDeathMarker = decltype(ESM4::RuntimeReferenceState::mCustomState)::iterator;

    inline std::optional<LegacyDeathMarker> findLegacyDeathMarker(ESM4::RuntimeReferenceState* reference)
    {
        if (reference)
        {
            const auto found = reference->mCustomState.find("obscript.dead");
            if (found != reference->mCustomState.end())
                return found;
        }
        return std::nullopt;
    }
}
