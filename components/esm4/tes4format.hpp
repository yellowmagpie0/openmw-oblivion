#pragma once

#include "reader.hpp"

namespace ESM4
{
    inline bool isTes4Format(const Reader& reader)
    {
        return !reader.hasFormVersion() && (reader.esmVersionF() == 0.8f || reader.esmVersionF() == 1.f);
    }
}
