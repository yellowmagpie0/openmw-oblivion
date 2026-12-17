#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>

namespace NifBullet::RagdollLimits
{
    // Apply the same budgets to decoded shapes and runtime simulation inputs.
    inline constexpr std::size_t MaxShapeDepth = 128;
    inline constexpr std::size_t MaxShapeNodes = 4096;
    inline constexpr std::size_t MaxStripIndices = 4096;
    inline constexpr std::size_t MaxStripVertices = 1024;
    inline constexpr std::size_t MaxUniqueVertices = 256;
    inline constexpr std::size_t MaxStripTriangles = 512;
    inline constexpr std::size_t MaxChildCount = std::numeric_limits<std::uint16_t>::max();
    inline constexpr std::size_t MaxIndexedElements = MaxChildCount + 1;
    inline constexpr std::size_t TriangleVertices = 3;
    inline constexpr std::size_t MinimumHullVertices = TriangleVertices + 1;
    inline constexpr std::size_t MinimumClosedFaces = 4; // Tetrahedron.

    // The angular step holds half the rotation. Convert its squared length
    // to squared fractions of a half turn with the original float factor.
    inline constexpr float HalfAngleScaleSquared = 0.40528470277786255f;
    inline constexpr float MaxStepHalfTurns = .9f;
}
