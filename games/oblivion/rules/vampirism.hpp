#pragma once

#include <components/esm4/actorvalueids.hpp>
#include <components/esm4/loadspel.hpp>

#include <algorithm>

namespace Oblivion
{
    // The quest polls HasVampireFed on its next GameMode update. A save
    // made between activation and that update must retain the event.
    inline constexpr char PendingVampireFeed[] = "vampire.fed";

    inline bool isVampirismAbility(const ESM4::Spell& spell)
    {
        if (!spell.mData || spell.mData->mType != ESM4::SpellData::Ability || (spell.mFlags & ESM4::Rec_Deleted))
            return false;
        bool vampirism = false;
        for (const auto& effect : spell.mEffects)
        {
            if (effect.mRange != ESM4::SpellEffect::Self || effect.mDuration || effect.mArea || effect.mScriptEffect)
                return false;
            switch (effect.mId)
            {
                case ESM::fourCC("VAMP"):
                    if (vampirism || !effect.mMagnitude)
                        return false;
                    vampirism = true;
                    break;
                case ESM::fourCC("SUDG"):
                case ESM::fourCC("WKFI"):
                case ESM::fourCC("RSDI"):
                case ESM::fourCC("RSPA"):
                case ESM::fourCC("RSNW"):
                    break;
                default:
                    return false;
            }
        }
        return vampirism;
    }

    inline float sunlightDamage(const ESM4::Spell& spell, float duration, float daylight, float visibility)
    {
        if (duration <= 0.f || daylight <= 0.f || !isVampirismAbility(spell))
            return 0.f;
        const auto sun = std::ranges::find(spell.mEffects, ESM::fourCC("SUDG"), &ESM4::SpellEffect::mId);
        if (sun == spell.mEffects.end())
            return 0.f;
        return sun->mMagnitude * duration * std::clamp(daylight, 0.f, 1.f) * std::clamp(visibility, 0.f, 1.f);
    }

    inline bool isDrainFatigueDisease(const ESM4::Spell& spell)
    {
        if (!spell.mData || spell.mData->mType != ESM4::SpellData::Disease
            || (spell.mFlags & ESM4::Rec_Deleted) || spell.mEffects.size() != 1)
            return false;
        const auto& effect = spell.mEffects.front();
        return effect.mId == ESM::fourCC("DRFA") && effect.mActorValue == ESM4::AV::Fatigue
            && effect.mRange == ESM4::SpellEffect::Self && !effect.mDuration && !effect.mArea && !effect.mScriptEffect;
    }
}
