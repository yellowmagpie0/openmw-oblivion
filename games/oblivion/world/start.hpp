#pragma once

#include <string_view>

namespace MWWorld { class World; }

namespace Oblivion
{
    bool startAtReference(MWWorld::World& world, std::string_view startCell);
}
