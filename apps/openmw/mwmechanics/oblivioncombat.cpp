#include <components/esm4/ingredientuse.hpp>
#include "../mwworld/oblivionlevelled.hpp"
#include "../mwworld/oblivionhealthability.hpp"
#include <components/esm4/projectilerules.hpp>
#include "combatprojection.hpp"
#include "../mwworld/oblivioncombatmagic.hpp"
#include <components/esm4/loadspel.hpp>

#include <components/esm4/loadlvsp.hpp>

#include <components/esm4/masteryrules.hpp>
#include "oblivionmelee.hpp"
#include "../mwbase/world.hpp"
#include "../mwworld/worldimp.hpp"
#include "../mwworld/oblivionspawn.hpp"
#include "../mwworld/oblivionprofileservices.hpp"
#include "../mwworld/oblivionspelloverrides.hpp"
#include <components/esm4/loadweap.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadclot.hpp>
#include <components/esm4/loadench.hpp>
#include <components/esm4/common.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadidle.hpp>

#include <components/esm4/runtimestate.hpp>
#include <components/esm4/runtimereferences.hpp>
#include <components/esm4/actorclock.hpp>
#include <components/esm4/fatigueexpenditure.hpp>
#include <components/esm4/nativeclampsequence.hpp>
#include <components/esm4/nativesequencedeactivation.hpp>
#include <components/misc/strings/algorithm.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>
#include <type_traits>
#include <optional>
#include <list>
#include <limits>
#include <set>

#include "../mwclass/esm4interactive.hpp"

#include <components/esm4/physicalcombat.hpp>
#include <components/esm4/ability.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadclas.hpp>
#include <components/esm4/loadfact.hpp>
#include "../mwworld/class.hpp"
#include "../mwworld/ptr.hpp"
#include "../mwworld/player.hpp"
#include "../mwworld/inventorystore.hpp"
#include "../mwworld/esmstore.hpp"
#include <components/esm4/loadachr.hpp>

#include "creaturestats.hpp"
#include "npcstats.hpp"
#include "../mwworld/oblivionactorstats.hpp"
#include "../mwworld/oblivioncombatdata.hpp"
#include <components/esm4/weaponenchantment.hpp>

namespace MWMechanics
{
    using namespace CombatDetail;

    namespace CombatDetail
    {
        void validateNonPlayerIdentity(const MWWorld::Ptr& ptr, const ESM4::RuntimeActorValues& values)
        {
            if (ptr.isEmpty())
                throw std::invalid_argument("native nonplayer values require a TES4 actor reference");
            ESM::FormKey baseKey;
            if (ptr.getType() == ESM::REC_NPC_4)
            {
                const auto* base = ptr.get<ESM4::Npc>()->mBase;
                if (base && base->mIsTES4)
                    baseKey = base->mFormKey;
            }
            else if (ptr.getType() == ESM::REC_CREA4)
            {
                const auto* base = ptr.get<ESM4::Creature>()->mBase;
                if (base && base->mAttackReach)
                    baseKey = base->mFormKey;
            }
            if (baseKey.isNull() || values.mOwner != ESM4::ActorValueOwner::NonPlayer
                || values.mActor != ptr.getCellRef().getFormKey() || values.mBase != baseKey)
                throw std::invalid_argument("native nonplayer actor-value identity mismatch");
        }

        bool nativeBaseIsCreature(const ESM::FormKey& base, const MWWorld::ESMStore& store)
        {
            const auto* npc = store.search<ESM4::Npc>(base);
            const auto* creature = store.search<ESM4::Creature>(base);
            if ((!npc && !creature) || (npc && creature)
                || (npc && (!npc->mIsTES4 || npc->mFormKey != base))
                || (creature && (!creature->mAttackReach || creature->mFormKey != base)))
                throw std::invalid_argument("missing, ambiguous or unsupported native actor base: " + base.serialize());
            return creature != nullptr;
        }

        bool nonPlayerContentIsCreature(const ESM4::RuntimeActorValues& values, const MWWorld::ESMStore& store)
        {
            if (values.mOwner != ESM4::ActorValueOwner::NonPlayer)
                throw std::invalid_argument("native nonplayer content lookup has player ownership");
            const bool creature = nativeBaseIsCreature(values.mBase, store);
            if (values.mActor.isContent())
            {
                const auto* characterRef = store.search<ESM4::ActorCharacter>(values.mActor);
                const auto* creatureRef = store.search<ESM4::ActorCreature>(values.mActor);
                const ESM4::ActorCharacter* reference = creature ? creatureRef : characterRef;
                if ((!reference || (characterRef && creatureRef) || reference->mFormKey != values.mActor
                    || reference->mBaseKey != values.mBase)
                    && !MWWorld::oblivionLevelledActorContains(store, values.mActor, values.mBase))
                    throw std::invalid_argument("missing or mismatched native actor reference: " + values.mActor.serialize());
            }
            return creature;
        }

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

        void changeMeleeParalysisModifier(ESM4::RuntimeActorValues& values,
            ESM4::ActorValueModifier category, float delta)
        {
            // LowProcess's Maximum writer is a no-op. Damage zero still
            // uses ordinary sparse storage, rather than allocating zero.
            if (values.mOwner == ESM4::ActorValueOwner::NonPlayer
                && values.mProcess == ESM4::ActorValueProcess::Low
                && category == ESM4::ActorValueModifier::Maximum)
                return;
            values.mValues[48] = ESM4::changeActorValueModifier(
                values.mValues[48], values.mOwner, 48, category, delta);
        }

        float statModifierDelta(const ESM4::RuntimeActorValues& values, std::uint8_t value,
            ESM4::ActorValueModifier modifier, float requested)
        {
            if (!(value < 8 || (value >= 12 && value <= 36))
                || (modifier != ESM4::ActorValueModifier::Maximum && modifier != ESM4::ActorValueModifier::Damage)
                || !std::isfinite(requested))
                throw std::invalid_argument("native stat modifier request requires an attribute, skill or AI channel");
            const float old = values.mValues[value].mModifiers[static_cast<unsigned>(modifier)].value_or(0.f);
            const float delta = static_cast<float>(double(requested) - old);
            if (!std::isfinite(delta))
                throw std::invalid_argument("native stat modifier request delta overflow");
            return delta;
        }

        void validateNonPlayerQuery(std::uint8_t value)
        {
            // Inventory Encumbrance and High-process Paralysis use additional
            // native state. Do not silently treat either as an ordinary scalar.
            if (value >= 72 || value == 11 || value == 48)
                throw std::invalid_argument("native nonplayer scalar query excludes inventory Encumbrance and process Paralysis");
        }

        std::uint8_t nonPlayerValueIndex(bool creature, std::uint8_t value)
        {
            validateNonPlayerQuery(value);
            if (!creature)
                return value;
            // Original Creature runtime getter AND modifier wrappers alias
            // Marksman to Combat, unlike the base-form skill-group lookup.
            if ((value >= 12 && value <= 18) || value == 28)
                return 12;
            if (value >= 19 && value <= 25)
                return 19;
            return value >= 26 && value <= 32 ? 26 : value;
        }

        std::optional<std::int32_t> integerBaseOverride(const ESM4::RuntimeActorBaseOverride* base, std::uint8_t value)
        {
            if (base)
                for (const auto& entry : base->mValues)
                    if (entry.mActorValue == value)
                        return ESM4::actorBaseValueInteger(entry);
            return std::nullopt;
        }

        float nonPlayerFloat(const ESM4::RuntimeActorValues& values, std::uint8_t value,
            const ESM4::RuntimeActorBaseOverride* base)
        {
            validateNonPlayerQuery(value);
            auto integerBase = integerBaseOverride(base, value);
            if (!integerBase && value == 8)
                integerBase = values.mNonPlayerFormHealth;
            const auto current = integerBase
                ? ESM4::composeNonPlayerActorValue(*integerBase, values.mValues[value].mModifiers, values.mProcess)
                : ESM4::composeActorValue(values.mValues[value], values.mOwner, values.mProcess);
            if (value != 9)
                return current;
            const auto multiplier = ESM4::composeActorValue(values.mValues[40], values.mOwner, values.mProcess);
            return ESM4::scaleNpcMagicka(current, multiplier);
        }

        std::int32_t composeNonPlayerInteger(const ESM4::RuntimeActorValues& values, std::uint8_t value,
            const ESM4::RuntimeActorBaseOverride* base)
        {
            const auto& state = values.mValues[value];
            const auto override = integerBaseOverride(base, value);
            const auto integerBase = override ? *override : value == 8 && values.mNonPlayerFormHealth
                ? *values.mNonPlayerFormHealth : ESM4::combatBaseValue(state.mBase);
            const auto current = ESM4::composeIntegerActorValue(
                integerBase, state.mModifiers, values.mOwner, values.mProcess);
            if (value != 9)
                return current;
            const auto multiplier = ESM4::composeActorValue(values.mValues[40], values.mOwner, values.mProcess);
            return ESM4::scaleNpcIntegerMagicka(current, multiplier);
        }

        std::int32_t nonPlayerInteger(const ESM4::RuntimeActorValues& values, std::uint8_t value,
            const ESM4::RuntimeActorBaseOverride* base)
        {
            validateNonPlayerQuery(value);
            return composeNonPlayerInteger(values, value, base);
        }

        void validatePlayerIdentity(const ESM4::RuntimeActorValues& values)
        {
            if (values.mOwner != ESM4::ActorValueOwner::Player
                || values.mActor != ESM::FormKey::dynamic("player", 1)
                || values.mBase != ESM::FormKey::dynamic("player-base", 1)
                || !values.mPlayerFormValues)
                throw std::invalid_argument("native player values require player aliases and raw form inputs");
        }

        void validatePlayerQuery(std::uint8_t value)
        {
            if (value >= 72 || value == 11)
                throw std::invalid_argument("native player scalar query excludes inventory Encumbrance");
        }

        std::int32_t composeParalysisInteger(const ESM4::RuntimeActorValues& values,
            const ESM4::RuntimeActorBaseOverride* base)
        {
            if (values.mOwner != ESM4::ActorValueOwner::Player)
                return composeNonPlayerInteger(values, 48, base);
            const auto& state = values.mValues[48];
            return ESM4::composeIntegerActorValue(ESM4::combatBaseValue(state.mBase),
                state.mModifiers, values.mOwner, values.mProcess);
        }

        float fatigueRestoration(const ESM4::RuntimeActorValues& values, float duration,
            const ESM4::FatigueRegenerationSettings& settings)
        {
            const auto& fatigue = values.mValues[10];
            const auto& endurance = values.mValues[5];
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
            const auto& magicka = values.mValues[9];
            const auto integer = [&](std::uint8_t av) {
                const auto& value = values.mValues[av];
                return ESM4::composeIntegerActorValue(ESM4::combatBaseValue(value.mBase), value.mModifiers,
                    values.mOwner, values.mProcess);
            };
            const float current = values.mOwner == ESM4::ActorValueOwner::Player
                ? ESM4::composeActorValue(magicka, values.mOwner, values.mProcess)
                : nonPlayerFloat(values, 9, base);
            const float maximumModifier = values.mOwner == ESM4::ActorValueOwner::Player
                || values.mProcess == ESM4::ActorValueProcess::Active
                ? magicka.mModifiers[0].value_or(0.f) : 0.f;
            return ESM4::magickaRegeneration({current, ESM4::combatBaseValue(magicka.mBase), maximumModifier,
                integer(2), integer(57), duration, hasActiveMagicItem, true}, settings);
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
                restore(8, ESM4::healthRestoration(current(8), ESM4::combatBaseValue(values.mValues[8].mBase), maximum(8)));
            restore(9, magickaRestoration(values, input.mDuration, input.mHasActiveMagicItem, settings.mMagicka, base));
            restore(10, fatigueRestoration(values, input.mDuration, settings.mFatigue));
            return changed;
        }

        ESM4::MovementFatigueInput movementFatigueInput(const ESM4::RuntimeActorValues& values,
            std::int32_t encumbrance, std::uint8_t skill)
        {
            return {ESM4::composeActorValue(values.mValues[10], values.mOwner, values.mProcess),
                ESM4::composeActorValue(values.mValues[0], values.mOwner, values.mProcess), encumbrance,
                ESM4::combatBaseValue(values.mValues[skill].mBase)};
        }

        void changeFatigueDamage(ESM4::RuntimeActorValues& values, float delta)
        {
            values.mValues[10] = ESM4::changeActorValueModifier(
                values.mValues[10], values.mOwner, 10, ESM4::ActorValueModifier::Damage, delta);
        }

        bool updateFatigue(ESM4::RuntimeActorValues& values, const OblivionFatigueUpdate& input,
            const OblivionFatigueSettings& settings)
        {
            bool changed = false;
            if (input.mRunning && input.mCanSpend)
            {
                const float debit = ESM4::runningFatigueDebit(movementFatigueInput(values, input.mEncumbrance, 13),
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
                && values.mProcessAction == 5 && input.mCanSpend)
            {
                const auto& skill = values.mValues[28];
                const auto marksman = ESM4::composeIntegerActorValue(
                    ESM4::combatBaseValue(skill.mBase), skill.mModifiers, values.mOwner, values.mProcess);
                const float cost = ESM4::bowHoldFatigue(
                    marksman, true, true, input.mDuration, settings.mBow, settings.mMastery);
                const float current = ESM4::composeActorValue(values.mValues[10], values.mOwner, values.mProcess);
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
                values.mValues[9] = ESM4::changeActorValueModifier(
                    values.mValues[9], values.mOwner, 9, ESM4::ActorValueModifier::Damage, magicka);
            // Evaluate Fatigue even when Magicka changed; both remain staged on failure.
            return updateFatigue(values, input, settings.mFatigue) || magicka > 0;
        }

        bool spendJumpFatigue(ESM4::RuntimeActorValues& values, std::int32_t encumbrance, bool canSpend,
            const OblivionFatigueSettings& settings)
        {
            if (!canSpend)
                return false;
            const float debit = ESM4::jumpingFatigueDebit(movementFatigueInput(values, encumbrance, 26),
                settings.mMovement, settings.mMastery);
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
                    values.mValues[61] = ESM4::changeActorValueModifier(values.mValues[61], values.mOwner, 61,
                        ESM4::ActorValueModifier::Maximum, it->mMagnitude);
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
                values.mValues[46] = ESM4::changeActorValueModifier(values.mValues[46],
                    values.mOwner, 46, ESM4::ActorValueModifier::Maximum, -effect.mMagnitude);
                return true;
            });
        }

        void advanceBuoyancy(ESM4::RuntimeActorValues& values, float elapsed, bool dead = false)
        {
            if (!values.mBuoyancy) return;
            auto& effect = *values.mBuoyancy;
            effect.mRemaining -= elapsed;
            if (!dead && effect.mRemaining > 0) return;
            values.mValues[11] = ESM4::changeActorValueModifier(values.mValues[11],
                values.mOwner, 11, ESM4::ActorValueModifier::Maximum, effect.mMagnitude);
            values.mValues[55] = ESM4::changeActorValueModifier(values.mValues[55],
                values.mOwner, 55, ESM4::ActorValueModifier::Maximum, -1.f);
            values.mBuoyancy.reset();
        }

        void advanceFrostShell(ESM4::RuntimeActorValues& values, float elapsed, bool dead = false)
        {
            if (!values.mFrostShell) return;
            auto& effect = *values.mFrostShell;
            effect.mRemaining -= elapsed;
            if (!dead && effect.mRemaining > 0) return;
            for (const auto av : std::array<std::uint8_t, 2>{43, 62})
                values.mValues[av] = ESM4::changeActorValueModifier(values.mValues[av], values.mOwner, av,
                    ESM4::ActorValueModifier::Maximum, -effect.mMagnitude);
            Log(Debug::Info) << "M16 Frost Shell expired: scroll=" << effect.mSpell.serialize();
            values.mFrostShell.reset();
        }

        void advanceFortifyEffects(ESM4::RuntimeActorValues& values, float elapsed, bool dead = false,
            const ESM4::RuntimeActorBaseOverride* base = nullptr)
        {
            std::erase_if(values.mFortifyEffects, [&](auto& effect) {
                effect.mRemaining -= elapsed;
                if (!dead && effect.mRemaining > 0)
                    return false;
                const auto av = effect.mActorValue;
                const auto health = [&] {
                    return values.mOwner == ESM4::ActorValueOwner::Player
                        ? ESM4::composeActorValue(values.mValues[8], values.mOwner, values.mProcess)
                        : nonPlayerFloat(values, 8, base);
                };
                const bool preserveLife = !dead && av == 8
                    && health() >= 1.f;
                values.mValues[av] = ESM4::changeActorValueModifier(values.mValues[av], values.mOwner, av,
                    ESM4::ActorValueModifier::Maximum, -effect.mMagnitude);
                if (preserveLife && health() < 1.f)
                    values.mValues[av] = ESM4::changeActorValueModifier(values.mValues[av], values.mOwner, av,
                        ESM4::ActorValueModifier::Damage, 1.f - health());
                return true;
            });
        }

        void applyFortifyEffect(ESM4::RuntimeActorValues& values, const ESM4::RuntimeFortifyEffect& effect)
        {
            const auto existing = std::ranges::find_if(values.mFortifyEffects, [&](const auto& current) {
                return current.mSpell == effect.mSpell && current.mActorValue == effect.mActorValue;
            });
            const auto av = effect.mActorValue;
            const float delta = existing == values.mFortifyEffects.end()
                ? effect.mMagnitude : effect.mMagnitude - existing->mMagnitude;
            if (delta != 0.f)
                values.mValues[av] = ESM4::changeActorValueModifier(values.mValues[av], values.mOwner,
                    av, ESM4::ActorValueModifier::Maximum, delta);
            if (existing == values.mFortifyEffects.end())
                values.mFortifyEffects.push_back(effect);
            else
                *existing = effect;
        }

        void changeMeleeEnchantmentModifier(ESM4::RuntimeActorValues& values, std::uint8_t av, float delta)
        {
            if (av == 8 || av == ESM4::RuntimeMeleeEnchantmentModifier::TurnUndead)
                return; // Damage and fear use the timer without changing Maximum.
            values.mValues[av] = ESM4::changeActorValueModifier(
                values.mValues[av], values.mOwner, av, ESM4::ActorValueModifier::Maximum, delta);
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

        void prepareResurrectionReset(ESM4::RuntimeActorValues& values, ESM4::RuntimeActorLife& life)
        {
            advanceBuoyancy(values, 0.f, true);
            advanceFrostShell(values, 0.f, true);
            advanceFortifyEffects(values, 0.f, true);
            values.mFireWeakness.clear();
            values.mSpellChameleon.clear();
            values.mMeleeEnchantmentModifiers.clear();
            for (std::uint8_t av = 0; av < values.mValues.size(); ++av)
                values.mValues[av] = ESM4::resetResurrectionModifiers(values.mValues[av], values.mOwner, av);
            values.mProcess = values.mOwner == ESM4::ActorValueOwner::Player
                ? ESM4::ActorValueProcess::Active : ESM4::ActorValueProcess::Low;
            values.mProcessAction = values.mProcess == ESM4::ActorValueProcess::Active
                ? std::optional<std::int16_t>{-1} : std::nullopt;
            values.mProcessKnockedState = values.mProcess == ESM4::ActorValueProcess::Active
                ? std::optional<std::int8_t>{0} : std::nullopt;
            life.mPhase = ESM4::ActorLifePhase::Alive;
            life.mRecoveryRemaining = 0;
            life.mKiller = {};
            values.validate();
            life.validate();
        }

        ESM4::ActorValueState playerValueWithApparel(const ESM4::RuntimeActorValues& values, std::uint8_t value,
            std::span<const float> apparelModifiers)
        {
            const auto& state = values.mValues[value];
            if (value >= apparelModifiers.size() || apparelModifiers[value] == 0.f)
                return state;
            return ESM4::changeActorValueModifier(state, values.mOwner, value,
                ESM4::ActorValueModifier::Maximum, apparelModifiers[value]);
        }

        OblivionActorProjectionInput actorProjection(const ESM4::RuntimeActorValues& values,
            const ESM4::RuntimeActorBaseOverride* base, const ESM4::RuntimeActorLife* life,
            std::span<const float> apparelModifiers)
        {
            OblivionActorProjectionInput input;
            if (life)
            {
                life->validate();
                if (life->mActor != values.mActor || life->mBase != values.mBase)
                    throw std::invalid_argument("native life projection identity mismatch");
                input.mLife = life->mPhase;
            }
            input.mOwner = values.mOwner;
            input.mProcess = values.mProcess;
            input.mParalyzed = composeParalysisInteger(values, base) != 0;
            input.mOwnsBounty = true;
            input.mOwnsReputation = true;
            if (values.mOwner == ESM4::ActorValueOwner::NonPlayer)
                input.mReputation = 0; // Native nonplayer reference Fame getter.
            else if (values.mReputation)
                input.mReputation = values.mReputation->mFame;
            if (values.mBounty)
                input.mBounty = ESM4::queryCrimeBounty(*values.mBounty,
                    values.mOwner == ESM4::ActorValueOwner::Player, values.mPlayerInShiveringIsles);
            std::copy_n(values.mValues.begin(), 8, input.mAttributes.begin());
            std::copy_n(values.mValues.begin() + 12, 21, input.mSkills.begin());
            if (values.mOwner == ESM4::ActorValueOwner::Player)
                for (std::size_t i = 0; i < input.mSkills.size(); ++i)
                    input.mSkills[i] = playerValueWithApparel(values, static_cast<std::uint8_t>(12 + i),
                        apparelModifiers);
            input.mAiSettings.emplace();
            constexpr std::array<std::uint8_t, 4> aiValues{35, 33, 34, 36};
            for (std::size_t i = 0; i < aiValues.size(); ++i)
            {
                (*input.mAiSettings)[i] = values.mValues[aiValues[i]];
                // Restore also prepares unloaded actors, without constructing
                // a class target. Reject an unsupported integer AI projection
                // before authority maps can be replaced.
                Stat<int> checked;
                checked.setNativeProjection((*input.mAiSettings)[i], values.mOwner, values.mProcess);
            }
            for (std::size_t i = 0; i < input.mDynamic.size(); ++i)
            {
                const auto& value = values.mValues[8 + i];
                // Native base-integer Health queries store the form float
                // before flooring. INT_MAX rounds to 2^31 and returns INT_MIN
                // in both native CPU modes; the current integer query instead
                // retains the exact form input through its process path.
                const auto integerBase = i == 0 && values.mNonPlayerFormHealth
                    ? ESM4::convertActorBaseFloat(value.mBase, ESM4::ActorValueConversionMode::Sse)
                    : ESM4::combatBaseValue(value.mBase);
                input.mDynamic[i] = {value.mBase,
                    ESM4::dynamicActorValueMaximum(integerBase,
                        value.mModifiers[0].value_or(0.f), values.mOwner, values.mProcess),
                    values.mOwner == ESM4::ActorValueOwner::Player
                        ? ESM4::composeActorValue(value, values.mOwner, values.mProcess)
                        : nonPlayerFloat(values, static_cast<std::uint8_t>(8 + i), base)};
            }
            return input;
        }

        void applyActorBase(ESM4::RuntimeActorValues& values, const ESM4::RuntimeActorBaseOverride* base)
        {
            if (!base)
                return;
            if (base->mBase != values.mBase
                || (values.mOwner == ESM4::ActorValueOwner::Player && base->mKind != ESM4::ActorBaseKind::Npc))
                throw std::invalid_argument("native actor base override identity mismatch");
            for (const auto& entry : base->mValues)
            {
                const auto av = entry.mActorValue;
                if (values.mOwner == ESM4::ActorValueOwner::Player && av >= 8 && av <= 10)
                {
                    validatePlayerIdentity(values);
                    (*values.mPlayerFormValues)[av - 8] = std::get<std::int32_t>(entry.mValue);
                    continue; // Derived player bases require winning settings.
                }
                const float resolved = static_cast<float>(ESM4::actorBaseValueInteger(entry));
                values.mValues[av].mBase = resolved;
                if (av == 8 && values.mNonPlayerFormHealth)
                    values.mNonPlayerFormHealth = std::get<std::int32_t>(entry.mValue);
                if (base->mKind == ESM4::ActorBaseKind::Creature && av >= 12 && av <= 26)
                    for (std::size_t i = av + 1; i < av + 7u; ++i)
                        values.mValues[i].mBase = resolved;
            }
        }

        void setActorBaseEntry(ESM4::RuntimeActorBaseOverride& base, const ESM4::ActorBaseValueSet& entry)
        {
            const auto found = std::find_if(base.mValues.begin(), base.mValues.end(),
                [&](const auto& item) { return item.mActorValue == entry.mActorValue; });
            if (found == base.mValues.end())
                base.mValues.push_back(entry);
            else
                *found = entry;
            base.validate();
        }

    }

