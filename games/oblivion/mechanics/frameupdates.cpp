#include <games/oblivion/rules/processcodes.hpp>
#include <components/esm4/actorvalueids.hpp>
#include "combatprojection.hpp"
#include <apps/openmw/mwmechanics/npcstats.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>

#include <components/esm4/ability.hpp>
#include <games/oblivion/rules/actorclock.hpp>
#include <games/oblivion/rules/masteryrules.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <list>
#include <stdexcept>

namespace MWMechanics
{
    using namespace CombatDetail;

    namespace
    {
        template <class Update>
        void updateWithActorClock(std::map<ESM::FormKey, float>& times, const ESM::FormKey& actor,
            float time, Update&& update)
        {
            const auto found = times.find(actor);
            const float elapsed = ESM4::actorUpdateDuration(time, found == times.end() ? -1.f : found->second);
            // Allocate a missing entry before touching resource authority. The
            // node transfer below allocates nothing; FormKey comparison only
            // compares its existing kind/string/integer members.
            std::map<ESM::FormKey, float> prepared;
            if (found == times.end())
                prepared.emplace(actor, time);
            update(elapsed);
            if (found == times.end())
                times.insert(prepared.extract(prepared.begin()));
            else
                found->second = time;
        }

        float fatigueRestoration(const ESM4::RuntimeActorValues& values, float duration,
            const ESM4::FatigueRegenerationSettings& settings)
        {
            const auto& fatigue = values.mValues[ESM4::AV::Fatigue];
            const auto& endurance = values.mValues[ESM4::AV::Endurance];
            const float maximumModifier = values.mOwner == ESM4::ActorValueOwner::Player
                || values.mProcess == ESM4::ActorValueProcess::Active
                ? fatigue.mModifiers[0].value_or(0.f) : 0.f;
            return ESM4::fatigueRegeneration({
                ESM4::composeActorValue(fatigue, values.mOwner, values.mProcess), fatigue.mBase, maximumModifier,
                ESM4::composeIntegerActorValue(ESM4::combatBaseValue(endurance.mBase), endurance.mModifiers,
                    values.mOwner, values.mProcess), duration}, settings);
        }

        float magickaRestoration(const ESM4::RuntimeActorValues& values, float duration,
            bool hasActiveMagicItem, const ESM4::MagickaRegenerationSettings& settings,
            const ESM4::RuntimeActorBaseOverride* base = nullptr)
        {
            const auto& magicka = values.mValues[ESM4::AV::Magicka];
            const auto integer = [&](std::uint8_t av) {
                const auto& value = values.mValues[av];
                return ESM4::composeIntegerActorValue(ESM4::combatBaseValue(value.mBase), value.mModifiers,
                    values.mOwner, values.mProcess);
            };
            const float current = values.mOwner == ESM4::ActorValueOwner::Player
                ? ESM4::composeActorValue(magicka, values.mOwner, values.mProcess)
                : nonPlayerFloat(values, ESM4::AV::Magicka, base);
            const float maximumModifier = values.mOwner == ESM4::ActorValueOwner::Player
                || values.mProcess == ESM4::ActorValueProcess::Active
                ? magicka.mModifiers[0].value_or(0.f) : 0.f;
            return ESM4::magickaRegeneration(
                { current, ESM4::combatBaseValue(magicka.mBase), maximumModifier, integer(ESM4::AV::Willpower),
                    integer(ESM4::AV::StuntedMagicka), duration, hasActiveMagicItem, true },
                settings);
        }

        bool restoreResources(ESM4::RuntimeActorValues& values, const OblivionRestorationUpdate& input,
            const OblivionRestorationSettings& settings, const ESM4::RuntimeActorBaseOverride* base = nullptr)
        {
            const auto current = [&](std::uint8_t av) {
                return values.mOwner == ESM4::ActorValueOwner::Player
                    ? ESM4::composeActorValue(values.mValues[av], values.mOwner, values.mProcess)
                    : nonPlayerFloat(values, av, base);
            };
            const auto maximum = [&](std::uint8_t av) {
                return values.mOwner == ESM4::ActorValueOwner::Player
                    || values.mProcess == ESM4::ActorValueProcess::Active
                    ? values.mValues[av].mModifiers[0].value_or(0.f) : 0.f;
            };
            bool changed = false;
            const auto restore = [&](std::uint8_t av, float delta) {
                if (delta > 0)
                {
                    values.mValues[av] = ESM4::changeActorValueModifier(
                        values.mValues[av], values.mOwner, av, ESM4::ActorValueModifier::Damage, delta);
                    changed = true;
                }
            };
            if (input.mRestoreHealth)
                restore(ESM4::AV::Health,
                    ESM4::healthRestoration(current(ESM4::AV::Health),
                        ESM4::combatBaseValue(values.mValues[ESM4::AV::Health].mBase), maximum(ESM4::AV::Health)));
            restore(ESM4::AV::Magicka,
                magickaRestoration(values, input.mDuration, input.mHasActiveMagicItem, settings.mMagicka, base));
            restore(ESM4::AV::Fatigue, fatigueRestoration(values, input.mDuration, settings.mFatigue));
            return changed;
        }

        ESM4::MovementFatigueInput movementFatigueInput(const ESM4::RuntimeActorValues& values,
            std::int32_t encumbrance, std::uint8_t skill)
        {
            return { ESM4::composeActorValue(values.mValues[ESM4::AV::Fatigue], values.mOwner, values.mProcess),
                ESM4::composeActorValue(values.mValues[ESM4::AV::Strength], values.mOwner, values.mProcess),
                encumbrance, ESM4::combatBaseValue(values.mValues[skill].mBase) };
        }

