#include "magicapplication.hpp"

#include <games/oblivion/state/runtimestate.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>

namespace ESM4
{
    bool isAbsorbMagic(std::uint32_t code)
    {
        using ESM::fourCC;
        return code == fourCC("ABHE") || code == fourCC("ABFA") || code == fourCC("ABSP")
            || code == fourCC("ABAT") || code == fourCC("ABSK");
    }

    namespace
    {
        using ESM::fourCC;
        enum class Action
        {
            None, Damage, Restore, Raise, Lower, Light, CurePoison, CureParalysis, CureDisease, Dispel, Fear, Command, SoulTrap
        };
        struct Operation
        {
            Action mAction = Action::None;
            unsigned mTarget = 0;
            bool mBinary = false;
        };

        Operation operation(std::uint32_t code, std::uint32_t value)
        {
            switch (code)
            {
                case fourCC("DGHE"):
                case fourCC("FIDG"):
                case fourCC("FRDG"):
                case fourCC("SHDG"):
                case fourCC("ABHE"): return { Action::Damage, AV::Health };
                case fourCC("DGSP"):
                case fourCC("ABSP"): return { Action::Damage, AV::Magicka };
                case fourCC("DGFA"):
                case fourCC("ABFA"): return { Action::Damage, AV::Fatigue };
                case fourCC("REHE"): return { Action::Restore, AV::Health };
                case fourCC("RESP"): return { Action::Restore, AV::Magicka };
                case fourCC("REFA"): return { Action::Restore, AV::Fatigue };
                case fourCC("DGAT"): return { value <= AV::Luck ? Action::Damage : Action::None, value };
                case fourCC("REAT"): return { value <= AV::Luck ? Action::Restore : Action::None, value };
                case fourCC("DGSK"): return { AV::isSkill(value) ? Action::Damage : Action::None, value };
                case fourCC("RESK"): return { AV::isSkill(value) ? Action::Restore : Action::None, value };
                case fourCC("FOHE"): return { Action::Raise, AV::Health };
                case fourCC("FOSP"): return { Action::Raise, AV::Magicka };
                case fourCC("FOFA"): return { Action::Raise, AV::Fatigue };
                case fourCC("FOAT"): return { value <= AV::Luck ? Action::Raise : Action::None, value };
                case fourCC("FOSK"): return { AV::isSkill(value) ? Action::Raise : Action::None, value };
                case fourCC("DRHE"): return { Action::Lower, AV::Health };
                case fourCC("DRSP"): return { Action::Lower, AV::Magicka };
                case fourCC("DRFA"): return { Action::Lower, AV::Fatigue };
                case fourCC("ABAT"):
                case fourCC("DRAT"): return { value <= AV::Luck ? Action::Lower : Action::None, value };
                case fourCC("ABSK"):
                case fourCC("DRSK"): return { AV::isSkill(value) ? Action::Lower : Action::None, value };
                case fourCC("SHLD"): return { Action::Raise, AV::DefendBonus };
                case fourCC("BRDN"): return { Action::Raise, AV::Encumbrance };
                case fourCC("FTHR"): return { Action::Lower, AV::Encumbrance };
                case fourCC("CHML"): return { Action::Raise, AV::Chameleon };
                case fourCC("INVI"): return { Action::Raise, AV::Invisibility, true };
                case fourCC("NEYE"): return { Action::Raise, AV::NightEyeBonus, true };
                case fourCC("WABR"): return { Action::Raise, AV::WaterBreathing, true };
                case fourCC("WAWA"): return { Action::Raise, AV::WaterWalking, true };
                case fourCC("PARA"): return { Action::Raise, AV::Paralysis, true };
                case fourCC("SLNC"): return { Action::Raise, AV::Silence, true };
                case fourCC("DTCT"): return { Action::Raise, AV::DetectLifeRange };
                case fourCC("TELE"): return { Action::Raise, AV::Telekinesis };
                case fourCC("SABS"): return { Action::Raise, AV::SpellAbsorbChance };
                case fourCC("RFLC"): return { Action::Raise, AV::SpellReflectChance };
                case fourCC("REDG"): return { Action::Raise, AV::ReflectDamage };
                case fourCC("FISH"):
                case fourCC("RSFI"): return { Action::Raise, AV::ResistFire };
                case fourCC("FRSH"):
                case fourCC("RSFR"): return { Action::Raise, AV::ResistFrost };
                case fourCC("LISH"):
                case fourCC("RSSH"): return { Action::Raise, AV::ResistShock };
                case fourCC("RSDI"): return { Action::Raise, AV::ResistDisease };
                case fourCC("RSMA"): return { Action::Raise, AV::ResistMagic };
                case fourCC("RSNW"): return { Action::Raise, AV::ResistNormalWeapons };
                case fourCC("RSPA"): return { Action::Raise, AV::ResistParalysis };
                case fourCC("RSPO"): return { Action::Raise, AV::ResistPoison };
                case fourCC("WKFI"): return { Action::Lower, AV::ResistFire };
                case fourCC("WKFR"): return { Action::Lower, AV::ResistFrost };
                case fourCC("WKSH"): return { Action::Lower, AV::ResistShock };
                case fourCC("WKDI"): return { Action::Lower, AV::ResistDisease };
                case fourCC("WKMA"): return { Action::Lower, AV::ResistMagic };
                case fourCC("WKNW"): return { Action::Lower, AV::ResistNormalWeapons };
                case fourCC("WKPO"): return { Action::Lower, AV::ResistPoison };
                case fourCC("LGHT"): return { Action::Light };
                case fourCC("CUPO"): return { Action::CurePoison };
                case fourCC("CUPA"): return { Action::CureParalysis };
                case fourCC("CUDI"): return { Action::CureDisease };
                case fourCC("DSPL"): return { Action::Dispel };
                case fourCC("CALM"): return { Action::Lower, AV::Aggression };
                case fourCC("FRNZ"): return { Action::Raise, AV::Aggression };
                case fourCC("RALY"): return { Action::Raise, AV::Confidence };
                case fourCC("COHU"):
                case fourCC("COCR"): return { Action::Command, 0xffffffffu };
                case fourCC("TURN"):
                case fourCC("DEMO"): return { Action::Fear, 0xffffffffu };
                case fourCC("STRP"): return { Action::SoulTrap, 0xffffffffu, true };
                default: return {};
            }
        }

