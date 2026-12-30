#include <components/esm4/randomdraw.hpp>
#include "combatstylepolicy.hpp"
#include "processcodes.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace ESM4
{
    namespace
    {
        void validate(const CombatStyleStandard& value)
        {
            if (!value.mRangeMultipliers || !value.mSwitchDistances || !value.mBuffStandoff
                || !value.mRangedGroupStandoff || !value.mRushChance || !value.mRushDistanceMultiplier
                || !value.mDoNotAcquire)
                throw std::invalid_argument("native combat policy requires complete default inputs");
            for (const auto chance : { value.mDodgeChance, value.mLeftRightChance, value.mBlockChance,
                     value.mAttackChance, value.mPowerAttackChance, value.mAcrobaticDodgeChance, *value.mRushChance })
                if (chance > ESM4::FullPercent)
                    throw std::invalid_argument("native combat policy percentage outside domain");
            for (const auto chance : value.mPowerAttackDirections)
                if (chance > ESM4::FullPercent)
                    throw std::invalid_argument("native combat policy directional weight outside domain");
            for (const auto timer : { value.mDodgeLeftRight, value.mDodgeForward, value.mDodgeBack,
                     value.mIdle, value.mHold })
                if (!std::isfinite(timer.mMinimum) || !std::isfinite(timer.mMaximum)
                    || timer.mMinimum < 0 || timer.mMinimum > timer.mMaximum)
                    throw std::invalid_argument("native combat policy has invalid timer interval");
            for (const float bonus : { value.mAttackRecoilBonus, value.mAttackUnconsciousBonus,
                     value.mAttackUnarmedBonus, value.mPowerAttackRecoilBonus, value.mPowerAttackUnconsciousBonus })
                if (!std::isfinite(bonus))
                    throw std::invalid_argument("native combat policy has nonfinite attack bonus");
            for (const float distance : { (*value.mRangeMultipliers)[0], (*value.mRangeMultipliers)[1],
                     (*value.mSwitchDistances)[0], (*value.mSwitchDistances)[1], *value.mBuffStandoff,
                     (*value.mRangedGroupStandoff)[0], (*value.mRangedGroupStandoff)[1], *value.mRushDistanceMultiplier })
                if (!std::isfinite(distance) || distance < 0)
                    throw std::invalid_argument("native combat policy has invalid range/distance input");
        }
    }

    CombatStyleStandard resolveCombatStyleStandard(
        const CombatStyleStandard* record, const CombatStyleStandard& defaults)
    {
        validate(defaults);
        if (!record)
            return defaults;

        CombatStyleStandard result = *record;
        // Original TES4's CSTD loader clears the record then seeds these tails
        // before copying the payload. Range multipliers are literal one and
        // the secondary acquisition flag stays zero, unlike DefaultCombatStyle.
        if (!result.mRangeMultipliers)
            result.mRangeMultipliers = std::array<float, 2>{ 1, 1 };
        if (!result.mSwitchDistances)
            result.mSwitchDistances = defaults.mSwitchDistances;
        if (!result.mBuffStandoff)
            result.mBuffStandoff = defaults.mBuffStandoff;
        if (!result.mRangedGroupStandoff)
            result.mRangedGroupStandoff = defaults.mRangedGroupStandoff;
        if (!result.mRushChance)
            result.mRushChance = defaults.mRushChance;
        if (!result.mRushDistanceMultiplier)
            result.mRushDistanceMultiplier = defaults.mRushDistanceMultiplier;
        if (!result.mDoNotAcquire)
            result.mDoNotAcquire = false;

        // Reject invalid caller input before applying the native zero-value
        // compatibility rule. The binary decoder likewise rejects bad domains.
        validate(result);
        for (std::size_t i = 0; i < 2; ++i)
            if ((*result.mSwitchDistances)[i] == 0)
                (*result.mSwitchDistances)[i] = (*defaults.mSwitchDistances)[i];
        if (*result.mRushChance == 0)
            result.mRushChance = defaults.mRushChance;
        if (*result.mRushDistanceMultiplier == 0)
            result.mRushDistanceMultiplier = defaults.mRushDistanceMultiplier;
        return result;
    }
    CombatStyleAdvanced resolveCombatStyleAdvanced(const CombatStyle* record, const CombatStyleAdvanced& defaults)
    {
        const auto check = [](const CombatStyleAdvanced& value) {
            for (const float field : { value.mDodgeFatigueMultiplier, value.mDodgeFatigueBase,
                     value.mEncumberedSpeedBase, value.mEncumberedSpeedMultiplier,
                     value.mDodgeUnderAttack, value.mDodgeNotUnderAttack,
                     value.mBackDodgeUnderAttack, value.mBackDodgeNotUnderAttack,
                     value.mForwardDodgeAttacking, value.mForwardDodgeNotAttacking,
                     value.mBlockSkillMultiplier, value.mBlockSkillBase, value.mBlockUnderAttack,
                     value.mBlockNotUnderAttack, value.mAttackSkillMultiplier, value.mAttackSkillBase,
                     value.mAttackUnderAttack, value.mAttackNotUnderAttack, value.mAttackDuringBlock,
                     value.mPowerAttackFatigueBase, value.mPowerAttackFatigueMultiplier })
                if (!std::isfinite(field))
                    throw std::invalid_argument("native advanced combat policy has nonfinite modifier");
        };
        check(defaults);
        if (!record)
            return defaults;
        if (!record->mStandard)
            throw std::invalid_argument("native combat style lacks standard data");
        if (!record->mStandard->has(CombatStyleFlag::Advanced))
            return defaults;
        if (!record->mAdvanced)
            throw std::invalid_argument("native advanced combat style lacks modifier data");
        check(*record->mAdvanced);
        return *record->mAdvanced;
    }

    MeleeTactic chooseMeleeTactic(const CombatStyleStandard& style, const CombatStyleAdvanced& advanced,
        const MeleeTacticInput& input, unsigned actionDraw, unsigned detailDraw)
    {
        if (!RandomDraw::validRaw(actionDraw) || !RandomDraw::validRaw(detailDraw))
            throw std::invalid_argument("invalid melee tactic draw");
        const bool underAttack = input.mTargetAction == ProcessAction::AttackWindup
            || input.mTargetAction == ProcessAction::AttackRelease;
        const bool vulnerable = input.mTargetAction == ProcessAction::Recoil
            || input.mTargetAction == ProcessAction::Stagger;

        // TES4 1.2.0416 attack/block scores (546800, 546d40). Keep a
        // disabled choice unavailable even with positive skill bonuses.
        float attack = style.mAttackChance + advanced.mAttackSkillBase
            + advanced.mAttackSkillMultiplier * input.mWeaponSkill / FullPercent;
        if (vulnerable) attack += style.mAttackRecoilBonus;
        if (input.mTargetDown) attack += style.mAttackUnconsciousBonus;
        if (input.mUnarmed) attack += style.mAttackUnarmedBonus;
        attack *= underAttack ? advanced.mAttackUnderAttack : advanced.mAttackNotUnderAttack;
        if (input.mTargetAction == ProcessAction::Block) attack *= advanced.mAttackDuringBlock;
        attack = style.mAttackChance ? std::max(0.f, attack) : 0.f;

        float block = style.mBlockChance + advanced.mBlockSkillBase
            + advanced.mBlockSkillMultiplier * input.mBlockSkill / FullPercent;
        block *= underAttack ? advanced.mBlockUnderAttack : advanced.mBlockNotUnderAttack;
        block = input.mCanBlock && style.mBlockChance ? std::max(0.f, block) : 0.f;

        // Practical in-reach subset of 6208ce. fCombatMaxHoldScore is 30
        // in the executable (9e9e60). No spell, rush or dodge candidates.
        const float hold = std::clamp(FullPercent - attack - block, 0.f, 30.f);
        const float roll = actionDraw / (RandomDraw::RawMaximum + 1.f) * (attack + block + hold);
        if (roll < attack)
        {
            // 546930 treats the two power chance endpoints specially.
            float power = style.mPowerAttackChance + advanced.mPowerAttackFatigueBase
                + advanced.mPowerAttackFatigueMultiplier * (1.f - input.mFatigueRatio);
            if (vulnerable) power += style.mPowerAttackRecoilBonus;
            if (input.mTargetDown) power += style.mPowerAttackUnconsciousBonus;
            const bool powered = input.mCanPower && style.mPowerAttackChance != 0
                && (style.mPowerAttackChance == FullPercent || detailDraw % RandomDraw::PercentileCount < power);
            return {powered ? MeleeTactic::Power : MeleeTactic::Attack, 0};
        }
        const bool guard = roll < attack + block;
        const auto& interval = guard ? style.mIdle : style.mHold;
        return {guard ? MeleeTactic::Block : MeleeTactic::Hold,
            std::lerp(interval.mMinimum, interval.mMaximum, static_cast<float>(RandomDraw::rawFraction(detailDraw)))};
    }
}