        void changeFatigueDamage(ESM4::RuntimeActorValues& values, float delta)
        {
            values.mValues[ESM4::AV::Fatigue] = ESM4::changeActorValueModifier(values.mValues[ESM4::AV::Fatigue],
                values.mOwner, ESM4::AV::Fatigue, ESM4::ActorValueModifier::Damage, delta);
        }

        bool updateFatigue(ESM4::RuntimeActorValues& values, const OblivionFatigueUpdate& input,
            const OblivionFatigueSettings& settings)
        {
            bool changed = false;
            if (input.mRunning && input.mCanSpend)
            {
                const float debit
                    = ESM4::runningFatigueDebit(movementFatigueInput(values, input.mEncumbrance, ESM4::AV::Athletics),
                        input.mDuration, settings.mMovement, settings.mMastery);
                if (debit > 0)
                {
                    changeFatigueDamage(values, -debit);
                    changed = true;
                }
            }
            // Native5FACC8: Player action5 (not a phase or rendered hold flag),
            // integer Marksman mastery, then expenditure before regeneration.
            if (values.mOwner == ESM4::ActorValueOwner::Player
                && values.mProcessAction == ESM4::ProcessAction::ArrowAttached && input.mCanSpend)
            {
                const auto& skill = values.mValues[ESM4::AV::Marksman];
                const auto marksman = ESM4::composeIntegerActorValue(
                    ESM4::combatBaseValue(skill.mBase), skill.mModifiers, values.mOwner, values.mProcess);
                const float cost = ESM4::bowHoldFatigue(
                    marksman, true, true, input.mDuration, settings.mBow, settings.mMastery);
                const float current
                    = ESM4::composeActorValue(values.mValues[ESM4::AV::Fatigue], values.mOwner, values.mProcess);
                // Common expenditure5E07D0 suppresses current<=0 and limits
                // this debit; direct fatigue damage has different semantics.
                const float debit = current > 0 && cost > 0 ? std::min(current, cost) : 0;
                if (debit > 0)
                {
                    changeFatigueDamage(values, -debit);
                    changed = true;
                }
            }
            const float restoration = fatigueRestoration(values, input.mDuration, settings.mRegeneration);
            if (restoration > 0)
            {
                changeFatigueDamage(values, restoration);
                changed = true;
            }
            return changed;
        }

        bool updateFrameResources(ESM4::RuntimeActorValues& values, const OblivionFatigueUpdate& input,
            bool hasActiveMagicItem, const OblivionFrameSettings& settings,
            const ESM4::RuntimeActorBaseOverride* base = nullptr)
        {
            const float magicka = magickaRestoration(values, input.mDuration, hasActiveMagicItem, settings.mMagicka, base);
            if (magicka > 0)
                values.mValues[ESM4::AV::Magicka] = ESM4::changeActorValueModifier(values.mValues[ESM4::AV::Magicka],
                    values.mOwner, ESM4::AV::Magicka, ESM4::ActorValueModifier::Damage, magicka);
            // Evaluate Fatigue even when Magicka changed; both remain staged on failure.
            return updateFatigue(values, input, settings.mFatigue) || magicka > 0;
        }

        bool spendJumpFatigue(ESM4::RuntimeActorValues& values, std::int32_t encumbrance, bool canSpend,
            const OblivionFatigueSettings& settings)
        {
            if (!canSpend)
                return false;
            const float debit = ESM4::jumpingFatigueDebit(
                movementFatigueInput(values, encumbrance, ESM4::AV::Acrobatics), settings.mMovement, settings.mMastery);
            if (debit <= 0)
                return false;
            changeFatigueDamage(values, -debit);
            return true;
        }

        void advanceFireWeakness(ESM4::RuntimeActorValues& values, float seconds)
        {
            for (auto it = values.mFireWeakness.begin(); it != values.mFireWeakness.end(); )
            {
                it->mRemaining -= seconds;
                if (it->mRemaining > 0.f)
                    ++it;
                else
                {
                    values.mValues[ESM4::AV::ResistFire]
                        = ESM4::changeActorValueModifier(values.mValues[ESM4::AV::ResistFire], values.mOwner,
                            ESM4::AV::ResistFire, ESM4::ActorValueModifier::Maximum, it->mMagnitude);
                    it = values.mFireWeakness.erase(it);
                }
            }
        }

        void advanceSpellChameleon(ESM4::RuntimeActorValues& values, float elapsed, bool dead = false)
        {
            std::erase_if(values.mSpellChameleon, [&](auto& effect) {
                effect.mRemaining -= elapsed;
                if (!dead && effect.mRemaining > 0)
                    return false;
                values.mValues[ESM4::AV::Chameleon]
                    = ESM4::changeActorValueModifier(values.mValues[ESM4::AV::Chameleon], values.mOwner,
                        ESM4::AV::Chameleon, ESM4::ActorValueModifier::Maximum, -effect.mMagnitude);
                return true;
            });
        }

        struct MeleeEnchantmentDamage
        {
            float mDamage = 0;
            ESM::FormKey mCaster;
        };

        MeleeEnchantmentDamage advanceMeleeEnchantmentModifiers(ESM4::RuntimeActorValues& values, float elapsed,
            bool dead, float health)
        {
            MeleeEnchantmentDamage result;
            std::erase_if(values.mMeleeEnchantmentModifiers, [&](auto& effect) {
                if (effect.isDamageOverTime() && !dead && elapsed > 0 && health > 0)
                {
                    if (result.mCaster.isNull() || result.mDamage < health)
                        result.mCaster = effect.mOtherActor;
                    result.mDamage -= effect.mDelta * std::min(elapsed, effect.mRemaining);
                }
                effect.mRemaining -= elapsed;
                if (!dead && effect.mRemaining > 0)
                    return false;
                changeMeleeEnchantmentModifier(values, effect.mActorValue, -effect.mDelta);
                return true;
            });
            return result;
        }
    }

