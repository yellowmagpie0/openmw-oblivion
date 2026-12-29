#pragma once

#include "actorrules.hpp"
#include <components/esm/refid.hpp>
#include "../mwbase/environment.hpp"
#include "../mwbase/world.hpp"

#include <optional>
#include <string>
#include <string_view>

namespace MWGui { struct BookRules; struct TradeRules; }
namespace MWMechanics { struct BrewingRules; struct ServiceRules; }
namespace MWWorld { class ESMStore; struct InventoryRules; class Action; class ConstPtr; }

namespace MWClass
{
    // Record classes can outlive the current world. Read its immutable table
    // on use and leave the default class behavior intact without a world.
    struct ItemRules
    {
        bool (*mHideArmor)(const MWWorld::ConstPtr&) = nullptr;
        std::optional<ESM::RefId> (*mArmorSkill)(const MWWorld::ConstPtr&, const MWWorld::ESMStore&) = nullptr;
        std::optional<float> (*mArmorRating)(
            const MWWorld::ConstPtr&, const MWWorld::Ptr&, const MWWorld::ESMStore&, float) = nullptr;
        float (*mWeight)(const MWWorld::ConstPtr&, const ESM::RefId&, float) = nullptr;
        std::unique_ptr<MWWorld::Action> (*mUse)(const MWWorld::Ptr&) = nullptr;
        std::optional<std::string> (*mText)(const MWWorld::ConstPtr&, float, int) = nullptr;
        bool (*mUseInterfaceLabels)(const MWWorld::ConstPtr&) = nullptr;
        std::string (*mIngredient)(MWBase::World&, const MWWorld::ConstPtr&) = nullptr;
        const MWMechanics::BrewingRules* mBrewing = nullptr;
        const MWMechanics::ServiceRules* mServices = nullptr;
        const MWGui::BookRules* mBooks = nullptr;
        const MWWorld::InventoryRules* mInventory = nullptr;
        const MWGui::TradeRules* mTrade = nullptr;
        bool mRequireIngredientEffect = true;
        bool mFallbackLabels = false;
        std::string_view (*mAmmoEquipWarning)(const MWWorld::ConstPtr&, const MWWorld::Ptr&) = nullptr;
    };

    inline const ItemRules& itemRules()
    {
        static constexpr ItemRules defaults;
        const auto* world = MWBase::Environment::get().getWorldOrNull();
        const auto* rules = world ? world->classRules() : nullptr;
        return rules && rules->mItems ? *rules->mItems : defaults;
    }

    inline float itemWeight(const MWWorld::ConstPtr& ptr, const ESM::RefId& id, float base)
    {
        if (!id.getIf<ESM::FormId>()) return base;
        if (const auto weight = itemRules().mWeight)
            return weight(ptr, id, base);
        return base;
    }
}
