#pragma once

#include <components/esm/formkey.hpp>

#include <vector>

namespace MWWorld
{
    class Ptr;
    class World;

    struct SpellOffer
    {
        ESM::FormKey mSpell;
        int mPrice;
        int mHaggle;
        bool operator==(const SpellOffer&) const = default;
    };

    std::vector<SpellOffer> spellOffers(World& world, const Ptr& actor, int haggle);
    bool purchaseSpell(World& world, const Ptr& actor, const SpellOffer& offer);
}