    void OblivionCombatService::advanceFrameClock(float duration)
    {
        if (!std::isfinite(duration) || duration < 0.f)
            throw std::invalid_argument("native frame clock requires finite nonnegative elapsed time");
        mContactFrameIdentity.mValue.reset();
        mActorManagerTime = ESM4::advanceActorManagerTime(mActorManagerTime, duration);
    }

    float OblivionCombatService::elapsedSinceActorUpdate(const ESM::FormKey& actor, float time) const
    {
        if (!mActorValues.contains(actor))
            throw std::invalid_argument("native actor clock requires registered actor values");
        if (!std::isfinite(time) || time > ESM4::ActorClockLimitSeconds)
            throw std::invalid_argument("invalid native actor manager time");
        const auto found = mActorUpdateTimes.find(actor);
        return ESM4::actorUpdateDuration(time, found == mActorUpdateTimes.end() ? -1.f : found->second);
    }

    void OblivionCombatService::regenerateNonPlayerFatigue(const MWWorld::Ptr& actor, float duration,
        const ESM4::FatigueRegenerationSettings& settings)
    {
        const auto& values = nonPlayerValues(actor);
        if (actor.getClass().getCreatureStats(actor).isDead())
            return;
        const float delta = fatigueRestoration(values, duration, settings);
        if (delta > 0)
            changeNonPlayerValue(actor, ESM4::AV::Fatigue, ESM4::ActorValueModifier::Damage, delta);
    }

    void OblivionCombatService::regeneratePlayerFatigue(MWWorld::Player& player, float duration,
        const ESM4::FatigueRegenerationSettings& settings, const ESM4::PlayerDynamicBaseSettings& baseSettings)
    {
        auto candidate = playerValues();
        const auto ptr = player.getPlayer();
        if (ptr.getClass().getCreatureStats(ptr).isDead())
            return;
        preparePlayerValues(candidate, baseSettings);
        const float delta = fatigueRestoration(candidate, duration, settings);
        if (delta > 0)
            candidate.mValues[ESM4::AV::Fatigue] = ESM4::changeActorValueModifier(candidate.mValues[ESM4::AV::Fatigue],
                candidate.mOwner, ESM4::AV::Fatigue, ESM4::ActorValueModifier::Damage, delta);
        if (candidate != playerValues())
            publishPlayerValues(player, std::move(candidate), baseSettings);
    }

    void OblivionCombatService::regenerateNonPlayerMagicka(const MWWorld::Ptr& actor, float duration,
        bool hasActiveMagicItem, const ESM4::MagickaRegenerationSettings& settings)
    {
        const auto& values = nonPlayerValues(actor);
        if (actor.getClass().getCreatureStats(actor).isDead())
            return;
        const float delta = magickaRestoration(values, duration, hasActiveMagicItem, settings, findActorBase(values.mBase));
        if (delta > 0)
            changeNonPlayerValue(actor, ESM4::AV::Magicka, ESM4::ActorValueModifier::Damage, delta);
    }

    void OblivionCombatService::regeneratePlayerMagicka(MWWorld::Player& player, float duration,
        bool hasActiveMagicItem, const ESM4::MagickaRegenerationSettings& settings,
        const ESM4::PlayerDynamicBaseSettings& baseSettings)
    {
        auto candidate = playerValues();
        const auto ptr = player.getPlayer();
        if (ptr.getClass().getCreatureStats(ptr).isDead())
            return;
        preparePlayerValues(candidate, baseSettings);
        const float delta = magickaRestoration(candidate, duration, hasActiveMagicItem, settings);
        if (delta > 0)
            candidate.mValues[ESM4::AV::Magicka] = ESM4::changeActorValueModifier(candidate.mValues[ESM4::AV::Magicka],
                candidate.mOwner, ESM4::AV::Magicka, ESM4::ActorValueModifier::Damage, delta);
        if (candidate != playerValues())
            publishPlayerValues(player, std::move(candidate), baseSettings);
    }

    bool OblivionCombatService::beginSpellCast(const ESM::FormKey& actor, ESM4::SpellCastState cast, bool usesMagicka)
    {
        cast.validate();
        if (cast.mElapsed != 0 || cast.mReleased)
            throw std::invalid_argument("new native spell cast must start before release");
        const auto* values = findActorValues(actor);
        const auto* life = findActorLife(actor);
        if (!values || !life || life->mPhase != ESM4::ActorLifePhase::Alive
            || values->mProcess == ESM4::ActorValueProcess::Low || mSpellCasts.contains(actor)
            || mBowStates.contains(actor) || getProcessParalysis(actor) != 0
            || (values->mProcessKnockedState && *values->mProcessKnockedState != ESM4::Knocked::Upright)) return false;
        const auto busy = [](const auto& view) {
            return view.mStrike || view.mReaction || view.mPassiveSequence
                || std::any_of(view.mHeldBlocks.begin(), view.mHeldBlocks.end(), [](const auto& h) { return h.resident(); });
        };
        if (const auto* melee = findMeleeState(actor); melee && (busy(*melee) || melee->mDodge
                || (melee->mFirstPerson && busy(*melee->mFirstPerson)))) return false;
        if (usesMagicka
            && (ESM4::composeActorValue(values->mValues[ESM4::AV::Silence], values->mOwner, values->mProcess) > 0
                || ESM4::composeActorValue(values->mValues[ESM4::AV::Magicka], values->mOwner, values->mProcess)
                    < cast.mCost))
            return false;
        mSpellCasts.emplace(actor, std::move(cast));
        return true;
    }