    OblivionCombatService::PreparedNonPlayerView::PreparedNonPlayerView(const MWWorld::Ptr& actor, const ESM4::RuntimeActorValues& values,
        const ESM4::RuntimeActorBaseOverride* base, const ESM4::RuntimeActorLife* life)
    {
        validateNonPlayerIdentity(actor, values);
        const auto projection = actorProjection(values, base, life);
        if (actor.getType() == ESM::REC_NPC_4)
            mProjection.emplace(actor.getClass().getNpcStats(actor), projection);
        else
        {
            for (std::size_t i = 0; i < mSkills.size(); ++i)
                mSkills[i] = nonPlayerFloat(values, nonPlayerValueIndex(true, static_cast<std::uint8_t>(12 + i)));
            mProjection.emplace(actor.getClass().getCreatureStats(actor), projection);
            auto& data = actor.getRefData().getCustomData()->asESM4CreatureCustomData();
            if (!data.mNativeSkills)
                throw std::logic_error("native creature lacks its skill projection");
            mSkillTarget = &*data.mNativeSkills;
        }
    }

    OblivionActorProjection::OblivionActorProjection(
        CreatureStats& target, const OblivionActorProjectionInput& input)
        : OblivionActorProjection(target, nullptr, input)
    {
    }

    OblivionActorProjection::OblivionActorProjection(
        NpcStats& target, const OblivionActorProjectionInput& input)
        : OblivionActorProjection(target, &target, input)
    {
    }

    OblivionActorProjection::OblivionActorProjection(
        CreatureStats& target, NpcStats* npc, const OblivionActorProjectionInput& input)
        : mTarget(target)
        , mLife(input.mLife)
        , mParalyzed(input.mParalyzed)
        , mNpcTarget(npc)
        , mOwnsBounty(input.mOwnsBounty)
        , mOwnsReputation(input.mOwnsReputation)
        , mReputation(input.mReputation)
    {
        // This pre-existing UI/Lua API returns int. Its compatibility view
        // truncates through the reviewed native SSE conversion; raw float
        // buckets remain solely in the service and T4ST.
        if (mOwnsBounty && input.mBounty)
            mBounty = ESM4::convertActorBaseFloat(*input.mBounty, ESM4::ActorValueConversionMode::Sse);
        if (mLife && *mLife != ESM4::ActorLifePhase::Alive && *mLife != ESM4::ActorLifePhase::Dead
            && *mLife != ESM4::ActorLifePhase::EssentialUnconscious)
            throw std::invalid_argument("invalid native lifecycle projection");
        for (std::size_t i = 0; i < input.mAttributes.size(); ++i)
        {
            mAttributeTargets[i] = &target.mAttributes.at(ESM::Attribute::indexToRefId(i));
            mAttributes[i].setNativeProjection(input.mAttributes[i], input.mOwner, input.mProcess);
        }
        if (input.mAiSettings)
        {
            mAiSettings.emplace();
            for (std::size_t i = 0; i < mAiSettings->size(); ++i)
                (*mAiSettings)[i].setNativeProjection((*input.mAiSettings)[i], input.mOwner, input.mProcess);
        }
        for (std::size_t i = 0; i < input.mDynamic.size(); ++i)
            mDynamic[i].setNativeProjection(input.mDynamic[i][0], input.mDynamic[i][1], input.mDynamic[i][2]);
        if (npc)
        {
            const auto& ids = MWWorld::oblivionSkillIds();
            for (std::size_t i = 0; i < ids.size(); ++i)
            {
                mSkillTargets[i] = &npc->mSkills.at(ids[i]);
                mSkills[i].setNativeProjection(input.mSkills[i], input.mOwner, input.mProcess);
            }
        }
    }

    void OblivionActorProjection::replaceAttribute(AttributeValue& target, const AttributeValue& value) noexcept
    {
        target.mBase = value.mBase;
        target.mModifier = value.mModifier;
        target.mDamage = value.mDamage;
        target.mNativeCurrent = value.mNativeCurrent;
    }

    bool OblivionActorProjection::commit() noexcept
    {
        if (mCommitted)
            return false;
        for (std::size_t i = 0; i < mAttributes.size(); ++i)
            replaceAttribute(*mAttributeTargets[i], mAttributes[i]);
        for (std::size_t i = 0; i < mSkills.size(); ++i)
            if (mSkillTargets[i])
                replaceAttribute(*mSkillTargets[i], mSkills[i]);
        for (std::size_t i = 0; i < mDynamic.size(); ++i)
        {
            // Bypass the deliberately guarded public assignment only here,
            // after complete preparation. These scalar copies cannot throw.
            mTarget.mDynamic[i].mStatic = mDynamic[i].mStatic;
            mTarget.mDynamic[i].mCurrent = mDynamic[i].mCurrent;
            mTarget.mDynamic[i].mNativeModified = mDynamic[i].mNativeModified;
        }
        if (mAiSettings)
            for (std::size_t i = 0; i < mAiSettings->size(); ++i)
                mTarget.mAiSettings[i] = (*mAiSettings)[i];
        if (mParalyzed.has_value())
            mTarget.mNativeParalyzed = *mParalyzed;
        if (mLife)
        {
            const bool dead = *mLife == ESM4::ActorLifePhase::Dead;
            const bool essential = *mLife == ESM4::ActorLifePhase::EssentialUnconscious;
            if (mTarget.isDead() != dead)
                mTarget.mDeathAnimationFinished = false;
            if (dead || (mTarget.mNativeEssentialUnconscious && !essential))
            {
                mTarget.mKnockdown = false;
                mTarget.mKnockdownOneFrame = false;
                mTarget.mKnockdownOverOneFrame = false;
            }
            mTarget.mNativeDead = dead;
            mTarget.mDead = dead;
            mTarget.mNativeEssentialUnconscious = essential;
        }
        if (mOwnsBounty && mNpcTarget)
            mNpcTarget->mNativeBounty = mBounty;
        if (mOwnsReputation && mNpcTarget)
            mNpcTarget->mNativeReputation = mReputation;
        mCommitted = true;
        return true;
    }

    struct OblivionActorLifeAdoption::Impl
    {
        OblivionCombatService& mService;
        ESM::FormKey mActor;
        CreatureStats& mTarget;
        std::optional<bool> mNativeDead;
        bool mDead;
        bool mEssentialUnconscious;
        bool mDeathAnimationFinished;
        bool mKnockdown;
        bool mKnockdownOneFrame;
        bool mKnockdownOverOneFrame;
        bool mCommitted = false;

        Impl(OblivionCombatService& service, const ESM::FormKey& actor, CreatureStats& target)
            : mService(service)
            , mActor(actor)
            , mTarget(target)
            , mNativeDead(target.mNativeDead)
            , mDead(target.mDead)
            , mEssentialUnconscious(target.mNativeEssentialUnconscious)
            , mDeathAnimationFinished(target.mDeathAnimationFinished)
            , mKnockdown(target.mKnockdown)
            , mKnockdownOneFrame(target.mKnockdownOneFrame)
            , mKnockdownOverOneFrame(target.mKnockdownOverOneFrame)
        {
        }

        ~Impl()
        {
            if (mCommitted)
                return;
            // Native writers prepare all fallible work before publishing AVs.
            // Adoption changes only this life node and these projection flags.
            mService.mActorLife.erase(mActor);
            mTarget.mNativeDead = mNativeDead;
            mTarget.mDead = mDead;
            mTarget.mNativeEssentialUnconscious = mEssentialUnconscious;
            mTarget.mDeathAnimationFinished = mDeathAnimationFinished;
            mTarget.mKnockdown = mKnockdown;
            mTarget.mKnockdownOneFrame = mKnockdownOneFrame;
            mTarget.mKnockdownOverOneFrame = mKnockdownOverOneFrame;
        }
    };

    OblivionActorLifeAdoption::OblivionActorLifeAdoption() = default;
    OblivionActorLifeAdoption::OblivionActorLifeAdoption(std::unique_ptr<Impl> impl)
        : mImpl(std::move(impl))
    {
    }
    OblivionActorLifeAdoption::~OblivionActorLifeAdoption() = default;
    OblivionActorLifeAdoption::OblivionActorLifeAdoption(OblivionActorLifeAdoption&&) noexcept = default;
    OblivionActorLifeAdoption& OblivionActorLifeAdoption::operator=(OblivionActorLifeAdoption&&) noexcept = default;

    void OblivionActorLifeAdoption::commit() noexcept
    {
        if (mImpl)
            mImpl->mCommitted = true;
    }

    OblivionActorLifeAdoption OblivionCombatService::guardLifeAdoption(
        const MWWorld::Ptr& actor, MWWorld::Player* player)
    {
        if (player && actor != player->getPlayer())
            throw std::invalid_argument("native player lifecycle guard requires the player's own reference");
        const auto& values = player ? playerValues() : nonPlayerValues(actor);
        if (findActorLife(values.mActor))
            return {};
        // engage/restore require initialized lifecycle. Initial adoption cannot
        // legitimately cancel an existing engagement through a Dead marker.
        if (isInCombat(values.mActor))
            throw std::invalid_argument("uninitialized native lifecycle has combat opponents");
        return OblivionActorLifeAdoption(std::make_unique<OblivionActorLifeAdoption::Impl>(
            *this, values.mActor, actor.getClass().getCreatureStats(actor)));
    }

    bool OblivionCombatService::canSpendFatigue(const MWWorld::Ptr& actor)
    {
        return !actor.isEmpty() && (actor.getType() != ESM::REC_CREA4
            || actor.getRefData().getOblivionCanSpendFatigue());
    }

    void OblivionCombatService::clear()
    {
        mPreparedReleaseIdentity.mValue.reset();
        mPreparedRagdollIdentity.mValue.reset();
        mPreparedGetUpIdentity.mValue.reset();
        mGetUpLoadIdentity.mValue.reset();
        mActions = {};
        mCombatRngState = 1;
        beginScriptActorFrame();
        mTurnArrest = false;
        mCrimeContracts = {};
        mActionOwners.clear();
        mMeleeStates.clear();
        mAnimationClocks.clear();
        mPlayerBowTimer.reset();
        mBowStates.clear();
        mSpellCasts.clear();
        mActorKnockback.clear();
        mActorRagdolls.clear();
        mGetUpIdles.clear();
        mGetUpPlayback.clear();
        mActorValues.clear();
        mActorBases.clear();
        mActorLife.clear();
        mNextDeathEvent = 1;
        mPendingDeathEvents.clear();
        mDeathCounts.clear();
        mActorBreath.clear();
        mActorManagerTime = 0;
        mActorUpdateTimes.clear();
        mCombatOpponents.clear();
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
        if (!std::isfinite(time) || time > 100000.f)
            throw std::invalid_argument("invalid native actor manager time");
        const auto found = mActorUpdateTimes.find(actor);
        return ESM4::actorUpdateDuration(time, found == mActorUpdateTimes.end() ? -1.f : found->second);
    }

    bool OblivionCombatService::engage(const ESM::FormKey& actor, const ESM::FormKey& opponent)
    {
        if (actor == opponent)
            throw std::invalid_argument("native actor cannot engage itself");
        for (const auto* key : {&actor, &opponent})
        {
            const auto* life = findActorLife(*key);
            const auto* values = findActorValues(*key);
            if (!life || !values || life->mBase != values->mBase || life->mPhase == ESM4::ActorLifePhase::Dead)
                throw std::invalid_argument("native combat engagement requires initialized nonterminal actors");
        }
        if (isInCombatWith(actor, opponent))
            return false;
        auto prepared = mCombatOpponents;
        prepared[actor].insert(opponent);
        prepared[opponent].insert(actor);
        mCombatOpponents.swap(prepared);
        return true;
    }

    bool OblivionCombatService::stopCombat(const ESM::FormKey& actor) noexcept
    {
        for (const auto& [owner, melee] : mMeleeStates)
            if (melee.mAiIntent && (owner == actor || melee.mAiIntent->mTarget == actor))
                clearMeleeAiIntent(owner);
        const auto found = mCombatOpponents.find(actor);
        if (found == mCombatOpponents.end())
            return false;
        for (const auto& opponent : found->second)
        {
            const auto other = mCombatOpponents.find(opponent);
            other->second.erase(actor);
            if (other->second.empty())
                mCombatOpponents.erase(other);
        }
        mCombatOpponents.erase(found);
        return true;
    }

    bool OblivionCombatService::isInCombat(const ESM::FormKey& actor) const
    {
        return mCombatOpponents.contains(actor);
    }

    bool OblivionCombatService::isInCombatWith(const ESM::FormKey& actor, const ESM::FormKey& opponent) const
    {
        const auto found = mCombatOpponents.find(actor);
        return found != mCombatOpponents.end() && found->second.contains(opponent);
    }

    std::vector<ESM::FormKey> OblivionCombatService::combatOpponents(const ESM::FormKey& actor) const
    {
        const auto found = mCombatOpponents.find(actor);
        if (found == mCombatOpponents.end())
            return {};
        return {found->second.begin(), found->second.end()};
    }

    const ESM4::RuntimeMeleeState* OblivionCombatService::findMeleeState(const ESM::FormKey& actor) const
    {
        const auto found = mMeleeStates.find(actor);
        return found == mMeleeStates.end() ? nullptr : &found->second;
    }

    void OblivionCombatService::clearBowPlaybackAction(const ESM::FormKey& actor) noexcept
    {
        const auto bow = mBowStates.find(actor);
        const auto values = mActorValues.find(actor);
        if (bow != mBowStates.end() && values != mActorValues.end()
            && values->second.mProcess == ESM4::ActorValueProcess::Active
            && values->second.mProcessAction == bow->second.mAction)
            values->second.mProcessAction = -1;
    }

    bool OblivionCombatService::clearMeleeAiIntent(const ESM::FormKey& actor) noexcept
    {
        const auto found = mMeleeStates.find(actor);
        if (found == mMeleeStates.end() || !found->second.mAiIntent)
            return false;
        if (found->second.mStrike)
        {
            const auto id = found->second.mStrike->mActionId;
            mActions.consume(id);
            mActionOwners.erase(id);
            clearMeleePlaybackAction(actor);
            found->second.mStrike.reset();
        }
        found->second.mInput = {};
        found->second.mAiIntent.reset();
        return true;
    }

    bool OblivionCombatService::cancelMeleeReaction(std::uint64_t contact, const ESM::FormKey& actor) noexcept
    {
        const auto melee = mMeleeStates.find(actor);
        if (melee == mMeleeStates.end()) return false;
        const bool body = melee->second.mReaction && melee->second.mReaction->mContactId == contact;
        const bool first = melee->second.mFirstPerson && melee->second.mFirstPerson->mReaction
            && melee->second.mFirstPerson->mReaction->mContactId == contact;
        if (!body && !first) return false;
        const auto values = mActorValues.find(actor);
        if (body && values != mActorValues.end() && values->second.mProcess == ESM4::ActorValueProcess::Active
            && values->second.mProcessAction == melee->second.mReaction->processAction())
            values->second.mProcessAction = -1;
        if (body) melee->second.mReaction.reset();
        if (first) melee->second.mFirstPerson->mReaction.reset();
        if (body) melee->second.mInput = {};
        return true;
    }

    void OblivionCombatService::clearMeleePlaybackAction(const ESM::FormKey& actor) noexcept
    {
        const auto found = mActorValues.find(actor);
        const auto* melee = findMeleeState(actor);
        const bool counter = melee && melee->mStrike && melee->mStrike->mKind == ESM4::MeleeStrikeKind::Counter;
        if (found != mActorValues.end() && found->second.mProcess == ESM4::ActorValueProcess::Active
            && (found->second.mProcessAction == 2
                || found->second.mProcessAction == (counter ? 6 : 3)))
            found->second.mProcessAction = -1;
    }

    bool OblivionCombatService::cancelMeleeStrike(std::uint64_t id, const ESM::FormKey& actor)
    {
        const auto found = mMeleeStates.find(actor);
        const bool body = found != mMeleeStates.end() && found->second.mStrike
            && found->second.mStrike->mActionId == id;
        const bool first = found != mMeleeStates.end() && found->second.mFirstPerson
            && found->second.mFirstPerson->mStrike && found->second.mFirstPerson->mStrike->mActionId == id;
        if (!body && !first) return false;
        if (body)
        {
            if (isActionPending(id, actor)) consumeContactAction(id, actor);
            clearMeleePlaybackAction(actor);
            found->second.mStrike.reset();
        }
        if (first) found->second.mFirstPerson->mStrike.reset();
        clearMeleeInput(actor);
        return true;
    }

    void OblivionCombatService::clearMeleeInput(const ESM::FormKey& actor) noexcept
    {
        const auto found = mMeleeStates.find(actor);
        if (found != mMeleeStates.end())
            found->second.mInput = {};
    }

    void OblivionCombatService::consumeContactAction(std::uint64_t id, const ESM::FormKey& actor) noexcept
    {
        mActions.consume(id);
        mActionOwners.erase(id);
        const auto found = mMeleeStates.find(actor);
        if (found != mMeleeStates.end() && found->second.mFirstPerson && found->second.mFirstPerson->mStrike
            && found->second.mFirstPerson->mStrike->mActionId == id)
            found->second.mFirstPerson->mStrike->mContactCommitted = true;
        if (found != mMeleeStates.end() && found->second.mStrike && found->second.mStrike->mActionId == id)
        {
            found->second.mStrike->mContactCommitted = true;
            const auto values = mActorValues.find(actor);
            if (values != mActorValues.end() && values->second.mProcess == ESM4::ActorValueProcess::Active
                && values->second.mProcessAction == 2)
                values->second.mProcessAction = found->second.mStrike->processAction();
        }
    }

    std::uint64_t OblivionCombatService::allocateAction()
    {
        return mActions.allocate();
    }

    std::uint64_t OblivionCombatService::allocateAction(const ESM::FormKey& actor)
    {
        const auto* values = findActorValues(actor);
        const auto* life = findActorLife(actor);
        if (!values || !life || values->mBase != life->mBase || life->mPhase != ESM4::ActorLifePhase::Alive)
            throw std::invalid_argument("native physical intent requires initialized Alive actor authority");
        // Allocate the map node first. Ledger allocation itself changes nothing
        // if its set allocation or exhausted-identity check fails.
        decltype(mActionOwners) prepared;
        prepared.emplace(0, actor);
        auto node = prepared.extract(prepared.begin());
        const auto id = mActions.allocate();
        node.key() = id;
        mActionOwners.insert(std::move(node));
        return id;
    }

    bool OblivionCombatService::isActionPending(std::uint64_t id, const ESM::FormKey& actor) const
    {
        const auto found = mActionOwners.find(id);
        return found != mActionOwners.end() && found->second == actor && mActions.isPending(id);
    }

    bool OblivionCombatService::consumeAction(std::uint64_t id, const ESM::FormKey& actor)
    {
        if (!isActionPending(id, actor))
            return false;
        mActions.consume(id);
        mActionOwners.erase(id);
        const auto bow = mBowStates.find(actor);
        if (bow != mBowStates.end() && bow->second.mActionId == id)
        { clearBowPlaybackAction(actor); mBowStates.erase(bow); }
        const auto melee = mMeleeStates.find(actor);
        if (melee != mMeleeStates.end() && melee->second.mFirstPerson && melee->second.mFirstPerson->mStrike
            && melee->second.mFirstPerson->mStrike->mActionId == id)
            melee->second.mFirstPerson->mStrike.reset();
        if (melee != mMeleeStates.end() && melee->second.mStrike && melee->second.mStrike->mActionId == id)
        {
            clearMeleePlaybackAction(actor);
            melee->second.mStrike.reset();
        }
        return true;
    }

    std::size_t OblivionCombatService::cancelActorActions(const ESM::FormKey& actor) noexcept
    {
        // Incapacitation invalidates the selected target even if combat
        // membership is retained for essential recovery.
        for (const auto& [owner, melee] : mMeleeStates)
            if (owner != actor && melee.mAiIntent && melee.mAiIntent->mTarget == actor)
                clearMeleeAiIntent(owner);
        std::size_t count = 0;
        for (auto it = mActionOwners.begin(); it != mActionOwners.end();)
        {
            if (it->second != actor)
            {
                ++it;
                continue;
            }
            mActions.consume(it->first);
            it = mActionOwners.erase(it);
            ++count;
        }
        const auto melee = mMeleeStates.find(actor);
        if (melee != mMeleeStates.end() && melee->second.mStrike)
            clearMeleePlaybackAction(actor);
        if (melee != mMeleeStates.end() && melee->second.mReaction)
            cancelMeleeReaction(melee->second.mReaction->mContactId, actor);
        endBlockingDodge(actor);
        mMeleeStates.erase(actor);
        clearBowPlaybackAction(actor);
        mBowStates.erase(actor);
        mSpellCasts.erase(actor);
        return count;
    }

    bool OblivionCombatService::isActionPending(std::uint64_t id) const
    {
        return mActions.isPending(id);
    }

    bool OblivionCombatService::isActionConsumed(std::uint64_t id) const
    {
        return mActions.isConsumed(id);
    }

    bool OblivionCombatService::consumeAction(std::uint64_t id)
    {
        if (mActionOwners.contains(id))
            throw std::invalid_argument("native owned physical action requires its actor identity");
        return mActions.consume(id);
    }

    const ESM4::RuntimeActorValues& OblivionCombatService::nonPlayerValues(const MWWorld::Ptr& actor) const
    {
        if (actor.isEmpty())
            throw std::invalid_argument("native nonplayer actor-value lookup has no actor");
        const auto* values = findActorValues(actor.getCellRef().getFormKey());
        if (!values)
            throw std::invalid_argument("native nonplayer actor values have not been initialized");
        validateNonPlayerIdentity(actor, *values);
        return *values;
    }

    void OblivionCombatService::publishNonPlayerValues(const MWWorld::Ptr& actor, ESM4::RuntimeActorValues values)
    {
        values.validate();
        validateNonPlayerIdentity(actor, values);
        const auto* base = findActorBase(values.mBase);
        if (base && (base->mKind == ESM4::ActorBaseKind::Creature) != (actor.getType() == ESM::REC_CREA4))
            throw std::invalid_argument("native actor base override kind mismatch");
        applyActorBase(values, base);
        values.validate();
        PreparedNonPlayerView prepared(actor, values, base, findActorLife(values.mActor));
        const auto found = mActorValues.find(values.mActor);
        if (found == mActorValues.end())
        {
            // Allocation can fail, but no views have changed yet.
            const auto key = values.mActor;
            mActorValues.emplace(key, std::move(values));
        }
        else
        {
            static_assert(std::is_nothrow_swappable_v<ESM4::RuntimeActorValues>);
            std::swap(found->second, values);
        }
        prepared.commit();
    }

