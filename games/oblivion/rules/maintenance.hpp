#pragma once

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>

namespace ESM4
{
    inline constexpr bool canRepairEnchantment(int armorer) { return armorer >= 50; }

    inline constexpr int repairLimit(int maximum, int armorer)
    {
        if (maximum <= 0 || armorer < 75)
            return maximum;
        return maximum + std::min(maximum / 4, std::numeric_limits<int>::max() - maximum);
    }

    inline std::optional<float> applySoul(float current, float maximum, int units)
    {
        if (!std::isfinite(current) || !std::isfinite(maximum) || current < 0 || current >= maximum || units <= 0)
            return std::nullopt;
        const float result = std::min(current + units, maximum);
        return result > current ? std::optional(result) : std::nullopt;
    }
}