    bool OblivionCombatService::canUsePlayerPower(const ESM::FormKey& spell, double gameHours) const
    {
        ESM4::PowerUseState{spell, gameHours}.validate();
        const auto& values = playerValues();
        const auto found = std::find_if(values.mUsedPowers.begin(), values.mUsedPowers.end(),
            [&](const auto& use) { return use.mSpell == spell; });
        return found == values.mUsedPowers.end() || found->available(gameHours);
    }

    bool OblivionCombatService::releasePlayerAbsorbFatiguePower(MWWorld::Player& player,
        const MWWorld::Ptr& target, const ESM::FormKey& spell, double gameHours, float magnitude,
        const ESM4::PlayerDynamicBaseSettings& settings)
    {
        const auto key = ESM::FormKey::dynamic("player", 1);
        const auto* cast = findSpellCast(key);
        if (!cast || cast->mSpell != spell || cast->mReleased || cast->mCost != 0
            || !canUsePlayerPower(spell, gameHours)) return false;
        if (!std::isfinite(magnitude) || magnitude < 0)
            throw std::invalid_argument("invalid native Absorb Fatigue magnitude");
        auto candidate = playerValues();
        const auto use = std::find_if(candidate.mUsedPowers.begin(), candidate.mUsedPowers.end(),
            [&](const auto& entry) { return entry.mSpell == spell; });
        if (use == candidate.mUsedPowers.end()) candidate.mUsedPowers.push_back({spell, gameHours});
        else use->mUsedAt = gameHours;
        const auto* life = findActorLife(key);
        if (!life || life->mPhase != ESM4::ActorLifePhase::Alive) return false;
        const auto targetKey = target.isEmpty() ? ESM::FormKey{} : target.getCellRef().getFormKey();
        const auto* targetLife = target.isEmpty() ? nullptr : findActorLife(targetKey);
        if (!targetLife || targetLife->mPhase != ESM4::ActorLifePhase::Alive
            || target == player.getPlayer())
        {
            publishPlayerValues(player, std::move(candidate), settings);
            return true;
        }
        auto victim = nonPlayerValues(target);
        victim.mValues[ESM4::AV::Fatigue] = ESM4::changeActorValueModifier(victim.mValues[ESM4::AV::Fatigue],
            victim.mOwner, ESM4::AV::Fatigue, ESM4::ActorValueModifier::Damage, -magnitude);
        candidate.mValues[ESM4::AV::Fatigue] = ESM4::changeActorValueModifier(candidate.mValues[ESM4::AV::Fatigue],
            candidate.mOwner, ESM4::AV::Fatigue, ESM4::ActorValueModifier::Damage, magnitude);
        preparePlayerValues(candidate, settings);
        const auto* base = findActorBase(victim.mBase);
        applyActorBase(victim, base);
        victim.validate();
        PreparedNonPlayerView receiving(target, victim, base, targetLife);
        const auto ptr = player.getPlayer();
        OblivionActorProjection giving(ptr.getClass().getNpcStats(ptr),
            actorProjection(candidate, nullptr, life, mPlayerApparelModifiers));
        auto& storedPlayer = mActorValues.at(key);
        auto& storedTarget = mActorValues.at(targetKey);
        static_assert(std::is_nothrow_swappable_v<ESM4::RuntimeActorValues>);
        // Both projections and all allocations precede either publication.
        std::swap(storedPlayer, candidate);
        std::swap(storedTarget, victim);
        giving.commit();
        receiving.commit();
        return true;
    }

    std::optional<OblivionCombatService::SpellCastUpdate> OblivionCombatService::advanceItemCast(
        const ESM::FormKey& actor, float duration, const std::function<bool()>& release)
    {
        const auto found = mSpellCasts.find(actor);
        if (found == mSpellCasts.end()) return {};
        const auto* life = findActorLife(actor);
        if (!life || life->mPhase != ESM4::ActorLifePhase::Alive)
        {
            mSpellCasts.erase(found);
            return {};
        }
        auto next = found->second;
        const bool released = ESM4::advanceSpellCast(next, duration);
        const bool applied = released && release();
        const bool finished = next.mElapsed >= next.mDuration;
        static_assert(std::is_nothrow_swappable_v<ESM4::SpellCastState>);
        if (finished) mSpellCasts.erase(found);
        else std::swap(found->second, next);
        return SpellCastUpdate{released, applied, finished};
    }

    std::optional<OblivionCombatService::SpellCastUpdate> OblivionCombatService::advanceRestorationCast(
        const MWWorld::Ptr& actor, MWWorld::Player* player, float duration,
        const std::array<float, 3>& amounts, const ESM4::PlayerDynamicBaseSettings& settings)
    {
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto found = mSpellCasts.find(key);
        if (found == mSpellCasts.end()) return {};
        const auto* life = findActorLife(key);
        if (!life || life->mPhase != ESM4::ActorLifePhase::Alive)
        {
            mSpellCasts.erase(found);
            return {};
        }
        auto next = found->second;
        const bool release = ESM4::advanceSpellCast(next, duration);
        bool applied = false;
        if (release)
        {
            for (float value : amounts)
                if (!std::isfinite(value) || value < 0)
                    throw std::invalid_argument("native restoration cast requires finite nonnegative magnitudes");
            auto candidate = player ? playerValues() : nonPlayerValues(actor);
            if (ESM4::composeActorValue(candidate.mValues[ESM4::AV::Magicka], candidate.mOwner, candidate.mProcess)
                >= next.mCost)
            {
                candidate.mValues[ESM4::AV::Magicka]
                    = ESM4::changeActorValueModifier(candidate.mValues[ESM4::AV::Magicka], candidate.mOwner,
                        ESM4::AV::Magicka, ESM4::ActorValueModifier::Damage, -next.mCost);
                for (std::size_t i = 0; i < amounts.size(); ++i)
                    if (amounts[i] > 0)
                        candidate.mValues[ESM4::AV::Health + i]
                            = ESM4::changeActorValueModifier(candidate.mValues[ESM4::AV::Health + i], candidate.mOwner,
                                8 + i, ESM4::ActorValueModifier::Damage, amounts[i]);
                if (player) publishPlayerValues(*player, std::move(candidate), settings);
                else publishNonPlayerValues(actor, std::move(candidate));
                applied = true;
            }
        }
        // Resource publication has completed; these ownership changes cannot throw.
        const bool finished = next.mElapsed >= next.mDuration;
        if (finished) mSpellCasts.erase(found);
        else std::swap(found->second, next);
        return SpellCastUpdate{release, applied, finished};
    }

