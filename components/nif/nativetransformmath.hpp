#ifndef OPENMW_COMPONENTS_NIF_NATIVETRANSFORMMATH_HPP
#define OPENMW_COMPONENTS_NIF_NATIVETRANSFORMMATH_HPP

#include "nativetransform.hpp"

#include <limits>
#include <cmath>

namespace Nif::Detail
{
    class NativeTransformMath
    {
        NativeTransformPrecision mPrecision;

        double round(double value) const noexcept
        {
            // Keep extreme products in double until they can be summed or cancelled.
            if (mPrecision == NativeTransformPrecision::Double || std::abs(value) > std::numeric_limits<float>::max()
                || std::abs(value) < std::numeric_limits<float>::min())
                return value;
            return static_cast<float>(value);
        }

    public:
        explicit NativeTransformMath(NativeTransformPrecision precision) : mPrecision(precision) {}
        bool valid() const noexcept
        {
            return mPrecision == NativeTransformPrecision::Single || mPrecision == NativeTransformPrecision::Double;
        }
        double add(double a, double b) const noexcept { return round(a + b); }
        double multiply(double a, double b) const noexcept { return round(a * b); }
        double divide(double a, double b) const noexcept { return round(a / b); }
        double reciprocal(double value) const noexcept { return round(1.0 / value); }
        double squareRoot(double value) const noexcept { return round(std::sqrt(value)); }
        double dot(float a0, float b0, float a1, float b1, float a2, float b2) const noexcept
        {
            return add(add(multiply(a0, b0), multiply(a1, b1)), multiply(a2, b2));
        }
    };
}

#endif
