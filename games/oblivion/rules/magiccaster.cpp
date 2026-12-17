#include <components/esm4/gamehours.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <components/esm4/randomdraw.hpp>
#include "magiccaster.hpp"
#include <components/esm/defs.hpp>
#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <set>
#include <utility>
namespace ESM4
{
    void PowerUseState::validate() const
    {
        if (!mSpell.isContent() || ESM::FormKey::deserialize(mSpell.serialize()) != mSpell
            || !std::isfinite(mUsedAt) || mUsedAt < 0)
            throw std::invalid_argument("invalid native greater-power use history");
    }

    bool PowerUseState::available(double gameHours) const
    {
        validate();
        if (!std::isfinite(gameHours) || gameHours < 0)
            throw std::invalid_argument("invalid native greater-power clock");
        return gameHours - mUsedAt >= ESM4::HoursPerGameDay;
    }

    void MagicProjectileState::validate() const
    {
        if (mCaster.isNull() || !mSource.isContent() || !mCell.isContent()
            || ESM::FormKey::deserialize(mCaster.serialize()) != mCaster
            || ESM::FormKey::deserialize(mSource.serialize()) != mSource
            || ESM::FormKey::deserialize(mCell.serialize()) != mCell
            || mModel.empty() || mModel.find('\0') != std::string::npos)
            throw std::invalid_argument("invalid native magic projectile identity or model");
        if (mEffectCode != ESM::fourCC("SHDG") && mEffectCode != ESM::fourCC("FIDG") && mEffectCode != ESM::fourCC("FRDG")
            && mEffectCode != ESM::fourCC("CHRM") && mEffectCode != ESM::fourCC("DGFA")
            && mEffectCode != ESM::fourCC("OPEN") && mEffectCode != ESM::fourCC("CHML")
            && mEffectCode != ESM::fourCC("DSPL") && mEffectCode != ESM::fourCC("FOSP")
            && mEffectCode != ESM::fourCC("SEFF") && mEffectCode != ESM::fourCC("DGHE")
            && mEffectCode != ESM::fourCC("DEMO") && mEffectCode != ESM::fourCC("FOHE")
            && mEffectCode != ESM::fourCC("REHE"))
            throw std::invalid_argument("unsupported native projectile effect");
        if (mEffectCode == ESM::fourCC("FOHE") && (!mCaster.isContent() || !(mMagnitude > 0.f)))
            throw std::invalid_argument("invalid Fortify Health projectile");
        if (mEffectCode == ESM::fourCC("REHE") && !mCaster.isContent())
            throw std::invalid_argument("native restoration bolt requires a placed caster");
        if (mEffectCode == ESM::fourCC("DGHE") && !mCaster.isContent())
            throw std::invalid_argument("native Damage Health projectile requires a placed caster");
        if (mEffectCode == ESM::fourCC("OPEN") && mCaster != ESM::FormKey::dynamic("player", 1))
            throw std::invalid_argument("native Open projectile requires a player caster");
        if (mEffectCode == ESM::fourCC("FOSP") && mCaster != ESM::FormKey::dynamic("player", 1))
            throw std::invalid_argument("native Elevate Magicka projectile requires a player caster");
        if (mEffectCode == ESM::fourCC("DEMO") && mCaster != ESM::FormKey::dynamic("player", 1))
            throw std::invalid_argument("native Demoralize projectile requires a player caster");
        if ((mEffectCode == ESM::fourCC("CHML") || mEffectCode == ESM::fourCC("DSPL"))
            && mCaster == ESM::FormKey::dynamic("player", 1))
            throw std::invalid_argument("scripted utility projectile requires a nonplayer caster");
        if (mEffectCode == ESM::fourCC("SEFF")
            && mMagnitude != 0.f)
            throw std::invalid_argument("invalid scripted projectile source, caster, or magnitude");
        for (float value : mPosition)
            if (!std::isfinite(value)) throw std::invalid_argument("nonfinite magic projectile position");
        double speedSquared = 0;
        for (float value : mVelocity)
        {
            if (!std::isfinite(value)) throw std::invalid_argument("nonfinite magic projectile velocity");
            speedSquared += double(value) * value;
        }
        if (speedSquared <= 0 || !std::isfinite(mMagnitude) || mMagnitude < 0
            || !std::isfinite(mDistance) || !std::isfinite(mMaximumDistance)
            || mDistance < 0 || mMaximumDistance <= 0 || mDistance > mMaximumDistance)
            throw std::invalid_argument("invalid native magic projectile magnitude or flight range");
    }

