#pragma once

#include <games/oblivion/rules/crafting.hpp>
#include <apps/openmw/mwworld/ptr.hpp>

namespace MWWorld
{
    class World;
    class ESMStore;

    struct AlchemyKit
    {
        ESM4::AlchemyBench mBench;
        std::array<Ptr, 4> mApparatus;
        struct Ingredient
        {
            Ptr mItem;
            ESM4::AlchemyIngredient mRecipe;
        };
        std::vector<Ingredient> mIngredients;

        ESM4::AlchemyResult mixture(std::span<const Ptr> selected) const;
    };

    ESM4::AlchemyBench alchemySettings(const ESMStore& store);
    AlchemyKit availableAlchemy(World& world);
    bool createMixture(World& world, std::span<const Ptr> selected, std::string name, const ESM4::AlchemyResult& quote);
}
