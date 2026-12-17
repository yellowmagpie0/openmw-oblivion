#pragma once

#include <array>

namespace ESM4
{
    // Persistent order shared by the graph codec and validation.
    constexpr auto getUpSlots(auto& requests)
    {
        return std::array{ &requests.mPrimary, &requests.mSecondary,
            &requests.mRetired[0], &requests.mRetired[1] };
    }
}