    bool OblivionCombatService::restorePotionResources(const MWWorld::Ptr& actor, MWWorld::Player* player,
        const std::array<float, 3>& amounts, const ESM4::PlayerDynamicBaseSettings& settings)
    {
        auto candidate = player ? playerValues() : nonPlayerValues(actor);
        const auto* life = findActorLife(candidate.mActor);
        if (!life || life->mPhase != ESM4::ActorLifePhase::Alive)
            return false;
        for (std::size_t i = 0; i < amounts.size(); ++i)
        {
            if (!std::isfinite(amounts[i]) || amounts[i] < 0.f)
                throw std::invalid_argument("native potion restoration requires finite nonnegative magnitudes");
            if (amounts[i] > 0.f)
                candidate.mValues[ESM4::AV::Health + i]
                    = ESM4::changeActorValueModifier(candidate.mValues[ESM4::AV::Health + i], candidate.mOwner, 8 + i,
                        ESM4::ActorValueModifier::Damage, amounts[i]);
        }
        if (player)
            publishPlayerValues(*player, std::move(candidate), settings);
        else
            publishNonPlayerValues(actor, std::move(candidate));
        return true;
    }

    void OblivionCombatService::restoreNonPlayerResources(const MWWorld::Ptr& actor,
        const OblivionRestorationUpdate& input, const OblivionRestorationSettings& settings)
    {
        auto candidate = nonPlayerValues(actor);
        if (!actor.getClass().getCreatureStats(actor).isDead()
            && restoreResources(candidate, input, settings, findActorBase(candidate.mBase)))
            publishNonPlayerValues(actor, std::move(candidate));
    }

    void OblivionCombatService::restorePlayerResources(MWWorld::Player& player,
        const OblivionRestorationUpdate& input, const OblivionRestorationSettings& settings)
    {
        auto candidate = playerValues();
        const auto ptr = player.getPlayer();
        if (ptr.getClass().getCreatureStats(ptr).isDead())
            return;
        preparePlayerValues(candidate, settings.mPlayerBase);
        restoreResources(candidate, input, settings);
        if (candidate != playerValues())
            publishPlayerValues(player, std::move(candidate), settings.mPlayerBase);
    }

    void OblivionCombatService::restoreResourceBatch(MWWorld::Player& player,
        std::span<const OblivionActorRestoration> updates, std::span<const MWWorld::Ptr> residents,
        const OblivionRestorationSettings& settings, std::optional<float> completedManagerTime)
    {
        ESM4::validateMagickaRegenerationSettings(settings.mMagicka);
        ESM4::validateFatigueRegenerationSettings(settings.mFatigue);
        auto candidates = mActorValues;
        if (completedManagerTime
            && (!std::isfinite(*completedManagerTime) || *completedManagerTime > ESM4::ActorClockLimitSeconds))
            throw std::invalid_argument("invalid native completed manager time");
        auto updateTimes = mActorUpdateTimes;
        std::set<ESM::FormKey> affected;
        std::optional<OblivionActorProjection> playerView;
        for (const auto& update : updates)
        {
            if (!affected.insert(update.mActor).second || update.mUpdates.empty())
                throw std::invalid_argument("duplicate or empty native resource update");
            const auto found = candidates.find(update.mActor);
            if (found == candidates.end())
                throw std::invalid_argument("native resource update requires registered actor values");
            auto& values = found->second;
            const auto* life = findActorLife(update.mActor);
            if (!life)
                throw std::invalid_argument("native resource update requires initialized lifecycle");
            for (const auto& step : update.mUpdates)
                if (!std::isfinite(step.mDuration) || step.mDuration < 0.f)
                    throw std::invalid_argument("invalid native resource update duration");
            const bool isPlayer = values.mOwner == ESM4::ActorValueOwner::Player;
            const auto* base = isPlayer ? nullptr : findActorBase(values.mBase);
            if (life->mPhase != ESM4::ActorLifePhase::Dead)
            {
                if (isPlayer)
                    preparePlayerValues(values, settings.mPlayerBase);
                // Preserve each native call's float store and sparse modifier
                // semantics; summing durations is not generally equivalent.
                for (const auto& step : update.mUpdates)
                {
                    advanceFireWeakness(values, step.mDuration);
                    advanceSpellChameleon(values, step.mDuration);
                    advanceBuoyancy(values, step.mDuration);
                    advanceFrostShell(values, step.mDuration);
                    advanceFortifyEffects(values, step.mDuration, false, base);
                    restoreResources(values, step, settings, base);
                }
            }
            values.validate();
            if (completedManagerTime)
                updateTimes.insert_or_assign(update.mActor, *completedManagerTime);
            const auto projection = actorProjection(values, base, life, mPlayerApparelModifiers);
            if (isPlayer)
                playerView.emplace(player.getPlayer().getClass().getNpcStats(player.getPlayer()), projection);
        }
        std::set<ESM::FormKey> identities;
        std::list<PreparedNonPlayerView> prepared;
        for (const auto& ptr : residents)
        {
            const auto& old = nonPlayerValues(ptr);
            if (!affected.contains(old.mActor) || !identities.insert(old.mActor).second)
                throw std::invalid_argument("unaffected or duplicate native resource resident");
            prepared.emplace_back(ptr, candidates.at(old.mActor), findActorBase(old.mBase), findActorLife(old.mActor));
        }
        // All fallible work precedes the authority/projection publication.
        mActorValues.swap(candidates);
        if (completedManagerTime)
        {
            mActorUpdateTimes.swap(updateTimes);
            mActorManagerTime = *completedManagerTime;
        }
        if (playerView)
            playerView->commit();
        for (auto& view : prepared)
            view.commit();
    }