    MagicProjectileState advanceMagicProjectile(const MagicProjectileState& state, float duration)
    {
        state.validate();
        if (!std::isfinite(duration) || duration < 0)
            throw std::invalid_argument("invalid magic projectile frame duration");
        const double speed = std::hypot(double(state.mVelocity[0]), double(state.mVelocity[1]), double(state.mVelocity[2]));
        const double distance = std::min(double(state.mMaximumDistance) - state.mDistance, speed * duration);
        auto next = state;
        for (std::size_t i = 0; i < 3; ++i)
            next.mPosition[i] = static_cast<float>(state.mPosition[i] + state.mVelocity[i] * (distance / speed));
        next.mDistance = static_cast<float>(state.mDistance + distance);
        next.validate();
        return next;
    }

    void SpellCastState::validate() const
    {
        if (!mSpell.isContent() || mSpell != ESM::FormKey::deserialize(mSpell.serialize()) || mAnimationGroup.empty()
            || mAnimationGroup.find('\0') != std::string::npos)
            throw std::invalid_argument("native cast requires a content spell and animation group");
        for (float value : {mCost, mElapsed, mReleaseTime, mDuration})
            if (!std::isfinite(value) || value < 0)
                throw std::invalid_argument("native cast timing and cost must be finite and nonnegative");
        if (mReleaseTime <= 0 || mReleaseTime >= mDuration || mElapsed > mDuration
            || mReleased != (mElapsed >= mReleaseTime))
            throw std::invalid_argument("inconsistent native cast release ownership");
    }

    bool advanceSpellCast(SpellCastState& state, float duration)
    {
        state.validate();
        if (!std::isfinite(duration) || duration < 0)
            throw std::invalid_argument("invalid native cast frame duration");
        const float elapsed = static_cast<float>(std::min(double(state.mDuration), double(state.mElapsed) + duration));
        const bool release = !state.mReleased && elapsed >= state.mReleaseTime;
        state.mElapsed = elapsed;
        state.mReleased = state.mReleased || release;
        return release;
    }

    ScrollChameleonStep advanceScrollChameleon(float elapsed, float duration, float lifetime)
    {
        if (!std::isfinite(lifetime) || !std::isfinite(elapsed) || elapsed < 0 || elapsed >= lifetime
            || !std::isfinite(duration) || duration < 0)
            throw std::invalid_argument("invalid native Chameleon lifetime");
        const float next = static_cast<float>(std::min(double(lifetime), double(elapsed) + duration));
        return {next, next >= lifetime};
    }

    void ScrollChameleonState::validate() const
    {
        if (!mScroll.isContent() || !mEnchantment.isContent()
            || ESM::FormKey::deserialize(mScroll.serialize()) != mScroll
            || ESM::FormKey::deserialize(mEnchantment.serialize()) != mEnchantment
            || !std::isfinite(mMagnitude) || mMagnitude <= 0)
            throw std::invalid_argument("invalid native Chameleon source or resolved magnitude");
        advanceScrollChameleon(mElapsed, 0.f, mDuration);
    }

    float applyScrollChameleon(std::vector<ScrollChameleonState>& effects, ScrollChameleonState application)
    {
        application.validate();
        if (application.mElapsed != 0)
            throw std::invalid_argument("new Chameleon application must start at zero");
        std::set<ESM::FormKey> sources;
        for (const auto& effect : effects)
        {
            effect.validate();
            if (!sources.insert(effect.mEnchantment).second)
                throw std::invalid_argument("duplicate Chameleon application source");
        }
        auto next = effects;
        const auto previous = std::find_if(next.begin(), next.end(),
            [&](const auto& effect) { return effect.mEnchantment == application.mEnchantment; });
        const float delta = application.mMagnitude - (previous == next.end() ? 0.f : previous->mMagnitude);
        if (previous != next.end()) next.erase(previous);
        next.push_back(std::move(application));
        effects.swap(next);
        return delta;
    }