    void OblivionCombatService::initializeNonPlayerActor(const MWWorld::Ptr& actor,
        const MWWorld::ESMStore& store, std::optional<std::uint16_t> playerLevel,
        ESM4::ActorValueProcess process, std::optional<bool> legacyDead, bool activate,
        const ESM4::RuntimeReferenceState* reference)
    {
        if (actor.isEmpty() || (process != ESM4::ActorValueProcess::Low
            && process != ESM4::ActorValueProcess::Active))
            throw std::invalid_argument("invalid native nonplayer construction target/process");
        ESM::FormKey baseKey;
        if (actor.getType() == ESM::REC_NPC_4)
        {
            const auto* record = actor.get<ESM4::Npc>()->mBase;
            if (record)
                baseKey = record->mFormKey;
        }
        else if (actor.getType() == ESM::REC_CREA4)
        {
            const auto* record = actor.get<ESM4::Creature>()->mBase;
            if (record)
                baseKey = record->mFormKey;
        }
        else
            throw std::invalid_argument("native nonplayer construction requires an NPC or creature");
        if (baseKey.isNull())
            throw std::invalid_argument("native nonplayer construction has no stable base identity");
        const auto key = actor.getCellRef().getFormKey();
        const auto* oldValues = findActorValues(key);
        const bool resetPhysicalHit = activate && oldValues && oldValues->mProcess != process;
        const auto* base = findActorBase(baseKey);
        const auto* level = base && base->mLevel ? &*base->mLevel : nullptr;
        auto values = oldValues ? *oldValues : MWWorld::resolveOblivionInitialNonPlayerValues(
            store, key, baseKey, playerLevel, process, level, base && base->mClass ? &*base->mClass : nullptr);
        validateNonPlayerIdentity(actor, values);
        if (base && (base->mKind == ESM4::ActorBaseKind::Creature) != (actor.getType() == ESM::REC_CREA4))
            throw std::invalid_argument("native actor base override kind mismatch");
        applyActorBase(values, base);
        values.validate();
        if (oldValues && values != *oldValues)
            throw std::logic_error("native construction snapshot disagrees with shared base authority");
        const auto expectedSpellRandom = mCombatRngState;
        std::optional<std::uint32_t> selectedSpellRandom;
        if ((!oldValues || activate) && !values.mLeveledContactSpells && actor.getType() == ESM::REC_CREA4)
        {
            const auto sources = MWWorld::resolveOblivionCreatureContactSpellSources(store, baseKey);
            if (sources && !sources->empty() && !oldValues)
            {
                values.mLeveledContactSpells.emplace();
                std::array<std::int32_t, 6> skills;
                skills.fill(nonPlayerInteger(values, 19, base)); // Creature magic-group alias.
                auto cursor = expectedSpellRandom;
                for (const auto& source : *sources)
                {
                    std::array<std::uint16_t, 7> words;
                    auto preview = cursor;
                    for (auto& word : words)
                    {
                        const auto draw = ESM4::combatRandomDraw(preview);
                        preview = draw.mNextState; word = draw.mValue;
                    }
                    const auto selected = ESM4::selectSingleLevelledSpell(*source.mList, source.mSchool, skills, words);
                    for (unsigned draw = 0; draw < selected.mDraws; ++draw)
                        cursor = ESM4::combatRandomDraw(cursor).mNextState;
                    if (selected.mSpell && std::find(values.mLeveledContactSpells->begin(),
                            values.mLeveledContactSpells->end(), *selected.mSpell) == values.mLeveledContactSpells->end())
                        values.mLeveledContactSpells->push_back(*selected.mSpell);
                }
                selectedSpellRandom = cursor;
            }
        }
        if (activate)
        {
            if (values.mProcess != process)
            {
                values.mProcessKnockedState = process == ESM4::ActorValueProcess::Active
                    ? std::optional<std::int8_t>{0} : std::nullopt;
                values.mProcessAction = process == ESM4::ActorValueProcess::Active
                    ? std::optional<std::int16_t>{-1} : std::nullopt;
            }
            values.mProcess = process;
            values.validate();
        }

        const auto* oldLife = findActorLife(key);
        if (!oldLife && isInCombat(key))
            throw std::invalid_argument("native constructor cannot adopt an engaged actor without lifecycle");
        ESM4::RuntimeActorLife life;
        if (oldLife)
        {
            life = *oldLife;
            if (legacyDead && *legacyDead != (life.mPhase == ESM4::ActorLifePhase::Dead))
                throw std::invalid_argument("native lifecycle conflicts with legacy death marker");
        }
        else
        {
            life.mActor = key;
            life.mBase = values.mBase;
            const bool dead = legacyDead ? *legacyDead : actor.getClass().getCreatureStats(actor).isDead();
            life.mPhase = dead ? ESM4::ActorLifePhase::Dead : ESM4::ActorLifePhase::Alive;
        }
        life.validate();
        const bool creature = actor.getType() == ESM::REC_CREA4;
        // Older creature saves can have unknown passive ownership. NPC saves
        // from before direct carry ability support never installed these grants.
        if (creature && !oldValues)
            values.mPassiveAbilities.emplace();
        if ((!oldValues || activate) && (!creature || values.mPassiveAbilities)
            && values.mProcess == ESM4::ActorValueProcess::Active && life.mPhase == ESM4::ActorLifePhase::Alive)
        {
            const auto abilities = creature ? MWWorld::resolveOblivionCreaturePassiveAbilityInputs(store, baseKey)
                                            : MWWorld::resolveOblivionNpcCarryAbilityInputs(store, baseKey);
            if (abilities && !abilities->empty())
            {
                if (!values.mPassiveAbilities)
                    values.mPassiveAbilities.emplace();
                for (const auto& ability : *abilities)
                {
                    if (reference && reference->mCustomState.contains(MWWorld::oblivionRemovedSpellKey(ability.mSpell)))
                        continue;
                    if (std::any_of(values.mPassiveAbilities->begin(), values.mPassiveAbilities->end(),
                            [&](const auto& owned) { return owned.mSpell == ability.mSpell; }))
                        continue;
                    ESM4::RuntimePassiveAbility owned{ability.mSpell, {}};
                    for (const auto& effect : ability.mEffects)
                    {
                        const auto av = static_cast<std::uint8_t>(effect.mValues.mActorValue);
                        float magnitude = effect.mFlags & 4 ? -effect.mValues.mMagnitude : effect.mValues.mMagnitude;
                        std::optional<float> current;
                        if (ESM4::valueModifierRequiresCurrent(av, effect.mCode, magnitude))
                        {
                            current = ESM4::composeActorValue(values.mValues[av], values.mOwner, values.mProcess);
                            if (effect.mCode == ESM::fourCC("FTHR"))
                            {
                                // Feather samples carried weight when applied. Later
                                // inventory changes retain the clamped magnitude.
                                const auto weight = oblivionInventoryWeight(*MWBase::Environment::get().getWorld(), actor);
                                current = std::max(0.f, weight + *current);
                            }
                        }
                        magnitude = ESM4::clampValueModifierDelta(av, effect.mCode, magnitude, current);
                        // Original VMOD6A84D0 routes nonplayer Ability4 to
                        // virtual294 (Maximum), not the Player base writer.
                        values.mValues[av] = ESM4::changeActorValueModifier(values.mValues[av], values.mOwner,
                            av, ESM4::ActorValueModifier::Maximum, magnitude);
                        owned.mEffects.push_back({effect.mEffectIndex, effect.mCode, av, magnitude,
                            effect.mValues.mMagnitude});
                    }
                    owned.validate();
                    values.mPassiveAbilities->push_back(std::move(owned));
                }
                values.validate();
            }
        }
        std::map<ESM::FormKey, ESM4::RuntimeActorValues> preparedValues;
        std::map<ESM::FormKey, ESM4::RuntimeActorLife> preparedLife;
        if (!oldValues)
            preparedValues.emplace(key, values);
        if (!oldLife)
            preparedLife.emplace(key, life);
        PreparedNonPlayerView view(actor, values, base, &life);
        if (selectedSpellRandom && mCombatRngState != expectedSpellRandom)
            throw std::invalid_argument("native spellbook construction lost its random source");
        // All allocations and projection checks precede insertion of prepared
        // map nodes. No callbacks or fallible stat setters occur during commit.
        if (!oldValues)
            mActorValues.insert(preparedValues.extract(preparedValues.begin()));
        else if (activate)
        {
            static_assert(std::is_nothrow_swappable_v<ESM4::RuntimeActorValues>);
            std::swap(mActorValues.find(key)->second, values);
        }
        if (!oldLife)
            mActorLife.insert(preparedLife.extract(preparedLife.begin()));
        if (selectedSpellRandom) mCombatRngState = *selectedSpellRandom;
        if (resetPhysicalHit)
            if (const auto graph = mGetUpPlayback.find(key); graph != mGetUpPlayback.end())
                graph->second.mPhysicalHit.reset();
        view.commit();
        if (level)
            actor.getClass().getCreatureStats(actor).setLevel(
                ESM4::resolveActorLevel(MWWorld::oblivionActorLevelConfig({}, level), playerLevel));
    }

    const ESM4::RuntimeActorBaseOverride* OblivionCombatService::findActorBase(const ESM::FormKey& base) const
    {
        const auto found = mActorBases.find(base);
        return found == mActorBases.end() ? nullptr : &found->second;
    }

    MWWorld::OblivionCombatPolicy OblivionCombatService::resolveCombatPolicy(
        const MWWorld::ESMStore& store, const ESM::FormKey& base, const ESM::FormKey& actor) const
    {
        const auto* saved = findActorBase(base);
        auto style = saved ? saved->mCombatStyle : std::nullopt;
        if (actor.isDynamic())
            if (const auto* world = dynamic_cast<const MWWorld::World*>(MWBase::Environment::get().getWorldOrNull()))
                if (const auto copied = world->getOblivionCopiedActorCombatStyle(actor))
                    style = copied;
        return MWWorld::resolveOblivionCombatPolicy(store, base, MWWorld::buildOblivionCombatDefaults(store), style);
    }

    void OblivionCombatService::setBaseCombatStyle(const ESM::FormKey& base, ESM4::ActorBaseKind kind,
        const ESM::FormKey& style, const MWWorld::ESMStore& store)
    {
        const auto* saved = findActorBase(base);
        auto candidate = saved ? *saved : ESM4::RuntimeActorBaseOverride{base, kind, {}};
        if (candidate.mKind != kind)
            throw std::invalid_argument("native combat style base kind mismatch");
        if (candidate.mCombatStyle == style)
            return;
        candidate.mCombatStyle = style;
        candidate.validate();
        const auto policy = MWWorld::resolveOblivionCombatPolicy(
            store, base, MWWorld::buildOblivionCombatDefaults(store), candidate.mCombatStyle);
        mActorBases.insert_or_assign(base, std::move(candidate));
        for (const auto& [actor, values] : mActorValues)
        {
            if (values.mBase != base)
                continue;
            const auto* melee = findMeleeState(actor);
            if (melee && melee->mAiIntent
                && melee->mAiIntent->mStyle != (actor.isDynamic() ? resolveCombatPolicy(store, base, actor).mStyle : policy.mStyle))
                clearMeleeAiIntent(actor);
        }
    }

    std::optional<bool> OblivionCombatService::getBaseEssential(const ESM::FormKey& base) const
    {
        const auto* saved = findActorBase(base);
        return saved ? saved->mEssential : std::nullopt;
    }

    const std::vector<ESM4::RuntimeActorFaction>* OblivionCombatService::getBaseFactions(const ESM::FormKey& base) const
    {
        const auto* saved = findActorBase(base);
        return saved && saved->mFactions ? &*saved->mFactions : nullptr;
    }

    void OblivionCombatService::setBaseEssential(const ESM::FormKey& base, ESM4::ActorBaseKind kind, bool essential)
    {
        auto candidate = findActorBase(base) ? *findActorBase(base) : ESM4::RuntimeActorBaseOverride{base, kind, {}};
        if (candidate.mKind != kind)
            throw std::invalid_argument("native essential base kind mismatch");
        candidate.mEssential = essential;
        candidate.validate();
        mActorBases.insert_or_assign(base, std::move(candidate));
    }

    void OblivionCombatService::setActorFullName(const ESM::FormKey& base, ESM4::ActorBaseKind kind, std::string name)
    {
        auto candidate = findActorBase(base) ? *findActorBase(base) : ESM4::RuntimeActorBaseOverride{base, kind, {}};
        if (candidate.mKind != kind)
            throw std::invalid_argument("native actor name base kind mismatch");
        candidate.mFullName = std::move(name);
        candidate.validate();
        mActorBases.insert_or_assign(base, std::move(candidate));
    }

    void OblivionCombatService::setActorLevel(const ESM::FormKey& base, ESM4::ActorBaseKind kind,
        ESM4::RuntimeActorLevel level, const MWWorld::ESMStore& store, std::uint16_t playerLevel,
        std::span<const MWWorld::Ptr> residents)
    {
        auto replacement = findActorBase(base) ? *findActorBase(base) : ESM4::RuntimeActorBaseOverride{base, kind, {}};
        if (replacement.mKind != kind)
            throw std::invalid_argument("native actor level base kind mismatch");
        replacement.mLevel = level;
        replaceActorBaseStats(std::move(replacement), store, playerLevel, residents);
    }

    void OblivionCombatService::setActorClass(const ESM::FormKey& base, const ESM::FormKey& actorClass,
        const MWWorld::ESMStore& store, std::uint16_t playerLevel, std::span<const MWWorld::Ptr> residents)
    {
        const auto* npc = store.search<ESM4::Npc>(base);
        const auto* cls = store.search<ESM4::Class>(actorClass);
        if (!npc || !npc->mIsTES4 || (npc->mFlags & ESM4::Rec_Deleted)
            || !cls || (cls->mFlags & ESM4::Rec_Deleted))
            throw std::invalid_argument("native class change requires a winning NPC and class");
        const auto* saved = findActorBase(base);
        if (saved && saved->mClass == actorClass)
            return;
        auto replacement = saved ? *saved : ESM4::RuntimeActorBaseOverride{base, ESM4::ActorBaseKind::Npc, {}};
        replacement.mClass = actorClass;
        replaceActorBaseStats(std::move(replacement), store, playerLevel, residents);
    }

    void OblivionCombatService::replaceActorBaseStats(ESM4::RuntimeActorBaseOverride replacement,
        const MWWorld::ESMStore& store, std::uint16_t playerLevel, std::span<const MWWorld::Ptr> residents)
    {
        replacement.validate();
        const auto base = replacement.mBase;
        const auto calculated = MWWorld::resolveOblivionActorBaseStats(store, base, playerLevel,
            replacement.mLevel ? &*replacement.mLevel : nullptr, replacement.mClass ? &*replacement.mClass : nullptr);
        std::map<ESM::FormKey, ESM4::RuntimeActorValues> changes;
        for (const auto& [key, old] : mActorValues)
        {
            if (old.mBase != base || old.mOwner != ESM4::ActorValueOwner::NonPlayer)
                continue;
            auto& values = changes.emplace(key, old).first->second;
            for (std::size_t i = 0; i < calculated.mAttributes.size(); ++i)
                values.mValues[i].mBase = calculated.mAttributes[i];
            for (std::size_t i = 0; i < calculated.mSkills.size(); ++i)
                values.mValues[12 + i].mBase = calculated.mSkills[i];
            values.mNonPlayerFormHealth = std::bit_cast<std::int32_t>(calculated.mHealth);
            values.mValues[8].mBase = static_cast<float>(*values.mNonPlayerFormHealth);
            values.mValues[9].mBase = calculated.mMagicka;
            values.mValues[10].mBase = calculated.mFatigue;
            applyActorBase(values, &replacement);
            values.validate();
        }
        std::list<PreparedNonPlayerView> views;
        std::vector<MWMechanics::CreatureStats*> levelTargets;
        for (const auto& ptr : residents)
            if (const auto it = changes.find(ptr.getCellRef().getFormKey()); it != changes.end())
            {
                views.emplace_back(ptr, it->second, &replacement, findActorLife(it->first));
                levelTargets.push_back(&ptr.getClass().getCreatureStats(ptr));
            }
        mActorBases.insert_or_assign(base, std::move(replacement));
        for (auto& [key, values] : changes)
            std::swap(mActorValues.at(key), values);
        for (auto& view : views)
            view.commit();
        for (auto* stats : levelTargets)
            stats->setLevel(calculated.mLevel);
    }

    void OblivionCombatService::setBaseFactions(const ESM::FormKey& base, ESM4::ActorBaseKind kind,
        std::vector<ESM4::RuntimeActorFaction> factions)
    {
        auto candidate = findActorBase(base) ? *findActorBase(base) : ESM4::RuntimeActorBaseOverride{base, kind, {}};
        if (candidate.mKind != kind)
            throw std::invalid_argument("native faction base kind mismatch");
        candidate.mFactions = std::move(factions);
        candidate.validate();
        mActorBases.insert_or_assign(base, std::move(candidate));
    }

    void OblivionCombatService::setNonPlayerBaseValue(const MWWorld::Ptr& actor, std::uint8_t value,
        std::int32_t requested, std::span<const MWWorld::Ptr> residents)
    {
        validateNonPlayerQuery(value);
        const auto& target = nonPlayerValues(actor);
        const auto kind = actor.getType() == ESM::REC_CREA4 ? ESM4::ActorBaseKind::Creature : ESM4::ActorBaseKind::Npc;
        if (!ESM4::prepareActorBaseValueSet(kind, value, requested))
            return;
        if (std::none_of(residents.begin(), residents.end(), [&](const auto& ptr) { return ptr == actor; }))
            throw std::invalid_argument("native shared-base transaction omits its target");
        setNonPlayerBaseValue(target, kind, value, requested, residents);
    }

    void OblivionCombatService::setNonPlayerBaseValue(const ESM4::RuntimeActorValues& target,
        ESM4::ActorBaseKind kind, std::uint8_t value, std::int32_t requested,
        std::span<const MWWorld::Ptr> residents)
    {
        const auto entry = ESM4::prepareActorBaseValueSet(kind, value, requested);
        if (!entry)
            return;
        if (target.mActor.isDynamic())
            if (const auto* world = dynamic_cast<const MWWorld::World*>(MWBase::Environment::get().getWorldOrNull());
                world && world->getOblivionActorCopyIdentity(target.mActor))
            {
                auto updated = target;
                ESM4::RuntimeActorBaseOverride local;
                local.mBase = target.mBase;
                local.mKind = kind;
                local.mValues.push_back(*entry);
                applyActorBase(updated, &local);
                updated.validate();
                const auto resident = std::ranges::find_if(residents, [&](const auto& ptr) {
                    return !ptr.isEmpty() && ptr.getCellRef().getFormKey() == target.mActor;
                });
                if (resident != residents.end())
                    publishNonPlayerValues(*resident, std::move(updated));
                else
                    mActorValues.at(target.mActor) = std::move(updated);
                return;
            }
        auto bases = mActorBases;
        auto [baseIt, inserted] = bases.try_emplace(target.mBase,
            ESM4::RuntimeActorBaseOverride{target.mBase, kind, {}});
        auto& base = baseIt->second;
        if (base.mKind != kind)
            throw std::invalid_argument("native actor base override kind mismatch");
        setActorBaseEntry(base, *entry);
        auto actors = mActorValues;
        for (auto& [key, values] : actors)
            if (values.mBase == target.mBase)
            {
                if (values.mOwner != ESM4::ActorValueOwner::NonPlayer)
                    throw std::invalid_argument("native shared base has mixed player ownership");
                applyActorBase(values, &base);
                values.validate();
                // Validate complete output even for an unloaded reference.
                actorProjection(values, &base);
            }
        std::set<ESM::FormKey> identities;
        std::list<PreparedNonPlayerView> prepared;
        for (const auto& ptr : residents)
        {
            const auto& old = nonPlayerValues(ptr);
            if (old.mBase != target.mBase || !identities.insert(old.mActor).second
                || (ptr.getType() == ESM::REC_CREA4) != (kind == ESM4::ActorBaseKind::Creature))
                throw std::invalid_argument("invalid or duplicate native shared-base resident");
            prepared.emplace_back(ptr, actors.at(old.mActor), &base, findActorLife(old.mActor));
        }
        mActorBases.swap(bases);
        mActorValues.swap(actors);
        for (auto& view : prepared)
            view.commit();
    }

    void OblivionCombatService::preparePlayerCharacterBase(ESM4::RuntimeActorValues& candidate,
        const ESM4::ActorCharacterBaseStats& stats, const ESM4::PlayerDynamicBaseSettings& settings)
    {
        auto [baseIt, inserted] = mActorBases.try_emplace(candidate.mBase,
            ESM4::RuntimeActorBaseOverride{candidate.mBase, ESM4::ActorBaseKind::Npc, {}});
        if (baseIt->second.mKind != ESM4::ActorBaseKind::Npc)
            throw std::invalid_argument("native Player character base override kind mismatch");
        const auto write = [&](std::uint8_t av, std::uint8_t value) {
            setActorBaseEntry(baseIt->second, *ESM4::prepareActorBaseValueSet(ESM4::ActorBaseKind::Npc, av, value));
        };
        for (std::size_t i = 0; i < stats.mAttributes.size(); ++i)
            write(i, stats.mAttributes[i]);
        for (std::size_t i = 0; i < stats.mSkills.size(); ++i)
            write(12 + i, stats.mSkills[i]);
        applyActorBase(candidate, &baseIt->second);
        preparePlayerValues(candidate, settings);
    }

    void OblivionCombatService::publishPlayerCharacterBase(MWWorld::Player& player,
        const ESM4::ActorCharacterBaseStats& stats, const ESM4::PlayerDynamicBaseSettings& settings)
    {
        auto candidate = playerValues();
        auto prepared = *this;
        prepared.preparePlayerCharacterBase(candidate, stats, settings);
        commitPreparedPlayer(player, prepared, std::move(candidate), settings);
    }

    void OblivionCombatService::setPlayerBaseValue(MWWorld::Player& player, std::uint8_t value,
        std::int32_t requested, const ESM4::PlayerDynamicBaseSettings& settings)
    {
        validatePlayerQuery(value);
        const auto entry = ESM4::prepareActorBaseValueSet(ESM4::ActorBaseKind::Npc, value, requested);
        if (entry)
            setPlayerBaseValues(player, { &*entry, 1 }, settings);
    }

    void OblivionCombatService::setPlayerBaseValues(MWWorld::Player& player,
        std::span<const ESM4::ActorBaseValueSet> changes, const ESM4::PlayerDynamicBaseSettings& settings)
    {
        if (changes.empty())
            return;
        auto candidate = playerValues();
        auto bases = mActorBases;
        auto [baseIt, inserted] = bases.try_emplace(candidate.mBase,
            ESM4::RuntimeActorBaseOverride{candidate.mBase, ESM4::ActorBaseKind::Npc, {}});
        if (baseIt->second.mKind != ESM4::ActorBaseKind::Npc)
            throw std::invalid_argument("native player base override kind mismatch");
        for (const auto& entry : changes)
            setActorBaseEntry(baseIt->second, entry);
        applyActorBase(candidate, &baseIt->second);
        // Publish on an isolated candidate authority so all preparation can
        // fail before the live base map, actor map or shared views change.
        OblivionCombatService prepared;
        prepared.mActorValues = mActorValues;
        prepared.mActorBases = std::move(bases);
        prepared.mActorLife = mActorLife;
        prepared.mPlayerApparelModifiers = mPlayerApparelModifiers;
        prepared.publishPlayerValues(player, std::move(candidate), settings);
        mActorValues.swap(prepared.mActorValues);
        mActorBases.swap(prepared.mActorBases);
    }

    void OblivionCombatService::changeNonPlayerValue(const MWWorld::Ptr& actor, std::uint8_t value,
        ESM4::ActorValueModifier modifier, float delta)
    {
        validateNonPlayerQuery(value);
        auto candidate = nonPlayerValues(actor);
        value = nonPlayerValueIndex(actor.getType() == ESM::REC_CREA4, value);
        // LowProcess +278 is a no-op in the original engine. Keep any
        // retained Maximum values intact rather than creating a latent write
        // that appears when the actor later enters an active process tier.
        if (modifier == ESM4::ActorValueModifier::Maximum && candidate.mProcess == ESM4::ActorValueProcess::Low)
        {
            if (!std::isfinite(delta))
                throw std::invalid_argument("native modifier delta must be finite");
            return;
        }
        candidate.mValues[value] = ESM4::changeActorValueModifier(
            candidate.mValues[value], candidate.mOwner, value, modifier, delta);
        publishNonPlayerValues(actor, std::move(candidate));
    }

    void OblivionCombatService::requestNonPlayerStatModifier(const MWWorld::Ptr& actor, std::uint8_t value,
        ESM4::ActorValueModifier modifier, float requested)
    {
        const auto& values = nonPlayerValues(actor);
        // Lua exposes skills only on NPCs. Do not turn one creature group
        // request into a different visible skill through runtime aliases.
        if (value >= 12 && value <= 32 && actor.getType() != ESM::REC_NPC_4)
            throw std::invalid_argument("native Lua skill modifier requires an NPC");
        changeNonPlayerValue(actor, value, modifier, statModifierDelta(values, value, modifier, requested));
    }

    void OblivionCombatService::requestPlayerStatModifier(MWWorld::Player& player, std::uint8_t value,
        ESM4::ActorValueModifier modifier, float requested, const ESM4::PlayerDynamicBaseSettings& settings)
    {
        changePlayerValue(player, value, modifier, statModifierDelta(playerValues(), value, modifier, requested), settings);
    }

    bool OblivionCombatService::changeNonPlayerHealth(const MWWorld::Ptr& actor, float delta,
        const ESM::FormKey& source, bool essential, const ESM4::EssentialRecoverySettings& settings)
    {
        auto candidate = nonPlayerValues(actor);
        candidate.mValues[8] = ESM4::changeActorValueModifier(
            candidate.mValues[8], candidate.mOwner, 8, ESM4::ActorValueModifier::Damage, delta);
        if (delta < 0.f)
            publishHealthChange(actor, std::move(candidate), essential, settings, false, source);
        else
            publishNonPlayerValues(actor, std::move(candidate));
        return true;
    }

    bool OblivionCombatService::changePlayerHealth(MWWorld::Player& player, float delta,
        const ESM::FormKey& source, bool essential, const ESM4::EssentialRecoverySettings& settings,
        const ESM4::PlayerDynamicBaseSettings& baseSettings, bool godMode)
    {
        auto candidate = playerValues();
        if (!std::isfinite(delta))
            throw std::invalid_argument("native Health delta must be finite");
        if (godMode && delta < 0.f)
            return false;
        candidate.mValues[8] = ESM4::changeActorValueModifier(
            candidate.mValues[8], candidate.mOwner, 8, ESM4::ActorValueModifier::Damage, delta);
        if (delta < 0.f)
        {
            preparePlayerValues(candidate, baseSettings);
            publishHealthChange(player.getPlayer(), std::move(candidate), essential, settings, godMode, source);
        }
        else
            publishPlayerValues(player, std::move(candidate), baseSettings);
        return true;
    }

