#pragma once

#include <components/esm3/effectlist.hpp>
#include <components/esm4/loadspel.hpp>

#include <array>
#include <optional>
#include <span>
#include <vector>

namespace ESM4
{
    // Store generated magic in the ordinary dynamic record stream. The type
    // tags distinguish native effect codes and actor values from TES3 effects.
    ESM::EffectList storeCraftedEffects(std::span<const SpellEffect> effects);
    std::vector<SpellEffect> readCraftedEffects(const ESM::EffectList& source);

    struct IngredientEffect
    {
        std::uint32_t mCode;
        std::uint32_t mActorValue;
        std::uint32_t mFlags;
        float mBaseCost;
        bool matches(const IngredientEffect& other) const;
    };

    struct AlchemyIngredient
    {
        ESM::RefId mId;
        float mWeight;
        std::vector<IngredientEffect> mEffects;
    };

    struct AlchemyBench
    {
        float mSkill = 0;
        float mLuck = 50;
        std::array<int, 4> mThresholds{ 25, 50, 75, 100 };
        // Mortar, alembic, calcinator, retort, in APPA order.
        std::array<float, 4> mQuality{};
        float mCostScale = 1.28f;
        float mDurationMultiplier = 0.1f;
        float mGoldMultiplier = 0.45f;
        // The three potion families have magnitude and duration (T1),
        // duration only (T2) or magnitude only (T3).
        float mAlembicMagnitude = -0.02f;
        float mAlembicDuration = -0.02f;
        float mAlembicDurationOnly = -0.02f;
        float mAlembicMagnitudeOnly = -0.02f;
        float mCalcinatorDuration = 0.01f;
        float mRetortDuration = 0.01f;

        std::size_t knownEffects() const;
        bool singleIngredient() const;
    };

    struct AlchemyResult
    {
        std::vector<SpellEffect> mEffects;
        float mWeight = 0;
        int mValue = 0;
        bool mPoison = false;
        std::size_t mPrimary = 0;
    };

    std::optional<SpellEffect> wortcraftEffect(const AlchemyBench& bench, const IngredientEffect& first);
    AlchemyResult mixIngredients(const AlchemyBench& bench, std::span<const AlchemyIngredient> ingredients);
}
