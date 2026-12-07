#ifndef OPENMW_ESM4_SCRIPTREFERENCEANGLE_H
#define OPENMW_ESM4_SCRIPTREFERENCEANGLE_H

#include <cmath>
#include <cstdint>
#include <numbers>

namespace ESM4
{
    inline float advanceScriptReferenceAngle(float radians, std::int32_t degreesPerSecond, double seconds)
    {
        // Oblivion Rotate (0x510620) stores the integrated angle in radians
        // before wrapping it into one positive turn. GetAngle reads that store.
        constexpr float radiansPerDegree = std::numbers::pi_v<float> / 180;
        constexpr float fullTurn = 2 * std::numbers::pi_v<float>;
        float angle = static_cast<float>(radians + degreesPerSecond * double(radiansPerDegree) * seconds);
        if (angle < 0 || angle >= fullTurn)
        {
            angle = std::fmod(angle, fullTurn);
            if (angle < 0)
                angle += fullTurn;
        }
        return angle;
    }
}

#endif
