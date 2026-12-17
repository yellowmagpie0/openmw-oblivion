#include "dropplacement.hpp"
#include "placementsincos.hpp"

#include <components/nif/niftypes.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace ESM4
{
    float droppedReferenceScale(std::optional<float> sourceExtraScale)
    {
        if (!sourceExtraScale) return 1.f;
        const float scale = *sourceExtraScale;
        if (!std::isfinite(scale))
            throw std::invalid_argument("Nonfinite dropped-reference source scale");
        if (scale <= .01f) return .01f;
        if (scale >= 10.f) return 10.f;
        return static_cast<float>(std::round(double(scale) * 100) / 100);
    }

    float scriptReferenceScale(float requestedScale)
    {
        if (!std::isfinite(requestedScale))
            throw std::invalid_argument("Nonfinite script reference scale");
        return droppedReferenceScale(std::clamp(requestedScale, .5f, 2.f));
    }

    std::optional<ESM::Position> defaultDroppedItemPlacement(
        const ESM::Position& actor, Nif::NativeTransformPrecision precision) noexcept
    {
        for (float value : actor.rot)
            if (!std::isfinite(value) || std::abs(double(value)) >= 0x1p63) return std::nullopt;
        for (float value : actor.pos)
            if (!std::isfinite(value)) return std::nullopt;
        const auto [sx, cx] = Detail::placementSinCos(actor.rot[0]);
        const auto [sy, cy] = Detail::placementSinCos(actor.rot[1]);
        const auto [sz, cz] = Detail::placementSinCos(actor.rot[2]);
        auto x = Nif::NiTransform::getIdentity(), y = x, z = x;
        x.mRotation.mValues[1][1] = x.mRotation.mValues[2][2] = cx;
        x.mRotation.mValues[1][2] = sx; x.mRotation.mValues[2][1] = -sx;
        y.mRotation.mValues[0][0] = y.mRotation.mValues[2][2] = cy;
        y.mRotation.mValues[0][2] = -sy; y.mRotation.mValues[2][0] = sy;
        z.mRotation.mValues[0][0] = z.mRotation.mValues[1][1] = cz;
        z.mRotation.mValues[0][1] = sz; z.mRotation.mValues[1][0] = -sz;
        const auto yz = Nif::tryMultiplyNativeMatrices(y.mRotation, z.mRotation, precision);
        if (!yz) return std::nullopt;
        const auto rotation = Nif::tryMultiplyNativeMatrices(x.mRotation, *yz, precision);
        if (!rotation) return std::nullopt;
        auto parent = Nif::NiTransform::getIdentity(), offset = parent;
        parent.mRotation = *rotation; parent.mTranslation = actor.asVec3();
        offset.mTranslation.set(0, 50, 30);
        const auto world = Nif::tryComposeNativeTransform(parent, offset, precision);
        if (!world) return std::nullopt;
        auto result = actor;
        for (unsigned i = 0; i < 3; ++i) result.pos[i] = world->mTranslation[i];
        return result;
    }

    namespace
    {
        constexpr float halfPi = std::numbers::pi_v<float> / 2;

        float angleFromAxes(float y, float x)
        {
            // Choose a consistent heading when an axis vanishes or lies on the negative X axis.
            if (y == 0.f)
                return x < 0.f ? std::numbers::pi_v<float> : 0.f;
            return std::atan2(y, x);
        }

        void validateRotation(const std::array<float, 9>& rotation)
        {
            for (float value : rotation)
                if (!std::isfinite(value)) throw std::invalid_argument("Nonfinite native drop rotation");
        }
    }

    DroppedItemPlacement droppedItemPlacement(
        const std::array<float, 9>& rotation, const std::array<float, 3>& translation)
    {
        validateRotation(rotation);
        for (float value : translation)
            if (!std::isfinite(value)) throw std::invalid_argument("Nonfinite native drop position");
        DroppedItemPlacement result;
        std::copy(translation.begin(), translation.end(), result.mPosition.pos);
        auto& angles = result.mPosition.rot;
        const float sine = rotation[7];
        angles[0] = -std::asin(std::clamp(sine, -1.f, 1.f));
        result.mUniqueRotation = angles[0] > -halfPi && angles[0] < halfPi;
        if (result.mUniqueRotation)
        {
            angles[1] = -angleFromAxes(-rotation[6], rotation[8]);
            angles[2] = -angleFromAxes(-rotation[1], rotation[4]);
        }
        else
        {
            angles[1] = 0;
            const float angle = angleFromAxes(rotation[2], rotation[0]);
            angles[2] = angles[0] <= -halfPi ? angle : -angle;
        }
        return result;
    }

    DroppedItemPlacement droppedItemPlacement(const Nif::NiTransform& worldTransform)
    {
        std::array<float, 9> rotation;
        for (unsigned row = 0; row < 3; ++row)
            for (unsigned column = 0; column < 3; ++column)
                rotation[row * 3 + column] = worldTransform.mRotation.mValues[row][column];
        return droppedItemPlacement(rotation, {worldTransform.mTranslation.x(),
            worldTransform.mTranslation.y(), worldTransform.mTranslation.z()});
    }

    DroppedItemPlacement physicalDroppedItemPlacement(
        const std::array<float, 9>& rotation, const std::array<float, 3>& translation)
    {
        validateRotation(rotation);
        for (float value : translation)
            if (!std::isfinite(value)) throw std::invalid_argument("Nonfinite physical reference position");
        DroppedItemPlacement result;
        std::copy(translation.begin(), translation.end(), result.mPosition.pos);
        auto& angles = result.mPosition.rot;
        const float sine = rotation[2];
        angles[1] = -std::asin(std::clamp(sine, -1.f, 1.f));
        result.mUniqueRotation = angles[1] > -halfPi && angles[1] < halfPi;
        if (result.mUniqueRotation)
        {
            angles[0] = -angleFromAxes(-rotation[5], rotation[8]);
            angles[2] = -angleFromAxes(-rotation[1], rotation[0]);
        }
        else
        {
            const float angle = angleFromAxes(rotation[3], rotation[4]);
            angles[0] = angles[1] <= -halfPi ? angle : -angle;
            angles[2] = 0;
        }
        return result;
    }
}