    bool OblivionCombatService::applyTrapImpact(const MWWorld::Ptr& actor, MWWorld::Player* player,
        float damage, const std::array<float, 3>& incomingVelocity, float pushback, bool essential,
        const ESM4::EssentialRecoverySettings& recovery,
        const ESM4::PlayerDynamicBaseSettings& playerBase, bool godMode)
    {
        if (!std::isfinite(damage) || damage < 0 || !std::isfinite(pushback)
            || std::any_of(incomingVelocity.begin(), incomingVelocity.end(), [](float v) { return !std::isfinite(v); })
            || (player && player->getPlayer() != actor))
            throw std::invalid_argument("invalid environmental trap impact");
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto* life = findActorLife(key);
        if (!life) throw std::invalid_argument("trap impact requires actor lifecycle ownership");
        if (damage == 0 || life->mPhase == ESM4::ActorLifePhase::Dead || (player && godMode)) return false;
        decltype(mActorKnockback) prepared;
        if (pushback > 0)
        {
            const auto previous = actorKnockback(key).value_or(ESM4::TimedKnockbackState{});
            // Original noncontinuous controller branch caps force at1000 and
            // passes duration0.5 to8907A0, the shared timed knockback setter.
            const auto vector = ESM4::nativeKnockbackVector(incomingVelocity, std::min(pushback, 1000.f));
            const auto pulse = ESM4::replaceNativeKnockback(previous, vector, .5f);
            if (pulse != ESM4::TimedKnockbackState{}) prepared.emplace(key, pulse);
        }
        const bool changed = player
            ? changePlayerHealth(*player, -damage, {}, essential, recovery, playerBase, godMode)
            : changeNonPlayerHealth(actor, -damage, {}, essential, recovery);
        if (changed && !prepared.empty())
        {
            const auto found = mActorKnockback.find(key);
            if (found == mActorKnockback.end()) mActorKnockback.insert(prepared.extract(prepared.begin()));
            else found->second = prepared.begin()->second;
        }
        return changed;
    }

    std::optional<OblivionBreathUpdateResult> OblivionCombatService::prepareBreathUpdate(
        const ESM4::RuntimeActorValues& values, float duration, bool needsAir, float potionWaterBreathing,
        const ESM4::SwimBreathSettings& settings) const
    {
        if (!std::isfinite(duration) || duration < 0.f)
            throw std::invalid_argument("invalid native breath frame duration");
        ESM4::validateSwimBreathSettings(settings);
        const auto* life = findActorLife(values.mActor);
        if (!life)
            throw std::invalid_argument("native breath update requires initialized lifecycle");
        if (life->mPhase == ESM4::ActorLifePhase::Dead)
            return std::nullopt;
        const auto integer = [&](std::uint8_t value) {
            return values.mOwner == ESM4::ActorValueOwner::Player
                ? ESM4::composeIntegerActorValue(ESM4::combatBaseValue(values.mValues[value].mBase),
                    values.mValues[value].mModifiers, values.mOwner, values.mProcess)
                : nonPlayerInteger(values, value, findActorBase(values.mBase));
        };
        const float maximum = ESM4::swimBreathMaximum(integer(5), settings);
        if (!needsAir)
            return OblivionBreathUpdateResult{maximum, maximum, 0.f, false};
        // Original HighProcess construction/reset stores 20 at process+238.
        // Older native saves have no timer until this process is first adopted.
        const bool waterBreathing = static_cast<float>(integer(55)) + potionWaterBreathing != 0.f;
        const auto update = ESM4::updateSwimBreath(
            findActorBreath(values.mActor).value_or(20.f), maximum, duration, waterBreathing);
        const float damage = update.mDrowning
            ? ESM4::drowningDamage(ESM4::combatBaseValue(values.mValues[8].mBase), duration, settings) : 0.f;
        return OblivionBreathUpdateResult{update.mRemaining, maximum, damage, update.mDrowning};
    }

    void OblivionCombatService::publishBreathUpdate(const MWWorld::Ptr& actor, MWWorld::Player* player,
        const ESM::FormKey& key, const OblivionBreathUpdateResult& update, bool essential,
        const ESM4::EssentialRecoverySettings& recovery, const ESM4::PlayerDynamicBaseSettings& playerBase)
    {
        const auto found = mActorBreath.find(key);
        std::map<ESM::FormKey, float> prepared;
        if (found == mActorBreath.end())
        {
            // Allocate only on adoption, before the fallible Health transition.
            prepared = mActorBreath;
            prepared.emplace(key, update.mRemaining);
        }
        if (update.mDamage > 0.f)
        {
            if (player)
                changePlayerHealth(*player, -update.mDamage, {}, essential, recovery, playerBase);
            else
                changeNonPlayerHealth(actor, -update.mDamage, {}, essential, recovery);
        }
        // No callbacks occur inside the Health transaction. Existing timer writes
        // and prepared-map swaps cannot fail after its publication.
        if (found != mActorBreath.end())
            found->second = update.mRemaining;
        else
            mActorBreath.swap(prepared);
    }

    std::optional<OblivionBreathUpdateResult> OblivionCombatService::updateNonPlayerBreath(
        const MWWorld::Ptr& actor, float duration, bool needsAir, bool essential,
        const ESM4::SwimBreathSettings& settings, const ESM4::EssentialRecoverySettings& recovery)
    {
        const auto& values = nonPlayerValues(actor);
        const auto update = prepareBreathUpdate(values, duration, needsAir, 0.f, settings);
        if (update)
            publishBreathUpdate(actor, nullptr, values.mActor, *update, essential, recovery, {});
        return update;
    }

    std::optional<OblivionBreathUpdateResult> OblivionCombatService::updatePlayerBreath(
        MWWorld::Player& player, float duration, bool needsAir, bool essential,
        const ESM4::SwimBreathSettings& settings, const ESM4::EssentialRecoverySettings& recovery,
        const ESM4::PlayerDynamicBaseSettings& playerBase, bool godMode)
    {
        const auto& values = playerValues();
        const auto update = prepareBreathUpdate(values, duration, needsAir && !godMode,
            MWWorld::oblivionPotionWaterBreathing(player.getPlayer()), settings);
        if (update)
            publishBreathUpdate(player.getPlayer(), &player, values.mActor, *update, essential, recovery, playerBase);
        return update;
    }

    bool OblivionCombatService::requestNonPlayerResourceCurrent(const MWWorld::Ptr& actor,
        std::uint8_t value, float requested, const ESM4::ActorValueCommandPolicy& policy,
        bool essential, const ESM4::EssentialRecoverySettings& recovery)
    {
        if (value < 8 || value > 10 || !std::isfinite(requested))
            throw std::invalid_argument("native resource request requires a finite Health/Magicka/Fatigue value");
        const auto& values = nonPlayerValues(actor);
        const float scale = value == 9
            ? ESM4::actorMagickaScale(ESM4::composeActorValue(values.mValues[40], values.mOwner, values.mProcess)) : 1.f;
        const float delta = static_cast<float>((double(requested) - getNonPlayerValue(actor, value)) / scale);
        if (!std::isfinite(delta))
            throw std::invalid_argument("native resource request delta overflow");
        if (value == 10 && delta < 0.f && !policy.mCanSpendFatigue)
            return false;
        if (value == 8)
            return changeNonPlayerHealth(actor, delta, {}, essential, recovery);
        changeNonPlayerValue(actor, value, ESM4::ActorValueModifier::Damage, delta);
        return true;
    }

    bool OblivionCombatService::requestPlayerResourceCurrent(MWWorld::Player& player,
        std::uint8_t value, float requested, bool godMode, bool essential,
        const ESM4::EssentialRecoverySettings& recovery, const ESM4::PlayerDynamicBaseSettings& settings)
    {
        if (value < 8 || value > 10 || !std::isfinite(requested))
            throw std::invalid_argument("native resource request requires a finite Health/Magicka/Fatigue value");
        auto values = playerValues();
        preparePlayerValues(values, settings);
        const float current = ESM4::composeActorValue(values.mValues[value], values.mOwner, values.mProcess);
        const float delta = static_cast<float>(double(requested) - current);
        if (!std::isfinite(delta))
            throw std::invalid_argument("native resource request delta overflow");
        if (godMode && delta < 0.f)
            return false;
        if (value == 8)
            return changePlayerHealth(player, delta, {}, essential, recovery, settings, godMode);
        changePlayerValue(player, value, ESM4::ActorValueModifier::Damage, delta, settings);
        return true;
    }

    OblivionActorValueCommandResult OblivionCombatService::executeNonPlayerValueCommand(
        const MWWorld::Ptr& actor, std::uint8_t value, ESM4::ActorValueCommand command,
        ESM4::ActorValueCommandSource source, std::int32_t requested,
        const ESM4::ActorValueCommandPolicy& policy, std::span<const MWWorld::Ptr> residents,
        bool essential, const ESM4::EssentialRecoverySettings& recoverySettings)
    {
        validateNonPlayerQuery(value);
        nonPlayerValues(actor);
        if (source != ESM4::ActorValueCommandSource::Script && source != ESM4::ActorValueCommandSource::Console)
            throw std::invalid_argument("invalid native actor-value command source");
        if (command == ESM4::ActorValueCommand::Set)
        {
            setNonPlayerBaseValue(actor, value, requested, residents);
            return {true, std::nullopt};
        }
        const auto change = ESM4::prepareActorValueModifierCommand(ESM4::ActorValueOwner::NonPlayer,
            value, command, source, requested,
            command == ESM4::ActorValueCommand::Force ? getNonPlayerValue(actor, value) : 0.f, policy);
        if (!change)
            return {false, std::nullopt};
        if (change->mHealthReaction)
        {
            auto candidate = nonPlayerValues(actor);
            candidate.mValues[8] = ESM4::changeActorValueModifier(
                candidate.mValues[8], candidate.mOwner, 8, change->mModifier, change->mDelta);
            publishHealthChange(actor, std::move(candidate), essential, recoverySettings, false);
        }
        else
            changeNonPlayerValue(actor, value, change->mModifier, change->mDelta);
        return {true, change->mHealthReaction ? std::optional(change->mDelta) : std::nullopt};
    }

    OblivionActorValueCommandResult OblivionCombatService::executeUnloadedValueCommand(
        const ESM::FormKey& actor, const MWWorld::ESMStore& store, std::uint8_t value,
        ESM4::ActorValueCommand command, ESM4::ActorValueCommandSource source,
        std::int32_t requested, const ESM4::ActorValueCommandPolicy& policy,
        std::span<const MWWorld::Ptr> residents, bool essential,
        const ESM4::EssentialRecoverySettings& recoverySettings)
    {
        validateNonPlayerQuery(value);
        auto candidate = nonPlayerValues(actor);
        const bool creature = nonPlayerContentIsCreature(candidate, store);
        if (source != ESM4::ActorValueCommandSource::Script && source != ESM4::ActorValueCommandSource::Console)
            throw std::invalid_argument("invalid native actor-value command source");
        for (const auto& ptr : residents)
            if (!ptr.isEmpty() && ptr.getCellRef().getFormKey() == actor)
                throw std::invalid_argument("unloaded native command target has a resident projection");
        if (command == ESM4::ActorValueCommand::Set)
        {
            setNonPlayerBaseValue(candidate, creature ? ESM4::ActorBaseKind::Creature : ESM4::ActorBaseKind::Npc,
                value, requested, residents);
            return {true, std::nullopt};
        }
        if (!residents.empty())
            throw std::invalid_argument("unloaded modifier command does not affect resident siblings");
        const auto change = ESM4::prepareActorValueModifierCommand(ESM4::ActorValueOwner::NonPlayer,
            value, command, source, requested,
            command == ESM4::ActorValueCommand::Force ? getNonPlayerValue(actor, value, store) : 0.f, policy);
        if (!change)
            return {false, std::nullopt};
        value = nonPlayerValueIndex(creature, value);
        candidate.mValues[value] = ESM4::changeActorValueModifier(
            candidate.mValues[value], candidate.mOwner, value, change->mModifier, change->mDelta);
        if (change->mHealthReaction)
            publishHealthChange({}, std::move(candidate), essential, recoverySettings, false);
        else
        {
            candidate.validate();
            actorProjection(candidate, findActorBase(candidate.mBase), findActorLife(actor));
            std::swap(mActorValues.at(actor), candidate);
        }
        return {true, change->mHealthReaction ? std::optional(change->mDelta) : std::nullopt};
    }

    OblivionActorValueCommandResult OblivionCombatService::executePlayerValueCommand(
        MWWorld::Player& player, std::uint8_t value, ESM4::ActorValueCommand command,
        ESM4::ActorValueCommandSource source, std::int32_t requested,
        const ESM4::ActorValueCommandPolicy& policy, const ESM4::PlayerDynamicBaseSettings& settings,
        bool essential, const ESM4::EssentialRecoverySettings& recoverySettings)
    {
        validatePlayerQuery(value);
        playerValues();
        if (source != ESM4::ActorValueCommandSource::Script && source != ESM4::ActorValueCommandSource::Console)
            throw std::invalid_argument("invalid native actor-value command source");
        if (command == ESM4::ActorValueCommand::Set)
        {
            setPlayerBaseValue(player, value, requested, settings);
            return {true, std::nullopt};
        }
        const auto change = ESM4::prepareActorValueModifierCommand(ESM4::ActorValueOwner::Player,
            value, command, source, requested,
            command == ESM4::ActorValueCommand::Force ? getPlayerValue(value) : 0.f, policy);
        if (!change)
            return {false, std::nullopt};
        if (change->mHealthReaction)
        {
            auto candidate = playerValues();
            candidate.mValues[8] = ESM4::changeActorValueModifier(
                candidate.mValues[8], candidate.mOwner, 8, change->mModifier, change->mDelta);
            preparePlayerValues(candidate, settings);
            publishHealthChange(player.getPlayer(), std::move(candidate), essential, recoverySettings, policy.mGodMode);
        }
        else
            changePlayerValue(player, value, change->mModifier, change->mDelta, settings);
        return {true, change->mHealthReaction ? std::optional(change->mDelta) : std::nullopt};
    }

    float OblivionCombatService::getNonPlayerValue(const MWWorld::Ptr& actor, std::uint8_t value) const
    {
        const auto& values = nonPlayerValues(actor);
        return nonPlayerFloat(values, nonPlayerValueIndex(actor.getType() == ESM::REC_CREA4, value),
            findActorBase(values.mBase));
    }

    std::int32_t OblivionCombatService::getNonPlayerIntegerValue(const MWWorld::Ptr& actor, std::uint8_t value) const
    {
        const auto& values = nonPlayerValues(actor);
        return nonPlayerInteger(values, nonPlayerValueIndex(actor.getType() == ESM::REC_CREA4, value),
            findActorBase(values.mBase));
    }

    const ESM4::RuntimeActorValues& OblivionCombatService::nonPlayerValues(const ESM::FormKey& actor) const
    {
        const auto* values = findActorValues(actor);
        if (!values || values->mOwner != ESM4::ActorValueOwner::NonPlayer)
            throw std::invalid_argument("native nonplayer values have not been initialized");
        return *values;
    }

    float OblivionCombatService::getNonPlayerValue(
        const ESM::FormKey& actor, std::uint8_t value, const MWWorld::ESMStore& store) const
    {
        const auto& values = nonPlayerValues(actor);
        return nonPlayerFloat(values, nonPlayerValueIndex(nonPlayerContentIsCreature(values, store), value),
            findActorBase(values.mBase));
    }

    std::int32_t OblivionCombatService::getNonPlayerIntegerValue(
        const ESM::FormKey& actor, std::uint8_t value, const MWWorld::ESMStore& store) const
    {
        const auto& values = nonPlayerValues(actor);
        return nonPlayerInteger(values, nonPlayerValueIndex(nonPlayerContentIsCreature(values, store), value),
            findActorBase(values.mBase));
    }

    std::int32_t OblivionCombatService::getNonPlayerBaseValue(
        const ESM::FormKey& actor, std::uint8_t value, const MWWorld::ESMStore& store) const
    {
        if (value >= 72)
            throw std::invalid_argument("invalid native base actor-value query");
        const auto& values = nonPlayerValues(actor);
        nonPlayerContentIsCreature(values, store);
        if (value == 37 && values.mBounty)
            return ESM4::convertActorBaseFloat(std::floor(values.mBounty->mNormal), ESM4::ActorValueConversionMode::Sse);
        if (value == 8 && values.mNonPlayerFormHealth)
            return ESM4::convertActorBaseFloat(values.mValues[8].mBase, ESM4::ActorValueConversionMode::Sse);
        return ESM4::combatBaseValue(values.mValues[value].mBase);
    }

    std::int32_t OblivionCombatService::getPlayerBaseValue(std::uint8_t value) const
    {
        if (value >= 72)
            throw std::invalid_argument("invalid native base actor-value query");
        const auto& values = playerValues();
        if (values.mReputation && (value == 38 || value == 39))
            return ESM4::convertActorBaseFloat(static_cast<float>(value == 38
                    ? values.mReputation->mFame : values.mReputation->mInfamy), ESM4::ActorValueConversionMode::Sse);
        const float base = value == 37 && values.mBounty ? values.mBounty->mNormal : values.mValues[value].mBase;
        return value == 37 && values.mBounty
            ? ESM4::convertActorBaseFloat(std::floor(base), ESM4::ActorValueConversionMode::Sse)
            : ESM4::combatBaseValue(base);
    }

    double OblivionCombatService::getScriptActorValue(const ESM::FormKey& actor, std::uint8_t value,
        bool base, bool disabled, const MWWorld::ESMStore& store) const
    {
        if (value >= 72)
            throw std::invalid_argument("invalid native script actor-value query");
        const bool player = actor == ESM::FormKey::dynamic("player", 1);
        if (base)
            return player ? getPlayerBaseValue(value) : getNonPlayerBaseValue(actor, value, store);
        if (!disabled)
            return player ? getPlayerValue(value) : getNonPlayerValue(actor, value, store);
        const auto& values = player ? playerValues() : nonPlayerValues(actor);
        if (!player)
            nonPlayerContentIsCreature(values, store);
        if (value >= 37 && value <= 39)
            return 0; // These are reference queries, not base-form fields.
        if (player && value >= 8 && value <= 11)
            return (*values.mPlayerFormValues)[value - 8];
        if (const auto raw = integerBaseOverride(findActorBase(values.mBase), value))
            return *raw;
        if (!player && value == 8 && values.mNonPlayerFormHealth)
            return *values.mNonPlayerFormHealth;
        return ESM4::actorBaseValueInteger({value, values.mValues[value].mBase});
    }

    const ESM4::RuntimeActorValues& OblivionCombatService::playerValues() const
    {
        const auto* values = findActorValues(ESM::FormKey::dynamic("player", 1));
        if (!values)
            throw std::invalid_argument("native player values have not been initialized");
        validatePlayerIdentity(*values);
        return *values;
    }

    void OblivionCombatService::preparePlayerValues(ESM4::RuntimeActorValues& values,
        const ESM4::PlayerDynamicBaseSettings& settings) const
    {
        values.validate();
        validatePlayerIdentity(values);
        applyActorBase(values, findActorBase(values.mBase));
        std::array<std::int32_t, 8> attributes;
        for (std::size_t i = 0; i < attributes.size(); ++i)
            attributes[i] = ESM4::composeIntegerActorValue(ESM4::combatBaseValue(values.mValues[i].mBase),
                values.mValues[i].mModifiers, values.mOwner, values.mProcess);
        const auto magickaMultiplier = ESM4::composeActorValue(values.mValues[40], values.mOwner, values.mProcess);
        for (std::size_t i = 0; i < values.mPlayerFormValues->size(); ++i)
            values.mValues[8 + i].mBase = ESM4::calculatePlayerDynamicBaseValue(
                {static_cast<ESM4::DynamicActorValue>(8 + i), (*values.mPlayerFormValues)[i],
                    attributes, magickaMultiplier}, settings);
        values.validate();
    }

    void OblivionCombatService::publishPlayerValues(MWWorld::Player& player, ESM4::RuntimeActorValues values,
        const ESM4::PlayerDynamicBaseSettings& settings)
    {
        preparePlayerValues(values, settings);
        const auto ptr = player.getPlayer();
        OblivionActorProjection prepared(ptr.getClass().getNpcStats(ptr),
            actorProjection(values, nullptr, findActorLife(values.mActor), mPlayerApparelModifiers));
        const auto found = mActorValues.find(values.mActor);
        if (found == mActorValues.end())
        {
            const auto key = values.mActor;
            mActorValues.emplace(key, std::move(values));
        }
        else
            std::swap(found->second, values);
        prepared.commit();
    }

    ESM4::RuntimeActorValues OblivionCombatService::preparePlayerInitialization(MWWorld::Player& player,
        const MWWorld::ESMStore& store, std::optional<bool> legacyDead)
    {
        const auto key = ESM::FormKey::dynamic("player", 1);
        const auto* oldValues = findActorValues(key);
        auto values = oldValues ? *oldValues : MWWorld::resolveOblivionInitialPlayerValues(store);
        validatePlayerIdentity(values);
        if (oldValues)
        {
            applyActorBase(values, findActorBase(values.mBase));
            values.validate();
            if (values != *oldValues)
                throw std::logic_error("native Player construction snapshot disagrees with base authority");
        }
        else
        {
            // TESNPC post-load resets Player form7's three resource fields
            // before actor construction (5240B2..5240E0). The winning store
            // retains authored data; readiness uses those separate zero form
            // contributions. preparePlayerValues then applies saved base
            // overrides before deriving resources from current attributes.
            values.mPlayerFormValues = {{0, 0, 0, 0}};
            values.mPassiveAbilities.emplace();
            preparePlayerValues(values, MWWorld::resolveOblivionPlayerDynamicBaseSettings(store));
        }

        const auto ptr = player.getPlayer();
        if (ptr.isEmpty())
            throw std::invalid_argument("native Player construction requires a ready Player view");
        const auto* oldLife = findActorLife(key);
        if (!oldLife && isInCombat(key))
            throw std::invalid_argument("native Player constructor cannot adopt engagement without lifecycle");
        ESM4::RuntimeActorLife life;
        if (oldLife)
        {
            life = *oldLife;
            if (legacyDead && *legacyDead != (life.mPhase == ESM4::ActorLifePhase::Dead))
                throw std::invalid_argument("native Player lifecycle conflicts with legacy death marker");
        }
        else
        {
            life.mActor = key;
            life.mBase = values.mBase;
            // Original construction starts Alive; Player identity suppresses
            // the nonplayer zero-form-Health attachment predicate. An older
            // snapshot without life retains its explicit legacy death view.
            const bool dead = legacyDead ? *legacyDead
                : oldValues && ptr.getClass().getCreatureStats(ptr).isDead();
            life.mPhase = dead ? ESM4::ActorLifePhase::Dead : ESM4::ActorLifePhase::Alive;
        }
        life.validate();
        if (life.mActor != key || life.mBase != values.mBase)
            throw std::invalid_argument("native Player construction has mismatched lifecycle identity");
        std::map<ESM::FormKey, ESM4::RuntimeActorValues> preparedValues;
        std::map<ESM::FormKey, ESM4::RuntimeActorLife> preparedLife;
        if (!oldValues)
            preparedValues.emplace(key, values);
        if (!oldLife)
            preparedLife.emplace(key, life);
        if (!oldValues)
            mActorValues.insert(preparedValues.extract(preparedValues.begin()));
        if (!oldLife)
            mActorLife.insert(preparedLife.extract(preparedLife.begin()));
        return values;
    }

    void OblivionCombatService::initializePlayerActorFromLegacyView(MWWorld::Player& player,
        const MWWorld::ESMStore& store, ESM4::RuntimeActorValues values,
        float breathRemaining, std::optional<bool> legacyDead)
    {
        validatePlayerIdentity(values);
        if (findActorValues(values.mActor))
            throw std::invalid_argument("legacy Player adoption cannot overwrite existing native authority");
        if (!std::isfinite(breathRemaining))
            throw std::invalid_argument("nonfinite legacy Player breath timer");
        const auto key = values.mActor;
        auto prepared = *this;
        prepared.mActorValues.emplace(key, std::move(values));
        prepared.mActorBreath.insert_or_assign(ESM::FormKey::dynamic("player", 1), breathRemaining);
        const auto candidate = prepared.preparePlayerInitialization(player, store, legacyDead);
        commitPreparedPlayer(player, prepared, candidate, MWWorld::resolveOblivionPlayerDynamicBaseSettings(store));
    }