    void OblivionCombatService::updateNonPlayerFatigue(const MWWorld::Ptr& actor,
        const OblivionFatigueUpdate& input, const OblivionFatigueSettings& settings)
    {
        auto candidate = nonPlayerValues(actor);
        if (!actor.getClass().getCreatureStats(actor).isDead() && updateFatigue(candidate, input, settings))
            publishNonPlayerValues(actor, std::move(candidate));
    }

    void OblivionCombatService::updatePlayerFatigue(MWWorld::Player& player,
        const OblivionFatigueUpdate& input, const OblivionFatigueSettings& settings)
    {
        auto candidate = playerValues();
        const auto ptr = player.getPlayer();
        if (ptr.getClass().getCreatureStats(ptr).isDead())
            return;
        preparePlayerValues(candidate, settings.mPlayerBase);
        updateFatigue(candidate, input, settings);
        if (candidate != playerValues())
            publishPlayerValues(player, std::move(candidate), settings.mPlayerBase);
    }

    void OblivionCombatService::updateNonPlayerFrameResources(const MWWorld::Ptr& actor,
        const OblivionFatigueUpdate& input, bool hasActiveMagicItem, const OblivionFrameSettings& settings)
    {
        auto candidate = nonPlayerValues(actor);
        if (!actor.getClass().getCreatureStats(actor).isDead()
            && updateFrameResources(candidate, input, hasActiveMagicItem, settings, findActorBase(candidate.mBase)))
            publishNonPlayerValues(actor, std::move(candidate));
    }

    void OblivionCombatService::updatePlayerFrameResources(MWWorld::Player& player,
        const OblivionFatigueUpdate& input, bool hasActiveMagicItem, const OblivionFrameSettings& settings)
    {
        auto candidate = playerValues();
        const auto ptr = player.getPlayer();
        if (ptr.getClass().getCreatureStats(ptr).isDead())
            return;
        preparePlayerValues(candidate, settings.mFatigue.mPlayerBase);
        updateFrameResources(candidate, input, hasActiveMagicItem, settings);
        if (candidate != playerValues())
            publishPlayerValues(player, std::move(candidate), settings.mFatigue.mPlayerBase);
    }

    namespace
    {
        // Original actor2E4 runs before life/resource handling. This prepares
        // only the verified recoverable NoMagnitude PARA scalar ownership;
        // the World supplies external preparation before its publication.
        void prepareIngredientRestoration(ESM4::RuntimeActorValues& values, float duration, bool dead, bool process)
        {
            if (!dead && (!process || duration == 0)) return;
            for (auto it = values.mIngredientRestoration.begin(); it != values.mIngredientRestoration.end(); )
            {
                if (it->mActorValue == ESM4::AV::Health && it->mMagnitude < 0)
                {
                    it->mElapsed = std::min(it->mDuration, it->mElapsed + duration);
                    if (!dead && it->mElapsed < it->mDuration) { ++it; continue; }
                    values.mValues[ESM4::AV::Health] = ESM4::changeActorValueModifier(values.mValues[ESM4::AV::Health],
                        values.mOwner, ESM4::AV::Health, ESM4::ActorValueModifier::Maximum, -it->mMagnitude);
                }
                else if (!dead)
                {
                    const auto step = it->mActorValue == ESM4::AV::Health
                        ? ESM4::advanceIngredientHealthRestoration(it->mElapsed, duration, {it->mMagnitude, it->mDuration})
                        : ESM4::advanceIngredientFatigue(it->mElapsed, duration, {it->mMagnitude, it->mDuration});
                    it->mElapsed = step.mElapsed;
                    values.mValues[it->mActorValue] = ESM4::changeActorValueModifier(
                        values.mValues[it->mActorValue], values.mOwner, it->mActorValue,
                        ESM4::ActorValueModifier::Damage, step.mAmount);
                    Log(Debug::Verbose) << "TES4 ingredient restoration: ingredient=" << it->mIngredient.serialize()
                        << " amount=" << step.mAmount << " elapsed=" << step.mElapsed
                        << " actor_value=" << unsigned(it->mActorValue);
                    if (!step.mFinished) { ++it; continue; }
                }
                it = values.mIngredientRestoration.erase(it);
            }
        }

        void prepareScrollChameleon(ESM4::RuntimeActorValues& values, float duration, bool dead, bool process)
        {
            if (!process || (!dead && duration == 0)) return;
            for (auto it = values.mScrollChameleon.begin(); it != values.mScrollChameleon.end(); )
            {
                const auto step = dead ? ESM4::ScrollChameleonStep{it->mElapsed, true}
                    : ESM4::advanceScrollChameleon(it->mElapsed, duration, it->mDuration);
                if (!step.mExpired) { it->mElapsed = step.mElapsed; ++it; continue; }
                values.mValues[ESM4::AV::Chameleon]
                    = ESM4::changeActorValueModifier(values.mValues[ESM4::AV::Chameleon], values.mOwner,
                        ESM4::AV::Chameleon, ESM4::ActorValueModifier::Maximum, -it->mMagnitude);
                Log(Debug::Info) << "M16 Chameleon expired: scroll=" << it->mScroll.serialize()
                    << " elapsed=" << step.mElapsed << " magnitude=" << it->mMagnitude << " dead=" << dead;
                it = values.mScrollChameleon.erase(it);
            }
        }

