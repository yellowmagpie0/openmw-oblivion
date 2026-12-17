#ifndef OPENMW_COMPONENTS_ESM4_REFERENCEPLACEMENT_H
#define OPENMW_COMPONENTS_ESM4_REFERENCEPLACEMENT_H

#include <components/esm/position.hpp>
#include <components/nif/nativetransform.hpp>

namespace ESM4
{
    std::optional<Nif::NiTransform> referencePlacementRoot(const ESM::Position& position,
        float referenceScale, Nif::NativeTransformPrecision precision = Nif::NativeTransformPrecision::Single) noexcept;
}

#endif
