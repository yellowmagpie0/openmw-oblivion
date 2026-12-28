#pragma once

#include <algorithm>
#include <cmath>
#include <limits>

namespace ESM4
{
    inline int magicItemValue(int base, double benefit)
    {
        if (!std::isfinite(benefit) || benefit <= 0)
            return base;
        return static_cast<int>(std::min<double>(std::numeric_limits<int>::max(), base + benefit));
    }

    // The stock inventory prices a weapon or arrow from its maximum
    // charge and the charge consumed by a single hit, even when empty.
    inline int chargedItemValue(int base, double capacity, double cost)
    {
        return magicItemValue(base, (capacity + cost) * 0.4);
    }
}