        void change(RuntimeActorValues& values, unsigned index, ActorValueModifier type, float amount)
        {
            auto& state = values.mValues.at(index);
            state = changeActorValueModifier(state, values.mOwner, static_cast<std::uint8_t>(index), type, amount);
        }

        Operation recipientOperation(const RuntimeActorValues& values, const TimedMagic& effect)
        {
            auto op = operation(effect.mCode, effect.mActorValue);
            // Player spell and scroll applications use the same source and
            // effect code on both owners. Only the caster receives the gain.
            if (values.mOwner == ActorValueOwner::Player && isAbsorbMagic(effect.mCode)
                && (effect.mOrigin == MagicOrigin::Spell || effect.mOrigin == MagicOrigin::Scroll))
            {
                if (op.mAction == Action::Lower)
                    op.mAction = Action::Raise;
                else if (op.mAction == Action::Damage)
                    op.mAction = Action::Restore;
            }
            return op;
        }

        void modify(RuntimeActorValues& values, const TimedMagic& effect, float direction)
        {
            const auto op = recipientOperation(values, effect);
            if (op.mAction != Action::Raise && op.mAction != Action::Lower)
                return;
            const float delta = direction * effect.mMagnitude * (op.mAction == Action::Raise ? 1.f : -1.f);
            change(values, op.mTarget, ActorValueModifier::Maximum, delta);
            if (effect.mCode == fourCC("FISH") || effect.mCode == fourCC("FRSH") || effect.mCode == fourCC("LISH"))
                change(values, AV::DefendBonus, ActorValueModifier::Maximum, delta);
        }

        void remove(RuntimeActorValues& values, auto matches)
        {
            std::erase_if(values.mTimedMagic, [&](const auto& effect) {
                if (!matches(effect))
                    return false;
                modify(values, effect, -1.f);
                return true;
            });
        }

        std::uint32_t nextApplication(const RuntimeActorValues& values)
        {
            std::uint32_t result = values.mTimedMagic.empty() ? 1 : values.mTimedMagic.back().mApplication + 1;
            while (result == 0 || std::ranges::find(values.mTimedMagic, result, &TimedMagic::mApplication)
                != values.mTimedMagic.end())
                ++result;
            return result;
        }
    }

    bool supportsTimedMagic(const SpellEffect& effect)
    {
        return !effect.mScriptEffect && operation(effect.mId, effect.mActorValue).mAction != Action::None
            && effect.mMagnitude <= 65535 && effect.mDuration <= 65535;
    }

