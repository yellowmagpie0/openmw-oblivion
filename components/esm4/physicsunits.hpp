#pragma once

namespace ESM4::PhysicsUnits
{
    // Preserve the two measured factors and each caller's rounding point.
    inline constexpr double HavokPerWorldUnit = 0.1428767293691635;
    inline constexpr double WorldUnitsPerHavok = 6.999040126800537;
    inline constexpr float DefaultGravityZ = -73.57500457763672f;

    constexpr double toHavok(double world) { return world * HavokPerWorldUnit; }
    constexpr double toWorld(double havok) { return havok * WorldUnitsPerHavok; }
}
