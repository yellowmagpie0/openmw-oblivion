#pragma once

#include <string>
#include <utility>
#include <vector>

namespace MWGui
{
    class MenuView;
}

namespace MWWorld
{
    class World;
}

namespace Oblivion::Ui
{
    // Keep the digit strings intact when binding uint32 counters to XML traits.
    using PlayerStatistics = std::vector<std::pair<std::string, std::string>>;
    PlayerStatistics playerStatistics(MWWorld::World& world, const MWGui::MenuView& menu);
}
