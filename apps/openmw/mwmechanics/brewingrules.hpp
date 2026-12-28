#pragma once

#include "alchemy.hpp"

namespace MWMechanics
{
    // A matching recipe supplies a deterministic result. With a recipe
    // catalog, unmatched ingredients stay in the inventory.
    struct Recipe
    {
        ESM::ENAMstruct mEffect;
        int mValue;
        std::string (*mDescribe)(const ESM::ENAMstruct&, bool detailed);
        void (*mConfigure)(ESM::Potion&);
    };

    struct BrewingRules
    {
        const Recipe* (*mMatch)(const MWWorld::Ptr&, const Alchemy::TToolsContainer&,
            const Alchemy::TIngredientsContainer&, int count);
        void (*mTrain)();
        bool (*mKnown)(size_t index);
        std::string (*mMessage)(Alchemy::Result);
    };
}