    bool matchesAppliedEffect(const TimedMagic& saved, const SpellEffect& effect)
    {
        if (saved.mCode != effect.mId || !supportsTimedMagic(effect))
            return false;
        const auto op = operation(effect.mId, effect.mActorValue);
        if (op.mAction == Action::CureDisease || op.mAction == Action::CureParalysis || op.mAction == Action::CurePoison
            || op.mAction == Action::Dispel || (op.mAction == Action::Restore && !effect.mDuration))
            return false;
        // EFIT may carry an unused actor value. The save stores the actual
        // recipient field (e.g. DefendBonus for Shield).
        if (saved.mActorValue != op.mTarget || saved.mDuration != std::max(1u, effect.mDuration))
            return false;
        // Resistance and weakness are resolved on contact. They can change
        // a harmful spell's magnitude in either direction before saving.
        if (op.mBinary)
            return saved.mMagnitude == 1.f;
        return saved.mMagnitude == effect.mMagnitude
            || (effect.mRange != SpellEffect::Self && harmfulMagic(effect.mId));
    }

    bool matchesScrollEffect(const TimedMagic& saved, const SpellEffect& effect)
    {
        return saved.mOrigin == MagicOrigin::Scroll && saved.mMagnitude > 0 && matchesAppliedEffect(saved, effect);
    }

    bool matchesIngredientEffect(const TimedMagic& saved, const SpellEffect& dose)
    {
        return saved.mOrigin == MagicOrigin::Ingredient && dose.mRange == SpellEffect::Self && !dose.mArea
            && dose.mDuration && matchesAppliedEffect(saved, dose);
    }

    bool isInstantEquipmentDamage(const SpellEffect& effect)
    {
        return (effect.mId == fourCC("DIWE") || effect.mId == fourCC("DIAR"))
            && (effect.mRange == SpellEffect::Touch || effect.mRange == SpellEffect::Target)
            && !effect.mDuration && !effect.mArea
            && !effect.mScriptEffect && effect.mMagnitude <= 65535;
    }

    void addApparelModifiers(std::span<float> modifiers, std::span<const SpellEffect> effects)
    {
        for (const auto& entry : effects)
        {
            if (entry.mRange != SpellEffect::Self || entry.mArea || entry.mDuration || !supportsTimedMagic(entry))
                continue;
            const auto op = operation(entry.mId, entry.mActorValue);
            if ((op.mAction != Action::Raise && op.mAction != Action::Lower) || op.mTarget >= modifiers.size())
                continue;
            const float amount = op.mBinary ? 1.f : static_cast<float>(entry.mMagnitude);
            modifiers[op.mTarget] += op.mAction == Action::Raise ? amount : -amount;
            if ((entry.mId == fourCC("FISH") || entry.mId == fourCC("FRSH") || entry.mId == fourCC("LISH"))
                && AV::DefendBonus < modifiers.size())
                modifiers[AV::DefendBonus] += amount;
        }
    }

    bool harmfulMagic(std::uint32_t code)
    {
        if (code == fourCC("DIWE") || code == fourCC("DIAR"))
            return true;
        if (code == fourCC("FTHR") || code == fourCC("CALM"))
            return false;
        const auto action = operation(code, code == fourCC("DGSK") || code == fourCC("DRSK")
            || code == fourCC("ABSK") ? AV::Armorer : AV::Strength).mAction;
        return action == Action::Damage || action == Action::Lower || action == Action::Fear || code == fourCC("BRDN")
            || action == Action::SoulTrap || code == fourCC("PARA") || code == fourCC("SLNC");
    }

    bool hasSoulTrap(const RuntimeActorValues& recipient)
    {
        return std::ranges::any_of(recipient.mTimedMagic, [](const TimedMagic& effect) {
            return effect.mCode == fourCC("STRP") && effect.mMagnitude > 0
                && (effect.mOrigin == MagicOrigin::Spell || effect.mOrigin == MagicOrigin::Scroll
                    || effect.mOrigin == MagicOrigin::Strike);
        });
    }

    bool soulTrapStrike(std::span<const SpellEffect> effects)
    {
        // The elemental damage and trap on a soul weapon belong to the same
        // application. Do not also charge or deal instant damage on contact.
        return std::ranges::any_of(effects, [](const SpellEffect& effect) {
            return effect.mId == fourCC("STRP") && effect.mDuration;
        }) && std::ranges::all_of(effects, [](const SpellEffect& effect) {
            return effect.mRange == SpellEffect::Touch && supportsTimedMagic(effect);
        });
    }

