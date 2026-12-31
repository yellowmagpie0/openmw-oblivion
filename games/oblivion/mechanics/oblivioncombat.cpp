#include <games/oblivion/world/enchanting.hpp>
#include <games/oblivion/world/oblivioninventoryidentity.hpp>
#include <games/oblivion/rules/crafting.hpp>
#include <components/esm3/loadench.hpp>
#include <games/oblivion/rules/magicapplication.hpp>
#include <components/esm4/effectprofiles.hpp>
#include <games/oblivion/rules/processcodes.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <apps/openmw/mwmechanics/statprojection.hpp>
#include <games/oblivion/mechanics/projectstat.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/rules/ingredientuse.hpp>
#include <games/oblivion/world/oblivionlevelled.hpp>
#include <games/oblivion/world/oblivionhealthability.hpp>
#include <games/oblivion/rules/projectilerules.hpp>
#include "combatprojection.hpp"
#include <components/esm4/loadspel.hpp>

#include <components/esm4/loadlvsp.hpp>

#include <games/oblivion/rules/masteryrules.hpp>
#include "oblivionmelee.hpp"
#include <components/esm4/loadcrea.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <games/oblivion/world/oblivionspawn.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <games/oblivion/world/oblivionspelloverrides.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadclot.hpp>
#include <components/esm4/loadench.hpp>
#include <components/esm4/common.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadidle.hpp>

#include <games/oblivion/state/runtimestate.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>
#include <games/oblivion/rules/nativeclampsequence.hpp>
#include <games/oblivion/rules/nativesequencedeactivation.hpp>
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

#include <games/oblivion/classes/esm4creaturedata.hpp>

#include <games/oblivion/rules/physicalcombat.hpp>
#include <components/esm4/ability.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadclas.hpp>
#include <components/esm4/loadfact.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/ptr.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <components/esm4/loadachr.hpp>

