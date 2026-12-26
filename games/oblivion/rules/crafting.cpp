#include "crafting.hpp"

#include <components/esm3/loadmgef.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <components/esm4/effectprofiles.hpp>

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace ESM4
{
    ESM::EffectList storeCraftedEffects(std::span<const SpellEffect> effects)
    {
        ESM::EffectList result;
        if (effects.empty() || effects.size() > 64)
            throw std::invalid_argument("Invalid generated magic effect count");
        for (const auto& source : effects)
        {
            if (!source.mId || source.mScriptEffect || source.mRange > SpellEffect::Target
                || source.mArea > 65535 || source.mDuration > 65535 || source.mMagnitude > 65535)
                throw std::invalid_argument("Invalid generated magic effect");
            ESM::ENAMstruct effect{};
            effect.mEffectID = ESM::RefId::index(ESM::REC_MGEF4, source.mId);
            effect.mAttribute = ESM::RefId::index(ESM::REC_AVIF4, source.mActorValue);
            effect.mRange = source.mRange;
            effect.mArea = source.mArea;
            effect.mDuration = source.mDuration;
            effect.mMagnMin = effect.mMagnMax = source.mMagnitude;
            result.mList.push_back({ effect, static_cast<std::uint32_t>(result.mList.size()) });
        }
        return result;
    }

    std::vector<SpellEffect> readCraftedEffects(const ESM::EffectList& source)
    {
        std::vector<SpellEffect> result;
        if (source.mList.size() > 64)
            return {};
        for (const auto& item : source.mList)
        {
            const auto& effect = item.mData;
            const auto* code = effect.mEffectID.getIf<ESM::IndexRefId>();
            const auto* actor = effect.mAttribute.getIf<ESM::IndexRefId>();
            if (!effect.mSkill.empty() || effect.mRange < 0 || effect.mRange > 2 || effect.mArea < 0
                || effect.mArea > 65535 || effect.mDuration < 0 || effect.mDuration > 65535
                || effect.mMagnMin != effect.mMagnMax || effect.mMagnMax < 0 || effect.mMagnMax > 65535)
                return {};
            auto& target = result.emplace_back();
            if (code && code->getRecordType() == ESM::REC_MGEF4 && code->getValue() && actor
                && actor->getRecordType() == ESM::REC_AVIF4)
            {
                target.mId = code->getValue();
                target.mActorValue = actor->getValue();
            }
            else if (effect.mEffectID == ESM::MagicEffect::DamageHealth && effect.mAttribute.empty())
            {
                // Existing saves from the tutorial poison recipe.
                target.mId = ESM::fourCC("DGHE");
                target.mActorValue = AV::Health;
            }
            else
                return {};
            target.mMagnitude = effect.mMagnMin;
            target.mDuration = effect.mDuration;
            target.mArea = effect.mArea;
            target.mRange = effect.mRange;
        }
        return result;
    }

    bool IngredientEffect::matches(const IngredientEffect& other) const
    {
        if (mCode != other.mCode || !mCode || mCode == ESM::fourCC("SEFF"))
            return false;
        // EFIT actor values on static effects are ignored. Attribute and
        // skill families must match the particular attribute or skill.
        constexpr unsigned useSkill = 0x80000;
        constexpr unsigned useAttribute = 0x100000;
        return (mFlags & EffectProfile::StaticActorValue) || !(mFlags & (useSkill | useAttribute))
            || mActorValue == other.mActorValue;
    }

    std::size_t AlchemyBench::knownEffects() const
    {
        return 1 + std::count_if(mThresholds.begin(), mThresholds.end() - 1,
            [&](int minimum) { return mSkill >= minimum; });
    }

    bool AlchemyBench::singleIngredient() const
    {
        return mSkill >= mThresholds.back();
    }

    namespace
    {
        bool validQuality(float quality) { return std::isfinite(quality) && quality >= 0.f && quality <= 10000.f; }

        // Approximate scaling anchored at the tutorial's 1 point for 5s
        // Damage Health mixture. Better tools and skill improve potency.
        SpellEffect brewEffect(const IngredientEffect& effect, const AlchemyBench& bench, float skill, bool poison)
        {
            const auto& q = bench.mQuality;
            const bool hostile = effect.mFlags & EffectProfile::Hostile;
            const float retort = hostile ? 1.f : 1.f + q[3] / 250.f;
            const float alembic = !hostile || poison ? 1.f : 1.f / (1.f + q[1] / 60.f);
            const float power = (1.f + (skill - 5.f) / 26.f + (q[0] - 10.f) / 95.f)
                * (1.f + q[2] / 260.f) * retort * alembic;
            const float cost = std::clamp(effect.mBaseCost, 0.01f, 10000.f);
            const auto amount = [](float value) {
                return static_cast<unsigned>(std::round(std::clamp(value, 1.f, 65535.f)));
            };
            SpellEffect result;
            result.mId = effect.mCode;
            result.mActorValue = effect.mActorValue;
            if (!(effect.mFlags & EffectProfile::NoMagnitude))
                result.mMagnitude = amount(power * std::pow(12.f / cost, 0.4f));
            if (!(effect.mFlags & EffectProfile::NoDuration))
                result.mDuration = amount(power * 5.f * std::pow(12.f / cost, 0.32f));
            return result;
        }
    }

    AlchemyResult mixIngredients(const AlchemyBench& bench, std::span<const AlchemyIngredient> ingredients)
    {
        if (ingredients.empty() || ingredients.size() > 4 || (ingredients.size() == 1 && !bench.singleIngredient())
            || !std::isfinite(bench.mSkill) || !std::isfinite(bench.mLuck) || bench.mQuality[0] <= 0.f
            || !std::ranges::all_of(bench.mQuality, validQuality))
            return {};
        struct Match
        {
            IngredientEffect mEffect;
            std::size_t mSources;
        };
        std::vector<Match> matches;
        AlchemyResult result;
        for (std::size_t i = 0; i < ingredients.size(); ++i)
        {
            const auto& item = ingredients[i];
            if (item.mId.empty() || !std::isfinite(item.mWeight) || item.mWeight < 0.f
                || std::ranges::find(ingredients.first(i), item.mId, &AlchemyIngredient::mId)
                    != ingredients.first(i).end())
                return {};
            result.mWeight += item.mWeight / ingredients.size();
            const auto count = ingredients.size() == 1 ? std::size_t{ 1 } : bench.knownEffects();
            for (std::size_t j = 0; j < std::min(count, item.mEffects.size()); ++j)
            {
                const auto& effect = item.mEffects[j];
                if (!effect.matches(effect) || !std::isfinite(effect.mBaseCost))
                    continue;
                auto existing = std::ranges::find_if(matches, [&](const Match& m) { return m.mEffect.matches(effect); });
                if (existing == matches.end())
                    matches.push_back({ effect, 1u << i });
                else
                    existing->mSources |= 1u << i;
            }
        }
        if (ingredients.size() > 1)
            std::erase_if(matches, [](const Match& match) { return !(match.mSources & (match.mSources - 1)); });
        if (matches.empty() || !std::isfinite(result.mWeight))
            return {};
        const auto beneficial = std::ranges::find_if(matches, [](const Match& m) {
            return !(m.mEffect.mFlags & EffectProfile::Hostile);
        });
        result.mPoison = beneficial == matches.end();
        if (!result.mPoison)
            result.mPrimary = beneficial - matches.begin();
        const float skill = std::clamp(bench.mSkill + 0.4f * (bench.mLuck - 50.f), 0.f, 100.f);
        result.mValue = std::max(1, static_cast<int>(std::lround(skill * 0.5f + 0.05f * bench.mQuality[0])));
        for (const auto& match : matches)
            result.mEffects.push_back(brewEffect(match.mEffect, bench, skill, result.mPoison));
        return result;
    }
}