        void preparePotionAttributes(ESM4::RuntimeActorValues& values, float duration, bool dead, bool process)
        {
            if (!process || (!dead && duration == 0)) return;
            for (auto it = values.mPotionAttributeEffects.begin(); it != values.mPotionAttributeEffects.end(); )
            {
                const auto step = dead ? ESM4::PotionAttributeStep{it->mElapsed, true}
                    : ESM4::advancePotionAttributes(it->mElapsed, it->mDuration, duration);
                if (!step.mExpired) { it->mElapsed = step.mElapsed; ++it; continue; }
                for (const auto& modifier : it->mModifiers)
                    values.mValues[modifier.mAttribute] = ESM4::changeActorValueModifier(
                        values.mValues[modifier.mAttribute], values.mOwner, modifier.mAttribute,
                        ESM4::ActorValueModifier::Maximum, -modifier.mDelta);
                Log(Debug::Info) << "M16 potion attributes expired: potion=" << it->mPotion.serialize()
                    << " elapsed=" << step.mElapsed << " modifiers=" << it->mModifiers.size() << " dead=" << dead;
                it = values.mPotionAttributeEffects.erase(it);
            }
        }

        unsigned prepareMeleeParalysis(ESM4::RuntimeActorValues& values, float elapsed,
            bool deadOrEssential, bool processEffects)
        {
            if (!std::isfinite(elapsed))
                throw std::invalid_argument("nonfinite native paralysis frame");
            if (!processEffects) return 0;
            unsigned applications = 0;
            for (auto& effect : values.mMeleeParalysis)
            {
                auto update = ESM4::updateCombatParalysis(effect.mState, elapsed);
                // PARA update6A3770 queries actor198(false): native states1/2
                // and essential state6 cancel immediately on a positive frame.
                if (elapsed > 0 && !update.mState.mTerminated && deadOrEssential)
                {
                    const auto cancel = ESM4::cancelCombatParalysis(update.mState, true);
                    update.mState = cancel.mState;
                    update.mRemove = update.mRemove || cancel.mRemove;
                }
                if (update.mApply)
                {
                    ++applications;
                    changeMeleeParalysisModifier(values, ESM4::ActorValueModifier::Maximum, 1.f);
                }
                if (update.mRemove)
                {
                    changeMeleeParalysisModifier(values, ESM4::ActorValueModifier::Damage, 0.f);
                    changeMeleeParalysisModifier(values, ESM4::ActorValueModifier::Maximum, -1.f);
                }
                effect.mState = update.mState;
            }
            // 6A2280 unlinks terminated entries after their owner update,
            // including pre-application cancellation with no removal call.
            std::erase_if(values.mMeleeParalysis,
                [](const auto& effect) { return effect.mState.mTerminated; });
            return applications;
        }
    }

    namespace
    {
        float prepareWeaponPoison(ESM4::RuntimeActorValues& values, float duration, bool dead, bool process)
        {
            if (!process) return 0;
            if (dead) { values.mWeaponPoisonEffects.clear(); return 0; }
            float damage = 0;
            for (auto it = values.mWeaponPoisonEffects.begin(); it != values.mWeaponPoisonEffects.end(); )
            {
                const auto step = ESM4::advanceWeaponPoison(*it, duration);
                damage += step.mDamage;
                it->mElapsed = step.mElapsed;
                if (step.mExpired) it = values.mWeaponPoisonEffects.erase(it);
                else ++it;
            }
            return damage;
        }
    }

    void OblivionCombatService::updateNonPlayerFrameResourcesFromClock(const MWWorld::Ptr& actor,
        const OblivionActorMovement& movement, bool hasActiveMagicItem, const OblivionFrameSettings& settings,
        const std::function<void()>& prepareParalysis, bool processEffects,
        const ESM4::EssentialRecoverySettings& recovery, bool godMode)
    {
        const auto before = nonPlayerValues(actor);
        const auto key = before.mActor;
        const auto* life = findActorLife(key);
        const bool deadOrEssential = life ? life->mPhase != ESM4::ActorLifePhase::Alive
            : actor.getClass().getCreatureStats(actor).isDead();
        const float managerTime = mActorManagerTime;
        updateWithActorClock(mActorUpdateTimes, key, managerTime, [&](float elapsed) {
            auto candidate = before;
            const float poisonDamage = prepareWeaponPoison(candidate, elapsed, deadOrEssential, processEffects);
            const auto applications = prepareMeleeParalysis(candidate, elapsed, deadOrEssential, processEffects);
            MeleeEnchantmentDamage enchantment;
            if (processEffects)
            {
                advanceFireWeakness(candidate, deadOrEssential ? std::numeric_limits<float>::max() : elapsed);
                advanceSpellChameleon(candidate, elapsed, deadOrEssential);
                const float health
                    = nonPlayerFloat(candidate, ESM4::AV::Health, findActorBase(candidate.mBase)) - poisonDamage;
                enchantment = advanceMeleeEnchantmentModifiers(candidate, elapsed, deadOrEssential, health);
                advanceFortifyEffects(candidate, elapsed,
                    life && life->mPhase == ESM4::ActorLifePhase::Dead, findActorBase(candidate.mBase));
            }
            if (!deadOrEssential)
                updateFrameResources(candidate,
                    {elapsed, movement.mEncumbrance, movement.mRunning, movement.mCanSpend},
                    hasActiveMagicItem, settings, findActorBase(candidate.mBase));
            if (applications && !prepareParalysis)
                throw std::invalid_argument("native paralysis application requires World preparation");
            for (unsigned i = 0; i < applications; ++i) prepareParalysis();
            const auto* current = findActorValues(key);
            if (!current || *current != before || mActorManagerTime != managerTime)
                throw std::runtime_error("native paralysis frame changed during preparation");
            if (poisonDamage > 0 || enchantment.mDamage > 0)
            {
                const float health = nonPlayerFloat(candidate, ESM4::AV::Health, findActorBase(candidate.mBase));
                const auto killer = poisonDamage >= health || enchantment.mCaster.isNull()
                    ? ESM::FormKey::dynamic("player", 1) : enchantment.mCaster;
                candidate.mValues[ESM4::AV::Health]
                    = ESM4::changeActorValueModifier(candidate.mValues[ESM4::AV::Health], candidate.mOwner,
                        ESM4::AV::Health, ESM4::ActorValueModifier::Damage, -(poisonDamage + enchantment.mDamage));
                publishHealthChange(actor, std::move(candidate), actor.getClass().isEssential(actor), recovery,
                    false, killer);
            }
            else if (candidate != before) publishNonPlayerValues(actor, std::move(candidate));
        });
    }

