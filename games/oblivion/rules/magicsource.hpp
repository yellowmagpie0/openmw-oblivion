#pragma once

#include <components/esm/defs.hpp>
#include <components/esm/formkey.hpp>

namespace ESM4
{
    inline bool generatedMagicSource(const ESM::FormKey& source)
    {
        return source.isDynamic() && source.mNamespace == "shared-item" && source.mValue > 0;
    }

    // One flight can deliver several target effects from the same record.
    // Preserve the source and the cast's effectiveness until collision.
    inline constexpr auto SpellProjectile = ESM::fourCC("SPEL");
}
