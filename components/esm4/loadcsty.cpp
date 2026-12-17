#include <components/esm4/tes4format.hpp>
#include "loadcsty.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>

#include "common.hpp"
#include "reader.hpp"
#include "oblivionfields.hpp"

namespace ESM4
{
    namespace
    {
        class StyleFields : public OblivionFields
        {
        public:
            using OblivionFields::OblivionFields;

            float number(bool nonnegative = true)
            {
                const auto start = offset();
                const auto value = read<float>();
                if (!std::isfinite(value) || (nonnegative && value < 0))
                    throw std::runtime_error("CSTY invalid numeric field at byte " + std::to_string(start));
                return value;
            }

            std::uint8_t percent()
            {
                const auto start = offset();
                const auto value = byte();
                if (value > 100)
                    throw std::runtime_error("CSTY percentage exceeds 100 at byte " + std::to_string(start));
                return value;
            }

            CombatStyleTimers timers()
            {
                CombatStyleTimers result{ number(), number() };
                if (result.mMinimum > result.mMaximum)
                    throw std::runtime_error("CSTY minimum timer exceeds maximum");
                return result;
            }
        };
    }

    CombatStyleStandard decodeCombatStyleStandard(std::span<const std::uint8_t> bytes)
    {
        StyleFields fields(bytes);
        CombatStyleStandard value;
        value.mDodgeChance = fields.percent();
        value.mLeftRightChance = fields.percent();
        fields.skipPadding<2>(); // Padding before the first float.
        value.mDodgeLeftRight = fields.timers();
        value.mDodgeForward = fields.timers();
        value.mDodgeBack = fields.timers();
        value.mIdle = fields.timers();
        value.mBlockChance = fields.percent();
        value.mAttackChance = fields.percent();
        fields.skipPadding<2>();
        value.mAttackRecoilBonus = fields.number(false);
        value.mAttackUnconsciousBonus = fields.number(false);
        value.mAttackUnarmedBonus = fields.number(false);
        value.mPowerAttackChance = fields.percent();
        fields.skipPadding<3>();
        value.mPowerAttackRecoilBonus = fields.number(false);
        value.mPowerAttackUnconsciousBonus = fields.number(false);
        for (auto& direction : value.mPowerAttackDirections)
            direction = fields.percent();
        fields.skipPadding<3>();
        value.mHold = fields.timers();
        value.mFlags = fields.byte();
        value.mAcrobaticDodgeChance = fields.percent();
        fields.skipPadding<2>();

        // Each historical revision ends after a complete group, never in the middle.
        if (!fields.empty())
            value.mRangeMultipliers = { fields.number(), fields.number() };
        if (!fields.empty())
        {
            value.mSwitchDistances = { fields.number(), fields.number() };
            value.mBuffStandoff = fields.number();
        }
        if (!fields.empty())
            value.mRangedGroupStandoff = { fields.number(), fields.number() };
        if (!fields.empty())
        {
            value.mRushChance = fields.percent();
            fields.skipPadding<3>();
            value.mRushDistanceMultiplier = fields.number();
        }
        if (!fields.empty())
        {
            const auto flag = fields.integer();
            if (flag > 1)
                throw std::runtime_error("CSTY Do Not Acquire has unknown flag bits");
            value.mDoNotAcquire = flag != 0;
        }
        fields.requireEnd();
        return value;
    }

    CombatStyleAdvanced decodeCombatStyleAdvanced(std::span<const std::uint8_t> bytes)
    {
        StyleFields fields(bytes);
        CombatStyleAdvanced value;
        // CSAD allows signed bonuses, unlike timers and distances.
        value.mDodgeFatigueMultiplier = fields.number(false);
        value.mDodgeFatigueBase = fields.number(false);
        value.mEncumberedSpeedBase = fields.number(false);
        value.mEncumberedSpeedMultiplier = fields.number(false);
        value.mDodgeUnderAttack = fields.number(false);
        value.mDodgeNotUnderAttack = fields.number(false);
        value.mBackDodgeUnderAttack = fields.number(false);
        value.mBackDodgeNotUnderAttack = fields.number(false);
        value.mForwardDodgeAttacking = fields.number(false);
        value.mForwardDodgeNotAttacking = fields.number(false);
        value.mBlockSkillMultiplier = fields.number(false);
        value.mBlockSkillBase = fields.number(false);
        value.mBlockUnderAttack = fields.number(false);
        value.mBlockNotUnderAttack = fields.number(false);
        value.mAttackSkillMultiplier = fields.number(false);
        value.mAttackSkillBase = fields.number(false);
        value.mAttackUnderAttack = fields.number(false);
        value.mAttackNotUnderAttack = fields.number(false);
        value.mAttackDuringBlock = fields.number(false);
        value.mPowerAttackFatigueBase = fields.number(false);
        value.mPowerAttackFatigueMultiplier = fields.number(false);
        fields.requireEnd();
        return value;
    }

    void CombatStyle::load(Reader& reader)
    {
        if (!ESM4::isTes4Format(reader))
            reader.fail("CSTY semantic decoder supports TES4 only");
        *this = {};
        RawRecord::load(reader);
        for (const auto& sub : mSubRecords)
        {
            if (sub.mType == ESM::fourCC("CSTD"))
            {
                if (mStandard)
                    reader.fail("CSTY has duplicate CSTD");
                mStandard = decodeCombatStyleStandard(sub.mData);
            }
            else if (sub.mType == ESM::fourCC("CSAD"))
            {
                if (mAdvanced)
                    reader.fail("CSTY has duplicate CSAD");
                mAdvanced = decodeCombatStyleAdvanced(sub.mData);
            }
        }
        if (!mStandard && !(mFlags & Rec_Deleted))
            reader.fail("CSTY is missing required CSTD");
    }
}