    std::optional<std::vector<SpellEffect>> prepareTimedWeaponMagic(
        std::span<const SpellEffect> effects, float resistMagic, float resistParalysis)
    {
        if (effects.empty() || !std::isfinite(resistMagic) || !std::isfinite(resistParalysis))
            return std::nullopt;
        const float magicFactor = std::max(0.f, 1.f - resistMagic * .01f);
        const float paralysisFactor = std::max(0.f, 1.f - resistParalysis * .01f);
        std::vector<SpellEffect> applied;
        for (auto effect : effects)
        {
            if (effect.mRange != SpellEffect::Touch || effect.mArea || !effect.mDuration || !supportsTimedMagic(effect))
                return std::nullopt;
            if (effect.mId == fourCC("PARA") && effect.mActorValue == AV::Paralysis && !effect.mMagnitude)
            {
                effect.mDuration = static_cast<unsigned>(
                    std::clamp(std::round(effect.mDuration * magicFactor * paralysisFactor), 0.f, 65535.f));
                if (effect.mDuration)
                    applied.push_back(std::move(effect));
            }
            else if (effect.mId == fourCC("DRHE") && effect.mActorValue == AV::Health)
            {
                effect.mMagnitude = static_cast<unsigned>(
                    std::clamp(std::round(effect.mMagnitude * magicFactor), 0.f, 65535.f));
                if (effect.mMagnitude)
                    applied.push_back(std::move(effect));
            }
            else
                return std::nullopt;
        }
        return applied;
    }

    bool retreatsFromPlayerMagic(const RuntimeActorValues& recipient, bool undead, int level)
    {
        // Use the level scale of the magic menu. Resistance and spell
        // effectiveness are already folded into the applied magnitude.
        const auto code = undead ? fourCC("TURN") : fourCC("DEMO");
        return std::ranges::any_of(recipient.mTimedMagic, [&](const TimedMagic& effect) {
            return effect.mCode == code && effect.mMagnitude * .25f >= level;
        });
    }

    bool commandedByPlayerMagic(const RuntimeActorValues& recipient, bool humanoid, int level)
    {
        if (recipient.mOwner != ActorValueOwner::NonPlayer)
            return false;
        const auto code = humanoid ? fourCC("COHU") : fourCC("COCR");
        return std::ranges::any_of(recipient.mTimedMagic, [&](const TimedMagic& effect) {
            return effect.mCode == code && effect.mMagnitude * .25f >= level
                && (effect.mOrigin == MagicOrigin::Scroll || effect.mOrigin == MagicOrigin::Spell
                    || effect.mOrigin == MagicOrigin::Strike);
        });
    }

    unsigned activePotionCount(const RuntimeActorValues& recipient, const PotionActivity& activity)
    {
        struct Doses
        {
            unsigned mApplications = 0;
            std::size_t mEffects = 0;
        };
        std::map<ESM::FormKey, Doses> sources;
        for (const auto& entry : recipient.mPotionAttributeEffects)
        {
            auto& doses = sources[entry.mPotion];
            ++doses.mApplications;
            doses.mEffects += entry.mModifiers.size();
        }
        const auto addEffect = [&](const ESM::FormKey& source) {
            auto& doses = sources[source];
            ++doses.mApplications;
            ++doses.mEffects;
        };
        for (const auto& light : recipient.mPotionLightEffects)
            addEffect(light.mPotion);
        for (const auto& source : activity.mOtherEffects)
            addEffect(source);
        std::uint32_t previous = 0;
        for (const auto& effect : recipient.mTimedMagic)
            if (effect.mOrigin == MagicOrigin::Potion)
            {
                auto& doses = sources[effect.mSource];
                doses.mApplications += effect.mApplication != previous;
                ++doses.mEffects;
                previous = effect.mApplication;
            }

        // Until gameplay resumes, the original counts each new drink and
        // skips its source in the active list. Afterwards, group surviving
        // effects by ALCH and fill slots the size of the complete recipe,
        // including instant effects. Four Meads leave eight of twelve
        // effects running, filling three slots.
        unsigned count = static_cast<unsigned>(activity.mPending.size());
        for (const auto& [source, doses] : sources)
        {
            if (std::ranges::find(activity.mPending, source) != activity.mPending.end())
                continue;
            const auto size = activity.mEffectCount ? activity.mEffectCount(source) : 0;
            count += size && doses.mEffects ? static_cast<unsigned>(1 + (doses.mEffects - 1) / size)
                                           : doses.mApplications;
        }
        return count;
    }

    void removeTimedInvisibility(RuntimeActorValues& recipient)
    {
        // Remove the effect, not the source. Other effects from the same
        // casting keep their own remaining durations and application IDs.
        remove(recipient, [](const TimedMagic& effect) {
            return effect.mCode == fourCC("INVI") && effect.mOrigin != MagicOrigin::Apparel;
        });
    }

    void curePoisons(RuntimeActorValues& recipient)
    {
        recipient.mWeaponPoisonEffects.clear();
        remove(recipient, [](const TimedMagic& effect) { return effect.mOrigin == MagicOrigin::Poison; });
    }

