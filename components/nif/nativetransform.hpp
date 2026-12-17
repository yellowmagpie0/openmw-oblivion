#ifndef OPENMW_COMPONENTS_NIF_NATIVETRANSFORM_HPP
#define OPENMW_COMPONENTS_NIF_NATIVETRANSFORM_HPP

#include "niftypes.hpp"
#include <optional>

namespace Nif
{
    enum class NativeTransformPrecision { Single, Double };

    // Nearest-even binary32 store. Values just above FLT_MAX can still round
    // to finite FLT_MAX; the overflow midpoint and nonfinite values reject.
    // Failure leaves destination unchanged.
    bool tryStoreNativeTransformFloat(double value, float& destination) noexcept;

    std::optional<Matrix3> tryMultiplyNativeMatrices(const Matrix3& left, const Matrix3& right,
        NativeTransformPrecision precision = NativeTransformPrecision::Double) noexcept;

    // Compose local transforms in parent space.
    std::optional<NiTransform> tryComposeNativeTransform(
        const NiTransform& parent, const NiTransform& local,
        NativeTransformPrecision precision = NativeTransformPrecision::Double) noexcept;
}

#endif
