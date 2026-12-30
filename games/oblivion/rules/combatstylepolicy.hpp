#ifndef OPENMW_ESM4_COMBATSTYLEPOLICY_H
#define OPENMW_ESM4_COMBATSTYLEPOLICY_H

#include <components/esm4/loadcsty.hpp>

namespace ESM4
{
    // Resolve parsed historical fields against a complete native default policy.
    // Null selects DefaultCombatStyle; an explicit record follows TES4's distinct
    // load-time defaults. This does not alter the lossless source record.
    CombatStyleStandard resolveCombatStyleStandard(
        const CombatStyleStandard* record, const CombatStyleStandard& defaults);

    CombatStyleAdvanced resolveCombatStyleAdvanced(
        const CombatStyle* record, const CombatStyleAdvanced& defaults);

    struct MeleeTacticInput
    {
        float mWeaponSkill, mBlockSkill; // Effective, luck-adjusted skills.
        float mFatigueRatio;
        std::int16_t mTargetAction;
        bool mTargetDown, mUnarmed, mCanBlock, mCanPower;
    };
    struct MeleeTactic
    {
        enum Action { Attack, Power, Block, Hold } mAction;
        float mDuration; // Seconds to hold this input. Strikes own their own playback.
    };

    // Sample once at a reachable, facing decision point. The second raw draw
    // selects the attack type or the duration of a defensive decision.
    MeleeTactic chooseMeleeTactic(const CombatStyleStandard& style, const CombatStyleAdvanced& advanced,
        const MeleeTacticInput& input, unsigned actionDraw, unsigned detailDraw);
}

#endif
