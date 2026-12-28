#include "magicdesign.hpp"
#include "itemvalue.hpp"

#include <components/esm4/actorvalueids.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace ESM4
{
    using namespace EffectProfile;

    bool MagicDesign::allowsRange(AltarKind kind, unsigned range) const
    {
        if (range > SpellEffect::Target)
            return false;
        if (kind == AltarKind::Apparel)
            return range == SpellEffect::Self && (mFlags & AllowSelf);
        if (kind == AltarKind::Weapon)
            return range == SpellEffect::Touch && (mFlags & AllowTouch);
        return mFlags & (AllowSelf << range);
    }

    bool MagicDesign::allows(AltarKind kind) const
    {
        if (!mCode || mSchool > Restoration || !std::isfinite(mBaseCost) || mBaseCost < 0.f)
            return false;
        switch (kind)
        {
            case AltarKind::Spell: return (mFlags & Spellmaking) && (mFlags & (AllowSelf | AllowTarget | AllowTouch));
            case AltarKind::Weapon: return (mFlags & Enchanting) && (mFlags & AllowTouch);
            case AltarKind::Apparel:
                return (mFlags & Enchanting) && (mFlags & AllowSelf)
                    && std::isfinite(mFactors.mEnchantment) && mFactors.mEnchantment >= 0
                    && std::isfinite(mFactors.mBarter) && mFactors.mBarter >= 0;
        }
        return false;
    }

    bool MagicDesign::sameEffect(const SpellEffect& a, const SpellEffect& b) const
    {
        return a.mId == b.mId && (!(mFlags & (UseSkill | UseAttribute)) || a.mActorValue == b.mActorValue);
    }

    SpellEffect MagicDesign::initial(AltarKind kind, unsigned soul, const AltarSettings& settings) const
    {
        SpellEffect result;
        result.mId = mCode;
        result.mActorValue = mFlags & UseSkill ? static_cast<unsigned>(AV::Armorer)
            : mFlags & UseAttribute ? static_cast<unsigned>(AV::Strength) : mActorValue;
        for (unsigned range = SpellEffect::Self; range <= SpellEffect::Target; ++range)
            if (allowsRange(kind, range))
            {
                result.mRange = range;
                break;
            }
        if (!(mFlags & NoDuration) && kind != AltarKind::Apparel)
            result.mDuration = 1;
        if (!(mFlags & NoMagnitude))
        {
            result.mMagnitude = 1;
            if (kind == AltarKind::Apparel)
            {
                // A constant effect starts at five points. Its increase per
                // soul level is determined by the two authored MGEF values.
                const float strength = 5.f + mBaseCost * mFactors.mEnchantment * settings.soulLevel(soul);
                if (std::isfinite(strength))
                    result.mMagnitude = static_cast<unsigned>(std::clamp(std::round(strength), 1.f, 65535.f));
            }
        }
        return result;
    }

    bool MagicDesign::accepts(const SpellEffect& effect, AltarKind kind, unsigned soul, const AltarSettings& settings) const
    {
        if (!allows(kind) || effect.mId != mCode || effect.mScriptEffect || !allowsRange(kind, effect.mRange))
            return false;
        if ((mFlags & UseSkill) ? !AV::isSkill(effect.mActorValue)
            : (mFlags & UseAttribute) ? effect.mActorValue > AV::Luck : effect.mActorValue != mActorValue)
            return false;
        if (kind == AltarKind::Apparel)
            return !effect.mDuration && !effect.mArea && settings.soulLevel(soul)
                && effect.mMagnitude == initial(kind, soul, settings).mMagnitude;
        const auto adjustable = [](unsigned value, unsigned maximum, bool locked) {
            return locked ? value == 0 : value > 0 && value <= maximum;
        };
        return adjustable(effect.mMagnitude, 100, mFlags & NoMagnitude)
            && adjustable(effect.mDuration, 120, mFlags & NoDuration)
            && effect.mArea <= (effect.mRange == SpellEffect::Self || (mFlags & NoArea) ? 0u : 100u);
    }

    static WeaponEnchantmentCostEffect costEffect(const MagicDesign& design, const SpellEffect& effect)
    {
        return { design.mBaseCost, effect.mMagnitude, effect.mArea, effect.mDuration, effect.mRange,
            bool(design.mFlags & NoMagnitude), bool(design.mFlags & NoArea), bool(design.mFlags & NoDuration),
            bool(design.mFlags & SkipAutoCost) };
    }

    std::optional<DesignQuote> stoneQuote(AltarKind kind, unsigned uses, std::span<const MagicDesign> definitions,
        std::span<const SpellEffect> effects, const WeaponEnchantmentCostSettings& settings)
    {
        if (effects.empty() || effects.size() > 8 || kind == AltarKind::Spell || !uses || uses > 255)
            return {};
        std::vector<WeaponEnchantmentCostEffect> costs;
        for (const auto& effect : effects)
        {
            const auto design = std::ranges::find(definitions, effect.mId, &MagicDesign::mCode);
            if (design == definitions.end() || effect.mScriptEffect || effect.mArea > 65535
                || effect.mMagnitude > 65535 || effect.mDuration > 65535
                || effect.mRange != (kind == AltarKind::Apparel ? SpellEffect::Self : SpellEffect::Touch))
                return {};
            costs.push_back(costEffect(*design, effect));
        }
        DesignQuote quote;
        if (kind == AltarKind::Weapon)
        {
            const auto cost = weaponEnchantmentCost({}, costs, settings);
            if (cost > static_cast<float>(std::numeric_limits<std::uint16_t>::max() / uses))
                return {};
            quote.mCost = std::max(1, static_cast<int>(cost));
            quote.mUses = static_cast<int>(uses);
        }
        return quote;
    }

    unsigned AltarSettings::soulLevel(unsigned soul) const
    {
        const auto tier = std::ranges::find(mSoulValues, soul);
        return soul && tier != mSoulValues.end() ? static_cast<unsigned>(tier - mSoulValues.begin()) + 1 : 0;
    }

    bool AltarSettings::meetsSpellRank(unsigned school, unsigned rank) const
    {
        return school < mSkills.size() && rank <= mRankCosts.size() && mSkills[school] >= static_cast<int>(rank) * 25;
    }

    int AltarSettings::enchantmentLimit(unsigned soul) const
    {
        // The altar limits the cost of a single strike by the captured
        // soul's tier. The whole charge is still available when counting uses.
        constexpr std::array limits{ 0, 15, 25, 40, 60, 85 };
        return limits[soulLevel(soul)];
    }

    std::optional<DesignQuote> designQuote(AltarKind kind, unsigned soul, std::span<const MagicDesign> known,
        std::span<const SpellEffect> effects, const AltarSettings& settings)
    {
        if (effects.empty() || effects.size() > (kind == AltarKind::Apparel ? 1 : 8))
            return {};
        DesignQuote quote;
        double base = 0;
        double cast = 0;
        double mostExpensive = -1;
        for (std::size_t i = 0; i < effects.size(); ++i)
        {
            const auto& effect = effects[i];
            const auto design = std::ranges::find(known, effect.mId, &MagicDesign::mCode);
            if (design == known.end() || !design->accepts(effect, kind, soul, settings)
                || std::ranges::any_of(effects.first(i), [&](const auto& e) { return design->sameEffect(e, effect); }))
                return {};
            if (kind == AltarKind::Apparel)
            {
                const double price = apparelEffectValue(
                    design->mFactors.mBarter, effect.mMagnitude, design->mFlags & NoMagnitude);
                if (price > std::numeric_limits<int>::max())
                    return {};
                quote.mGold = static_cast<int>(price);
                quote.mSchool = design->mSchool;
                return quote;
            }
            const auto raw = costEffect(*design, effect);
            const float units = weaponEnchantmentCost({}, std::span(&raw, 1), settings.mEnchantments);
            base += units;
            if (units > mostExpensive)
            {
                mostExpensive = units;
                quote.mSchool = design->mSchool;
            }
            if (kind == AltarKind::Spell)
                cast += spellEffectMagickaCost({ design->mBaseCost, effect.mMagnitude, effect.mDuration,
                    effect.mArea, effect.mRange == SpellEffect::Target }, settings.mSkills[design->mSchool],
                    settings.mLuck, settings.mSpells);
        }
        const double price = kind == AltarKind::Spell ? cast * settings.mSpellGold : base * settings.mEnchantGold;
        if (!(price >= 0 && price <= std::numeric_limits<int>::max())
            || std::max(cast, base) > std::numeric_limits<int>::max())
            return {};
        quote.mGold = std::max(1, static_cast<int>(price));
        if (kind == AltarKind::Spell)
        {
            quote.mCost = std::max(1, static_cast<int>(cast));
            quote.mRank = std::ranges::count_if(settings.mRankCosts, [base](int value) { return base >= value; });
        }
        else
        {
            quote.mCost = std::max(1, static_cast<int>(base));
            quote.mUses = static_cast<int>(soul / static_cast<unsigned>(quote.mCost));
            quote.mMaximumCost = settings.enchantmentLimit(soul);
            quote.mAffordableCharge = quote.mUses > 0 && quote.mCost <= quote.mMaximumCost;
        }
        return quote;
    }
}