    namespace
    {
        void validateSpellCostSettings(const SpellCostSettings& settings)
        {
            for (float value : {settings.mAreaMultiplier, settings.mDurationMultiplier,
                     settings.mMagnitudeExponent, settings.mTargetMultiplier, settings.mSkillBase,
                     settings.mSkillMultiplier, settings.mLuckMultiplier})
                if (!std::isfinite(value) || value < 0)
                    throw std::invalid_argument("invalid native spell cost setting");
        }

        double spellCostSkillFactor(std::int32_t skill, std::int32_t luck, const SpellCostSettings& settings)
        {
            const double adjusted = std::clamp(double(skill) + double(luck) * settings.mLuckMultiplier
                    + settings.mLuckBase, 0., double(AV::SkillCap));
            return settings.mSkillBase + (1. - adjusted / AV::SkillCap) * settings.mSkillMultiplier;
        }

        float checkedSpellCost(double cost)
        {
            if (!std::isfinite(cost) || cost < 0 || cost > std::numeric_limits<float>::max())
                throw std::invalid_argument("native spell cost overflow");
            return static_cast<float>(cost);
        }

        float integerRatio24(std::int32_t numerator, std::int32_t denominator)
        {
            const bool negative = (numerator < 0) != (denominator < 0);
            const auto magnitude = [](std::int32_t value) {
                return static_cast<std::uint64_t>(value < 0 ? -std::int64_t(value) : std::int64_t(value));
            };
            const auto n = magnitude(numerator), d = magnitude(denominator);
            if (n == 0) return negative ? -0.f : 0.f;
            int exponent = int(std::bit_width(n)) - int(std::bit_width(d));
            if (exponent >= 0 ? n < (d << exponent) : (n << -exponent) < d) --exponent;
            const int shift = 23 - exponent;
            const auto scaledNumerator = shift >= 0 ? n << shift : n;
            const auto scaledDenominator = shift < 0 ? d << -shift : d;
            auto significand = scaledNumerator / scaledDenominator;
            const auto remainder = scaledNumerator % scaledDenominator;
            if (remainder * 2 > scaledDenominator ||
                (remainder * 2 == scaledDenominator && significand % 2)) ++significand;
            const float result = static_cast<float>(std::ldexp(double(significand), exponent - 23));
            return negative ? -result : result;
        }
        // factor is the nonnegative normal binary32 coverage fraction, or
        // zero. Keep the exact integer product before PC24 rounding: its up
        // to 55 significant bits can otherwise double-round through double.
        float integerProduct24(std::int32_t integer, float factor)
        {
            const auto magnitude = static_cast<std::uint64_t>(
                integer < 0 ? -std::int64_t(integer) : std::int64_t(integer));
            if (magnitude == 0 || factor == 0)
                return integer < 0 ? -0.f : 0.f;
            const auto encoded = std::bit_cast<std::uint32_t>(factor);
            const auto mantissa = (encoded & 0x7fffffu) | 0x800000u;
            const auto product = magnitude * mantissa;
            const int excess = int(std::bit_width(product)) - 24;
            const int shift = excess > 0 ? excess : 0;
            auto significand = product >> shift;
            if (shift != 0)
            {
                const auto remainder = product & ((std::uint64_t{1} << shift) - 1);
                const auto half = std::uint64_t{1} << (shift - 1);
                if (remainder > half || (remainder == half && significand % 2))
                    ++significand;
            }
            const int exponent = int((encoded >> 23) & 0xffu) - 127 - 23;
            const float result = static_cast<float>(std::ldexp(double(significand), exponent + shift));
            return integer < 0 ? -result : result;
        }
        // Original x87 PC24 rounds precision at arithmetic instructions but
        // retains its extended exponent until explicit binary32 stores.
        double rounded24(double value)
        {
            if (value == 0 || !std::isfinite(value)) return value;
            int exponent;
            const double scaled = std::ldexp(std::frexp(std::abs(value), &exponent), 24);
            const double lower = std::floor(scaled);
            const double fraction = scaled - lower;
            const double mantissa = lower + (fraction > .5 || (fraction == .5 && static_cast<std::uint32_t>(lower) % 2));
            return std::copysign(std::ldexp(mantissa, exponent - 24), value);
        }
    }

