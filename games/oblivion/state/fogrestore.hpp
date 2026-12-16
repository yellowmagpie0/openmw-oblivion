#pragma once

#include <components/esm3/fogstate.hpp>

namespace ESM4
{
    ESM::FogState prepareFogState(const ESM::FogState& state, bool interior);
}