    void removeTimedMagic(RuntimeActorValues& recipient, const ESM::FormKey& source, MagicOrigin origin)
    {
        remove(recipient, [&](const TimedMagic& effect) { return effect.mSource == source && effect.mOrigin == origin; });
    }

    bool applyTimedMagic(RuntimeActorValues& recipient, const ESM::FormKey& source, MagicOrigin origin,
        std::span<const SpellEffect> effects, float strength,
        const std::function<bool(const ESM::FormKey&)>& canDispel)
    {
        if (effects.empty() || !std::ranges::all_of(effects, supportsTimedMagic)
            || !std::isfinite(strength) || strength < 0.f)
            return false;
        if ((origin == MagicOrigin::Scroll || origin == MagicOrigin::Spell)
            && std::ranges::any_of(effects, [](const auto& entry) {
                   return isAbsorbMagic(entry.mId) && entry.mRange == SpellEffect::Self;
               }))
            return false;
        if (origin == MagicOrigin::Spell || origin == MagicOrigin::Scroll || origin == MagicOrigin::Apparel)
            removeTimedMagic(recipient, source, origin);
        const auto application = nextApplication(recipient);
        for (const auto& entry : effects)
        {
            const auto op = operation(entry.mId, entry.mActorValue);
            const float delta = std::clamp(op.mBinary ? 1.f : entry.mMagnitude * strength, 0.f, 65535.f);
            switch (op.mAction)
            {
                case Action::CurePoison:
                    curePoisons(recipient);
                    continue;
                case Action::CureParalysis:
                    remove(recipient, [](const TimedMagic& effect) { return effect.mCode == fourCC("PARA"); });
                    continue;
                case Action::Dispel:
                    remove(recipient, [&](const TimedMagic& effect) {
                        return effect.mOrigin == MagicOrigin::Spell && effect.mMagnitude <= delta
                            && (!canDispel || canDispel(effect.mSource));
                    });
                    continue;
                case Action::CureDisease:
                    // Known diseases belong to the spell list, handled by the world adapter.
                    continue;
                case Action::Restore:
                    if (entry.mDuration == 0)
                    {
                        change(recipient, op.mTarget, ActorValueModifier::Damage, delta);
                        continue;
                    }
                    break;
                default: break;
            }
            // With low Alchemy the duration of Night-Eye can round to
            // zero, while Restore Attribute may last a second at zero
            // points. Only the latter appears in Active Effects.
            if (strength == 0.f || (origin == MagicOrigin::Ingredient ? !entry.mDuration : delta == 0.f))
                continue;
            // Zero-duration damage goes through the same actor life and
            // attribution path as the final tick of a timed attack.
            TimedMagic effect{ source, origin, application, entry.mId, op.mTarget, delta,
                static_cast<float>(std::max(1u, entry.mDuration)), 0.f };
            effect.validate();
            modify(recipient, effect, 1.f);
            recipient.mTimedMagic.push_back(std::move(effect));
        }
        return true;
    }

    static float advanceMagic(RuntimeActorValues& recipient, float seconds, bool dead, bool resting)
    {
        if (!std::isfinite(seconds) || seconds < 0.f)
            throw std::invalid_argument("Invalid active magic frame time");
        float healthDamage = 0.f;
        std::erase_if(recipient.mTimedMagic, [&](TimedMagic& effect) {
            if (effect.mOrigin == MagicOrigin::Apparel)
                return false;
            if (!dead)
            {
                const auto op = recipientOperation(recipient, effect);
                if (resting && op.mAction == Action::Damage && op.mTarget == AV::Health)
                    return false;
                const float amount = std::min(effect.mDuration - effect.mElapsed, seconds);
                if (op.mAction == Action::Damage || op.mAction == Action::Restore)
                {
                    const float delta = amount * effect.mMagnitude * (op.mAction == Action::Damage ? -1.f : 1.f);
                    if (op.mTarget == AV::Health && delta < 0.f)
                        healthDamage -= delta;
                    else
                        change(recipient, op.mTarget, ActorValueModifier::Damage, delta);
                }
                effect.mElapsed += amount;
                if (effect.mElapsed < effect.mDuration)
                    return false;
            }
            modify(recipient, effect, -1.f);
            return true;
        });
        return healthDamage;
    }

    float advanceTimedMagic(RuntimeActorValues& recipient, float seconds, bool dead)
    {
        return advanceMagic(recipient, seconds, dead, false);
    }

    void advanceRestingMagic(RuntimeActorValues& recipient, float seconds)
    {
        advanceMagic(recipient, seconds, false, true);
    }
}