    void OblivionCombatService::initializePlayerActor(MWWorld::Player& player,
        const MWWorld::ESMStore& store, std::optional<bool> legacyDead)
    {
        auto prepared = *this;
        const auto values = prepared.preparePlayerInitialization(player, store, legacyDead);
        const auto ptr = player.getPlayer();
        OblivionActorProjection view(ptr.getClass().getNpcStats(ptr),
            actorProjection(values, nullptr, prepared.findActorLife(values.mActor), mPlayerApparelModifiers));
        mActorValues.swap(prepared.mActorValues);
        mActorLife.swap(prepared.mActorLife);
        if (const auto* life = findActorLife(ESM::FormKey::dynamic("player", 1));
            life && life->mPhase != ESM4::ActorLifePhase::Alive)
            cancelActorActions(life->mActor);
        view.commit();
    }

    bool OblivionCombatService::preparePlayerPassiveGrants(ESM4::RuntimeActorValues& candidate,
        std::span<const ESM4::PassiveAbilityInput> abilities,
        const ESM4::PlayerDynamicBaseSettings& settings, bool essential,
        const ESM4::EssentialRecoverySettings& recovery, bool godMode)
    {
        if (abilities.empty())
            return false;
        if (!candidate.mPassiveAbilities)
            throw std::invalid_argument("native passive grant requires known ability ownership");
        const auto* oldLife = findActorLife(candidate.mActor);
        if (!oldLife)
            throw std::invalid_argument("native passive grant requires initialized lifecycle");
        std::set<ESM::FormKey> requested;
        for (const auto& ability : abilities)
        {
            ESM4::RuntimePassiveAbility shape{ability.mSpell, {}};
            shape.mSpellType = ability.mSpellType;
            if (!requested.insert(ability.mSpell).second)
                throw std::invalid_argument("duplicate native passive grant request");
            for (const auto& effect : ability.mEffects)
            {
                const bool healthAbility = ability.mSpellType == 4
                    && (effect.mCode == ESM::fourCC("DRHE") || effect.mCode == ESM::fourCC("FOHE"));
                if (!(effect.mFlags & 2) || effect.mValues.mDuration != 0
                    || (effect.mValues.mActorValue == 8 && !healthAbility))
                    throw std::invalid_argument("unsupported native passive lifecycle or Health effect");
                shape.mEffects.push_back({effect.mEffectIndex, effect.mCode,
                    effect.mValues.mActorValue, effect.mValues.mMagnitude});
            }
            shape.validate();
        }
        auto life = *oldLife;
        bool changed = false;
        for (const auto& ability : abilities)
        {
            const auto existing = std::find_if(candidate.mPassiveAbilities->begin(), candidate.mPassiveAbilities->end(),
                [&](const auto& owned) { return owned.mSpell == ability.mSpell; });
            if (existing != candidate.mPassiveAbilities->end())
            {
                if (existing->mSpellType != ability.mSpellType)
                    throw std::invalid_argument("native passive grant conflicts with saved spell type");
                continue;
            }
            if (life.mPhase != ESM4::ActorLifePhase::Alive)
                throw std::invalid_argument("new native passive grants require an alive actor");
            changed = true;
            ESM4::RuntimePassiveAbility owned{ability.mSpell, {}};
            owned.mSpellType = ability.mSpellType;
            for (const auto& effect : ability.mEffects)
            {
                const auto av = static_cast<std::uint8_t>(effect.mValues.mActorValue);
                float magnitude = effect.mFlags & 4 ? -effect.mValues.mMagnitude : effect.mValues.mMagnitude;
                std::optional<float> current;
                if (ESM4::valueModifierRequiresCurrent(av, effect.mCode, magnitude))
                    current = ESM4::composeActorValue(candidate.mValues[av], candidate.mOwner, candidate.mProcess);
                magnitude = ESM4::clampValueModifierDelta(av, effect.mCode, magnitude, current);
                if (ability.mSpellType == 1)
                    candidate.mValues[av] = ESM4::changeActorValueModifier(candidate.mValues[av], candidate.mOwner,
                        av, ESM4::ActorValueModifier::Maximum, magnitude);
                else
                {
                    const auto formCurrent = av >= 8 && av <= 11 ? (*candidate.mPlayerFormValues)[av - 8]
                        : integerBaseOverride(findActorBase(candidate.mBase), av).value_or(
                            ESM4::actorBaseValueInteger({av, candidate.mValues[av].mBase}));
                    const auto entry = ESM4::prepareActorBaseValueFloatMod(
                        ESM4::ActorBaseKind::Npc, av, formCurrent, magnitude, ESM4::ActorValueConversionMode::Sse);
                    if (entry)
                    {
                        auto [it, inserted] = mActorBases.try_emplace(candidate.mBase,
                            ESM4::RuntimeActorBaseOverride{candidate.mBase, ESM4::ActorBaseKind::Npc, {}});
                        if (it->second.mKind != ESM4::ActorBaseKind::Npc)
                            throw std::invalid_argument("native passive Player base kind mismatch");
                        setActorBaseEntry(it->second, *entry);
                        applyActorBase(candidate, &it->second);
                    }
                }
                preparePlayerValues(candidate, settings);
                owned.mEffects.push_back({effect.mEffectIndex, effect.mCode, av, magnitude, effect.mValues.mMagnitude});
                if ((av == 5 || av == 8) && magnitude < 0 && life.mPhase == ESM4::ActorLifePhase::Alive
                    && ESM4::composeActorValue(candidate.mValues[8], candidate.mOwner, candidate.mProcess)
                        <= (av == 5 ? 1.f : 0.f))
                {
                    life.mKiller = candidate.mActor; // The self ability's caster.
                    life.mPhase = essential ? ESM4::ActorLifePhase::EssentialUnconscious : ESM4::ActorLifePhase::Dead;
                    if (essential)
                    {
                        const auto adjustment = ESM4::essentialRecoveryHealth(
                            ESM4::combatBaseValue(candidate.mValues[8].mBase),
                            ESM4::composeActorValue(candidate.mValues[8], candidate.mOwner, candidate.mProcess), recovery);
                        life.mRecoveryRemaining = recovery.mDelay;
                        if (!godMode || adjustment.mAdjustment >= 0.f)
                            candidate.mValues[8] = ESM4::changeActorValueModifier(candidate.mValues[8], candidate.mOwner,
                                8, ESM4::ActorValueModifier::Damage, adjustment.mAdjustment);
                    }
                }
            }
            candidate.mPassiveAbilities->push_back(std::move(owned));
        }
        if (!changed)
            return false;
        candidate.validate();
        const auto transition = prepareLifeTransition(life);
        mActorLife.at(candidate.mActor) = life;
        if (life.mPhase != ESM4::ActorLifePhase::Alive)
            cancelActorActions(candidate.mActor);
        if (transition)
        {
            mPendingDeathEvents = transition->mEvents;
            mDeathCounts = transition->mCounts;
            if (life.mPhase == ESM4::ActorLifePhase::Dead)
                ++mNextDeathEvent;
        }
        if (life.mPhase == ESM4::ActorLifePhase::Dead)
            stopCombat(candidate.mActor);
        return true;
    }

    void OblivionCombatService::grantPlayerPassiveAbilities(MWWorld::Player& player,
        std::span<const ESM4::PassiveAbilityInput> abilities,
        const ESM4::PlayerDynamicBaseSettings& settings, bool essential,
        const ESM4::EssentialRecoverySettings& recovery)
    {
        auto candidate = playerValues();
        auto prepared = *this;
        if (prepared.preparePlayerPassiveGrants(candidate, abilities, settings, essential, recovery, false))
            commitPreparedPlayer(player, prepared, std::move(candidate), settings);
    }

    bool OblivionCombatService::preparePlayerPassiveRemoval(ESM4::RuntimeActorValues& candidate,
        const ESM::FormKey& spell, std::uint32_t effectIndex,
        const ESM4::PlayerDynamicBaseSettings& settings, bool godMode)
    {
        if (!candidate.mPassiveAbilities)
            throw std::invalid_argument("native passive removal requires known ability ownership");
        if (spell.isNull())
            throw std::invalid_argument("native passive removal requires spell identity");
        const auto* life = findActorLife(candidate.mActor);
        if (!life)
            throw std::invalid_argument("native passive removal requires initialized lifecycle");
        auto ability = std::find_if(candidate.mPassiveAbilities->begin(), candidate.mPassiveAbilities->end(),
            [&](const auto& owned) { return owned.mSpell == spell; });
        if (ability == candidate.mPassiveAbilities->end())
            return false;
        auto effect = std::find_if(ability->mEffects.begin(), ability->mEffects.end(),
            [&](const auto& owned) { return owned.mEffectIndex == effectIndex; });
        if (effect == ability->mEffects.end())
            return false;
        if (effect->mActorValue == 8 && (ability->mSpellType != 4
                || (effect->mCode != ESM::fourCC("DRHE") && effect->mCode != ESM::fourCC("FOHE"))))
            throw std::invalid_argument("native passive Health removal is unsupported");
        const auto av = static_cast<std::uint8_t>(effect->mActorValue);
        const float magnitude = effect->mStoredMagnitude;
        std::optional<float> current;
        if (magnitude > 0 && ESM4::valueModifierRequiresCurrent(av, effect->mCode, -magnitude))
            current = ESM4::composeActorValue(candidate.mValues[av], candidate.mOwner, candidate.mProcess);
        auto damage = ESM4::initialValueModifierRemovalDamage(av, effect->mCode, magnitude, current);
        if (av == 8 && effect->mCode == ESM::fourCC("FOHE") && life->mPhase == ESM4::ActorLifePhase::Alive
            && current && damage)
            damage = std::max(*damage, 1.f + magnitude - *current);
        if (damage && (!godMode || *damage >= 0))
            candidate.mValues[av] = ESM4::changeActorValueModifier(candidate.mValues[av], candidate.mOwner,
                av, ESM4::ActorValueModifier::Damage, *damage);
        if (ability->mSpellType == 1)
            candidate.mValues[av] = ESM4::changeActorValueModifier(candidate.mValues[av], candidate.mOwner,
                av, ESM4::ActorValueModifier::Maximum, -magnitude);
        else
        {
            const auto formCurrent = av >= 8 && av <= 11 ? (*candidate.mPlayerFormValues)[av - 8]
                : integerBaseOverride(findActorBase(candidate.mBase), av).value_or(
                    ESM4::actorBaseValueInteger({av, candidate.mValues[av].mBase}));
            const auto entry = ESM4::prepareActorBaseValueFloatMod(
                ESM4::ActorBaseKind::Npc, av, formCurrent, -magnitude, ESM4::ActorValueConversionMode::Sse);
            if (entry)
            {
                auto [it, inserted] = mActorBases.try_emplace(candidate.mBase,
                    ESM4::RuntimeActorBaseOverride{candidate.mBase, ESM4::ActorBaseKind::Npc, {}});
                if (it->second.mKind != ESM4::ActorBaseKind::Npc)
                    throw std::invalid_argument("native passive Player base kind mismatch");
                setActorBaseEntry(it->second, *entry);
                applyActorBase(candidate, &it->second);
            }
        }
        preparePlayerValues(candidate, settings);
        // Original6A88D0 queries5E33B0(false): states1/2/6. This is a
        // terminal-state cleanup, not an essential form predicate. It uses
        // integer base Health after the inverse, without an Alive callback.
        if ((av == 5 || av == 8) && (life->mPhase == ESM4::ActorLifePhase::Dead
                || life->mPhase == ESM4::ActorLifePhase::EssentialUnconscious))
        {
            const auto baseHealth = ESM4::actorBaseValueInteger({8, candidate.mValues[8].mBase});
            if (baseHealth > 0 && !godMode)
                candidate.mValues[8] = ESM4::changeActorValueModifier(candidate.mValues[8], candidate.mOwner,
                    8, ESM4::ActorValueModifier::Damage, -static_cast<float>(baseHealth));
        }
        ability->mEffects.erase(effect);
        if (ability->mEffects.empty())
            candidate.mPassiveAbilities->erase(ability);
        candidate.validate();
        return true;
    }

    void OblivionCombatService::applyPlayerBlessing(MWWorld::Player& player,
        std::span<const ESM4::RuntimeFortifyEffect> effects, std::span<const float> restoration,
        std::span<const OblivionPassiveEffectIdentity> diseaseEffects,
        const ESM4::PlayerDynamicBaseSettings& settings, bool godMode, std::optional<ESM4::PowerUseState> powerUse,
        bool curePoison)
    {
        if (restoration.size() > 11)
            throw std::invalid_argument("A blessing can restore attributes, Health, Magicka and Fatigue");
        auto candidate = playerValues();
        if (curePoison)
            candidate.mWeaponPoisonEffects.clear();
        auto prepared = *this;
        for (const auto& disease : diseaseEffects)
            if (!prepared.preparePlayerPassiveRemoval(candidate, disease.mSpell, disease.mEffectIndex, settings, godMode))
                throw std::logic_error("Shrine disease removal lost its owned effect");

        for (const auto& effect : effects)
            applyFortifyEffect(candidate, effect);
        for (std::uint8_t av = 0; av < restoration.size(); ++av)
            if (restoration[av] > 0.f)
                candidate.mValues[av] = ESM4::changeActorValueModifier(candidate.mValues[av], candidate.mOwner,
                    av, ESM4::ActorValueModifier::Damage, restoration[av]);
        if (powerUse)
        {
            auto previous = std::ranges::find(candidate.mUsedPowers, powerUse->mSpell, &ESM4::PowerUseState::mSpell);
            if (previous == candidate.mUsedPowers.end())
                candidate.mUsedPowers.push_back(*powerUse);
            else
                *previous = *powerUse;
        }
        commitPreparedPlayer(player, prepared, std::move(candidate), settings);
    }

    void OblivionCombatService::advancePlayerFortifyEffects(MWWorld::Player& player, float seconds,
        const ESM4::PlayerDynamicBaseSettings& settings)
    {
        const auto& current = playerValues();
        if (current.mFortifyEffects.empty() || !(seconds > 0.f))
            return;
        auto candidate = current;
        advanceFortifyEffects(candidate, seconds);
        publishPlayerValues(player, std::move(candidate), settings);
    }

    void OblivionCombatService::applyNonPlayerFortify(const MWWorld::Ptr& actor, const ESM4::RuntimeFortifyEffect& effect)
    {
        auto values = nonPlayerValues(actor);
        const auto* life = findActorLife(values.mActor);
        if (!life || life->mPhase != ESM4::ActorLifePhase::Alive)
            return;
        applyFortifyEffect(values, effect);
        publishNonPlayerValues(actor, std::move(values));
    }

    void OblivionCombatService::removePlayerPassiveEffect(MWWorld::Player& player,
        const ESM::FormKey& spell, std::uint32_t effectIndex,
        const ESM4::PlayerDynamicBaseSettings& settings, bool godMode)
    {
        auto candidate = playerValues();
        auto prepared = *this;
        if (prepared.preparePlayerPassiveRemoval(candidate, spell, effectIndex, settings, godMode))
            commitPreparedPlayer(player, prepared, std::move(candidate), settings);
    }

    void OblivionCombatService::commitPreparedPlayer(MWWorld::Player& player,
        OblivionCombatService& prepared, ESM4::RuntimeActorValues values,
        const ESM4::PlayerDynamicBaseSettings& settings)
    {
        using std::swap;
        prepared.publishPlayerValues(player, std::move(values), settings);
        swap(mActions, prepared.mActions);
        std::swap(mCombatRngState, prepared.mCombatRngState);
        mActionOwners.swap(prepared.mActionOwners);
        mActorValues.swap(prepared.mActorValues);
        mActorBases.swap(prepared.mActorBases);
        mActorLife.swap(prepared.mActorLife);
        if (const auto* life = findActorLife(ESM::FormKey::dynamic("player", 1));
            life && life->mPhase != ESM4::ActorLifePhase::Alive)
            cancelActorActions(life->mActor);
        mActorBreath.swap(prepared.mActorBreath);
        mPendingDeathEvents.swap(prepared.mPendingDeathEvents);
        mDeathCounts.swap(prepared.mDeathCounts);
        mCombatOpponents.swap(prepared.mCombatOpponents);
        std::swap(mNextDeathEvent, prepared.mNextDeathEvent);
    }

    void OblivionCombatService::preparePlayerCharacterReplacement(ESM4::RuntimeActorValues& candidate,
        const ESM4::ActorCharacterBaseStats& stats, std::span<const ESM4::PassiveAbilityInput> abilities,
        std::span<const OblivionPassiveEffectIdentity> removalOrder,
        const ESM4::PlayerDynamicBaseSettings& settings, bool essential,
        const ESM4::EssentialRecoverySettings& recovery, bool godMode)
    {
        if (!candidate.mPassiveAbilities)
            throw std::invalid_argument("native character replacement requires known passive ownership");
        if (!findActorLife(candidate.mActor))
            throw std::invalid_argument("native character replacement requires initialized lifecycle");
        std::set<std::pair<ESM::FormKey, std::uint32_t>> remaining;
        for (const auto& ability : *candidate.mPassiveAbilities)
            if (ability.mSpellType == 4)
                for (const auto& effect : ability.mEffects)
                    remaining.emplace(ability.mSpell, effect.mEffectIndex);
        for (const auto& ability : abilities)
            if (ability.mSpellType != 4)
                throw std::invalid_argument("character selection grants require Ability4");
        for (const auto& effect : removalOrder)
            if (remaining.erase({effect.mSpell, effect.mEffectIndex}) != 1)
                throw std::invalid_argument("invalid or duplicate native character removal identity");
        if (!remaining.empty())
            throw std::invalid_argument("incomplete native character removal order");
        for (const auto& effect : removalOrder)
            if (!preparePlayerPassiveRemoval(candidate, effect.mSpell, effect.mEffectIndex, settings, godMode))
                throw std::logic_error("validated native character effect disappeared during preparation");
        preparePlayerCharacterBase(candidate, stats, settings);
        preparePlayerPassiveGrants(candidate, abilities, settings, essential, recovery, godMode);
    }

    void OblivionCombatService::replacePlayerCharacter(MWWorld::Player& player,
        const ESM4::ActorCharacterBaseStats& stats, std::span<const ESM4::PassiveAbilityInput> abilities,
        std::span<const OblivionPassiveEffectIdentity> removalOrder,
        const ESM4::PlayerDynamicBaseSettings& settings, bool essential,
        const ESM4::EssentialRecoverySettings& recovery, bool godMode)
    {
        auto prepared = *this;
        auto candidate = prepared.playerValues();
        prepared.preparePlayerCharacterReplacement(candidate, stats, abilities, removalOrder,
            settings, essential, recovery, godMode);
        commitPreparedPlayer(player, prepared, std::move(candidate), settings);
    }

    void OblivionCombatService::initializePlayerCharacter(MWWorld::Player& player,
        const MWWorld::ESMStore& store, const ESM4::ActorCharacterBaseStats& stats,
        std::span<const ESM4::PassiveAbilityInput> abilities,
        std::span<const OblivionPassiveEffectIdentity> removalOrder,
        const ESM4::PlayerDynamicBaseSettings& settings, bool essential,
        const ESM4::EssentialRecoverySettings& recovery, bool godMode, std::optional<bool> legacyDead)
    {
        auto prepared = *this;
        auto candidate = prepared.preparePlayerInitialization(player, store, legacyDead);
        prepared.preparePlayerCharacterReplacement(candidate, stats, abilities, removalOrder,
            settings, essential, recovery, godMode);
        commitPreparedPlayer(player, prepared, std::move(candidate), settings);
    }

    void OblivionCombatService::changePlayerValue(MWWorld::Player& player, std::uint8_t value,
        ESM4::ActorValueModifier modifier, float delta, const ESM4::PlayerDynamicBaseSettings& settings)
    {
        validatePlayerQuery(value);
        auto candidate = playerValues();
        candidate.mValues[value] = ESM4::changeActorValueModifier(
            candidate.mValues[value], candidate.mOwner, value, modifier, delta);
        publishPlayerValues(player, std::move(candidate), settings);
    }

    void OblivionCombatService::regenerateNonPlayerFatigue(const MWWorld::Ptr& actor, float duration,
        const ESM4::FatigueRegenerationSettings& settings)
    {
        const auto& values = nonPlayerValues(actor);
        if (actor.getClass().getCreatureStats(actor).isDead())
            return;
        const float delta = fatigueRestoration(values, duration, settings);
        if (delta > 0)
            changeNonPlayerValue(actor, 10, ESM4::ActorValueModifier::Damage, delta);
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
            candidate.mValues[10] = ESM4::changeActorValueModifier(
                candidate.mValues[10], candidate.mOwner, 10, ESM4::ActorValueModifier::Damage, delta);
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
            changeNonPlayerValue(actor, 9, ESM4::ActorValueModifier::Damage, delta);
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
            candidate.mValues[9] = ESM4::changeActorValueModifier(
                candidate.mValues[9], candidate.mOwner, 9, ESM4::ActorValueModifier::Damage, delta);
        if (candidate != playerValues())
            publishPlayerValues(player, std::move(candidate), baseSettings);
    }

    const ESM4::SpellCastState* OblivionCombatService::findSpellCast(const ESM::FormKey& actor) const
    {
        const auto found = mSpellCasts.find(actor);
        return found == mSpellCasts.end() ? nullptr : &found->second;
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
            || (values->mProcessKnockedState && *values->mProcessKnockedState != 0)) return false;
        const auto busy = [](const auto& view) {
            return view.mStrike || view.mReaction || view.mPassiveSequence
                || std::any_of(view.mHeldBlocks.begin(), view.mHeldBlocks.end(), [](const auto& h) { return h.resident(); });
        };
        if (const auto* melee = findMeleeState(actor); melee && (busy(*melee) || melee->mDodge
                || (melee->mFirstPerson && busy(*melee->mFirstPerson)))) return false;
        if (usesMagicka
            && (ESM4::composeActorValue(values->mValues[49], values->mOwner, values->mProcess) > 0
                || ESM4::composeActorValue(values->mValues[9], values->mOwner, values->mProcess) < cast.mCost))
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
        victim.mValues[10] = ESM4::changeActorValueModifier(victim.mValues[10], victim.mOwner,
            10, ESM4::ActorValueModifier::Damage, -magnitude);
        candidate.mValues[10] = ESM4::changeActorValueModifier(candidate.mValues[10], candidate.mOwner,
            10, ESM4::ActorValueModifier::Damage, magnitude);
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

