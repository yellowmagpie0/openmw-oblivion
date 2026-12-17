#ifndef OPENMW_COMPONENTS_ESM4_BIPEDMODEL_H
#define OPENMW_COMPONENTS_ESM4_BIPEDMODEL_H

#include <components/esm/path.hpp>

namespace ESM4
{
    // Female roles can fall back to male voices. The reverse is not allowed.
    inline const ESM::Path& bipedModelForSex(const ESM::Path& male, const ESM::Path& female, bool isFemale)
    {
        return isFemale && !female.empty() ? female : male;
    }
}

#endif