    void OblivionCombatService::updatePlayerFrameResourcesFromClock(MWWorld::Player& player,
        const OblivionActorMovement& movement, bool hasActiveMagicItem, const OblivionFrameSettings& settings,
        const std::function<void()>& prepareParalysis, bool processEffects,
        const ESM4::EssentialRecoverySettings& recovery, bool godMode)
    {
        const auto before = playerValues();
        const auto key = before.mActor;
        const auto ptr = player.getPlayer();
        const auto* life = findActorLife(key);
        const bool deadOrEssential = life ? life->mPhase != ESM4::ActorLifePhase::Alive
            : ptr.getClass().getCreatureStats(ptr).isDead();
        const float managerTime = mActorManagerTime;
        updateWithActorClock(mActorUpdateTimes, key, managerTime, [&](float elapsed) {
            auto candidate = before;
            const float poisonDamage = prepareWeaponPoison(candidate, elapsed, deadOrEssential, processEffects);
            const auto applications = prepareMeleeParalysis(candidate, elapsed, deadOrEssential, processEffects);
            const bool dead = life ? life->mPhase == ESM4::ActorLifePhase::Dead
                : ptr.getClass().getCreatureStats(ptr).isDead();
            preparePotionAttributes(candidate, elapsed, dead, processEffects);
            if (!deadOrEssential)
            {
                preparePlayerValues(candidate, settings.mFatigue.mPlayerBase);
                updateFrameResources(candidate,
                    {elapsed, movement.mEncumbrance, movement.mRunning, movement.mCanSpend},
                    hasActiveMagicItem, settings);
            }
            prepareIngredientRestoration(candidate, elapsed, deadOrEssential, processEffects);
            prepareScrollChameleon(candidate, elapsed, dead, processEffects);
            MeleeEnchantmentDamage enchantment;
            if (processEffects)
            {
                const float health = deadOrEssential
                    ? 0.f
                    : ESM4::composeActorValue(candidate.mValues[ESM4::AV::Health], candidate.mOwner, candidate.mProcess)
                        - poisonDamage;
                enchantment = advanceMeleeEnchantmentModifiers(candidate, elapsed, dead, health);
                advanceBuoyancy(candidate, elapsed, dead);
                advanceFrostShell(candidate, elapsed, dead);
                advanceFortifyEffects(candidate, elapsed, dead);
                for (auto& light : candidate.mPotionLightEffects)
                    light.mElapsed += elapsed;
                std::erase_if(candidate.mPotionLightEffects, [&](const auto& light) {
                    if (!dead && light.mElapsed < light.mDuration) return false;
                    Log(Debug::Info) << "M16 potion Light expired: potion=" << light.mPotion.serialize()
                                     << " elapsed=" << light.mElapsed << " dead=" << dead;
                    return true;
                });
            }
            if (applications && !prepareParalysis)
                throw std::invalid_argument("native paralysis application requires World preparation");
            for (unsigned i = 0; i < applications; ++i) prepareParalysis();
            const auto* current = findActorValues(key);
            if (!current || *current != before || mActorManagerTime != managerTime)
                throw std::runtime_error("native paralysis frame changed during preparation");
            if ((poisonDamage > 0 || enchantment.mDamage > 0) && !godMode)
            {
                const float health = ESM4::composeActorValue(
                    candidate.mValues[ESM4::AV::Health], candidate.mOwner, candidate.mProcess);
                const auto killer = poisonDamage >= health || enchantment.mCaster.isNull()
                    ? ESM::FormKey::dynamic("player", 1) : enchantment.mCaster;
                candidate.mValues[ESM4::AV::Health]
                    = ESM4::changeActorValueModifier(candidate.mValues[ESM4::AV::Health], candidate.mOwner,
                        ESM4::AV::Health, ESM4::ActorValueModifier::Damage, -(poisonDamage + enchantment.mDamage));
                preparePlayerValues(candidate, settings.mFatigue.mPlayerBase);
                publishHealthChange(ptr, std::move(candidate), ptr.getClass().isEssential(ptr), recovery,
                    false, killer);
            }
            else if (candidate != before)
                publishPlayerValues(player, std::move(candidate), settings.mFatigue.mPlayerBase);
        });
    }

    void OblivionCombatService::spendPlayerJumpFatigue(MWWorld::Player& player,
        std::int32_t encumbrance, bool canSpend, const OblivionFatigueSettings& settings)
    {
        auto candidate = playerValues();
        const auto ptr = player.getPlayer();
        if (ptr.getClass().getCreatureStats(ptr).isDead())
            return;
        preparePlayerValues(candidate, settings.mPlayerBase);
        spendJumpFatigue(candidate, encumbrance, canSpend, settings);
        if (candidate != playerValues())
            publishPlayerValues(player, std::move(candidate), settings.mPlayerBase);
    }
}