    float spellEffectMagickaCost(const SpellEffectCostInput& effect, std::int32_t skill,
        std::int32_t luck, const SpellCostSettings& settings)
    {
        validateSpellCostSettings(settings);
        if (!std::isfinite(effect.mBaseCost) || effect.mBaseCost < 0)
            throw std::invalid_argument("invalid native effect base cost");
        for (auto value : {effect.mMagnitude, effect.mDuration, effect.mArea})
            if (value > std::uint32_t(std::numeric_limits<std::int32_t>::max()))
                throw std::invalid_argument("unrepresentable native spell cost input");
        const double area = std::max(1., double(effect.mArea) * settings.mAreaMultiplier);
        const double magnitude = std::pow(double(std::max(1u, effect.mMagnitude)), settings.mMagnitudeExponent);
        const double base = effect.mBaseCost * double(settings.mDurationMultiplier)
            * std::max(1u, effect.mDuration) * area * magnitude
            * (effect.mTarget ? settings.mTargetMultiplier : 1.f);
        const float cost = checkedSpellCost(base * spellCostSkillFactor(skill, luck, settings));
        // Original 413890 floors each calculated effect and applies a minimum
        // of one. Gameplay arithmetic uses ordinary floating point here.
        return std::max(1.f, std::floor(cost));
    }

    float manualSpellMagickaCost(std::uint32_t cost, std::int32_t skill,
        std::int32_t luck, const SpellCostSettings& settings)
    {
        validateSpellCostSettings(settings);
        if (cost > std::uint32_t(std::numeric_limits<std::int32_t>::max()))
            throw std::invalid_argument("unrepresentable native manual spell cost");
        return checkedSpellCost(cost * spellCostSkillFactor(skill, luck, settings));
    }

    void validateCombatSpellPowerSettings(const CombatSpellPowerSettings& settings)
    {
        for (float value : {settings.mFatigueBase, settings.mFatigueMultiplier,
                 settings.mArmorPenaltyMinimum, settings.mArmorPenaltyMaximum})
            if (!std::isfinite(value))
                throw std::invalid_argument("nonfinite native combat spell power setting");
    }

    float playerCombatSpellPower(const PlayerCombatSpellPower& input, const CombatSpellPowerSettings& settings)
    {
        for (const auto coverage : {input.mLightCoverage, input.mHeavyCoverage})
            if (coverage < 0 || coverage > FullPercent)
                throw std::invalid_argument("invalid native casting armor coverage");
        validateCombatSpellPowerSettings(settings);
        float armor = 1.f;
        if (input.mLightCoverage + input.mHeavyCoverage > 0)
        {
            const auto term = [&](std::int32_t skill, std::int32_t coverage) {
                if (skill >= settings.mJourneymanMinimum) return 0.f;
                skill = std::min(skill, AV::SkillCap);
                // Original integer SUB/ADD wrap before FILD; retain their
                // int32 result even for negative/extreme current skills.
                const auto twice = std::bit_cast<std::int32_t>(
                    (std::uint32_t{ AV::SkillCap / 2 } - static_cast<std::uint32_t>(skill)) * 2u);
                const float fraction = static_cast<float>(rounded24(double(coverage) / FullPercent));
                return integerProduct24(twice, fraction);
            };
            const float light = term(input.mLightArmor, input.mLightCoverage);
            const float heavy = term(input.mHeavyArmor, input.mHeavyCoverage);
            const double sum = rounded24(double(light) + heavy);
            const double range = rounded24(double(settings.mArmorPenaltyMaximum) - settings.mArmorPenaltyMinimum);
            const double weighted = rounded24(sum * range);
            const double scaled = rounded24(weighted / FullPercent);
            const double remaining = rounded24(1. - scaled);
            armor = static_cast<float>(rounded24(remaining - settings.mArmorPenaltyMinimum));
        }
        float fatigue = 1.f;
        if (input.mBaseFatigue != 0 && input.mCurrentFatigue != input.mBaseFatigue)
        {
            const float ratio = integerRatio24(input.mCurrentFatigue, input.mBaseFatigue);
            const double contribution = rounded24(double(settings.mFatigueMultiplier) * ratio);
            fatigue = static_cast<float>(rounded24(double(settings.mFatigueBase) + contribution));
        }
        const float result = static_cast<float>(rounded24(double(armor) * fatigue));
        if (!std::isfinite(result)) throw std::invalid_argument("native combat spell power overflow");
        return result;
    }
}