#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwmechanics/npcstats.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <games/oblivion/world/oblivioncombatdata.hpp>
#include <games/oblivion/rules/weaponenchantment.hpp>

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

        void changeMeleeParalysisModifier(ESM4::RuntimeActorValues& values,
            ESM4::ActorValueModifier category, float delta)
        {
            // LowProcess's Maximum writer is a no-op. Damage zero still
            // uses ordinary sparse storage, rather than allocating zero.
            if (values.mOwner == ESM4::ActorValueOwner::NonPlayer
                && values.mProcess == ESM4::ActorValueProcess::Low
                && category == ESM4::ActorValueModifier::Maximum)
                return;
            values.mValues[ESM4::AV::Paralysis] = ESM4::changeActorValueModifier(
                values.mValues[ESM4::AV::Paralysis], values.mOwner, ESM4::AV::Paralysis, category, delta);
        }

        float statModifierDelta(const ESM4::RuntimeActorValues& values, std::uint8_t value,
            ESM4::ActorValueModifier modifier, float requested)
        {
            if (!(ESM4::AV::isAttribute(value) || (value >= ESM4::AV::Armorer && value <= ESM4::AV::Responsibility))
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
            if (value >= ESM4::AV::Count || value == ESM4::AV::Encumbrance || value == ESM4::AV::Paralysis)
                throw std::invalid_argument("native nonplayer scalar query excludes inventory Encumbrance and process Paralysis");
        }

        std::uint8_t nonPlayerValueIndex(bool creature, std::uint8_t value)
        {
            validateNonPlayerQuery(value);
            if (!creature)
                return value;
            // Original Creature runtime getter AND modifier wrappers alias
            // Marksman to Combat, unlike the base-form skill-group lookup.
            if ((value >= ESM4::AV::Armorer && value <= ESM4::AV::HeavyArmor) || value == ESM4::AV::Marksman)
                return ESM4::AV::Armorer;
            if (value >= ESM4::AV::Alchemy && value <= ESM4::AV::Restoration)
                return ESM4::AV::Alchemy;
            if (value >= ESM4::AV::Acrobatics && value <= ESM4::AV::Speechcraft)
                return ESM4::AV::Acrobatics;
            return value;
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
            if (!integerBase && value == ESM4::AV::Health)
                integerBase = values.mNonPlayerFormHealth;
            const auto current = integerBase
                ? ESM4::composeNonPlayerActorValue(*integerBase, values.mValues[value].mModifiers, values.mProcess)
                : ESM4::composeActorValue(values.mValues[value], values.mOwner, values.mProcess);
            if (value != ESM4::AV::Magicka)
                return current;
            const auto multiplier
                = ESM4::composeActorValue(values.mValues[ESM4::AV::MagickaMultiplier], values.mOwner, values.mProcess);
            return ESM4::scaleNpcMagicka(current, multiplier);
        }

        std::int32_t composeNonPlayerInteger(const ESM4::RuntimeActorValues& values, std::uint8_t value,
            const ESM4::RuntimeActorBaseOverride* base)
        {
            const auto& state = values.mValues[value];
            const auto override = integerBaseOverride(base, value);
            const auto integerBase = override ? *override : value == ESM4::AV::Health && values.mNonPlayerFormHealth
                ? *values.mNonPlayerFormHealth : ESM4::combatBaseValue(state.mBase);
            const auto current = ESM4::composeIntegerActorValue(
                integerBase, state.mModifiers, values.mOwner, values.mProcess);
            if (value != ESM4::AV::Magicka)
                return current;
            const auto multiplier
                = ESM4::composeActorValue(values.mValues[ESM4::AV::MagickaMultiplier], values.mOwner, values.mProcess);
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
            if (value >= ESM4::AV::Count || value == ESM4::AV::Encumbrance)
                throw std::invalid_argument("native player scalar query excludes inventory Encumbrance");
        }

        std::int32_t composeParalysisInteger(const ESM4::RuntimeActorValues& values,
            const ESM4::RuntimeActorBaseOverride* base)
        {
            if (values.mOwner != ESM4::ActorValueOwner::Player)
                return composeNonPlayerInteger(values, ESM4::AV::Paralysis, base);
            const auto& state = values.mValues[ESM4::AV::Paralysis];
            return ESM4::composeIntegerActorValue(ESM4::combatBaseValue(state.mBase),
                state.mModifiers, values.mOwner, values.mProcess);
        }

        void advanceBuoyancy(ESM4::RuntimeActorValues& values, float elapsed, bool dead)
        {
            if (!values.mBuoyancy) return;
            auto& effect = *values.mBuoyancy;
            effect.mRemaining -= elapsed;
            if (!dead && effect.mRemaining > 0) return;
            values.mValues[ESM4::AV::Encumbrance]
                = ESM4::changeActorValueModifier(values.mValues[ESM4::AV::Encumbrance], values.mOwner,
                    ESM4::AV::Encumbrance, ESM4::ActorValueModifier::Maximum, effect.mMagnitude);
            values.mValues[ESM4::AV::WaterBreathing]
                = ESM4::changeActorValueModifier(values.mValues[ESM4::AV::WaterBreathing], values.mOwner,
                    ESM4::AV::WaterBreathing, ESM4::ActorValueModifier::Maximum, -1.f);
            values.mBuoyancy.reset();
        }

        void advanceFrostShell(ESM4::RuntimeActorValues& values, float elapsed, bool dead)
        {
            if (!values.mFrostShell) return;
            auto& effect = *values.mFrostShell;
            effect.mRemaining -= elapsed;
            if (!dead && effect.mRemaining > 0) return;
            for (const auto av : std::array{ ESM4::AV::DefendBonus, ESM4::AV::ResistFrost })
                values.mValues[av] = ESM4::changeActorValueModifier(values.mValues[av], values.mOwner, av,
                    ESM4::ActorValueModifier::Maximum, -effect.mMagnitude);
            Log(Debug::Info) << "M16 Frost Shell expired: scroll=" << effect.mSpell.serialize();
            values.mFrostShell.reset();
        }

        void advanceFortifyEffects(ESM4::RuntimeActorValues& values, float elapsed, bool dead,
            const ESM4::RuntimeActorBaseOverride* base)
        {
            std::erase_if(values.mFortifyEffects, [&](auto& effect) {
                effect.mRemaining -= elapsed;
                if (!dead && effect.mRemaining > 0)
                    return false;
                const auto av = effect.mActorValue;
                const auto health = [&] {
                    return values.mOwner == ESM4::ActorValueOwner::Player
                        ? ESM4::composeActorValue(values.mValues[ESM4::AV::Health], values.mOwner, values.mProcess)
                        : nonPlayerFloat(values, ESM4::AV::Health, base);
                };
                const bool preserveLife = !dead && av == ESM4::AV::Health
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
            if (av == ESM4::AV::Health || av == ESM4::RuntimeMeleeEnchantmentModifier::TurnUndead)
                return; // Damage and fear use the timer without changing Maximum.
            values.mValues[av] = ESM4::changeActorValueModifier(
                values.mValues[av], values.mOwner, av, ESM4::ActorValueModifier::Maximum, delta);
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

        template <class Id>
        void addNativeApparelModifiers(std::span<float> modifiers, const MWWorld::ESMStore& store, const Id& id)
        {
            ESM::FormId enchantmentId;
            if (const auto* armor = store.get<ESM4::Armor>().search(id))
                enchantmentId = armor->mEnchantment;
            else if (const auto* clothing = store.get<ESM4::Clothing>().search(id))
                enchantmentId = clothing->mEnchantment;
            if (enchantmentId.isZeroOrUnset())
                return;
            const auto* enchantment = store.get<ESM4::Enchantment>().search(enchantmentId);
            if (enchantment && enchantment->mData
                && static_cast<MWWorld::OblivionEnchantmentType>(enchantment->mData->mType)
                    == MWWorld::OblivionEnchantmentType::Apparel)
                ESM4::addApparelModifiers(modifiers, enchantment->mEffects);
        }

        float wornResistance(const MWWorld::Ptr& actor, std::uint8_t value, ESM4::ActorValueProcess process)
        {
            // Live inventory owns these constant effects. Like other maximum modifiers they
            // apply only during active processing and must never accumulate in the save.
            if (value < ESM4::AV::ResistFire || value > ESM4::AV::ResistShock
                || process != ESM4::ActorValueProcess::Active || actor.getType() != ESM::REC_NPC_4 || !actor.isInCell())
                return 0.f;
            const auto* world = MWBase::Environment::get().getWorldOrNull();
            if (!world)
                return 0.f;
            const auto& store = world->getStore();
            const auto& inventory = actor.getClass().getInventoryStore(actor);
            std::array<float, ESM4::AV::Count> modifiers{};
            for (int slot = 0; slot < MWWorld::InventoryStore::Slots; ++slot)
            {
                const auto worn = inventory.getSlot(slot);
                if (worn == inventory.end() || worn->getCellRef().getCount() <= 0
                    || worn->getCellRef().getNativeItemCondition() == 0.f)
                    continue;
                const auto id = MWWorld::OblivionProfileServices::nativeItemId(store, worn->getCellRef().getRefId());
                addNativeApparelModifiers(modifiers, store, id);
            }
            return modifiers[value];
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
            std::copy_n(values.mValues.begin(), input.mAttributes.size(), input.mAttributes.begin());
            std::copy_n(values.mValues.begin() + ESM4::AV::Armorer, input.mSkills.size(), input.mSkills.begin());
            if (values.mOwner == ESM4::ActorValueOwner::Player)
            {
                for (std::size_t i = 0; i < input.mSkills.size(); ++i)
                    input.mSkills[i] = playerValueWithApparel(values, ESM4::AV::skillId(i), apparelModifiers);
                for (std::size_t i = 0; i < input.mAttributes.size(); ++i)
                    input.mAttributes[i] = playerValueWithApparel(values, i, apparelModifiers);
            }
            input.mAiSettings.emplace();
            constexpr std::array<std::uint8_t, ESM4::AV::AiSettingCount> aiValues{ ESM4::AV::Energy,
                ESM4::AV::Aggression, ESM4::AV::Confidence, ESM4::AV::Responsibility };
            for (std::size_t i = 0; i < aiValues.size(); ++i)
            {
                (*input.mAiSettings)[i] = values.mValues[aiValues[i]];
                // Restore also prepares unloaded actors, without constructing
                // a class target. Reject an unsupported integer AI projection
                // before authority maps can be replaced.
                Stat<int> checked;
                Oblivion::projectStat(checked, (*input.mAiSettings)[i], values.mOwner, values.mProcess);
            }
            for (std::size_t i = 0; i < input.mDynamic.size(); ++i)
            {
                const auto value = values.mOwner == ESM4::ActorValueOwner::Player
                    ? playerValueWithApparel(values, ESM4::AV::Health + i, apparelModifiers)
                    : values.mValues[ESM4::AV::Health + i];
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
                        : nonPlayerFloat(values, static_cast<std::uint8_t>(ESM4::AV::Health + i), base)};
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
                if (values.mOwner == ESM4::ActorValueOwner::Player && av >= ESM4::AV::Health && av <= ESM4::AV::Fatigue)
                {
                    validatePlayerIdentity(values);
                    (*values.mPlayerFormValues)[av - ESM4::AV::Health] = std::get<std::int32_t>(entry.mValue);
                    continue; // Derived player bases require winning settings.
                }
                const float resolved = static_cast<float>(ESM4::actorBaseValueInteger(entry));
                values.mValues[av].mBase = resolved;
                if (av == ESM4::AV::Health && values.mNonPlayerFormHealth)
                    values.mNonPlayerFormHealth = std::get<std::int32_t>(entry.mValue);
                if (base->mKind == ESM4::ActorBaseKind::Creature && av >= ESM4::AV::Armorer
                    && av <= ESM4::AV::Acrobatics)
                    for (std::size_t i = av + 1; i < static_cast<std::size_t>(av) + ESM4::AV::SkillsPerSpecialization;
                        ++i)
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
                mSkills[i] = nonPlayerFloat(values, nonPlayerValueIndex(true, ESM4::AV::skillId(i)));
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
            mAttributeTargets[i] = &StatProjection::attribute(target, ESM::Attribute::indexToRefId(i));
            Oblivion::projectStat(mAttributes[i], input.mAttributes[i], input.mOwner, input.mProcess);
        }
        if (input.mAiSettings)
        {
            mAiSettings.emplace();
            for (std::size_t i = 0; i < mAiSettings->size(); ++i)
                Oblivion::projectStat((*mAiSettings)[i], (*input.mAiSettings)[i], input.mOwner, input.mProcess);
        }
        for (std::size_t i = 0; i < input.mDynamic.size(); ++i)
            mDynamic[i].setNativeProjection(input.mDynamic[i][0], input.mDynamic[i][1], input.mDynamic[i][2]);
        if (npc)
        {
            const auto& ids = MWWorld::oblivionSkillIds();
            for (std::size_t i = 0; i < ids.size(); ++i)
            {
                mSkillTargets[i] = &StatProjection::skill(*npc, ids[i]);
                Oblivion::projectStat(mSkills[i], input.mSkills[i], input.mOwner, input.mProcess);
            }
        }
    }

    bool OblivionActorProjection::commit() noexcept
    {
        if (mCommitted)
            return false;
        for (std::size_t i = 0; i < mAttributes.size(); ++i)
            StatProjection::publish(*mAttributeTargets[i], mAttributes[i]);
        for (std::size_t i = 0; i < mSkills.size(); ++i)
            if (mSkillTargets[i])
                StatProjection::publish(*mSkillTargets[i], mSkills[i]);
        StatProjection::publish(mTarget, mDynamic, mAiSettings, mParalyzed);
        if (mLife)
        {
            const bool dead = *mLife == ESM4::ActorLifePhase::Dead;
            const bool essential = *mLife == ESM4::ActorLifePhase::EssentialUnconscious;
            auto life = StatProjection::life(mTarget);
            if (mTarget.isDead() != dead)
                life.mDeathAnimationFinished = false;
            if (dead || (life.mEssentialUnconscious && !essential))
            {
                life.mKnockdown = false;
                life.mKnockdownOneFrame = false;
                life.mKnockdownOverOneFrame = false;
            }
            life.mNativeDead = dead;
            life.mDead = dead;
            life.mEssentialUnconscious = essential;
            StatProjection::publish(mTarget, life);
        }
        if (mOwnsBounty && mNpcTarget)
            StatProjection::bounty(*mNpcTarget, mBounty);
        if (mOwnsReputation && mNpcTarget)
            StatProjection::reputation(*mNpcTarget, mReputation);
        mCommitted = true;
        return true;
    }

    struct OblivionActorLifeAdoption::Impl
    {
        OblivionCombatService& mService;
        ESM::FormKey mActor;
        CreatureStats& mTarget;
        StatProjection::Life mBefore;
        bool mCommitted = false;

        Impl(OblivionCombatService& service, const ESM::FormKey& actor, CreatureStats& target)
            : mService(service)
            , mActor(actor)
            , mTarget(target)
            , mBefore(StatProjection::life(target))
        {
        }

        ~Impl()
        {
            if (mCommitted)
                return;
            // Native writers prepare all fallible work before publishing AVs.
            // Adoption changes only this life node and these projection flags.
            mService.mActorLife.erase(mActor);
            StatProjection::publish(mTarget, mBefore);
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
            || actor.getRefData().getModelCollisionFlag());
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
            values->second.mProcessAction = ESM4::ProcessAction::Idle;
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
            values->second.mProcessAction = ESM4::ProcessAction::Idle;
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
            && (found->second.mProcessAction == ESM4::ProcessAction::AttackWindup
                || found->second.mProcessAction
                    == (counter ? ESM4::ProcessAction::Block : ESM4::ProcessAction::AttackRelease)))
            found->second.mProcessAction = ESM4::ProcessAction::Idle;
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
                && values->second.mProcessAction == ESM4::ProcessAction::AttackWindup)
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

    void OblivionCombatService::recordObservedCrime(ESM4::CrimeRequest request, ESM4::CrimeOutcome outcome)
    {
        if (mCrimeContracts.mIncidents.size() >= ESM4::MaxCrimeContractEntries
            || mCrimeContracts.mNextIncident == std::numeric_limits<std::uint64_t>::max())
            return;
        request.mAction = allocateAction();
        consumeAction(request.mAction);
        outcome.mIncident = mCrimeContracts.mNextIncident;
        request.validate();
        outcome.validate();
        mCrimeContracts.mIncidents.push_back({std::move(request), std::move(outcome)});
        ++mCrimeContracts.mNextIncident;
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
                skills.fill(nonPlayerInteger(values, ESM4::AV::Alchemy, base)); // Creature magic-group alias.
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
        // Older creature saves can have unknown passive ownership. Older NPC
        // saves may lack direct or racial grants. Reconcile on activation.
        if (creature && !oldValues)
            values.mPassiveAbilities.emplace();
        if ((!oldValues || activate) && (!creature || values.mPassiveAbilities)
            && values.mProcess == ESM4::ActorValueProcess::Active && life.mPhase == ESM4::ActorLifePhase::Alive)
        {
            const auto abilities = creature ? MWWorld::resolveOblivionCreaturePassiveAbilityInputs(store, baseKey)
                                            : MWWorld::resolveOblivionNpcPassiveAbilityInputs(store, baseKey);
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
                        float magnitude = effect.mFlags & ESM4::EffectProfile::Detrimental ? -effect.mValues.mMagnitude
                                                                                           : effect.mValues.mMagnitude;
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
                        // Non-player abilities modify the maximum value.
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
                if (const auto copied = MWWorld::Game::getCopiedActorCombatStyle(*world, actor))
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
                values.mValues[ESM4::AV::skillId(i)].mBase = calculated.mSkills[i];
            values.mNonPlayerFormHealth = std::bit_cast<std::int32_t>(calculated.mHealth);
            values.mValues[ESM4::AV::Health].mBase = static_cast<float>(*values.mNonPlayerFormHealth);
            values.mValues[ESM4::AV::Magicka].mBase = calculated.mMagicka;
            values.mValues[ESM4::AV::Fatigue].mBase = calculated.mFatigue;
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
                world && MWWorld::Game::getActorCopyIdentity(*world, target.mActor))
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
            write(ESM4::AV::skillId(i), stats.mSkills[i]);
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
        // Ignore Maximum changes while inactive so they cannot surface after activation.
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
        if (ESM4::AV::isSkill(value) && actor.getType() != ESM::REC_NPC_4)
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
        candidate.mValues[ESM4::AV::Health] = ESM4::changeActorValueModifier(candidate.mValues[ESM4::AV::Health],
            candidate.mOwner, ESM4::AV::Health, ESM4::ActorValueModifier::Damage, delta);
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
        candidate.mValues[ESM4::AV::Health] = ESM4::changeActorValueModifier(candidate.mValues[ESM4::AV::Health],
            candidate.mOwner, ESM4::AV::Health, ESM4::ActorValueModifier::Damage, delta);
        if (delta < 0.f)
        {
            preparePlayerValues(candidate, baseSettings);
            publishHealthChange(player.getPlayer(), std::move(candidate), essential, settings, godMode, source);
        }
        else
            publishPlayerValues(player, std::move(candidate), baseSettings);
        return true;
    }

    bool OblivionCombatService::requestNonPlayerResourceCurrent(const MWWorld::Ptr& actor,
        std::uint8_t value, float requested, const ESM4::ActorValueCommandPolicy& policy,
        bool essential, const ESM4::EssentialRecoverySettings& recovery)
    {
        if (value < ESM4::AV::Health || value > ESM4::AV::Fatigue || !std::isfinite(requested))
            throw std::invalid_argument("native resource request requires a finite Health/Magicka/Fatigue value");
        const auto& values = nonPlayerValues(actor);
        const float scale = value == ESM4::AV::Magicka
            ? ESM4::actorMagickaScale(
                  ESM4::composeActorValue(values.mValues[ESM4::AV::MagickaMultiplier], values.mOwner, values.mProcess))
            : 1.f;
        const float delta = static_cast<float>((double(requested) - getNonPlayerValue(actor, value)) / scale);
        if (!std::isfinite(delta))
            throw std::invalid_argument("native resource request delta overflow");
        if (value == ESM4::AV::Fatigue && delta < 0.f && !policy.mCanSpendFatigue)
            return false;
        if (value == ESM4::AV::Health)
            return changeNonPlayerHealth(actor, delta, {}, essential, recovery);
        changeNonPlayerValue(actor, value, ESM4::ActorValueModifier::Damage, delta);
        return true;
    }

    bool OblivionCombatService::requestPlayerResourceCurrent(MWWorld::Player& player,
        std::uint8_t value, float requested, bool godMode, bool essential,
        const ESM4::EssentialRecoverySettings& recovery, const ESM4::PlayerDynamicBaseSettings& settings)
    {
        if (value < ESM4::AV::Health || value > ESM4::AV::Fatigue || !std::isfinite(requested))
            throw std::invalid_argument("native resource request requires a finite Health/Magicka/Fatigue value");
        auto values = playerValues();
        preparePlayerValues(values, settings);
        const float current = ESM4::composeActorValue(values.mValues[value], values.mOwner, values.mProcess);
        const float delta = static_cast<float>(double(requested) - current);
        if (!std::isfinite(delta))
            throw std::invalid_argument("native resource request delta overflow");
        if (godMode && delta < 0.f)
            return false;
        if (value == ESM4::AV::Health)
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
            command == ESM4::ActorValueCommand::Mod ? 0.f : getNonPlayerValue(actor, value), policy);
        if (!change)
            return {false, std::nullopt};
        if (change->mHealthReaction)
        {
            auto candidate = nonPlayerValues(actor);
            candidate.mValues[ESM4::AV::Health] = ESM4::changeActorValueModifier(candidate.mValues[ESM4::AV::Health],
                candidate.mOwner, ESM4::AV::Health, change->mModifier, change->mDelta);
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
            command == ESM4::ActorValueCommand::Mod ? 0.f : getNonPlayerValue(actor, value, store), policy);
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
            command == ESM4::ActorValueCommand::Mod ? 0.f : getPlayerValue(value), policy);
        if (!change)
            return {false, std::nullopt};
        if (change->mHealthReaction)
        {
            auto candidate = playerValues();
            candidate.mValues[ESM4::AV::Health] = ESM4::changeActorValueModifier(candidate.mValues[ESM4::AV::Health],
                candidate.mOwner, ESM4::AV::Health, change->mModifier, change->mDelta);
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
        const auto current = nonPlayerFloat(values, nonPlayerValueIndex(actor.getType() == ESM::REC_CREA4, value),
            findActorBase(values.mBase));
        return current + wornResistance(actor, value, values.mProcess);
    }

    std::int32_t OblivionCombatService::getNonPlayerIntegerValue(const MWWorld::Ptr& actor, std::uint8_t value) const
    {
        const auto& values = nonPlayerValues(actor);
        const auto current = nonPlayerInteger(values, nonPlayerValueIndex(actor.getType() == ESM::REC_CREA4, value),
            findActorBase(values.mBase));
        return current + static_cast<std::int32_t>(wornResistance(actor, value, values.mProcess));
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
        if (value >= ESM4::AV::Count)
            throw std::invalid_argument("invalid native base actor-value query");
        const auto& values = nonPlayerValues(actor);
        nonPlayerContentIsCreature(values, store);
        if (value == ESM4::AV::Bounty && values.mBounty)
            return ESM4::convertActorBaseFloat(std::floor(values.mBounty->mNormal), ESM4::ActorValueConversionMode::Sse);
        if (value == ESM4::AV::Health && values.mNonPlayerFormHealth)
            return ESM4::convertActorBaseFloat(
                values.mValues[ESM4::AV::Health].mBase, ESM4::ActorValueConversionMode::Sse);
        return ESM4::combatBaseValue(values.mValues[value].mBase);
    }

    std::int32_t OblivionCombatService::getPlayerBaseValue(std::uint8_t value) const
    {
        if (value >= ESM4::AV::Count)
            throw std::invalid_argument("invalid native base actor-value query");
        const auto& values = playerValues();
        if (values.mReputation && (value == ESM4::AV::Fame || value == ESM4::AV::Infamy))
            return ESM4::convertActorBaseFloat(static_cast<float>(value == ESM4::AV::Fame
                    ? values.mReputation->mFame : values.mReputation->mInfamy), ESM4::ActorValueConversionMode::Sse);
        const float base
            = value == ESM4::AV::Bounty && values.mBounty ? values.mBounty->mNormal : values.mValues[value].mBase;
        return value == ESM4::AV::Bounty && values.mBounty
            ? ESM4::convertActorBaseFloat(std::floor(base), ESM4::ActorValueConversionMode::Sse)
            : ESM4::combatBaseValue(base);
    }

    double OblivionCombatService::getScriptActorValue(const ESM::FormKey& actor, std::uint8_t value,
        bool base, bool disabled, const MWWorld::ESMStore& store) const
    {
        if (value >= ESM4::AV::Count)
            throw std::invalid_argument("invalid native script actor-value query");
        const bool player = actor == ESM::FormKey::dynamic("player", 1);
        if (base)
            return player ? getPlayerBaseValue(value) : getNonPlayerBaseValue(actor, value, store);
        if (!disabled)
            return player ? getPlayerValue(value) : getNonPlayerValue(actor, value, store);
        const auto& values = player ? playerValues() : nonPlayerValues(actor);
        if (!player)
            nonPlayerContentIsCreature(values, store);
        if (value >= ESM4::AV::Bounty && value <= ESM4::AV::Infamy)
            return 0; // These are reference queries, not base-form fields.
        if (player && value >= ESM4::AV::Health && value <= ESM4::AV::Encumbrance)
            return (*values.mPlayerFormValues)[value - ESM4::AV::Health];
        if (const auto raw = integerBaseOverride(findActorBase(values.mBase), value))
            return *raw;
        if (!player && value == ESM4::AV::Health && values.mNonPlayerFormHealth)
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
        std::array<std::int32_t, ESM4::AV::AttributeCount> attributes;
        for (std::size_t i = 0; i < attributes.size(); ++i)
            attributes[i] = ESM4::composeIntegerActorValue(ESM4::combatBaseValue(values.mValues[i].mBase),
                values.mValues[i].mModifiers, values.mOwner, values.mProcess);
        const auto magickaMultiplier
            = ESM4::composeActorValue(values.mValues[ESM4::AV::MagickaMultiplier], values.mOwner, values.mProcess);
        for (std::size_t i = 0; i < values.mPlayerFormValues->size(); ++i)
            values.mValues[ESM4::AV::Health + i].mBase = ESM4::calculatePlayerDynamicBaseValue(
                {static_cast<ESM4::DynamicActorValue>(ESM4::AV::Health + i), (*values.mPlayerFormValues)[i],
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
                const bool healthAbility = ability.mSpellType == ESM4::SpellData::Ability
                    && (effect.mCode == ESM::fourCC("DRHE") || effect.mCode == ESM::fourCC("FOHE"));
                if (!(effect.mFlags & 2) || effect.mValues.mDuration != 0
                    || (effect.mValues.mActorValue == ESM4::AV::Health && !healthAbility))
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
                float magnitude = effect.mFlags & ESM4::EffectProfile::Detrimental ? -effect.mValues.mMagnitude
                                                                                   : effect.mValues.mMagnitude;
                std::optional<float> current;
                if (ESM4::valueModifierRequiresCurrent(av, effect.mCode, magnitude))
                    current = ESM4::composeActorValue(candidate.mValues[av], candidate.mOwner, candidate.mProcess);
                magnitude = ESM4::clampValueModifierDelta(av, effect.mCode, magnitude, current);
                if (ability.mSpellType == 1)
                    candidate.mValues[av] = ESM4::changeActorValueModifier(candidate.mValues[av], candidate.mOwner,
                        av, ESM4::ActorValueModifier::Maximum, magnitude);
                else
                {
                    const auto formCurrent = av >= ESM4::AV::Health && av <= ESM4::AV::Encumbrance
                        ? (*candidate.mPlayerFormValues)[av - ESM4::AV::Health]
                        : integerBaseOverride(findActorBase(candidate.mBase), av)
                              .value_or(ESM4::actorBaseValueInteger({ av, candidate.mValues[av].mBase }));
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
                if ((av == ESM4::AV::Endurance || av == ESM4::AV::Health) && magnitude < 0
                    && life.mPhase == ESM4::ActorLifePhase::Alive
                    && ESM4::composeActorValue(
                           candidate.mValues[ESM4::AV::Health], candidate.mOwner, candidate.mProcess)
                        <= (av == ESM4::AV::Endurance ? 1.f : 0.f))
                {
                    life.mKiller = candidate.mActor; // The self ability's caster.
                    life.mPhase = essential ? ESM4::ActorLifePhase::EssentialUnconscious : ESM4::ActorLifePhase::Dead;
                    if (essential)
                    {
                        const auto adjustment = ESM4::essentialRecoveryHealth(
                            ESM4::combatBaseValue(candidate.mValues[ESM4::AV::Health].mBase),
                            ESM4::composeActorValue(
                                candidate.mValues[ESM4::AV::Health], candidate.mOwner, candidate.mProcess),
                            recovery);
                        life.mRecoveryRemaining = recovery.mDelay;
                        if (!godMode || adjustment.mAdjustment >= 0.f)
                            candidate.mValues[ESM4::AV::Health]
                                = ESM4::changeActorValueModifier(candidate.mValues[ESM4::AV::Health], candidate.mOwner,
                                    ESM4::AV::Health, ESM4::ActorValueModifier::Damage, adjustment.mAdjustment);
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
        if (effect->mActorValue == ESM4::AV::Health && (ability->mSpellType != ESM4::SpellData::Ability
                || (effect->mCode != ESM::fourCC("DRHE") && effect->mCode != ESM::fourCC("FOHE"))))
            throw std::invalid_argument("native passive Health removal is unsupported");
        const auto av = static_cast<std::uint8_t>(effect->mActorValue);
        const float magnitude = effect->mStoredMagnitude;
        std::optional<float> current;
        if (magnitude > 0 && ESM4::valueModifierRequiresCurrent(av, effect->mCode, -magnitude))
            current = ESM4::composeActorValue(candidate.mValues[av], candidate.mOwner, candidate.mProcess);
        auto damage = ESM4::initialValueModifierRemovalDamage(av, effect->mCode, magnitude, current);
        if (av == ESM4::AV::Health && effect->mCode == ESM::fourCC("FOHE")
            && life->mPhase == ESM4::ActorLifePhase::Alive && current && damage)
            damage = std::max(*damage, 1.f + magnitude - *current);
        if (damage && (!godMode || *damage >= 0))
            candidate.mValues[av] = ESM4::changeActorValueModifier(candidate.mValues[av], candidate.mOwner,
                av, ESM4::ActorValueModifier::Damage, *damage);
        if (ability->mSpellType == 1)
            candidate.mValues[av] = ESM4::changeActorValueModifier(candidate.mValues[av], candidate.mOwner,
                av, ESM4::ActorValueModifier::Maximum, -magnitude);
        else
        {
            const auto formCurrent = av >= ESM4::AV::Health && av <= ESM4::AV::Encumbrance
                ? (*candidate.mPlayerFormValues)[av - ESM4::AV::Health]
                : integerBaseOverride(findActorBase(candidate.mBase), av)
                      .value_or(ESM4::actorBaseValueInteger({ av, candidate.mValues[av].mBase }));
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
        // Terminal states require cleanup even for essential actors.
        if ((av == ESM4::AV::Endurance || av == ESM4::AV::Health) && (life->mPhase == ESM4::ActorLifePhase::Dead
                || life->mPhase == ESM4::ActorLifePhase::EssentialUnconscious))
        {
            const auto baseHealth
                = ESM4::actorBaseValueInteger({ ESM4::AV::Health, candidate.mValues[ESM4::AV::Health].mBase });
            if (baseHealth > 0 && !godMode)
                candidate.mValues[ESM4::AV::Health]
                    = ESM4::changeActorValueModifier(candidate.mValues[ESM4::AV::Health], candidate.mOwner,
                        ESM4::AV::Health, ESM4::ActorValueModifier::Damage, -static_cast<float>(baseHealth));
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
        if (restoration.size() > ESM4::AV::RestorableCount)
            throw std::invalid_argument("A blessing can restore attributes, Health, Magicka and Fatigue");
        auto candidate = playerValues();
        if (curePoison)
            ESM4::curePoisons(candidate);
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
        if ((current.mFortifyEffects.empty() && current.mTimedMagic.empty()) || !(seconds > 0.f))
            return;
        auto candidate = current;
        advanceFortifyEffects(candidate, seconds);
        ESM4::advanceRestingMagic(candidate, seconds);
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
            if (ability.mSpellType == ESM4::SpellData::Ability)
                for (const auto& effect : ability.mEffects)
                    remaining.emplace(ability.mSpell, effect.mEffectIndex);
        for (const auto& ability : abilities)
            if (ability.mSpellType != ESM4::SpellData::Ability)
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

    const ESM4::SpellCastState* OblivionCombatService::findSpellCast(const ESM::FormKey& actor) const
    {
        const auto found = mSpellCasts.find(actor);
        return found == mSpellCasts.end() ? nullptr : &found->second;
    }

    void OblivionCombatService::cancelSpellCast(const ESM::FormKey& actor) noexcept
    {
        mSpellCasts.erase(actor);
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
            if (const auto id = MWWorld::OblivionInventory::sharedId(item.mBase))
            {
                const auto* enchantment = MWWorld::itemEnchantment(store, *id);
                if (enchantment && enchantment->mData.mType == ESM::Enchantment::ConstantEffect)
                    ESM4::addApparelModifiers(modifiers, ESM4::readCraftedEffects(enchantment->mEffects));
                continue;
            }
            addNativeApparelModifiers(modifiers, store, item.mBase);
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
        if (values.mReputation && (value == ESM4::AV::Fame || value == ESM4::AV::Infamy))
            return ESM4::composePlayerReferenceCounter(value == ESM4::AV::Fame
                    ? values.mReputation->mFame : values.mReputation->mInfamy, values.mValues[value].mModifiers);
        auto state = playerValueWithApparel(values, value, mPlayerApparelModifiers);
        if (value == ESM4::AV::Bounty && values.mBounty)
            state.mBase = values.mBounty->mNormal;
        return ESM4::composeActorValue(state, values.mOwner, values.mProcess);
    }

    std::int32_t OblivionCombatService::getPlayerIntegerValue(std::uint8_t value) const
    {
        validatePlayerQuery(value);
        const auto& values = playerValues();
        if (values.mReputation && (value == ESM4::AV::Fame || value == ESM4::AV::Infamy))
            return ESM4::composePlayerReferenceCounterInteger(value == ESM4::AV::Fame
                    ? values.mReputation->mFame : values.mReputation->mInfamy, values.mValues[value].mModifiers);
        const auto state = playerValueWithApparel(values, value, mPlayerApparelModifiers);
        return ESM4::composeIntegerActorValue(value == ESM4::AV::Bounty && values.mBounty
                ? getPlayerBaseValue(value)
                : ESM4::combatBaseValue(state.mBase),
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
        values.mValues[ESM4::AV::Bounty].mBase = 0; // Explicit replacement of the legacy cached base only.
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
        if (action != ESM4::ProcessAction::BlockingDodge) endBlockingDodge(actor);
        found->second.mProcessAction = action;
    }

    bool OblivionCombatService::endBlockingDodge(const ESM::FormKey& actor) noexcept
    {
        const auto found = mMeleeStates.find(actor);
        if (found == mMeleeStates.end() || !found->second.mDodge) return false;
        found->second.mDodge.reset();
        const auto values = mActorValues.find(actor);
        if (values != mActorValues.end() && values->second.mProcessAction == ESM4::ProcessAction::BlockingDodge)
            values->second.mProcessAction = ESM4::ProcessAction::Idle;
        return true;
    }

    bool OblivionCombatService::beginBlocking(const ESM::FormKey& actor)
    {
        const auto* values = findActorValues(actor);
        const auto* life = findActorLife(actor);
        const auto* melee = findMeleeState(actor);
        if (!values || values->mProcess != ESM4::ActorValueProcess::Active || !values->mProcessKnockedState
            || *values->mProcessKnockedState != ESM4::Knocked::Upright || !values->mProcessAction
            || (*values->mProcessAction != ESM4::ProcessAction::Idle
                && *values->mProcessAction != ESM4::ProcessAction::Block)
            || !life || life->mPhase != ESM4::ActorLifePhase::Alive || (melee && (melee->mStrike || melee->mReaction))
            || mBowStates.contains(actor) || mSpellCasts.contains(actor) || getProcessParalysis(actor) != 0)
            return false;
        setProcessAction(actor, ESM4::ProcessAction::Block);
        clearMeleeInput(actor);
        return true;
    }

    bool OblivionCombatService::endBlocking(const ESM::FormKey& actor)
    {
        const auto* values = findActorValues(actor);
        const auto* melee = findMeleeState(actor);
        if (!values || values->mProcess != ESM4::ActorValueProcess::Active
            || values->mProcessAction != ESM4::ProcessAction::Block || (melee && (melee->mReaction || melee->mStrike)))
            return false;
        setProcessAction(actor, ESM4::ProcessAction::Idle);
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
            found->second.mProcessKnockedState = ESM4::Knocked::Upright;
        if (!found->second.mProcessAction)
            found->second.mProcessAction = ESM4::ProcessAction::Idle;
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
            return;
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
            const auto* values = findActorValues(life.mActor);
            const bool trapped = !afterRevival && values && values->mOwner != ESM4::ActorValueOwner::Player
                && ESM4::hasSoulTrap(*values);
            prepared.mEvents.push_back({mNextDeathEvent, life.mActor, life.mKiller, trapped});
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
            ? ESM4::composeActorValue(playerValueWithApparel(values, ESM4::AV::Health, mPlayerApparelModifiers),
                values.mOwner, values.mProcess)
            : nonPlayerFloat(values, ESM4::AV::Health, base);
        auto life = found->second;
        if (life.mPhase == ESM4::ActorLifePhase::Alive && current < 1.f)
        {
            life.mKiller = source;
            life.mPhase = essential ? ESM4::ActorLifePhase::EssentialUnconscious : ESM4::ActorLifePhase::Dead;
            if (essential)
            {
                const auto recovery = ESM4::essentialRecoveryHealth(
                    ESM4::combatBaseValue(values.mValues[ESM4::AV::Health].mBase), current, settings);
                life.mRecoveryRemaining = settings.mDelay;
                if (!player || !godMode || recovery.mAdjustment >= 0.f)
                    values.mValues[ESM4::AV::Health] = ESM4::changeActorValueModifier(values.mValues[ESM4::AV::Health],
                        values.mOwner, ESM4::AV::Health, ESM4::ActorValueModifier::Damage, recovery.mAdjustment);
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
        const float current = nonPlayerFloat(candidate, ESM4::AV::Health, base);
        if (found->second.mPhase != ESM4::ActorLifePhase::Alive || (healthGate && current >= 1.f))
            return false;
        auto life = found->second;
        life.mKiller = killer;
        life.mPhase = essential ? ESM4::ActorLifePhase::EssentialUnconscious : ESM4::ActorLifePhase::Dead;
        if (!essential)
            return transitionNonPlayerLife(actor, std::move(life));
        const auto recovery = ESM4::essentialRecoveryHealth(
            ESM4::combatBaseValue(candidate.mValues[ESM4::AV::Health].mBase), current, settings);
        life.mRecoveryRemaining = settings.mDelay;
        candidate.mValues[ESM4::AV::Health] = ESM4::changeActorValueModifier(candidate.mValues[ESM4::AV::Health],
            candidate.mOwner, ESM4::AV::Health, ESM4::ActorValueModifier::Damage, recovery.mAdjustment);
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
        const float current
            = ESM4::composeActorValue(candidate.mValues[ESM4::AV::Health], candidate.mOwner, candidate.mProcess);
        if (found->second.mPhase != ESM4::ActorLifePhase::Alive || (healthGate && current >= 1.f))
            return false;
        auto life = found->second;
        life.mKiller = killer;
        life.mPhase = essential ? ESM4::ActorLifePhase::EssentialUnconscious : ESM4::ActorLifePhase::Dead;
        if (!essential)
            return transitionPlayerLife(player, std::move(life));
        const auto recovery = ESM4::essentialRecoveryHealth(
            ESM4::combatBaseValue(candidate.mValues[ESM4::AV::Health].mBase), current, settings);
        life.mRecoveryRemaining = settings.mDelay;
        if (!godMode || recovery.mAdjustment >= 0.f)
            candidate.mValues[ESM4::AV::Health] = ESM4::changeActorValueModifier(candidate.mValues[ESM4::AV::Health],
                candidate.mOwner, ESM4::AV::Health, ESM4::ActorValueModifier::Damage, recovery.mAdjustment);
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
        const auto baseHealth = ESM4::combatBaseValue(values.mValues[ESM4::AV::Health].mBase);
        const float delta = ESM4::forceActorValueDelta(baseHealth, nonPlayerFloat(values, ESM4::AV::Health, base));
        auto life = found->second;
        life.mPhase = ESM4::ActorLifePhase::Alive;
        life.mRecoveryRemaining = 0;
        life.mKiller = {};
        values.mValues[ESM4::AV::Health] = ESM4::changeActorValueModifier(
            values.mValues[ESM4::AV::Health], values.mOwner, ESM4::AV::Health, ESM4::ActorValueModifier::Damage, delta);
        const float current = nonPlayerFloat(values, ESM4::AV::Health, base);
        if (delta < 0.f && current < 1.f)
        {
            life.mPhase = essential ? ESM4::ActorLifePhase::EssentialUnconscious : ESM4::ActorLifePhase::Dead;
            if (essential)
            {
                const auto recovery = ESM4::essentialRecoveryHealth(baseHealth, current, settings);
                life.mRecoveryRemaining = settings.mDelay;
                values.mValues[ESM4::AV::Health] = ESM4::changeActorValueModifier(values.mValues[ESM4::AV::Health],
                    values.mOwner, ESM4::AV::Health, ESM4::ActorValueModifier::Damage, recovery.mAdjustment);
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
            return player ? ESM4::composeActorValue(values.mValues[ESM4::AV::Health], values.mOwner, values.mProcess)
                : nonPlayerFloat(values, ESM4::AV::Health, findActorBase(values.mBase));
        };
        const auto restoreHealth = [&]() {
            const auto recovery = ESM4::essentialRecoveryHealth(
                ESM4::combatBaseValue(values.mValues[ESM4::AV::Health].mBase), current(), settings);
            if (player && godMode && recovery.mAdjustment < 0.f)
                return false;
            values.mValues[ESM4::AV::Health] = ESM4::changeActorValueModifier(values.mValues[ESM4::AV::Health],
                values.mOwner, ESM4::AV::Health, ESM4::ActorValueModifier::Damage, recovery.mAdjustment);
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
}