    void OblivionCombatService::cancelSpellCast(const ESM::FormKey& actor) noexcept
    {
        mSpellCasts.erase(actor);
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
            if (ESM4::composeActorValue(candidate.mValues[9], candidate.mOwner, candidate.mProcess) >= next.mCost)
            {
                candidate.mValues[9] = ESM4::changeActorValueModifier(candidate.mValues[9],
                    candidate.mOwner, 9, ESM4::ActorValueModifier::Damage, -next.mCost);
                for (std::size_t i = 0; i < amounts.size(); ++i)
                    if (amounts[i] > 0)
                        candidate.mValues[8 + i] = ESM4::changeActorValueModifier(candidate.mValues[8 + i],
                            candidate.mOwner, 8 + i, ESM4::ActorValueModifier::Damage, amounts[i]);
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
                candidate.mValues[8 + i] = ESM4::changeActorValueModifier(candidate.mValues[8 + i],
                    candidate.mOwner, 8 + i, ESM4::ActorValueModifier::Damage, amounts[i]);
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
        if (completedManagerTime && (!std::isfinite(*completedManagerTime) || *completedManagerTime > 100000.f))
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
                if (it->mActorValue == 8 && it->mMagnitude < 0)
                {
                    it->mElapsed = std::min(it->mDuration, it->mElapsed + duration);
                    if (!dead && it->mElapsed < it->mDuration) { ++it; continue; }
                    values.mValues[8] = ESM4::changeActorValueModifier(values.mValues[8], values.mOwner, 8,
                        ESM4::ActorValueModifier::Maximum, -it->mMagnitude);
                }
                else if (!dead)
                {
                    const auto step = it->mActorValue == 8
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
                values.mValues[46] = ESM4::changeActorValueModifier(values.mValues[46], values.mOwner, 46,
                    ESM4::ActorValueModifier::Maximum, -it->mMagnitude);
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
                const float health = nonPlayerFloat(candidate, 8, findActorBase(candidate.mBase)) - poisonDamage;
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
                const float health = nonPlayerFloat(candidate, 8, findActorBase(candidate.mBase));
                const auto killer = poisonDamage >= health || enchantment.mCaster.isNull()
                    ? ESM::FormKey::dynamic("player", 1) : enchantment.mCaster;
                candidate.mValues[8] = ESM4::changeActorValueModifier(candidate.mValues[8], candidate.mOwner, 8,
                    ESM4::ActorValueModifier::Damage, -(poisonDamage + enchantment.mDamage));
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
                const float health = deadOrEssential ? 0.f
                    : ESM4::composeActorValue(candidate.mValues[8], candidate.mOwner, candidate.mProcess) - poisonDamage;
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
                const float health = ESM4::composeActorValue(candidate.mValues[8], candidate.mOwner, candidate.mProcess);
                const auto killer = poisonDamage >= health || enchantment.mCaster.isNull()
                    ? ESM::FormKey::dynamic("player", 1) : enchantment.mCaster;
                candidate.mValues[8] = ESM4::changeActorValueModifier(candidate.mValues[8], candidate.mOwner, 8,
                    ESM4::ActorValueModifier::Damage, -(poisonDamage + enchantment.mDamage));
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

    void OblivionCombatService::setPlayerApparelModifiers(std::span<const ESM4::RuntimeInventoryItem> inventory,
        const MWWorld::ESMStore& store, MWWorld::Player* livePlayer)
    {
        // Equipped inventory owns these constant effects. Rebuild the overlay on load
        // and equipment changes so it never enters the saved actor-value modifiers.
        decltype(mPlayerApparelModifiers) modifiers{};
        for (const auto& item : inventory)
        {
            if (item.mCount <= 0 || item.mEquippedSlots == 0)
                continue;
            ESM::FormId enchantmentId;
            if (const auto* armor = store.search<ESM4::Armor>(item.mBase))
                enchantmentId = armor->mEnchantment;
            else if (const auto* clothing = store.search<ESM4::Clothing>(item.mBase))
                enchantmentId = clothing->mEnchantment;
            if (enchantmentId.isZeroOrUnset())
                continue;
            const auto* enchantment = store.get<ESM4::Enchantment>().search(enchantmentId);
            if (!enchantment || !enchantment->mData || static_cast<MWWorld::OblivionEnchantmentType>(enchantment->mData->mType) != MWWorld::OblivionEnchantmentType::Apparel)
                continue;
            for (const auto& effect : enchantment->mEffects)
            {
                if (effect.mRange || effect.mArea)
                    continue;
                const auto value = effect.mActorValue;
                const bool skill = effect.mId == ESM::fourCC("FOSK") && value >= 12 && value <= 32;
                const bool protection = !effect.mDuration && !effect.mScriptEffect
                    && ((effect.mId == ESM::fourCC("RSDI") && value == 63)
                        || (effect.mId == ESM::fourCC("RFLC") && value == 53)
                        || (effect.mId == ESM::fourCC("SHLD") && value == 43));
                if (skill || protection)
                    modifiers[value] += static_cast<float>(effect.mMagnitude);
            }
        }
        if (modifiers == mPlayerApparelModifiers)
            return;
        if (livePlayer)
            if (const auto* values = findActorValues(ESM::FormKey::dynamic("player", 1)))
            {
                const auto ptr = livePlayer->getPlayer();
                OblivionActorProjection view(ptr.getClass().getNpcStats(ptr),
                    actorProjection(*values, nullptr, findActorLife(values->mActor), modifiers));
                view.commit();
            }
        mPlayerApparelModifiers = modifiers;
    }

    float OblivionCombatService::getPlayerValue(std::uint8_t value) const
    {
        validatePlayerQuery(value);
        const auto& values = playerValues();
        if (values.mReputation && (value == 38 || value == 39))
            return ESM4::composePlayerReferenceCounter(value == 38
                    ? values.mReputation->mFame : values.mReputation->mInfamy, values.mValues[value].mModifiers);
        auto state = playerValueWithApparel(values, value, mPlayerApparelModifiers);
        if (value == 37 && values.mBounty)
            state.mBase = values.mBounty->mNormal;
        return ESM4::composeActorValue(state, values.mOwner, values.mProcess);
    }

    std::int32_t OblivionCombatService::getPlayerIntegerValue(std::uint8_t value) const
    {
        validatePlayerQuery(value);
        const auto& values = playerValues();
        if (values.mReputation && (value == 38 || value == 39))
            return ESM4::composePlayerReferenceCounterInteger(value == 38
                    ? values.mReputation->mFame : values.mReputation->mInfamy, values.mValues[value].mModifiers);
        const auto state = playerValueWithApparel(values, value, mPlayerApparelModifiers);
        return ESM4::composeIntegerActorValue(
            value == 37 && values.mBounty ? getPlayerBaseValue(value) : ESM4::combatBaseValue(state.mBase),
            state.mModifiers, values.mOwner, values.mProcess);
    }

    std::optional<ESM4::PlayerReputationState> OblivionCombatService::playerReputation() const
    {
        const auto* values = findActorValues(ESM::FormKey::dynamic("player", 1));
        return values ? values->mReputation : std::nullopt;
    }

    std::optional<bool> OblivionCombatService::playerInShiveringIsles() const
    {
        const auto* values = findActorValues(ESM::FormKey::dynamic("player", 1));
        return values ? std::optional(values->mPlayerInShiveringIsles) : std::nullopt;
    }

    void OblivionCombatService::setPlayerInShiveringIsles(MWWorld::Player& player, bool inShiveringIsles,
        const ESM4::PlayerDynamicBaseSettings& settings)
    {
        auto values = playerValues();
        if (values.mPlayerInShiveringIsles == inShiveringIsles)
            return;
        values.mPlayerInShiveringIsles = inShiveringIsles;
        publishPlayerValues(player, std::move(values), settings);
    }

    void OblivionCombatService::publishPlayerReputation(MWWorld::Player& player,
        ESM4::PlayerReputationState reputation, const ESM4::PlayerDynamicBaseSettings& settings)
    {
        auto values = playerValues();
        values.mReputation = reputation;
        publishPlayerValues(player, std::move(values), settings);
    }

    void OblivionCombatService::setPlayerCrimeLevel(MWWorld::Player& player, int amount,
        const ESM4::PlayerDynamicBaseSettings& settings)
    {
        auto values = playerValues();
        if (!values.mBounty)
            values.mBounty.emplace();
        values.mValues[37].mBase = 0; // Explicit replacement of the legacy cached base only.
        if (values.mPlayerInShiveringIsles)
            values.mBounty->mShiveringIsles = static_cast<float>(amount);
        else
            values.mBounty->mNormal = std::max(0.f, static_cast<float>(amount));
        publishPlayerValues(player, std::move(values), settings);
    }

    std::optional<float> OblivionCombatService::crimeBounty(const ESM::FormKey& actor) const
    {
        const auto* values = findActorValues(ESM4::runtimeReferenceKey(actor));
        if (!values || !values->mBounty)
            return std::nullopt;
        return ESM4::queryCrimeBounty(*values->mBounty, values->mOwner == ESM4::ActorValueOwner::Player,
            values->mPlayerInShiveringIsles);
    }

    std::int16_t OblivionCombatService::getProcessAction(const ESM::FormKey& actor) const
    {
        const auto* values = findActorValues(actor);
        if (!values)
            throw std::invalid_argument("native action query requires actor authority");
        if (values->mProcess == ESM4::ActorValueProcess::Low)
            return -1;
        if (!values->mProcessAction)
            throw std::invalid_argument("native action query has unknown legacy Active state");
        return *values->mProcessAction;
    }

    std::int32_t OblivionCombatService::getProcessParalysis(const ESM::FormKey& actor) const
    {
        const auto* values = findActorValues(actor);
        if (!values)
            throw std::invalid_argument("native paralysis query requires actor authority");
        // Common native paralysis tests integer AV48, not its float magnitude.
        // The High cache's fresh result is the same integer composition as
        // Middle; authoritative channels invalidate derived results on writes.
        if (values->mOwner == ESM4::ActorValueOwner::Player)
            return composeParalysisInteger(playerValues(), nullptr);
        return composeParalysisInteger(*values, findActorBase(values->mBase));
    }

    void OblivionCombatService::setProcessAction(const ESM::FormKey& actor, std::int16_t action)
    {
        auto found = mActorValues.find(actor);
        if (found == mActorValues.end())
            throw std::invalid_argument("native action transition requires actor authority");
        if (found->second.mProcess == ESM4::ActorValueProcess::Low)
            return;
        const auto melee = mMeleeStates.find(actor);
        if (melee != mMeleeStates.end() && melee->second.mReaction
            && melee->second.mReaction->processAction() != action)
        {
            melee->second.mReaction.reset();
            melee->second.mInput = {};
        }
        if (action != 9) endBlockingDodge(actor);
        found->second.mProcessAction = action;
    }

    bool OblivionCombatService::endBlockingDodge(const ESM::FormKey& actor) noexcept
    {
        const auto found = mMeleeStates.find(actor);
        if (found == mMeleeStates.end() || !found->second.mDodge) return false;
        found->second.mDodge.reset();
        const auto values = mActorValues.find(actor);
        if (values != mActorValues.end() && values->second.mProcessAction == 9)
            values->second.mProcessAction = -1;
        return true;
    }

    bool OblivionCombatService::beginBlocking(const ESM::FormKey& actor)
    {
        const auto* values = findActorValues(actor);
        const auto* life = findActorLife(actor);
        const auto* melee = findMeleeState(actor);
        if (!values || values->mProcess != ESM4::ActorValueProcess::Active
            || !values->mProcessKnockedState || *values->mProcessKnockedState != 0
            || !values->mProcessAction || (*values->mProcessAction != -1 && *values->mProcessAction != 6)
            || !life || life->mPhase != ESM4::ActorLifePhase::Alive
            || (melee && (melee->mStrike || melee->mReaction))
            || mBowStates.contains(actor) || mSpellCasts.contains(actor) || getProcessParalysis(actor) != 0)
            return false;
        setProcessAction(actor, 6);
        clearMeleeInput(actor);
        return true;
    }

    bool OblivionCombatService::endBlocking(const ESM::FormKey& actor)
    {
        const auto* values = findActorValues(actor);
        const auto* melee = findMeleeState(actor);
        if (!values || values->mProcess != ESM4::ActorValueProcess::Active
            || values->mProcessAction != 6 || (melee && (melee->mReaction || melee->mStrike)))
            return false;
        setProcessAction(actor, -1);
        return true;
    }

    void OblivionCombatService::initializeConstructedActorProcess(const ESM::FormKey& actor)
    {
        const auto found = mActorValues.find(actor);
        if (found == mActorValues.end() || found->second.mProcess != ESM4::ActorValueProcess::Active)
            throw std::invalid_argument("native process construction requires Active actor authority");
        // The constructor initializes these fields before saved process data
        // is overlaid. Preserve all known bytes, including nonzero/signed ones.
        if (!found->second.mProcessKnockedState)
            found->second.mProcessKnockedState = 0;
        if (!found->second.mProcessAction)
            found->second.mProcessAction = -1;
    }

    bool OblivionCombatService::setProcessAlerted(const ESM::FormKey& actor, bool alerted)
    {
        const auto found = mActorValues.find(actor);
        if (found == mActorValues.end()) return false;
        found->second.mProcessAlerted = alerted;
        return true;
    }

    bool OblivionCombatService::getProcessAlerted(const ESM::FormKey& actor) const
    {
        const auto* values = findActorValues(actor);
        return values && values->mProcessAlerted.value_or(false);
    }

    std::int8_t OblivionCombatService::getProcessKnockedState(const ESM::FormKey& actor) const
    {
        const auto* values = findActorValues(actor);
        if (!values)
            throw std::invalid_argument("native knocked query requires actor authority");
        if (values->mProcess == ESM4::ActorValueProcess::Low)
            return 0;
        if (!values->mProcessKnockedState)
            throw std::invalid_argument("native knocked query has unknown legacy Active state");
        return *values->mProcessKnockedState;
    }

    void OblivionCombatService::setProcessKnockedState(const ESM::FormKey& actor, std::int8_t state)
    {
        const auto found = mActorValues.find(actor);
        if (found == mActorValues.end())
            throw std::invalid_argument("native knocked transition requires actor authority");
        if (found->second.mProcess == ESM4::ActorValueProcess::Low)
            return; // Original Low/MiddleLow virtual68F970 is a no-op.
        mPreparedGetUpIdentity.mValue.reset();
        if (state != 0) endBlockingDodge(actor);
        found->second.mProcessKnockedState = state;
        if (state == 0)
            if (const auto graph = mGetUpPlayback.find(actor); graph != mGetUpPlayback.end())
                graph->second.mPhysicalHit.reset();
    }

    const ESM4::RuntimeActorValues* OblivionCombatService::findActorValues(const ESM::FormKey& actor) const
    {
        const auto found = mActorValues.find(actor);
        return found == mActorValues.end() ? nullptr : &found->second;
    }

    void OblivionCombatService::publishNonPlayerLife(const MWWorld::Ptr& actor, ESM4::RuntimeActorLife life)
    {
        const auto& values = nonPlayerValues(actor);
        PreparedNonPlayerView prepared(actor, values, findActorBase(values.mBase), &life);
        const bool terminal = life.mPhase == ESM4::ActorLifePhase::Dead;
        const auto found = mActorLife.find(life.mActor);
        if (found == mActorLife.end())
        {
            const auto key = life.mActor;
            mActorLife.emplace(key, std::move(life));
        }
        else
        {
            static_assert(std::is_nothrow_swappable_v<ESM4::RuntimeActorLife>);
            std::swap(found->second, life);
        }
        if (findActorLife(values.mActor)->mPhase != ESM4::ActorLifePhase::Alive)
            cancelActorActions(values.mActor);
        prepared.commit();
        if (terminal)
            stopCombat(values.mActor);
    }

    void OblivionCombatService::publishPlayerLife(MWWorld::Player& player, ESM4::RuntimeActorLife life)
    {
        const auto& values = playerValues();
        const auto ptr = player.getPlayer();
        OblivionActorProjection prepared(ptr.getClass().getNpcStats(ptr),
            actorProjection(values, nullptr, &life, mPlayerApparelModifiers));
        const bool terminal = life.mPhase == ESM4::ActorLifePhase::Dead;
        const auto found = mActorLife.find(life.mActor);
        if (found == mActorLife.end())
        {
            const auto key = life.mActor;
            mActorLife.emplace(key, std::move(life));
        }
        else
            std::swap(found->second, life);
        if (findActorLife(values.mActor)->mPhase != ESM4::ActorLifePhase::Alive)
            cancelActorActions(values.mActor);
        prepared.commit();
        if (terminal)
            stopCombat(values.mActor);
    }

    std::optional<OblivionCombatService::PreparedLifeTransition> OblivionCombatService::prepareLifeTransition(
        const ESM4::RuntimeActorLife& life, bool afterRevival) const
    {
        life.validate();
        const auto* previous = findActorLife(life.mActor);
        if (!previous || previous->mBase != life.mBase)
            throw std::invalid_argument("native lifecycle transition requires initialized matching authority");
        // Resurrection visits Alive before its Health writer, even if the
        // prepared final phase is Dead again. That is a new terminal entry.
        if (!afterRevival && previous->mPhase == life.mPhase)
            return std::nullopt;
        PreparedLifeTransition prepared{mPendingDeathEvents, mDeathCounts};
        if (life.mPhase == ESM4::ActorLifePhase::Dead)
        {
            if (mNextDeathEvent == std::numeric_limits<std::uint64_t>::max())
                throw std::overflow_error("native death event namespace exhausted");
            prepared.mEvents.push_back({mNextDeathEvent, life.mActor, life.mKiller});
            auto& count = prepared.mCounts[life.mBase];
            count = static_cast<std::uint16_t>(static_cast<std::uint32_t>(count) + 1);
        }
        return prepared;
    }

    bool OblivionCombatService::transitionNonPlayerLife(const MWWorld::Ptr& actor, ESM4::RuntimeActorLife life)
    {
        const auto& values = nonPlayerValues(actor);
        if (values.mActor != life.mActor || values.mBase != life.mBase)
            throw std::invalid_argument("native lifecycle transition identity mismatch");
        auto events = prepareLifeTransition(life);
        if (!events)
            return false;
        const bool death = life.mPhase == ESM4::ActorLifePhase::Dead;
        publishNonPlayerLife(actor, std::move(life));
        // All potentially throwing preparation is finished before publication.
        mPendingDeathEvents.swap(events->mEvents);
        mDeathCounts.swap(events->mCounts);
        if (death)
            ++mNextDeathEvent;
        return true;
    }

    bool OblivionCombatService::transitionPlayerLife(MWWorld::Player& player, ESM4::RuntimeActorLife life)
    {
        const auto& values = playerValues();
        if (values.mActor != life.mActor || values.mBase != life.mBase)
            throw std::invalid_argument("native lifecycle transition identity mismatch");
        auto events = prepareLifeTransition(life);
        if (!events)
            return false;
        const bool death = life.mPhase == ESM4::ActorLifePhase::Dead;
        publishPlayerLife(player, std::move(life));
        mPendingDeathEvents.swap(events->mEvents);
        mDeathCounts.swap(events->mCounts);
        if (death)
            ++mNextDeathEvent;
        return true;
    }

    ESM4::RuntimeActorLife OblivionCombatService::prepareHealthReaction(
        ESM4::RuntimeActorValues& values, bool essential,
        const ESM4::EssentialRecoverySettings& settings, bool godMode, const ESM::FormKey& source) const
    {
        const auto found = mActorLife.find(values.mActor);
        if (found == mActorLife.end())
            throw std::invalid_argument("native Health reaction requires initialized lifecycle");
        const bool player = values.mOwner == ESM4::ActorValueOwner::Player;
        const auto* base = findActorBase(values.mBase);
        const float current = player
            ? ESM4::composeActorValue(values.mValues[8], values.mOwner, values.mProcess)
            : nonPlayerFloat(values, 8, base);
        auto life = found->second;
        if (life.mPhase == ESM4::ActorLifePhase::Alive && current < 1.f)
        {
            life.mKiller = source;
            life.mPhase = essential ? ESM4::ActorLifePhase::EssentialUnconscious : ESM4::ActorLifePhase::Dead;
            if (essential)
            {
                const auto recovery = ESM4::essentialRecoveryHealth(
                    ESM4::combatBaseValue(values.mValues[8].mBase), current, settings);
                life.mRecoveryRemaining = settings.mDelay;
                if (!player || !godMode || recovery.mAdjustment >= 0.f)
                    values.mValues[8] = ESM4::changeActorValueModifier(values.mValues[8], values.mOwner, 8,
                        ESM4::ActorValueModifier::Damage, recovery.mAdjustment);
            }
        }
        values.validate();
        life.validate();
        return life;
    }

    void OblivionCombatService::publishHealthChange(const MWWorld::Ptr& actor,
        ESM4::RuntimeActorValues values, bool essential,
        const ESM4::EssentialRecoverySettings& settings, bool godMode, const ESM::FormKey& source)
    {
        auto life = prepareHealthReaction(values, essential, settings, godMode, source);
        const auto found = mActorLife.find(values.mActor);
        const bool player = values.mOwner == ESM4::ActorValueOwner::Player;
        const auto* base = findActorBase(values.mBase);
        auto transition = prepareLifeTransition(life);
        std::optional<OblivionActorProjection> playerView;
        std::optional<PreparedNonPlayerView> actorView;
        if (player)
            playerView.emplace(actor.getClass().getNpcStats(actor),
                actorProjection(values, nullptr, &life, mPlayerApparelModifiers));
        else if (!actor.isEmpty())
            actorView.emplace(actor, values, base, &life);
        else
            actorProjection(values, base, &life);
        const bool terminal = life.mPhase == ESM4::ActorLifePhase::Dead;
        std::swap(mActorValues.at(values.mActor), values);
        std::swap(found->second, life);
        if (found->second.mPhase != ESM4::ActorLifePhase::Alive)
            cancelActorActions(found->first);
        if (playerView)
            playerView->commit();
        else if (actorView)
            actorView->commit();
        if (terminal)
            stopCombat(found->first);
        if (transition)
        {
            mPendingDeathEvents.swap(transition->mEvents);
            mDeathCounts.swap(transition->mCounts);
            if (terminal)
                ++mNextDeathEvent;
        }
    }

    bool OblivionCombatService::enterNonPlayerDeath(const MWWorld::Ptr& actor,
        const ESM::FormKey& killer, bool essential, const ESM4::EssentialRecoverySettings& settings, bool healthGate)
    {
        auto candidate = nonPlayerValues(actor);
        const auto found = mActorLife.find(candidate.mActor);
        if (found == mActorLife.end())
            throw std::invalid_argument("native Health reaction requires initialized lifecycle");
        const auto* base = findActorBase(candidate.mBase);
        const float current = nonPlayerFloat(candidate, 8, base);
        if (found->second.mPhase != ESM4::ActorLifePhase::Alive || (healthGate && current >= 1.f))
            return false;
        auto life = found->second;
        life.mKiller = killer;
        life.mPhase = essential ? ESM4::ActorLifePhase::EssentialUnconscious : ESM4::ActorLifePhase::Dead;
        if (!essential)
            return transitionNonPlayerLife(actor, std::move(life));
        const auto recovery = ESM4::essentialRecoveryHealth(
            ESM4::combatBaseValue(candidate.mValues[8].mBase), current, settings);
        life.mRecoveryRemaining = settings.mDelay;
        candidate.mValues[8] = ESM4::changeActorValueModifier(candidate.mValues[8], candidate.mOwner, 8,
            ESM4::ActorValueModifier::Damage, recovery.mAdjustment);
        candidate.validate();
        PreparedNonPlayerView prepared(actor, candidate, base, &life);
        std::swap(mActorValues.at(candidate.mActor), candidate);
        std::swap(found->second, life);
        if (found->second.mPhase != ESM4::ActorLifePhase::Alive)
            cancelActorActions(found->first);
        prepared.commit();
        return true;
    }

    bool OblivionCombatService::enterPlayerDeath(MWWorld::Player& player,
        const ESM::FormKey& killer, bool essential, const ESM4::EssentialRecoverySettings& settings, bool healthGate, bool godMode)
    {
        auto candidate = playerValues();
        const auto found = mActorLife.find(candidate.mActor);
        if (found == mActorLife.end())
            throw std::invalid_argument("native Health reaction requires initialized lifecycle");
        const float current = ESM4::composeActorValue(candidate.mValues[8], candidate.mOwner, candidate.mProcess);
        if (found->second.mPhase != ESM4::ActorLifePhase::Alive || (healthGate && current >= 1.f))
            return false;
        auto life = found->second;
        life.mKiller = killer;
        life.mPhase = essential ? ESM4::ActorLifePhase::EssentialUnconscious : ESM4::ActorLifePhase::Dead;
        if (!essential)
            return transitionPlayerLife(player, std::move(life));
        const auto recovery = ESM4::essentialRecoveryHealth(
            ESM4::combatBaseValue(candidate.mValues[8].mBase), current, settings);
        life.mRecoveryRemaining = settings.mDelay;
        if (!godMode || recovery.mAdjustment >= 0.f)
            candidate.mValues[8] = ESM4::changeActorValueModifier(candidate.mValues[8], candidate.mOwner, 8,
                ESM4::ActorValueModifier::Damage, recovery.mAdjustment);
        candidate.validate();
        const auto ptr = player.getPlayer();
        OblivionActorProjection prepared(ptr.getClass().getNpcStats(ptr),
            actorProjection(candidate, nullptr, &life, mPlayerApparelModifiers));
        std::swap(mActorValues.at(candidate.mActor), candidate);
        std::swap(found->second, life);
        if (found->second.mPhase != ESM4::ActorLifePhase::Alive)
            cancelActorActions(found->first);
        prepared.commit();
        return true;
    }

    bool OblivionCombatService::reactNonPlayerHealth(const MWWorld::Ptr& actor,
        const ESM::FormKey& killer, bool essential, const ESM4::EssentialRecoverySettings& settings)
    {
        return enterNonPlayerDeath(actor, killer, essential, settings, true);
    }

    bool OblivionCombatService::reactPlayerHealth(MWWorld::Player& player,
        const ESM::FormKey& killer, bool essential, const ESM4::EssentialRecoverySettings& settings, bool godMode)
    {
        return enterPlayerDeath(player, killer, essential, settings, true, godMode);
    }

    bool OblivionCombatService::killNonPlayer(const MWWorld::Ptr& actor,
        const ESM::FormKey& killer, bool essential, const ESM4::EssentialRecoverySettings& settings)
    {
        return enterNonPlayerDeath(actor, killer, essential, settings, false);
    }

    bool OblivionCombatService::killPlayer(MWWorld::Player& player,
        const ESM::FormKey& killer, bool essential, const ESM4::EssentialRecoverySettings& settings, bool godMode)
    {
        return enterPlayerDeath(player, killer, essential, settings, false, godMode);
    }

    void OblivionCombatService::resetNonPlayerForResurrection(const MWWorld::Ptr& actor)
    {
        auto values = nonPlayerValues(actor);
        const auto found = mActorLife.find(values.mActor);
        if (found == mActorLife.end())
            throw std::invalid_argument("native resurrection requires initialized lifecycle");
        auto life = found->second;
        prepareResurrectionReset(values, life);
        // Original fresh LowProcess6438F0 clears the containing DWORD30,
        // including BaseProcess's alert byte31.
        values.mProcessAlerted = false;
        PreparedNonPlayerView prepared(actor, values, findActorBase(values.mBase), &life);
        std::swap(mActorValues.at(values.mActor), values);
        std::swap(found->second, life);
        // A replacement process must not restore the old corpse's pose or any
        // owned contact, cast, knockback or recovery on the next cell load.
        cancelActorActions(found->first);
        stopCombat(found->first);
        mActorKnockback.erase(found->first);
        mActorRagdolls.erase(found->first);
        mGetUpIdles.erase(found->first);
        mGetUpPlayback.erase(found->first);
        mPreparedGetUpIdentity.mValue.reset();
        mPreparedRagdollIdentity.mValue.reset();
        prepared.commit();
    }

    void OblivionCombatService::resetPlayerForResurrection(MWWorld::Player& player)
    {
        auto values = playerValues();
        const auto found = mActorLife.find(values.mActor);
        if (found == mActorLife.end())
            throw std::invalid_argument("native resurrection requires initialized lifecycle");
        auto life = found->second;
        prepareResurrectionReset(values, life);
        const auto ptr = player.getPlayer();
        OblivionActorProjection prepared(ptr.getClass().getNpcStats(ptr),
            actorProjection(values, nullptr, &life, mPlayerApparelModifiers));
        std::swap(mActorValues.at(values.mActor), values);
        std::swap(found->second, life);
        // The new process cannot retain the old contact's pending/applied hit.
        if (const auto graph = mGetUpPlayback.find(found->first); graph != mGetUpPlayback.end())
            graph->second.mPhysicalHit.reset();
        if (found->second.mPhase != ESM4::ActorLifePhase::Alive)
            cancelActorActions(found->first);
        prepared.commit();
    }

    void OblivionCombatService::reviveNonPlayerPreservingState(const MWWorld::Ptr& actor, bool essential,
        const ESM4::EssentialRecoverySettings& settings)
    {
        auto values = nonPlayerValues(actor);
        const auto found = mActorLife.find(values.mActor);
        if (found == mActorLife.end())
            throw std::invalid_argument("native resurrection requires initialized lifecycle");
        const auto* base = findActorBase(values.mBase);
        const auto baseHealth = ESM4::combatBaseValue(values.mValues[8].mBase);
        const float delta = ESM4::forceActorValueDelta(baseHealth, nonPlayerFloat(values, 8, base));
        auto life = found->second;
        life.mPhase = ESM4::ActorLifePhase::Alive;
        life.mRecoveryRemaining = 0;
        life.mKiller = {};
        values.mValues[8] = ESM4::changeActorValueModifier(values.mValues[8], values.mOwner, 8,
            ESM4::ActorValueModifier::Damage, delta);
        const float current = nonPlayerFloat(values, 8, base);
        if (delta < 0.f && current < 1.f)
        {
            life.mPhase = essential ? ESM4::ActorLifePhase::EssentialUnconscious : ESM4::ActorLifePhase::Dead;
            if (essential)
            {
                const auto recovery = ESM4::essentialRecoveryHealth(baseHealth, current, settings);
                life.mRecoveryRemaining = settings.mDelay;
                values.mValues[8] = ESM4::changeActorValueModifier(values.mValues[8], values.mOwner, 8,
                    ESM4::ActorValueModifier::Damage, recovery.mAdjustment);
            }
        }
        values.validate();
        life.validate();
        auto terminal = life.mPhase == ESM4::ActorLifePhase::Dead ? prepareLifeTransition(life, true) : std::nullopt;
        auto& stats = actor.getClass().getCreatureStats(actor);
        PreparedNonPlayerView prepared(actor, values, base, &life);
        std::swap(mActorValues.at(values.mActor), values);
        std::swap(found->second, life);
        if (found->second.mPhase != ESM4::ActorLifePhase::Alive)
            cancelActorActions(found->first);
        prepared.commit();
        // Revival passes through Alive even when its Health write immediately kills again.
        stats.setDeathAnimationFinished(false);
        if (terminal)
        {
            stopCombat(found->first);
            mPendingDeathEvents.swap(terminal->mEvents);
            mDeathCounts.swap(terminal->mCounts);
            ++mNextDeathEvent;
        }
    }

    void OblivionCombatService::prepareEssentialWake(ESM4::RuntimeActorValues& values,
        ESM4::RuntimeActorLife& life, bool essential, bool godMode,
        const ESM4::EssentialRecoverySettings& settings) const
    {
        const bool player = values.mOwner == ESM4::ActorValueOwner::Player;
        const auto current = [&]() {
            return player ? ESM4::composeActorValue(values.mValues[8], values.mOwner, values.mProcess)
                : nonPlayerFloat(values, 8, findActorBase(values.mBase));
        };
        const auto restoreHealth = [&]() {
            const auto recovery = ESM4::essentialRecoveryHealth(
                ESM4::combatBaseValue(values.mValues[8].mBase), current(), settings);
            if (player && godMode && recovery.mAdjustment < 0.f)
                return false;
            values.mValues[8] = ESM4::changeActorValueModifier(values.mValues[8], values.mOwner, 8,
                ESM4::ActorValueModifier::Damage, recovery.mAdjustment);
            return recovery.mAdjustment < 0.f;
        };
        // Original wake changes life to Alive before its Damage-channel write.
        // A negative write can immediately enter death again; prepare the whole
        // result before exposing any intermediate life/value state to readers.
        life.mPhase = ESM4::ActorLifePhase::Alive;
        life.mRecoveryRemaining = 0;
        life.mKiller = {};
        if (restoreHealth() && current() < 1.f)
        {
            life.mPhase = essential ? ESM4::ActorLifePhase::EssentialUnconscious : ESM4::ActorLifePhase::Dead;
            if (essential)
            {
                life.mRecoveryRemaining = settings.mDelay;
                restoreHealth(); // The new unconscious phase suppresses another health reaction.
            }
        }
        values.validate();
        life.validate();
    }

    bool OblivionCombatService::advanceNonPlayerEssentialRecovery(const MWWorld::Ptr& actor,
        float frameSeconds, std::int8_t knockedState, bool essential,
        const ESM4::EssentialRecoverySettings& settings)
    {
        auto values = nonPlayerValues(actor);
        const auto found = mActorLife.find(values.mActor);
        if (found == mActorLife.end())
            throw std::invalid_argument("native essential recovery requires initialized lifecycle");
        const auto tick = ESM4::advanceEssentialRecovery(found->second.mRecoveryRemaining, frameSeconds,
            found->second.mPhase == ESM4::ActorLifePhase::EssentialUnconscious, knockedState);
        if (!tick.mRecover)
        {
            found->second.mRecoveryRemaining = tick.mRemaining;
            return false;
        }
        auto life = found->second;
        prepareEssentialWake(values, life, essential, false, settings);
        auto terminal = life.mPhase == ESM4::ActorLifePhase::Dead ? prepareLifeTransition(life) : std::nullopt;
        PreparedNonPlayerView prepared(actor, values, findActorBase(values.mBase), &life);
        std::swap(mActorValues.at(values.mActor), values);
        std::swap(found->second, life);
        if (found->second.mPhase != ESM4::ActorLifePhase::Alive)
            cancelActorActions(found->first);
        prepared.commit();
        if (terminal)
        {
            stopCombat(found->first);
            mPendingDeathEvents.swap(terminal->mEvents);
            mDeathCounts.swap(terminal->mCounts);
            ++mNextDeathEvent;
        }
        return true;
    }

    bool OblivionCombatService::advancePlayerEssentialRecovery(MWWorld::Player& player,
        float frameSeconds, std::int8_t knockedState, bool essential,
        const ESM4::EssentialRecoverySettings& settings, bool godMode)
    {
        auto values = playerValues();
        const auto found = mActorLife.find(values.mActor);
        if (found == mActorLife.end())
            throw std::invalid_argument("native essential recovery requires initialized lifecycle");
        const auto tick = ESM4::advanceEssentialRecovery(found->second.mRecoveryRemaining, frameSeconds,
            found->second.mPhase == ESM4::ActorLifePhase::EssentialUnconscious, knockedState);
        if (!tick.mRecover)
        {
            found->second.mRecoveryRemaining = tick.mRemaining;
            return false;
        }
        auto life = found->second;
        prepareEssentialWake(values, life, essential, godMode, settings);
        auto terminal = life.mPhase == ESM4::ActorLifePhase::Dead ? prepareLifeTransition(life) : std::nullopt;
        const auto ptr = player.getPlayer();
        OblivionActorProjection prepared(ptr.getClass().getNpcStats(ptr),
            actorProjection(values, nullptr, &life, mPlayerApparelModifiers));
        std::swap(mActorValues.at(values.mActor), values);
        std::swap(found->second, life);
        if (found->second.mPhase != ESM4::ActorLifePhase::Alive)
            cancelActorActions(found->first);
        prepared.commit();
        if (terminal)
        {
            stopCombat(found->first);
            mPendingDeathEvents.swap(terminal->mEvents);
            mDeathCounts.swap(terminal->mCounts);
            ++mNextDeathEvent;
        }
        return true;
    }

    const ESM4::RuntimeActorLife* OblivionCombatService::findActorLife(const ESM::FormKey& actor) const
    {
        const auto found = mActorLife.find(actor);
        return found == mActorLife.end() ? nullptr : &found->second;
    }

    std::int32_t OblivionCombatService::getDeadCount(const ESM::FormKey& base) const
    {
        const auto found = mDeathCounts.find(base);
        if (found == mDeathCounts.end())
            return 0;
        const std::int32_t count = found->second;
        return count >= 32768 ? count - 65536 : count;
    }

    std::optional<float> OblivionCombatService::findActorBreath(const ESM::FormKey& actor) const
    {
        const auto found = mActorBreath.find(actor);
        return found == mActorBreath.end() ? std::nullopt : std::optional(found->second);
    }

    std::optional<ESM4::TimedKnockbackState> OblivionCombatService::actorKnockback(const ESM::FormKey& actor) const
    {
        const auto found = mActorKnockback.find(actor);
        return found == mActorKnockback.end() ? std::nullopt : std::optional(found->second);
    }

    bool OblivionCombatService::applyTimedKnockback(
        const ESM::FormKey& actor, const std::array<float, 3>& worldVector, float duration)
    {
        const auto previous = actorKnockback(actor).value_or(ESM4::TimedKnockbackState{});
        const auto next = ESM4::replaceNativeKnockback(previous, worldVector, duration);
        if (next == previous)
            return false;
        mActorKnockback.insert_or_assign(actor, next);
        return true;
    }

    bool OblivionCombatService::syncActorKnockback(const ESM::FormKey& actor,
        const ESM4::TimedKnockbackState& expected, const ESM4::TimedKnockbackState& updated)
    {
        const auto found = mActorKnockback.find(actor);
        if (found == mActorKnockback.end() || found->second != expected)
            return false;
        // Validate before publication without modifying either input.
        auto checked = updated;
        ESM4::advanceNativeKnockback(checked, 0);
        if (updated.mRemaining == 0 && updated.mAcceleration == std::array<float, 3>{})
            mActorKnockback.erase(found);
        else
            found->second = updated;
        return true;
    }

    std::optional<ESM4::RuntimeActorRagdoll> OblivionCombatService::actorRagdoll(const ESM::FormKey& actor) const
    {
        const auto found = mActorRagdolls.find(actor);
        return found == mActorRagdolls.end() ? std::nullopt : std::optional(found->second);
    }

    namespace
    {
        void validatePhysicalPoseUpdate(const std::optional<ESM4::RuntimeActorRagdoll>& expected,
            const std::optional<ESM4::RuntimeActorRagdoll>& updated,
            const ESM4::RuntimeActorValues* values, const ESM4::RuntimeActorLife* life)
        {
            updated->validate();
            if (!values || !life
                || values->mBase != updated->mBase || life->mBase != updated->mBase)
                throw std::invalid_argument("native physical pose requires a matching actor/base/lifecycle owner");
            if (expected)
            {
                if (expected->mBase != updated->mBase || expected->mModel != updated->mModel
                    || expected->mAssetHash != updated->mAssetHash || expected->mBodies.size() != updated->mBodies.size())
                    throw std::invalid_argument("native physical pose cannot replace a bound asset");
                for (std::size_t i = 0; i < expected->mBodies.size(); ++i)
                    if (expected->mBodies[i].mRecord != updated->mBodies[i].mRecord
                        || expected->mBodies[i].mNodeRecord != updated->mBodies[i].mNodeRecord)
                        throw std::invalid_argument("native physical pose cannot replace a bound body identity");
            }
        }
    }

    struct OblivionCombatService::PreparedActorRagdollUpdate::Impl
    {
        OblivionCombatService* mOwner;
        std::weak_ptr<const char> mIdentity;
        ESM::FormKey mActor;
        std::optional<ESM4::RuntimeActorRagdoll> mExpected;
        std::optional<ESM4::RuntimeActorValues> mValues;
        std::optional<ESM4::RuntimeActorLife> mLife;
        std::map<ESM::FormKey, ESM4::RuntimeActorRagdoll> mNext;
        bool mCommitted = false;
    };

    OblivionCombatService::PreparedActorRagdollUpdate::PreparedActorRagdollUpdate(std::unique_ptr<Impl> impl)
        : mImpl(std::move(impl)) {}
    OblivionCombatService::PreparedActorRagdollUpdate::~PreparedActorRagdollUpdate() = default;

    bool OblivionCombatService::PreparedActorRagdollUpdate::isValid() const noexcept
    {
        return mImpl && !mImpl->mIdentity.expired() && mImpl->mOwner->validateActorRagdollUpdate(*this);
    }

    bool OblivionCombatService::PreparedActorRagdollUpdate::commit() noexcept
    {
        return mImpl && !mImpl->mIdentity.expired() && mImpl->mOwner->commitActorRagdollUpdate(*this);
    }

    std::unique_ptr<OblivionCombatService::PreparedActorRagdollUpdate>
    OblivionCombatService::prepareActorRagdollUpdate(const ESM::FormKey& actor,
        const std::optional<ESM4::RuntimeActorRagdoll>& expected,
        const std::optional<ESM4::RuntimeActorRagdoll>& updated)
    {
        const auto found = mActorRagdolls.find(actor);
        if (expected ? found == mActorRagdolls.end() || found->second != *expected
                     : found != mActorRagdolls.end())
            return {};
        auto data = std::make_unique<PreparedActorRagdollUpdate::Impl>();
        data->mOwner = this;
        data->mActor = actor;
        data->mExpected = expected;
        if (updated)
        {
            const auto* values = findActorValues(actor);
            const auto* life = findActorLife(actor);
            validatePhysicalPoseUpdate(expected, updated, values, life);
            data->mValues = *values;
            data->mLife = *life;
            data->mNext.emplace(actor, *updated);
        }
        if (!mPreparedRagdollIdentity.mValue)
            mPreparedRagdollIdentity.mValue = std::make_shared<const char>();
        data->mIdentity = mPreparedRagdollIdentity.mValue;
        return std::unique_ptr<PreparedActorRagdollUpdate>(new PreparedActorRagdollUpdate(std::move(data)));
    }

    bool OblivionCombatService::validateActorRagdollUpdate(const PreparedActorRagdollUpdate& update) const noexcept
    {
        const auto* data = update.mImpl.get();
        if (!data || data->mOwner != this || data->mCommitted || data->mIdentity.expired()
            || data->mIdentity.lock() != mPreparedRagdollIdentity.mValue)
            return false;
        const auto found = mActorRagdolls.find(data->mActor);
        if (data->mExpected ? found == mActorRagdolls.end() || found->second != *data->mExpected
                            : found != mActorRagdolls.end())
            return false;
        if (!data->mNext.empty())
        {
            const auto* values = findActorValues(data->mActor);
            const auto* life = findActorLife(data->mActor);
            if (!values || !life || *values != *data->mValues || *life != *data->mLife) return false;
        }
        return true;
    }

    bool OblivionCombatService::commitActorRagdollUpdate(PreparedActorRagdollUpdate& update) noexcept
    {
        static_assert(std::is_nothrow_swappable_v<ESM4::RuntimeActorRagdoll>);
        if (!validateActorRagdollUpdate(update)) return false;
        auto& data = *update.mImpl;
        const auto found = mActorRagdolls.find(data.mActor);
        if (data.mNext.empty())
        {
            if (found != mActorRagdolls.end()) mActorRagdolls.erase(found);
        }
        else if (found == mActorRagdolls.end())
            mActorRagdolls.insert(data.mNext.extract(data.mNext.begin()));
        else
            std::swap(found->second, data.mNext.begin()->second);
        data.mCommitted = true;
        mPreparedRagdollIdentity.mValue.reset();
        return true;
    }

    bool OblivionCombatService::syncActorRagdoll(const ESM::FormKey& actor,
        const std::optional<ESM4::RuntimeActorRagdoll>& expected,
        const std::optional<ESM4::RuntimeActorRagdoll>& updated)
    {
        const auto found = mActorRagdolls.find(actor);
        if (expected ? found == mActorRagdolls.end() || found->second != *expected
                     : found != mActorRagdolls.end())
            return false;
        if (!updated)
        {
            if (found != mActorRagdolls.end())
                mActorRagdolls.erase(found);
            mPreparedRagdollIdentity.mValue.reset();
            return true;
        }
        validatePhysicalPoseUpdate(expected, updated, findActorValues(actor), findActorLife(actor));
        auto candidate = *updated;
        if (found == mActorRagdolls.end())
            mActorRagdolls.emplace(actor, std::move(candidate));
        else
        {
            static_assert(std::is_nothrow_swappable_v<ESM4::RuntimeActorRagdoll>);
            std::swap(found->second, candidate);
        }
        mPreparedRagdollIdentity.mValue.reset();
        return true;
    }

    bool OblivionCombatService::syncActorRagdolls(const PhysicalPoseUpdates& updates)
    {
        // Check the entire compare-and-swap input before validating updates or
        // allocating a candidate. No stale later owner can publish an earlier one.
        for (const auto& [actor, update] : updates)
        {
            const auto found = mActorRagdolls.find(actor);
            if (update.first ? found == mActorRagdolls.end() || found->second != *update.first
                             : found != mActorRagdolls.end())
                return false;
        }
        for (const auto& [actor, update] : updates)
            if (update.second)
                validatePhysicalPoseUpdate(
                    update.first, update.second, findActorValues(actor), findActorLife(actor));
        if (updates.empty())
            return true;
        auto candidate = mActorRagdolls;
        for (const auto& [actor, update] : updates)
        {
            if (update.second)
                candidate.insert_or_assign(actor, *update.second);
            else
                candidate.erase(actor);
        }
        // All validation and allocations have finished. Unmentioned owners,
        // actor values/life, action IDs, and events retain their live authority.
        static_assert(noexcept(mActorRagdolls.swap(candidate)));
        mActorRagdolls.swap(candidate);
        mPreparedRagdollIdentity.mValue.reset();
        return true;
    }

    void OblivionCombatService::capture(ESM4::RuntimeState& state) const
    {
        const bool reputation = std::any_of(mActorValues.begin(), mActorValues.end(),
            [](const auto& entry) { return entry.second.mReputation.has_value(); });
        if (reputation && (state.mVersion < 46 || state.mPlayer.mActorValues.contains("infamy")))
            throw std::invalid_argument("owned Player reputation requires v46 without legacy Infamy authority");
        if (state.mVersion < 42 && mCrimeContracts != ESM4::CrimeStateContracts{})
            throw std::invalid_argument("native crime contracts require an Oblivion v42+ save");
        if (state.mVersion == 42)
            for (const auto& incident : mCrimeContracts.mIncidents)
            {
                const double delta = incident.mOutcome.mBountyDelta;
                if (std::trunc(delta) != delta || (delta == 0 && std::signbit(delta))
                    || delta < std::numeric_limits<std::int32_t>::min()
                    || delta > std::numeric_limits<std::int32_t>::max())
                    throw std::invalid_argument("fractional crime bounty delta requires an Oblivion v43+ save");
            }
        if (state.mVersion < 44 && std::any_of(mActorValues.begin(), mActorValues.end(),
                [](const auto& entry) { return entry.second.mBounty.has_value(); }))
            throw std::invalid_argument("owned crime gold requires an Oblivion v44+ save");
        auto crime = mCrimeContracts;
        if (state.mProfile != ESM::GameProfile::Oblivion || state.mVersion < 8
            || state.mVersion > ESM4::CurrentRuntimeStateVersion)
            throw std::invalid_argument("native physical actions require an Oblivion v8+ save");
        if (state.mVersion < 28 && std::any_of(mMeleeStates.begin(), mMeleeStates.end(),
                [](const auto& entry) { return entry.second.mAiIntent.has_value(); }))
            throw std::invalid_argument("native melee AI intent requires an Oblivion v28+ save");
        if (state.mVersion < 27 && mCombatRngState != 1)
            throw std::invalid_argument("native combat random state requires an Oblivion v27+ save");
        if (state.mVersion < 30 && !mActorKnockback.empty())
            throw std::invalid_argument("native actor knockback requires an Oblivion v30+ save");
        if (state.mVersion < 72 && !mGetUpPlayback.empty())
            throw std::invalid_argument("GetUp playback ownership requires schema72");
        if (state.mVersion < 73 && std::any_of(mGetUpPlayback.begin(), mGetUpPlayback.end(),
                [](const auto& entry) { return !entry.second.mRequestSelections.empty(); }))
            throw std::invalid_argument("GetUp request selections require schema73");
        if (state.mVersion < 74 && std::any_of(mGetUpPlayback.begin(), mGetUpPlayback.end(),
                [](const auto& entry) { return !entry.second.mPendingRequests.empty(); }))
            throw std::invalid_argument("Pending GetUp requests require schema74");
        if (state.mVersion < 75 && std::any_of(mGetUpPlayback.begin(), mGetUpPlayback.end(),
                [](const auto& entry) { return entry.second.mPhysicalHit.has_value(); }))
            throw std::invalid_argument("Owned physical hit requires schema75");
        if (state.mVersion < 71 && !mGetUpIdles.empty())
            throw std::invalid_argument("selected GetUp IDLE ownership requires schema71");
        if (state.mVersion < 31 && !mActorRagdolls.empty())
            throw std::invalid_argument("native physical poses require an Oblivion v31+ save");
        if (state.mVersion < 39 && std::any_of(mBowStates.begin(), mBowStates.end(),
                [](const auto& entry) { return entry.second.mPlayerHoldLatched; }))
            throw std::invalid_argument("native Player bow hold latch requires an Oblivion v39+ save");
        if (state.mVersion < 38 && !mBowStates.empty())
            throw std::invalid_argument("native owned bow playback requires an Oblivion v38+ save");
        if (state.mVersion < 54 && std::any_of(mMeleeStates.begin(), mMeleeStates.end(),
                [](const auto& entry) { return entry.second.mReaction.has_value(); }))
            throw std::invalid_argument("native owned melee reactions require an Oblivion v54+ save");
        if (state.mVersion < 57 && std::any_of(mMeleeStates.begin(), mMeleeStates.end(),
                [](const auto& entry) { return entry.second.mFirstPerson.has_value(); }))
            throw std::invalid_argument("native first-person melee ownership requires an Oblivion v57+ save");
        if (state.mVersion < 61 && std::any_of(mMeleeStates.begin(), mMeleeStates.end(), [](const auto& entry) {
                return !entry.second.mHeldBlocks.empty()
                    || (entry.second.mFirstPerson && !entry.second.mFirstPerson->mHeldBlocks.empty());
            }))
            throw std::invalid_argument("native held-block cache history requires an Oblivion v61+ save");
        if (state.mVersion < 59 && std::any_of(mMeleeStates.begin(), mMeleeStates.end(), [](const auto& entry) {
                return entry.second.mPassiveSequence
                    || (entry.second.mFirstPerson && entry.second.mFirstPerson->mPassiveSequence);
            }))
            throw std::invalid_argument("native passive slot3 ownership requires an Oblivion v59+ save");
        if (state.mVersion < 55 && std::any_of(mMeleeStates.begin(), mMeleeStates.end(), [](const auto& entry) {
                return !entry.second.mRetiringSequences.empty()
                    || (entry.second.mReaction && entry.second.mReaction->mInactive);
            }))
            throw std::invalid_argument("native melee retirement ownership requires an Oblivion v55+ save");
        if (state.mVersion < 37 && mPlayerBowTimer)
            throw std::invalid_argument("native Player bow timer requires an Oblivion v37+ save");
        if (state.mVersion < 23 && (!mAnimationClocks.empty()
                || std::any_of(mMeleeStates.begin(), mMeleeStates.end(), [](const auto& entry) {
                    return entry.second.mStrike && entry.second.mStrike->mSequenceTiming.has_value();
                })))
            throw std::invalid_argument("native animation timing requires an Oblivion v23+ save");
        if (state.mVersion < 21 && !mMeleeStates.empty())
            throw std::invalid_argument("native melee state requires an Oblivion v21+ save");
        if (state.mVersion < 22)
            for (const auto& [actor, melee] : mMeleeStates)
                if (melee.mStrike && melee.mStrike->mOrdinaryPhase != ESM4::OrdinaryMeleePhase::Start)
                    throw std::invalid_argument("native ordinary melee phase requires an Oblivion v22+ save");
        if (state.mVersion < 20 && !mActionOwners.empty())
            throw std::invalid_argument("native physical action owners require an Oblivion v20+ save");
        if (state.mVersion < 9 && !mActorValues.empty())
            throw std::invalid_argument("native actor values require an Oblivion v9+ save");
        if (state.mVersion < 84 && std::ranges::any_of(mActorBases,
                [](const auto& entry) { return entry.second.mEssential.has_value(); }))
            throw std::invalid_argument("native essential base overrides require an Oblivion v84+ save");
        if (state.mVersion < 11 && !mActorBases.empty())
            throw std::invalid_argument("native actor base overrides require an Oblivion v11+ save");
        if (state.mVersion < 12 && (!mActorLife.empty() || !mPendingDeathEvents.empty() || mNextDeathEvent != 1))
            throw std::invalid_argument("native actor lifecycle requires an Oblivion v12+ save");
        if (state.mVersion < 13 && !mDeathCounts.empty())
            throw std::invalid_argument("native death counts require an Oblivion v13+ save");
        if (state.mVersion < 14 && !mActorBreath.empty())
            throw std::invalid_argument("native actor breath requires an Oblivion v14+ save");
        if (state.mVersion < 15 && !mCombatOpponents.empty())
            throw std::invalid_argument("native combat engagements require an Oblivion v15+ save");
        if (state.mVersion < 16 && (mActorManagerTime != 0.f || !mActorUpdateTimes.empty()))
            throw std::invalid_argument("native actor clocks require an Oblivion v16+ save");
        decltype(state.mNativeCombatEngagements) engagements;
        for (const auto& [actor, opponents] : mCombatOpponents)
            for (const auto& opponent : opponents)
                if (actor < opponent)
                    engagements.emplace(actor, opponent);
        auto breath = mActorBreath;
        auto updateTimes = mActorUpdateTimes;
        auto deathCounts = mDeathCounts;
        std::vector<ESM4::RuntimeActorLife> lives;
        lives.reserve(mActorLife.size());
        for (const auto& [key, life] : mActorLife)
            lives.push_back(life);
        std::vector<ESM4::RuntimeActorDeathEvent> events(mPendingDeathEvents.begin(), mPendingDeathEvents.end());
        std::vector<ESM4::RuntimeActorBaseOverride> bases;
        bases.reserve(mActorBases.size());
        for (const auto& [key, base] : mActorBases)
            bases.push_back(base);
        std::vector<ESM4::RuntimeActorValues> actors;
        actors.reserve(mActorValues.size());
        for (const auto& [key, actor] : mActorValues)
        {
            if (state.mVersion < 117 && !actor.mMeleeEnchantmentModifiers.empty())
                throw std::invalid_argument("native timed melee enchantments require an Oblivion v117+ save");
            if (state.mVersion < 113 && !actor.mFireWeakness.empty())
                throw std::invalid_argument("native fire weakness requires an Oblivion v113+ save");
            if (state.mVersion < 105 && !actor.mWeaponPoisonEffects.empty())
                throw std::invalid_argument("native timed poison requires an Oblivion v105+ save");
            if (state.mVersion < 94 && !actor.mPotionAttributeEffects.empty())
                throw std::invalid_argument("native potion attributes require an Oblivion v94+ save");
            if (state.mVersion < 93 && !actor.mScrollChameleon.empty())
                throw std::invalid_argument("native scroll Chameleon requires an Oblivion v93+ save");
            if (state.mVersion < 102)
                for (const auto& effect : actor.mIngredientRestoration)
                    if (effect.mActorValue == 5)
                        throw std::invalid_argument("ingredient Endurance restoration requires an Oblivion v102+ save");
            if (state.mVersion < 100)
                for (const auto& effect : actor.mIngredientRestoration)
                    if (effect.mActorValue != 10)
                        throw std::invalid_argument("ingredient Health drain requires an Oblivion v100+ save");
            if (state.mVersion < 98)
                for (const auto& effect : actor.mIngredientRestoration)
                    if (effect.mMagnitude != 5.f || effect.mDuration != 1.f)
                        throw std::invalid_argument("resolved ingredient potency requires an Oblivion v98+ save");
            if (state.mVersion < 92 && !actor.mIngredientRestoration.empty())
                throw std::invalid_argument("native ingredient restoration requires an Oblivion v92+ save");
            if (state.mVersion < 70 && !actor.mMeleeParalysis.empty())
                throw std::invalid_argument("native melee paralysis requires an Oblivion v70+ save");
            if (state.mVersion < 26 && actor.mProcessAction)
                throw std::invalid_argument("native process action requires an Oblivion v26+ save");
            if (state.mVersion < 25 && actor.mProcessKnockedState)
                throw std::invalid_argument("native process knocked state requires an Oblivion v25+ save");
            if (state.mVersion < 10 && actor.mPlayerFormValues)
                throw std::invalid_argument("native player form values require an Oblivion v10+ save");
            if (state.mVersion < 17 && actor.mNonPlayerFormHealth)
                throw std::invalid_argument("native nonplayer form Health requires an Oblivion v17+ save");
            if (state.mVersion < 18 && actor.mPassiveAbilities)
                throw std::invalid_argument("native passive ownership requires an Oblivion v18+ save");
            if (state.mVersion < 79 && actor.mLeveledContactSpells)
                throw std::invalid_argument("native leveled contact spells require an Oblivion v79+ save");
            if (state.mVersion < 78 && actor.mPassiveAbilities)
                for (const auto& ability : *actor.mPassiveAbilities)
                    if (ability.mSpellType != 4)
                        throw std::invalid_argument("native disease ownership requires an Oblivion v78+ save");
            if (state.mVersion < 19 && actor.mPassiveAbilities)
                for (const auto& ability : *actor.mPassiveAbilities)
                    for (const auto& effect : ability.mEffects)
                        if (effect.mInitialMagnitude)
                            throw std::invalid_argument("native passive initial magnitude requires an Oblivion v19+ save");
            actors.push_back(actor);
        }
        auto actions = mActions.capture();
        auto actionOwners = mActionOwners;
        if (state.mVersion < 77 && std::any_of(mMeleeStates.begin(), mMeleeStates.end(),
                [](const auto& entry) { return entry.second.mDodge.has_value(); }))
            throw std::invalid_argument("blocking dodge requires an Oblivion v77+ save");
        auto meleeStates = mMeleeStates;
        if (state.mVersion < 87 && !mSpellCasts.empty())
            throw std::invalid_argument("Pending native casts require schema87");
        auto spellCasts = mSpellCasts;
        auto bowStates = mBowStates;
        auto animationClocks = mAnimationClocks;
        auto knockback = mActorKnockback;
        auto ragdolls = mActorRagdolls;
        auto getupIdles = mGetUpIdles;
        auto getupPlayback = mGetUpPlayback;
        state.mCombatRngState = mCombatRngState;
        state.mNativeActorBases.swap(bases);
        state.mNativeActorValues.swap(actors);
        state.mPhysicalActions = std::move(actions);
        state.mNativeCrime = std::move(crime);
        state.mPhysicalActionOwners.swap(actionOwners);
        state.mNativeMeleeStates.swap(meleeStates);
        state.mNativeBowStates.swap(bowStates);
        state.mNativeSpellCasts.swap(spellCasts);
        state.mNativeAnimationClocks.swap(animationClocks);
        state.mNativePlayerBowTimer = mPlayerBowTimer;
        state.mNativeActorKnockback.swap(knockback);
        state.mNativeActorRagdolls.swap(ragdolls);
        state.mNativeGetUpIdles.swap(getupIdles);
        state.mNativeGetUpPlayback.swap(getupPlayback);
        state.mNativeActorLife.swap(lives);
        state.mNativeDeathCounts.swap(deathCounts);
        state.mNativeActorBreath.swap(breath);
        state.mNativeActorManagerTime = mActorManagerTime;
        state.mNativeActorUpdateTimes.swap(updateTimes);
        state.mNativeCombatEngagements.swap(engagements);
        state.mPendingDeathEvents.swap(events);
        state.mNextDeathEvent = mNextDeathEvent;
    }

    void OblivionCombatService::validateRestoredPlayerBinding() const
    {
        const auto playerKey = ESM::FormKey::dynamic("player", 1);
        for (const auto& [key, values] : mActorValues)
            if (values.mOwner == ESM4::ActorValueOwner::Player || key == playerKey)
                validatePlayerIdentity(values);
    }

    struct OblivionCombatService::PreparedRestoredActorState::Impl
    {
        OblivionCombatService* mTarget;
        OblivionCombatService mReplacement;
        std::optional<OblivionActorProjection> mPlayer;
        std::list<PreparedNonPlayerView> mResidents;

        explicit Impl(OblivionCombatService& target)
            : mTarget(&target) {}
    };

    OblivionCombatService::PreparedRestoredActorState::PreparedRestoredActorState(std::unique_ptr<Impl> impl)
        : mImpl(std::move(impl)) {}
    OblivionCombatService::PreparedRestoredActorState::~PreparedRestoredActorState() = default;
    OblivionCombatService::PreparedRestoredActorState::PreparedRestoredActorState(
        PreparedRestoredActorState&&) noexcept = default;
    OblivionCombatService::PreparedRestoredActorState&
    OblivionCombatService::PreparedRestoredActorState::operator=(PreparedRestoredActorState&&) noexcept = default;

    bool OblivionCombatService::PreparedRestoredActorState::commit() noexcept
    {
        if (!mImpl || !mImpl->mTarget)
            return false;
        static_assert(std::is_nothrow_move_assignable_v<OblivionCombatService>);
        *mImpl->mTarget = std::move(mImpl->mReplacement);
        if (mImpl->mPlayer)
            mImpl->mPlayer->commit();
        for (auto& view : mImpl->mResidents)
            view.commit();
        mImpl->mTarget = nullptr;
        return true;
    }

    OblivionCombatService::PreparedRestoredActorState OblivionCombatService::prepareRestoredActorState(
        OblivionCombatService&& replacement, std::span<const MWWorld::Ptr> residents, MWWorld::Player* player)
    {
        if (this == &replacement)
            throw std::invalid_argument("native restore replacement aliases live authority");
        replacement.validateRestoredPlayerBinding();
        auto plan = std::make_unique<PreparedRestoredActorState::Impl>(*this);
        auto& authority = replacement;
        if (const auto* values = authority.findActorValues(ESM::FormKey::dynamic("player", 1)))
        {
            if (!player || player->getPlayer().isEmpty())
                throw std::invalid_argument("native restore requires a ready Player view");
            const auto ptr = player->getPlayer();
            plan->mPlayer.emplace(ptr.getClass().getNpcStats(ptr),
                actorProjection(*values, authority.findActorBase(values->mBase),
                    authority.findActorLife(values->mActor), authority.mPlayerApparelModifiers));
        }
        std::map<ESM::FormKey, MWWorld::Ptr> seen;
        for (const auto& actor : residents)
        {
            if (actor.isEmpty())
                continue;
            const auto* values = authority.findActorValues(actor.getCellRef().getFormKey());
            if (!values || values->mOwner != ESM4::ActorValueOwner::NonPlayer)
                continue;
            // Validate even duplicate keys so a second conflicting live owner
            // cannot hide behind the first resident's identity.
            validateNonPlayerIdentity(actor, *values);
            const auto [owner, inserted] = seen.emplace(values->mActor, actor);
            if (!inserted)
            {
                if (owner->second != actor)
                    throw std::invalid_argument("native restore has multiple live owners for one actor key");
                continue;
            }
            plan->mResidents.emplace_back(actor, *values, authority.findActorBase(values->mBase),
                authority.findActorLife(values->mActor));
        }
        // Rejection must leave the caller's replacement intact for retry.
        plan->mReplacement = std::move(replacement);
        return PreparedRestoredActorState(std::move(plan));
    }

    void OblivionCombatService::installRestoredActorState(OblivionCombatService&& replacement,
        std::span<const MWWorld::Ptr> residents, MWWorld::Player* player)
    {
        auto plan = prepareRestoredActorState(std::move(replacement), residents, player);
        plan.commit();
    }

    void OblivionCombatService::restore(const ESM4::RuntimeState& state, const MWWorld::ESMStore& store)
    {
        state.validate();
        for (const auto& reference : state.mReferences)
            MWWorld::validateOblivionLevelledActor(store, reference);
        for (const auto& [actor, idle] : state.mNativeGetUpIdles)
        {
            const auto* record = store.search<ESM4::IdleAnimation>(idle.mIdle);
            if (!record || std::string_view(record->mModel.getOriginal()).substr(
                    0, record->mModel.getOriginal().find('\0')) != idle.mModel)
                throw std::invalid_argument("Saved GetUp IDLE differs from winning content");
        }
        for (const auto& [actor, graph] : state.mNativeGetUpPlayback)
        {
            for (const auto& [id, resource] : graph.mResources)
            {
                const auto* record = store.search<ESM4::IdleAnimation>(resource.mIdle);
                if (!record || std::string_view(record->mModel.getOriginal()).substr(
                        0, record->mModel.getOriginal().find('\0')) != resource.mModel)
                    throw std::invalid_argument("Saved GetUp graph IDLE differs from winning content");
            }
            for (const auto& [request, selection] : graph.mRequestSelections)
            {
                const auto* record = store.search<ESM4::IdleAnimation>(selection.mIdle);
                if (!record || std::string_view(record->mModel.getOriginal()).substr(
                        0, record->mModel.getOriginal().find('\0')) != selection.mModel)
                    throw std::invalid_argument("Saved GetUp request IDLE differs from winning content");
            }
            for (const auto& [request, pending] : graph.mPendingRequests)
            {
                const auto* record = store.search<ESM4::IdleAnimation>(pending.mIdle);
                if (!record || std::string_view(record->mModel.getOriginal()).substr(
                        0, record->mModel.getOriginal().find('\0')) != pending.mModel)
                    throw std::invalid_argument("Saved pending GetUp IDLE differs from winning content");
            }
        }
        for (const auto& actor : state.mNativeActorValues)
            if (actor.mOwner == ESM4::ActorValueOwner::Player && actor.mBuoyancy)
            {
                const auto& effect = *actor.mBuoyancy;
                const auto* spell = store.search<ESM4::Spell>(effect.mSpell);
                const auto profile = spell ? MWWorld::resolveOblivionBuoyancy(store, *spell) : std::nullopt;
                if (!profile || effect.mRemaining > profile->mDuration)
                    throw std::invalid_argument("Saved Buoyancy differs from its winning spell");
            }
            else if (actor.mOwner == ESM4::ActorValueOwner::NonPlayer)
            {
                nonPlayerContentIsCreature(actor, store);
                for (const auto& effect : actor.mFireWeakness)
                {
                    const auto* spell = store.search<ESM4::Spell>(effect.mSpell);
                    if (!spell || !MWWorld::resolveOblivionSelfFireWeakness(store, *spell)
                        || effect.mRemaining > spell->mEffects.front().mDuration)
                        throw std::invalid_argument("Saved fire weakness differs from its winning spell");
                }
                for (const auto& effect : actor.mSpellChameleon)
                {
                    const auto* spell = store.search<ESM4::Spell>(effect.mSpell);
                    const auto resolved = spell ? MWWorld::resolveOblivionScriptedUtilitySpell(store, *spell)
                                                : std::nullopt;
                    if (!resolved || resolved->mEffectCode != ESM::fourCC("CHML")
                        || effect.mMagnitude != resolved->mMagnitude || effect.mRemaining > spell->mEffects.front().mDuration)
                        throw std::invalid_argument("Saved spell Chameleon differs from its winning spell");
                }
            }
        std::map<ESM::FormKey, ESM::FormKey> combatStyleOverrides;
        for (const auto& base : state.mNativeActorBases)
        {
            const bool creature = base.mBase == ESM::FormKey::dynamic("player-base", 1)
                ? false : nativeBaseIsCreature(base.mBase, store);
            if (creature != (base.mKind == ESM4::ActorBaseKind::Creature))
                throw std::invalid_argument("native actor base override kind mismatch: " + base.mBase.serialize());
            if (base.mCombatStyle)
            {
                MWWorld::resolveOblivionCombatPolicy(
                    store, base.mBase, MWWorld::buildOblivionCombatDefaults(store), base.mCombatStyle);
                combatStyleOverrides.emplace(base.mBase, *base.mCombatStyle);
            }
            if (base.mClass)
            {
                const auto* cls = store.search<ESM4::Class>(*base.mClass);
                if (!cls || (cls->mFlags & ESM4::Rec_Deleted))
                    throw std::invalid_argument("saved actor class is unresolved");
            }
            if (base.mFactions)
                for (const auto& membership : *base.mFactions)
                {
                    const auto* faction = store.search<ESM4::Faction>(membership.mFaction);
                    if (!faction || (faction->mFlags & ESM4::Rec_Deleted))
                        throw std::invalid_argument("saved actor base faction is unresolved");
                }
        }
        for (const auto& [base, count] : state.mNativeDeathCounts)
            if (base != ESM::FormKey::dynamic("player-base", 1))
                nativeBaseIsCreature(base, store); // Requires an actual winning NPC/creature base.
        const auto validateLifeIdentity = [&](const ESM::FormKey& actor, const ESM::FormKey& base) {
            if (actor == state.mPlayer.mReference)
            {
                if (base != ESM::FormKey::dynamic("player-base", 1) && nativeBaseIsCreature(base, store))
                    throw std::invalid_argument("native player life requires an NPC base");
                return;
            }
            ESM4::RuntimeActorValues identity;
            identity.mActor = actor;
            identity.mBase = base;
            nonPlayerContentIsCreature(identity, store);
        };
        std::map<ESM::FormKey, ESM::FormKey> references;
        std::map<ESM::FormKey, ESM::FormKey> copiedCombatStyles;
        for (const auto& reference : state.mReferences)
        {
            references.emplace(reference.mKey, reference.mBase);
            if (const auto style = MWWorld::oblivionCopiedActorCombatStyle(reference))
            {
                MWWorld::resolveOblivionCombatPolicy(
                    store, reference.mBase, MWWorld::buildOblivionCombatDefaults(store), style);
                copiedCombatStyles.emplace(reference.mKey, *style);
            }
        }
        const auto validateSource = [&](const ESM::FormKey& source) {
            if (source.isNull() || source == state.mPlayer.mReference)
                return;
            const auto& base = references.at(source);
            // Authored traps and spell markers can kill an actor without
            // having actor values of their own. Validate the placed source
            // against winning content and keep it as the recorded killer.
            if (const auto* placed = store.search<ESM4::Reference>(source);
                placed && !(placed->mFlags & ESM4::Rec_Deleted) && placed->mBaseKey == base)
                return;
            validateLifeIdentity(source, base);
        };
        for (const auto& life : state.mNativeActorLife)
        {
            validateLifeIdentity(life.mActor, life.mBase);
            validateSource(life.mKiller);
        }
        for (const auto& event : state.mPendingDeathEvents)
            validateSource(event.mKiller);
        for (const auto& [owner, melee] : state.mNativeMeleeStates)
            if (melee.mAiIntent)
            {
                const auto values = std::find_if(state.mNativeActorValues.begin(), state.mNativeActorValues.end(),
                    [&](const auto& actor) { return actor.mActor == owner; });
                if (values == state.mNativeActorValues.end())
                    throw std::invalid_argument("restored native melee AI lacks actor authority");
                nonPlayerContentIsCreature(*values, store);
                std::optional<ESM::FormKey> styleOverride;
                if (const auto style = combatStyleOverrides.find(values->mBase); style != combatStyleOverrides.end())
                    styleOverride = style->second;
                if (const auto style = copiedCombatStyles.find(owner); style != copiedCombatStyles.end())
                    styleOverride = style->second;
                if (MWWorld::resolveOblivionCombatPolicy(store, values->mBase,
                        MWWorld::buildOblivionCombatDefaults(store), styleOverride).mStyle != melee.mAiIntent->mStyle)
                    throw std::invalid_argument("restored native melee AI style does not match the actor's combat policy");
            }
        restore(state);
    }

    void OblivionCombatService::restore(const ESM4::RuntimeState& state)
    {
        state.validate();
        auto crime = state.mNativeCrime;
        ESM4::ActionLedger actions;
        actions.restore(state.mPhysicalActions);
        auto actionOwners = state.mPhysicalActionOwners;
        auto meleeStates = state.mNativeMeleeStates;
        auto bowStates = state.mNativeBowStates;
        auto spellCasts = state.mNativeSpellCasts;
        auto animationClocks = state.mNativeAnimationClocks;
        auto knockback = state.mNativeActorKnockback;
        auto ragdolls = state.mNativeActorRagdolls;
        auto getupIdles = state.mNativeGetUpIdles;
        auto getupPlayback = state.mNativeGetUpPlayback;
        std::map<ESM::FormKey, ESM4::RuntimeActorValues> actors;
        for (const auto& actor : state.mNativeActorValues)
            actors.emplace(actor.mActor, actor);
        std::map<ESM::FormKey, ESM4::RuntimeActorBaseOverride> bases;
        for (const auto& base : state.mNativeActorBases)
            bases.emplace(base.mBase, base);
        for (const auto& [key, actor] : actors)
        {
            const auto base = bases.find(actor.mBase);
            if (base != bases.end())
            {
                auto resolved = actor;
                applyActorBase(resolved, &base->second);
                if (resolved != actor)
                    throw std::invalid_argument("native actor snapshot disagrees with shared base override: " + key.serialize());
            }
            // Scalar validation alone does not include integer AI views,
            // dynamic maxima or the NPC outer Magicka scale. Prepare these
            // for both Player and nonplayer snapshots before map replacement
            // or World mutations, including for unloaded actors.
            actorProjection(actor, base == bases.end() ? nullptr : &base->second);
        }
        decltype(mCombatOpponents) opponents;
        for (const auto& [first, second] : state.mNativeCombatEngagements)
        {
            opponents[first].insert(second);
            opponents[second].insert(first);
        }
        auto deathCounts = state.mNativeDeathCounts;
        auto breath = state.mNativeActorBreath;
        auto updateTimes = state.mNativeActorUpdateTimes;
        std::map<ESM::FormKey, ESM4::RuntimeActorLife> lives;
        for (const auto& life : state.mNativeActorLife)
            lives.emplace(life.mActor, life);
        std::deque<ESM4::RuntimeActorDeathEvent> events(state.mPendingDeathEvents.begin(), state.mPendingDeathEvents.end());
        mPreparedReleaseIdentity.mValue.reset();
        mPreparedRagdollIdentity.mValue.reset();
        mPreparedGetUpIdentity.mValue.reset();
        mGetUpLoadIdentity.mValue.reset();
        mActions = std::move(actions);
        mScriptDispositionPair.reset();
        mCombatRngState = state.mCombatRngState;
        std::swap(mCrimeContracts, crime);
        mActionOwners.swap(actionOwners);
        mMeleeStates.swap(meleeStates);
        mBowStates.swap(bowStates);
        mSpellCasts.swap(spellCasts);
        mAnimationClocks.swap(animationClocks);
        mPlayerBowTimer = state.mNativePlayerBowTimer;
        mActorKnockback.swap(knockback);
        mActorRagdolls.swap(ragdolls);
        mGetUpIdles.swap(getupIdles);
        mGetUpPlayback.swap(getupPlayback);
        mActorValues.swap(actors);
        mActorBases.swap(bases);
        mActorLife.swap(lives);
        mDeathCounts.swap(deathCounts);
        mActorBreath.swap(breath);
        mActorManagerTime = state.mNativeActorManagerTime;
        mActorUpdateTimes.swap(updateTimes);
        mCombatOpponents.swap(opponents);
        mPendingDeathEvents.swap(events);
        mNextDeathEvent = state.mNextDeathEvent;
    }
}
