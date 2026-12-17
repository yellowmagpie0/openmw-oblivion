#include <components/esm4/actorvalueids.hpp>
#include <components/esm4/effectprofiles.hpp>
#include "combatmagicprofile.hpp"

#include <components/esm4/ability.hpp>
#include <components/esm4/common.hpp>
#include <components/esm4/loadmgef.hpp>
#include <components/esm4/loadspel.hpp>

#include <cmath>

namespace ESM4
{
    bool supportsDefaultCombatParalysisProfile(const Spell* spell, const EffectSetting* paralysis)
    {
        if (!paralysis || (paralysis->mFlags & Rec_Deleted)
            || paralysis->mEffectCode != ESM::fourCC("PARA") || !paralysis->mData)
            return false;
        const auto& authored = *paralysis->mData;
        if (authored.mSchool != EffectProfile::Illusion || authored.mResistanceActorValue != ESM4::AV::ResistParalysis
            || authored.mAssociatedForm || !std::isfinite(authored.mBaseCost))
            return false;
        // Original417420 initializer arguments: flags01000173, static AV48.
        // Full native self-cast matrices verify both compiled and vanilla
        // loaded01000D73 profiles. General authored flag variants stay guarded.
        const auto ready
            = mergeLoadedEffectSetting({ EffectProfile::CompiledParalysis, ESM4::AV::Paralysis }, authored);
        if (ready.mData != ESM4::AV::Paralysis
            || (ready.mFlags != EffectProfile::CompiledParalysis && ready.mFlags != EffectProfile::LoadedParalysis))
            return false;
        if (!spell)
            return true; // Original41D590 fallback: fixed cost0, one self PARA10.
        if ((spell->mFlags & Rec_Deleted) || !spell->mData || spell->mData->mType != 0 || spell->mData->mCost != 0
            || spell->mData->mLevel != 0 || spell->mData->mFlags != 1 || spell->mEffects.size() != 1)
            return false;
        // NoMagnitude supplies1 and compiled static data supplies AV48;
        // authored EFIT magnitude/actor-value fields do not select those values.
        constexpr unsigned paralysisDurationSeconds = 10;
        const auto& effect = spell->mEffects.front();
        return effect.mId == ESM::fourCC("PARA") && effect.mArea == 0 && effect.mDuration == paralysisDurationSeconds
            && effect.mRange == 0 && !effect.mScriptEffect;
    }
}
