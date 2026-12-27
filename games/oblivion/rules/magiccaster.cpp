#include <games/oblivion/rules/magicsource.hpp>
#include <components/esm4/gamehours.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <components/esm4/randomdraw.hpp>
#include "magiccaster.hpp"
#include <components/esm/defs.hpp>
#include <algorithm>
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
        const bool composite = mEffectCode == SpellProjectile;
        if (mCaster.isNull() || (!mSource.isContent() && !(composite && generatedMagicSource(mSource)))
            || !mCell.isContent()
            || ESM::FormKey::deserialize(mCaster.serialize()) != mCaster
            || ESM::FormKey::deserialize(mSource.serialize()) != mSource
            || ESM::FormKey::deserialize(mCell.serialize()) != mCell
            || mModel.empty() || mModel.find('\0') != std::string::npos)
            throw std::invalid_argument("invalid native magic projectile identity or model");
        if (composite && (mCaster != ESM::FormKey::dynamic("player", 1) || !mTarget.isNull()))
            throw std::invalid_argument("Invalid player spell projectile owner");
        if (!composite && mEffectCode != ESM::fourCC("SHDG") && mEffectCode != ESM::fourCC("FIDG") && mEffectCode != ESM::fourCC("FRDG")
            && mEffectCode != ESM::fourCC("CHRM") && mEffectCode != ESM::fourCC("DGFA")
            && mEffectCode != ESM::fourCC("OPEN") && mEffectCode != ESM::fourCC("CHML")
            && mEffectCode != ESM::fourCC("DSPL") && mEffectCode != ESM::fourCC("FOSP")
            && mEffectCode != ESM::fourCC("SEFF") && mEffectCode != ESM::fourCC("DGHE")
            && mEffectCode != ESM::fourCC("DEMO") && mEffectCode != ESM::fourCC("FOHE")
            && mEffectCode != ESM::fourCC("REHE") && mEffectCode != ESM::fourCC("STRP"))
            throw std::invalid_argument("unsupported native projectile effect");
        if (mEffectCode == ESM::fourCC("STRP")
            && (mCaster != ESM::FormKey::dynamic("player", 1) || mMagnitude != 0.f || !mTarget.isNull()))
            throw std::invalid_argument("Invalid Soul Trap staff projectile");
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
        if ((!mSpell.isContent() && !generatedMagicSource(mSpell))
            || mSpell != ESM::FormKey::deserialize(mSpell.serialize()) || mAnimationGroup.empty()
            || mAnimationGroup.find('\0') != std::string::npos)
            throw std::invalid_argument("native cast requires a spell identity and animation group");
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
        // Apply the minimum cost per effect before summing the spell.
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
            // Each armor type contributes only in proportion to the slots it covers.
            const auto penaltyWeight = [&](std::int32_t skill, std::int32_t coverage) {
                if (skill >= settings.mJourneymanMinimum)
                    return 0.f;
                const float fraction = static_cast<float>(coverage) / FullPercent;
                const auto cappedSkill = std::min(skill, AV::SkillCap);
                const auto deficit = static_cast<std::int32_t>(AV::SkillCap - 2LL * cappedSkill);
                return deficit * fraction;
            };
            const float weight = penaltyWeight(input.mLightArmor, input.mLightCoverage)
                + penaltyWeight(input.mHeavyArmor, input.mHeavyCoverage);
            const double range = double(settings.mArmorPenaltyMaximum) - settings.mArmorPenaltyMinimum;
            const double penalty = weight * range / FullPercent;
            armor = static_cast<float>(1. - penalty - settings.mArmorPenaltyMinimum);
        }
        float fatigue = 1.f;
        if (input.mBaseFatigue != 0 && input.mCurrentFatigue != input.mBaseFatigue)
        {
            const float ratio = static_cast<float>(double(input.mCurrentFatigue) / input.mBaseFatigue);
            fatigue = static_cast<float>(settings.mFatigueBase + double(settings.mFatigueMultiplier) * ratio);
        }
        const float result = armor * fatigue;
        if (!std::isfinite(result)) throw std::invalid_argument("native combat spell power overflow");
        return result;
    }
}
