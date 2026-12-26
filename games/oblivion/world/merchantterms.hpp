#pragma once

#include <games/oblivion/rules/inventorymechanics.hpp>

#include <optional>

namespace MWWorld
{
    class Ptr;
    class World;

    // Both the menu and the atomic stock transaction resolve a fresh quote.
    // Never take the displayed price, available funds or disposition on trust.
    std::optional<ESM4::BarterTerms> merchantTerms(World& world, const Ptr& merchant);
}
