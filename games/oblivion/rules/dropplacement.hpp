#ifndef OPENMW_COMPONENTS_ESM4_DROPPLACEMENT_H
#define OPENMW_COMPONENTS_ESM4_DROPPLACEMENT_H

#include <components/esm/position.hpp>
#include <components/nif/nativetransform.hpp>
#include <array>
#include <optional>

namespace Nif
{
    struct NiTransform;
}

namespace ESM4
{
    // Missing item scale uses the default for a fresh drop.
    float droppedReferenceScale(std::optional<float> sourceExtraScale);

    // Scripted scale changes have a narrower range than newly dropped items.
    float scriptReferenceScale(float requestedScale);

    // Use this pose when DropItem omits position and rotation.
    std::optional<ESM::Position> defaultDroppedItemPlacement(const ESM::Position& actor,
        Nif::NativeTransformPrecision precision = Nif::NativeTransformPrecision::Single) noexcept;

    struct DroppedItemPlacement
    {
        ESM::Position mPosition;
        // False at a pole: the selected angles are still valid drop arguments.
        bool mUniqueRotation = false;
    };

    // The nine consecutive original NiMatrix3 elements, with separate world
    // translation. Preserve embedded rotationScale; exclude only the separate
    // NiTransform scale. The native equipped-node caller does not forward its
    // separate scale to the drop. Nonfinite matrix/position inputs reject.
    // This computes arguments only; it does not select created-reference scale.
    DroppedItemPlacement droppedItemPlacement(
        const std::array<float, 9>& rotation, const std::array<float, 3>& translation);
    DroppedItemPlacement droppedItemPlacement(const Nif::NiTransform& worldTransform);

    DroppedItemPlacement physicalDroppedItemPlacement(
        const std::array<float, 9>& rotation, const std::array<float, 3>& translation);
}

#endif
