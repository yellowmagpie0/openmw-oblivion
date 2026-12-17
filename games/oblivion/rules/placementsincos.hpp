#ifndef OPENMW_COMPONENTS_ESM4_PLACEMENTSINCOS_H
#define OPENMW_COMPONENTS_ESM4_PLACEMENTSINCOS_H

#include <cmath>
#include <utility>

// Internal placement arithmetic. Callers validate finite |angle| < 2^63.
namespace ESM4::Detail
{
    inline std::pair<float, float> placementSinCos(float angle) noexcept
    {
        return {std::sin(angle), std::cos(angle)};
    }
}


#endif
