#include <components/esm4/gamehours.hpp>
#include <components/esm4/weapontype.hpp>
#include <components/esm4/effectprofiles.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/state/miscstats.hpp>
#include <games/oblivion/world/runtimestorage.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <components/esm4/loadcont.hpp>
#include <games/oblivion/world/oblivionroles.hpp>
#include <games/oblivion/world/oblivioncombatdata.hpp>
#include <components/esm4/loadstat.hpp>
#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <games/oblivion/mechanics/spellrules.hpp>
#include <games/oblivion/world/oblivionhealthability.hpp>
#include <games/oblivion/world/magicitems.hpp>

#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwrender/animation.hpp>
#include <apps/openmw/mwbase/soundmanager.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/misc/resourcehelpers.hpp>
#include <components/esm4/loadsoun.hpp>
#include <components/esm4/loadfact.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <apps/openmw/mwworld/timestamp.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <apps/openmw/mwworld/scene.hpp>
#include <apps/openmw/mwworld/worldmodel.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/luamanager.hpp>
#include <apps/openmw/mwbase/mechanicsmanager.hpp>
#include <apps/openmw/mwworld/projectilemanager.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include "oblivioncombat.hpp"
#include <games/oblivion/mechanics/oblivionai.hpp>
#include "oblivionmelee.hpp"
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <apps/openmw/mwphysics/collisiontype.hpp>
#include <apps/openmw/mwrender/renderingmanager.hpp>
#include <components/debug/debuglog.hpp>
#include <components/settings/values.hpp>

#include <games/oblivion/rules/combatmagicprofile.hpp>
#include <components/esm4/ability.hpp>
#include <components/esm4/common.hpp>
#include <components/esm3/loadalch.hpp>
#include <components/esm3/loadmgef.hpp>
#include <components/esm4/loadmgef.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadclot.hpp>
#include <components/esm4/loadligh.hpp>
#include <components/esm4/loadspel.hpp>
#include <games/oblivion/rules/combatsettings.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loadlvlc.hpp>
#include <components/esm4/loadench.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/esm4/loadacti.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>

#include <bit>
#include <set>
#include <cmath>
#include <sstream>
#include <limits>
#include <algorithm>
#include <ranges>
#include <components/esm4/loadalch.hpp>
#include <components/esm4/loadingr.hpp>
#include <components/esm4/loadbook.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <games/oblivion/rules/ingredientuse.hpp>

namespace MWWorld
{
    using namespace SpellRules;

    VFS::Path::Normalized oblivionMagicEffectModel(const ESM4::EffectSetting& effect)
    {
        const auto model = std::ranges::find(effect.mSubRecords, ESM::fourCC("MODL"), &ESM4::RawSubRecord::mType);
        if (model == effect.mSubRecords.end() || model->mData.empty() || model->mData.front() == 0)
            return {};
        const auto end = std::ranges::find(model->mData, std::uint8_t{0});
        return Misc::ResourceHelpers::correctMeshPath(VFS::Path::Normalized(
            std::string(model->mData.begin(), end)));
    }

    static void playOblivionCastSound(World& world, const Ptr& caster, const ESM4::EffectSetting& effect)
    {
        if (effect.mData && effect.mData->mCastSound)
            if (const auto* sound = world.getStore().search<ESM4::Sound>(*effect.mData->mCastSound))
                MWBase::Environment::get().getSoundManager()->playSound3D(caster, ESM::RefId(sound->mId), 1.f, 1.f);
    }

    void playOblivionSelfCastEffect(World& world, const Ptr& caster, const ESM4::EffectSetting& effect)
    {
        const auto path = oblivionMagicEffectModel(effect);
        auto* animation = world.getAnimation(caster);
        if (animation && animation->getNode("Bip01 R Hand") && !path.empty()
            && MWBase::Environment::get().getResourceSystem()->getVFS()->exists(path))
            animation->addEffect(path.value(), "", false, "Bip01 R Hand", {}, false, false);
        playOblivionCastSound(world, caster, effect);
    }

    std::optional<ESM4::IngredientFatigueProfile> resolveOblivionIngredientFatigue(
        const ESMStore& store, const ESM4::Ingredient& ingredient)
    {
        if ((ingredient.mFlags & ESM4::Rec_Deleted) || !ingredient.mScriptId.isZeroOrUnset()
            || ingredient.mEffects.empty()) return {};
        if (const auto key = store.get<ESM4::Ingredient>().findFormKey(ESM::RefId(ingredient.mId)))
            if (const auto* winner = store.getFormKeyIndex().winner(*key);
                winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_INGR)) return {};
        const auto& effect = ingredient.mEffects.front();
        if (effect.mRange != ESM4::SpellEffect::Self || effect.mArea || !effect.mMagnitude || !effect.mDuration
            || effect.mActorValue != ESM4::AV::Fatigue || effect.mScriptEffect) return {};
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        if (!definition || !definition->mData) return {};
        const auto& data = *definition->mData;
        if (data.mAssociatedForm || data.mAssociatedData != ESM4::AV::Fatigue) return {};
        // ENIT's upper three bytes are padding in original records. Food and
        // non-food ingestion have different potency; never infer one from EFIT.
        const auto flags = ESM4::EffectProfile::itemFlags(ingredient.mEnchantment.flags);
        if (effect.mId == ESM::fourCC("REFA") && flags == ESM4::EffectProfile::ManualFood
            && ESM4::EffectProfile::matchesRestoration(data, ESM4::EffectProfile::RestoreResource, ESM4::AV::Fatigue))
            return ESM4::IngredientFatigueProfile{};
        if (effect.mId == ESM::fourCC("DGFA") && flags == ESM4::EffectProfile::ManualValue
            && data.mFlags == ESM4::EffectProfile::DamageFatigue
            && data.mBaseCost == ESM4::EffectProfile::DamageFatigueCost
            && data.mSchool == ESM4::EffectProfile::Destruction && data.mResistanceActorValue == ESM4::AV::ResistMagic)
            return ESM4::NoviceIngredientFatigueDamage;
        return {};
    }

    static bool isManualIngredient(
        const ESMStore& store, const ESM4::Ingredient& ingredient)
    {
        if ((ingredient.mFlags & ESM4::Rec_Deleted) || !ingredient.mScriptId.isZeroOrUnset()
            || ingredient.mEffects.empty()
            || ESM4::EffectProfile::itemFlags(ingredient.mEnchantment.flags) != ESM4::EffectProfile::ManualValue)
            return false;
        const auto key = store.get<ESM4::Ingredient>().findFormKey(ESM::RefId(ingredient.mId));
        if (!key) return false;
        if (const auto* winner = store.getFormKeyIndex().winner(*key);
            winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_INGR)) return false;
        return true;
    }

    bool SpellRules::ingredientCuresDisease(const ESMStore& store, const ESM4::Ingredient& ingredient)
    {
        if (!isManualIngredient(store, ingredient))
            return false;
        const auto& effect = ingredient.mEffects.front();
        if (effect.mId != ESM::fourCC("CUDI") || effect.mRange != ESM4::SpellEffect::Self
            || effect.mMagnitude || effect.mDuration || effect.mArea || effect.mScriptEffect)
            return false;
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        return definition && definition->mData && definition->mData->mFlags == ESM4::EffectProfile::Cure
            && !definition->mData->mAssociatedForm && definition->mData->mAssociatedData == 0;
    }

    std::optional<ESM4::IngredientFatigueProfile> resolveOblivionIngredientHealthRestoration(
        const ESMStore& store, const ESM4::Ingredient& ingredient)
    {
        if (!isManualIngredient(store, ingredient))
            return {};
        const auto& effect = ingredient.mEffects.front();
        if (effect.mId != ESM::fourCC("REHE") || !effect.mMagnitude || effect.mDuration
            || effect.mRange || effect.mArea || effect.mActorValue != ESM4::AV::Health || effect.mScriptEffect) return {};
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        if (!definition || !definition->mData) return {};
        const auto& data = *definition->mData;
        if (data.mBaseCost != ESM4::EffectProfile::RestoreHealthCost
            || !ESM4::EffectProfile::matchesRestoration(data, ESM4::EffectProfile::RestoreResource, ESM4::AV::Health))
            return {};
        return ESM4::NoviceIngredientHealthRestoration;
    }

    static bool supportsEnduranceFood(const ESMStore& store, const ESM4::Ingredient& ingredient)
    {
        const auto key = store.get<ESM4::Ingredient>().findFormKey(ESM::RefId(ingredient.mId));
        if (!key || (ingredient.mFlags & ESM4::Rec_Deleted) || !ingredient.mScriptId.isZeroOrUnset()
            || ingredient.mEffects.empty()
            || ESM4::EffectProfile::itemFlags(ingredient.mEnchantment.flags) != ESM4::EffectProfile::ManualFood)
            return false;
        if (const auto* winner = store.getFormKeyIndex().winner(*key);
            winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_INGR)) return false;
        const auto& effect = ingredient.mEffects.front();
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        if (effect.mId != ESM::fourCC("REAT") || !effect.mMagnitude || !effect.mDuration
            || effect.mRange || effect.mArea || effect.mActorValue != ESM4::AV::Endurance || effect.mScriptEffect
            || !definition || !definition->mData) return false;
        const auto& data = *definition->mData;
        return data.mBaseCost == ESM4::EffectProfile::RestoreAttributeCost
            && ESM4::EffectProfile::matchesRestoration(data, ESM4::EffectProfile::RestoreAttribute, 0);
    }

    namespace
    {
        // Food uses Wortcraft potency independently of the authored EFIT values.
        bool supportsDrainHealthFood(const ESMStore& store, const ESM4::Ingredient& ingredient)
        {
            const auto key = store.get<ESM4::Ingredient>().findFormKey(ESM::RefId(ingredient.mId));
            if (!key || (ingredient.mFlags & ESM4::Rec_Deleted) || ingredient.mEffects.empty()
                || ESM4::EffectProfile::itemFlags(ingredient.mEnchantment.flags) != ESM4::EffectProfile::ManualFood)
                return false;
            if (const auto* winner = store.getFormKeyIndex().winner(*key);
                winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_INGR)) return false;
            const auto& effect = ingredient.mEffects.front();
            const auto* definition = ingredientEffectDefinition(store, effect.mId);
            return effect.mId == ESM::fourCC("DRHE") && effect.mRange == ESM4::SpellEffect::Self && !effect.mArea
                && effect.mMagnitude && effect.mDuration && effect.mActorValue == ESM4::AV::Health
                && !effect.mScriptEffect && definition && definition->mData && !definition->mData->mAssociatedForm
                && definition->mData->mAssociatedData == ESM4::AV::Health
                && definition->mData->mFlags == ESM4::EffectProfile::DrainHealth
                && definition->mData->mSchool == ESM4::EffectProfile::Destruction
                && definition->mData->mResistanceActorValue == ESM4::AV::ResistMagic;
        }
    }

    namespace
    {
        // Food uses a fixed one-second dose for these two effects. Keep save admission and ingestion together.
        constexpr ESM4::IngredientFatigueProfile enduranceFood{ 5.f, 1.f };
        constexpr ESM4::IngredientFatigueProfile drainHealthFood{ -5.f, 1.f };
    }

    bool consumeOblivionIngredient(MWBase::World& world, const Ptr& item, const Ptr& actor)
    {
        auto* native = dynamic_cast<World*>(&world);
        auto* combat = native ? MWMechanics::combatService(*native) : nullptr;
        if (!combat || item.isEmpty() || actor.isEmpty() || actor != world.getPlayerPtr()
            || item.getCellRef().getCount() < 1 || item.getCellRef().getNativeBoundSource()
            || actor.getClass().getCreatureStats(actor).isDead()) return false;
        auto& inventory = actor.getClass().getInventoryStore(actor);
        if (item.getContainerStore() != &inventory) return false;
        const auto& store = world.getStore();
        const auto* ingredient = store.get<ESM4::Ingredient>().search(item.getCellRef().getRefId());
        auto* scripts = MWWorld::scriptHost(*native);
        const bool attributeRestoration = ingredient && supportsEnduranceFood(store, *ingredient);
        const bool healthDrain = ingredient && supportsDrainHealthFood(store, *ingredient);
        const auto healthRestoration = ingredient
            ? resolveOblivionIngredientHealthRestoration(store, *ingredient) : std::nullopt;
        auto profile = attributeRestoration ? std::optional{enduranceFood}
            : healthDrain ? std::optional{drainHealthFood}
            : healthRestoration ? healthRestoration
            : ingredient ? resolveOblivionIngredientFatigue(store, *ingredient) : std::nullopt;
        const bool cureDisease = !profile && ingredient && ingredientCuresDisease(store, *ingredient);
        std::optional<ESM4::SpellEffect> dose;
        if (ingredient && !profile && !cureDisease)
        {
            dose = foodEffect(store, *ingredient);
            if (!dose)
                dose = rawIngredientEffect(store, *ingredient, combat->getPlayerValue(ESM4::AV::Alchemy),
                    combat->getPlayerValue(ESM4::AV::Luck));
        }
        const auto key = store.get<ESM4::Ingredient>().findFormKey(item.getCellRef().getRefId());
        const bool scripted = !profile && !cureDisease && !dose;
        if (!key || (scripted && (!scripts || !item.getCellRef().getNativeScriptOwner().isNull()
                        || !scripts->canUseScriptedIngredient(*key))))
            return false;
        const bool fatigueDamage = profile == ESM4::NoviceIngredientFatigueDamage;
        if ((healthDrain || fatigueDamage) && combat->getPlayerValue(ESM4::AV::ResistMagic) != 0.f)
            return false;
        if (fatigueDamage || healthRestoration)
        {
            const auto rank = ESM4::combatMastery(combat->getPlayerIntegerValue(ESM4::AV::Alchemy),
                resolveOblivionFatigueSettings(store).mMastery);
            profile = (fatigueDamage ? ESM4::WortcraftFatigueDamage : ESM4::WortcraftHealthRestoration)
                          .at(static_cast<std::size_t>(rank));
        }
        const auto scriptOwner = item.getCellRef().getNativeScriptOwner();
        if (!scriptOwner.isNull() && (item.getCellRef().getCount() != 1
                || !scripts || !scripts->canRetireConsumedInventoryOwner())) return false;
        const auto* before = combat->findActorValues(ESM::FormKey::dynamic("player", 1));
        const auto* life = combat->findActorLife(ESM::FormKey::dynamic("player", 1));
        if (!before || !life || life->mPhase != ESM4::ActorLifePhase::Alive) return false;
        const auto settings = resolveOblivionPlayerDynamicBaseSettings(store);
        auto debit = inventory.prepareItemRemoval(item, 1);
        if (debit->getCount() != 1 || !debit->isValid()) return false;
        // All effect paths prepare the player before publication. Commit the
        // validated debit without callbacks before notifying observers.
        MWBase::Environment::get().getWorldModel()->registerPtr(item);
        if (dose)
        {
            if (!applyPlayerMagic(*native, actor, *key, ESM4::MagicOrigin::Ingredient, { &*dose, 1 }))
                return false;
        }
        else if (cureDisease)
        {
            const auto removals = resolveOblivionPlayerDiseaseRemovalOrder(store, *before);
            if (!removals.empty())
                combat->applyPlayerBlessing(world.getPlayer(), {}, {}, removals, settings, world.getGodModeState());
        }
        else if (profile)
        {
            auto candidate = *before;
            candidate.mIngredientRestoration.push_back({ *key, 0.f, profile->mMagnitude, profile->mDuration,
                attributeRestoration                   ? ESM4::AV::Endurance
                    : healthDrain || healthRestoration ? ESM4::AV::Health
                                                       : ESM4::AV::Fatigue });
            if (healthDrain)
                candidate.mValues[ESM4::AV::Health] = ESM4::changeActorValueModifier(candidate.mValues[ESM4::AV::Health], candidate.mOwner, ESM4::AV::Health,
                    ESM4::ActorValueModifier::Maximum, profile->mMagnitude);
            candidate.validate();
            combat->publishPlayerValues(world.getPlayer(), std::move(candidate), settings);
        }
        if (!debit->commit()) throw std::logic_error("native ingredient debit changed during publication");
        ESM4::incrementPlayerStat(activeSnapshot(*native), ESM4::MiscStat::IngredientsEaten);
        const double scriptDuration = scripted ? scripts->dispatchScriptedIngredient(*key) : 0;
        if (!scriptOwner.isNull()) scripts->retireConsumedInventoryOwner(scriptOwner);
        if (!(ingredient->mEnchantment.flags & 2))
        {
            MWWorld::Game::usePlayerSkill(*native, ESM4::AV::Alchemy, 1);
            Log(Debug::Info) << "M16 Alchemy ingredient use: ingredient=" << key->serialize();
        }
        Log(Debug::Info) << "TES4 ingredient consumed: ingredient=" << key->serialize()
            << " magnitude=" << (dose ? dose->mMagnitude : profile ? profile->mMagnitude : 0.f)
            << " duration=" << (dose ? dose->mDuration : profile ? profile->mDuration : scriptDuration);
        MWBase::Environment::get().getLuaManager()->itemConsumed(item, actor);
        debit->notifyConsumed();
        return true;
    }

    void validateOblivionIngredientRestoration(const ESMStore& store, const ESM4::RuntimeState& state)
    {
        for (const auto& actor : state.mNativeActorValues)
            for (const auto& effect : actor.mIngredientRestoration)
            {
                const auto* ingredient = store.get<ESM4::Ingredient>().search(effect.mIngredient);
                const auto profile = ingredient && effect.mActorValue == ESM4::AV::Health && supportsDrainHealthFood(store, *ingredient)
                    ? std::optional{drainHealthFood}
                    : ingredient && effect.mActorValue == ESM4::AV::Health
                        ? resolveOblivionIngredientHealthRestoration(store, *ingredient)
                    : ingredient && effect.mActorValue == ESM4::AV::Endurance && supportsEnduranceFood(store, *ingredient)
                        ? std::optional{enduranceFood}
                    : ingredient && effect.mActorValue == ESM4::AV::Fatigue ? resolveOblivionIngredientFatigue(store, *ingredient)
                    : std::nullopt;
                const ESM4::IngredientFatigueProfile dose{effect.mMagnitude, effect.mDuration};
                if (profile == ESM4::NoviceIngredientFatigueDamage
                    && std::ranges::find(ESM4::WortcraftFatigueDamage, dose) != ESM4::WortcraftFatigueDamage.end())
                    continue;
                if (profile == ESM4::NoviceIngredientHealthRestoration
                    && std::ranges::find(ESM4::WortcraftHealthRestoration, dose) != ESM4::WortcraftHealthRestoration.end())
                    continue;
                if (profile != dose)
                    throw std::invalid_argument("saved native ingredient profile no longer resolves");
            }
    }

    bool releaseOblivionPilgrimsGrace(World& world, const ESM4::Spell& spell)
    {
        const auto& store = world.getStore();
        const auto* presentation = resolvePilgrimsGrace(store, spell);
        auto* combat = MWMechanics::combatService(world);
        const auto player = ESM::FormKey::dynamic("player", 1);
        const auto* cast = combat ? combat->findSpellCast(player) : nullptr;
        const auto time = world.getTimeStamp();
        const double gameHours = ESM4::elapsedGameHours(time.getDay(), time.getHour());
        if (!presentation || !cast || cast->mSpell != spell.mFormKey || cast->mReleased || cast->mCost != 0.f
            || !combat->canUsePlayerPower(spell.mFormKey, gameHours))
            return false;

        std::vector<ESM4::RuntimeFortifyEffect> effects;
        effects.reserve(spell.mEffects.size());
        for (const auto& effect : spell.mEffects)
            effects.push_back({ spell.mFormKey, static_cast<std::uint8_t>(effect.mActorValue),
                static_cast<float>(effect.mMagnitude), static_cast<float>(effect.mDuration) });
        combat->applyPlayerBlessing(world.getPlayer(), effects, {}, {}, resolveOblivionPlayerDynamicBaseSettings(store),
            world.getGodModeState(), ESM4::PowerUseState{ spell.mFormKey, gameHours });
        playOblivionSelfCastEffect(world, world.getPlayerPtr(), *presentation);
        return true;
    }

    bool releaseOblivionBlessingOfTalos(World& world, const ESM4::Spell& spell)
    {
        const auto& store = world.getStore();
        const auto* presentation = resolveBlessingOfTalos(store, spell);
        auto* combat = MWMechanics::combatService(world);
        const auto* cast = combat ? combat->findSpellCast(ESM::FormKey::dynamic("player", 1)) : nullptr;
        if (!presentation || !cast || cast->mSpell != spell.mFormKey || cast->mReleased || cast->mCost != 0.f
            || !MWWorld::scriptHost(world)
            || !MWWorld::scriptHost(world)->supportsStartEffect(spell.mEffects.front().mScriptEffect->mScript))
            return false;

        std::vector<ESM4::RuntimeFortifyEffect> effects(spell.mEffects.size() - 1);
        for (std::size_t i = 0; i < effects.size(); ++i)
        {
            const auto& effect = spell.mEffects[i + 1];
            effects[i] = {spell.mFormKey, static_cast<std::uint8_t>(effect.mActorValue),
                talosAttributeMagnitude(effect), static_cast<float>(effect.mDuration)};
        }
        combat->applyPlayerBlessing(world.getPlayer(), effects, {}, {}, resolveOblivionPlayerDynamicBaseSettings(store),
            world.getGodModeState());
        playOblivionSelfCastEffect(world, world.getPlayerPtr(), *presentation);
        return true;
    }

    const ESM4::SpellEffect* resolveOblivionHerdirTorture(const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData
            || spell.mData->mType != ESM4::SpellData::Spell || spell.mData->mCost || spell.mEffects.size() != 1)
            return nullptr;
        const auto& effect = spell.mEffects.front();
        if (effect.mId != ESM::fourCC("SEFF") || effect.mRange != ESM4::SpellEffect::Target || effect.mArea || effect.mMagnitude
            || effect.mActorValue != ESM4::AV::Health || !effect.mDuration || !effect.mScriptEffect)
            return nullptr;
        const auto& script = *effect.mScriptEffect;
        if (!script.mScript.isContent() || script.mVisualEffect != ESM::fourCC("SHDG")
            || script.mFlags != 0)
            return nullptr;
        return &effect;
    }

    void playOblivionSummonHaskillCastSound(World& world, const ESM4::SpellEffect& effect)
    {
        if (const auto* visual = ingredientEffectDefinition(world.getStore(), *effect.mScriptEffect->mVisualEffect))
            playOblivionCastSound(world, world.getPlayerPtr(), *visual);
    }

    bool isOblivionNonPlayerPassiveAbility(const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::Ability || spell.mEffects.empty())
            return false;
        if (const auto health = resolveOblivionHealthAbility(spell); health && health->mHasParalysisResistance)
            return true;
        const auto& first = spell.mEffects.front();
        if (spell.mEffects.size() == 1 && !first.mRange && !first.mArea && !first.mDuration && !first.mScriptEffect
            && ((first.mId == ESM::fourCC("WKFI") && first.mActorValue == ESM4::AV::ResistFire)
                || (first.mId == ESM::fourCC("FOSP") && first.mActorValue == ESM4::AV::Magicka)
                || (first.mId == ESM::fourCC("RFLC") && first.mActorValue == ESM4::AV::SpellReflectChance)
                || (first.mId == ESM::fourCC("REDG") && first.mActorValue == ESM4::AV::ReflectDamage)
                || (first.mId == ESM::fourCC("FISH") && first.mActorValue == ESM4::AV::ResistFire)
                || (first.mId == ESM::fourCC("FRSH") && first.mActorValue == ESM4::AV::ResistFrost)
                || (first.mId == ESM::fourCC("LISH") && first.mActorValue == ESM4::AV::ResistShock)))
            return true;
        if (spell.mEffects.size() == 1 && (first.mId == ESM::fourCC("CHML") || first.mId == ESM::fourCC("INVI")))
            return true;
        if (std::ranges::all_of(spell.mEffects, [](const ESM4::SpellEffect& effect) {
                return !effect.mRange && !effect.mArea && !effect.mDuration && !effect.mScriptEffect
                    && ((effect.mId == ESM::fourCC("RSMA") && effect.mActorValue == ESM4::AV::ResistMagic)
                        || (effect.mId == ESM::fourCC("RSPA") && effect.mActorValue == ESM4::AV::ResistParalysis));
            }))
            return true;
        return std::ranges::all_of(spell.mEffects, [](const ESM4::SpellEffect& effect) {
            return !effect.mRange && !effect.mArea && !effect.mDuration && !effect.mScriptEffect
                && ((effect.mId == ESM::fourCC("FOAT") && ESM4::AV::isAttribute(effect.mActorValue))
                    || (effect.mId == ESM::fourCC("FOSK") && ESM4::AV::isSkill(effect.mActorValue)));
        });
    }

    bool isOblivionFatigueDamageAbility(const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::Ability || spell.mEffects.size() != 1)
            return false;
        const auto& effect = spell.mEffects.front();
        return effect.mId == ESM::fourCC("DGFA") && effect.mActorValue == ESM4::AV::Fatigue && !effect.mRange
            && !effect.mArea && !effect.mDuration && effect.mMagnitude && !effect.mScriptEffect;
    }

    bool releaseOblivionBuoyancy(World& world, const ESM4::Spell& spell, float power)
    {
        auto* combat = MWMechanics::combatService(world);
        const auto player = ESM::FormKey::dynamic("player", 1);
        const auto* cast = combat ? combat->findSpellCast(player) : nullptr;
        const auto* before = combat ? combat->findActorValues(player) : nullptr;
        const auto profile = resolveOblivionBuoyancy(world.getStore(), spell);
        if (!profile || !before || !cast || cast->mSpell != spell.mFormKey || cast->mReleased
            || !std::isfinite(power) || power < 0 || combat->getPlayerValue(ESM4::AV::Magicka) < cast->mCost)
            return false;

        auto values = *before;
        const auto change = [&](std::uint8_t av, ESM4::ActorValueModifier category, float delta) {
            values.mValues[av] = ESM4::changeActorValueModifier(values.mValues[av], values.mOwner, av, category, delta);
        };
        const float previous = values.mBuoyancy ? values.mBuoyancy->mMagnitude : 0.f;
        const float weight = MWWorld::Game::getPlayerInventoryWeight(world);
        const float feather = -ESM4::clampValueModifierDelta(
            ESM4::AV::Encumbrance, ESM::fourCC("FTHR"), -profile->mFeather * power, weight);
        change(ESM4::AV::Magicka, ESM4::ActorValueModifier::Damage, -cast->mCost);
        change(ESM4::AV::Encumbrance, ESM4::ActorValueModifier::Maximum, previous - feather);
        if (!values.mBuoyancy)
            change(ESM4::AV::WaterBreathing, ESM4::ActorValueModifier::Maximum, 1.f);
        values.mBuoyancy = ESM4::RuntimeTimedSpellMagnitude{spell.mFormKey, feather, profile->mDuration};
        combat->publishPlayerValues(world.getPlayer(), std::move(values),
            resolveOblivionPlayerDynamicBaseSettings(world.getStore()));
        Log(Debug::Info) << "M16 Buoyancy applied: feather=" << feather << " duration=" << profile->mDuration;
        return true;
    }

    std::optional<std::array<float, 3>> resolveOblivionPotionRestoration(
        const ESMStore& store, const ESM4::Potion& potion)
    {
        if ((potion.mFlags & ESM4::Rec_Deleted) || !potion.mScriptId.isZeroOrUnset()) return {};
        return resolveInstantRestoration(store, potion.mEffects);
    }

    bool consumeOblivionPotionAttributes(MWBase::World& world, const Ptr& item, const Ptr& actor)
    {
        auto* native = dynamic_cast<World*>(&world);
        auto* combat = native ? MWMechanics::combatService(*native) : nullptr;
        if (!combat || item.isEmpty() || actor.isEmpty() || actor != world.getPlayerPtr()
            || item.getCellRef().getCount() < 1 || item.getCellRef().getNativeBoundSource()
            || actor.getClass().getCreatureStats(actor).isDead()) return false;
        auto& inventory = actor.getClass().getInventoryStore(actor);
        if (item.getContainerStore() != &inventory) return false;
        const auto& store = world.getStore();
        const auto* potion = store.get<ESM4::Potion>().search(item.getCellRef().getRefId());
        const auto effect = potion ? resolveOblivionPotionAttributes(store, *potion) : std::nullopt;
        const auto key = ESM::FormKey::dynamic("player", 1);
        const auto* before = combat->findActorValues(key);
        const auto* life = combat->findActorLife(key);
        if (!effect || !before || !life || life->mPhase != ESM4::ActorLifePhase::Alive) return false;
        auto candidate = *before;
        candidate.mPotionAttributeEffects.push_back(*effect);
        for (const auto& modifier : effect->mModifiers)
            candidate.mValues[modifier.mAttribute] = ESM4::changeActorValueModifier(
                candidate.mValues[modifier.mAttribute], candidate.mOwner, modifier.mAttribute,
                ESM4::ActorValueModifier::Maximum, modifier.mDelta);
        const auto restoration = std::find_if(potion->mEffects.begin(), potion->mEffects.end(),
            [](const auto& entry) { return entry.mId == ESM::fourCC("REFA"); });
        const auto fatigueAmount = restoration == potion->mEffects.end() ? 0u : restoration->mMagnitude;
        const float fatigueDamage = candidate.mValues[ESM4::AV::Fatigue].mModifiers[2].value_or(0.f);
        if (fatigueAmount)
            candidate.mValues[ESM4::AV::Fatigue] = ESM4::changeActorValueModifier(candidate.mValues[ESM4::AV::Fatigue], candidate.mOwner,
                ESM4::AV::Fatigue, ESM4::ActorValueModifier::Damage, static_cast<float>(fatigueAmount));
        const float restored = candidate.mValues[ESM4::AV::Fatigue].mModifiers[2].value_or(0.f) - fatigueDamage;
        candidate.validate();
        const auto settings = resolveOblivionPlayerDynamicBaseSettings(store);
        auto debit = inventory.prepareItemRemoval(item, 1);
        if (debit->getCount() != 1 || !debit->isValid()) return false;
        MWBase::Environment::get().getWorldModel()->registerPtr(item);
        combat->publishPlayerValues(world.getPlayer(), std::move(candidate), settings);
        if (!debit->commit()) throw std::logic_error("native potion debit changed during publication");
        // The active list presents the last attribute in the drink first.
        if (const auto windows = MWBase::Environment::get().getWindowManagerOrNull())
            for (const auto& modifier : effect->mModifiers | std::views::reverse)
                if (modifier.mDelta < 0)
                {
                    const auto message = windows->getGameSettingString(
                        "Interface:DrainAttribute" + std::to_string(modifier.mAttribute), {});
                    if (!message.empty())
                        windows->messageBox(std::string(message));
                }
        Log(Debug::Info) << "M16 potion attributes applied: potion=" << effect->mPotion.serialize()
            << " duration=" << effect->mDuration << " modifiers=" << effect->mModifiers.size()
            << " fatigue_amount=" << fatigueAmount << " fatigue_restored=" << restored << " count=1";
        MWBase::Environment::get().getLuaManager()->itemConsumed(item, actor);
        debit->notifyConsumed();
        return true;
    }

    bool consumeOblivionPotionLight(World& world, const Ptr& item, const Ptr& actor, const ESM4::Potion& potion)
    {
        auto* combat = MWMechanics::combatService(world);
        if (!combat || actor != world.getPlayerPtr() || actor.getClass().getCreatureStats(actor).isDead())
            return false;
        const auto effect = resolvePotionLight(world.getStore(), potion);
        const auto key = ESM::FormKey::dynamic("player", 1);
        const auto* before = combat->findActorValues(key);
        const auto* life = combat->findActorLife(key);
        if (!effect || !before || !life || life->mPhase != ESM4::ActorLifePhase::Alive)
            return false;
        auto candidate = *before;
        candidate.mPotionLightEffects.push_back(*effect);
        candidate.validate();
        const auto settings = resolveOblivionPlayerDynamicBaseSettings(world.getStore());
        auto& inventory = actor.getClass().getInventoryStore(actor);
        auto debit = inventory.prepareItemRemoval(item, 1);
        if (debit->getCount() != 1 || !debit->isValid()) return false;
        MWBase::Environment::get().getWorldModel()->registerPtr(item);
        combat->publishPlayerValues(world.getPlayer(), std::move(candidate), settings);
        if (!debit->commit()) throw std::logic_error("native potion Light debit changed during publication");
        Log(Debug::Info) << "M16 potion Light applied: potion=" << effect->mPotion.serialize()
                         << " light=" << effect->mLight.serialize() << " magnitude=" << effect->mMagnitude
                         << " duration=" << effect->mDuration << " count=1";
        MWBase::Environment::get().getLuaManager()->itemConsumed(item, actor);
        debit->notifyConsumed();
        return true;
    }

    void validateOblivionPotionLight(const ESMStore& store, const ESM4::RuntimeState& state)
    {
        for (const auto& actor : state.mNativeActorValues)
            for (const auto& effect : actor.mPotionLightEffects)
            {
                const auto* potion = store.get<ESM4::Potion>().search(effect.mPotion);
                auto profile = potion ? resolvePotionLight(store, *potion) : std::nullopt;
                if (profile) profile->mElapsed = effect.mElapsed;
                if (!profile || *profile != effect)
                    throw std::invalid_argument("saved native potion Light source no longer resolves");
            }
    }

    bool consumeOblivionSharedPotionEffect(World& world, const Ptr& item, const Ptr& actor, const ESM4::Potion& potion)
    {
        if (actor != world.getPlayerPtr())
            return false;
        auto& stats = actor.getClass().getCreatureStats(actor);
        const auto profile = resolveSharedPotionEffect(world.getStore(), potion);
        if (!profile || stats.isDead())
            return false;

        auto debit = actor.getClass().getInventoryStore(actor).prepareItemRemoval(item, 1);
        if (debit->getCount() != 1 || !debit->isValid())
            return false;
        auto& model = *MWBase::Environment::get().getWorldModel();
        model.registerPtr(actor);
        model.registerPtr(item);
        MWMechanics::ActiveSpells::ActiveSpellParams spell(
            actor, item.getCellRef().getRefId(), potion.mFullName, {});
        spell.setFlag(ESM::ActiveSpells::Flag_Temporary);
        spell.setFlag(ESM::ActiveSpells::Flag_Stackable);
        // The shared effect owns the duration. Skip the TES3 cast presentation for a TES4 potion.
        spell.setFlag(ESM::ActiveSpells::Flag_Lua);
        ESM::ActiveEffect effect{};
        effect.mEffectId = profile->mId;
        effect.mMinMagnitude = effect.mMaxMagnitude = 1.f;
        effect.mDuration = effect.mTimeLeft = static_cast<float>(profile->mDuration);
        effect.mFlags = ESM::ActiveEffect::Flag_Ignore_Resistances | ESM::ActiveEffect::Flag_Ignore_Reflect
            | ESM::ActiveEffect::Flag_Ignore_SpellAbsorption;
        spell.getEffects().push_back(effect);
        stats.getActiveSpells().addSpell(spell);
        if (!debit->commit())
            throw std::logic_error("native potion debit changed during shared effect publication");
        // Publish the queued effect while the inventory is still open.
        // The next drink, the HUD and the magic list must see this dose.
        MWBase::Environment::get().getMechanicsManager()->updateMagicEffects(actor);
        Log(Debug::Info) << "M16 potion " << profile->mName << " applied: potion="
                         << item.getCellRef().getRefId().toDebugString() << " duration=" << profile->mDuration
                         << " count=1";
        MWBase::Environment::get().getLuaManager()->itemConsumed(item, actor);
        debit->notifyConsumed();
        return true;
    }

    void validateOblivionPotionAttributes(const ESMStore& store, const ESM4::RuntimeState& state)
    {
        for (const auto& actor : state.mNativeActorValues)
            for (const auto& effect : actor.mPotionAttributeEffects)
            {
                const auto* potion = store.get<ESM4::Potion>().search(effect.mPotion);
                const auto profile = potion ? resolveOblivionPotionAttributes(store, *potion) : std::nullopt;
                if (!profile || effect.mDuration != profile->mDuration || effect.mModifiers != profile->mModifiers)
                    throw std::invalid_argument("saved native potion attribute source no longer resolves");
            }
    }

    std::optional<std::array<float, 3>> resolveOblivionSpellRestoration(
        const ESMStore& store, const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::Spell) return {};
        return resolveInstantRestoration(store, spell.mEffects);
    }

    namespace SpellRules
    {
        constexpr std::array<std::string_view, 4> sFireFields{
            "native.fire.spell", "native.fire.magnitude", "native.fire.duration", "native.fire.elapsed"};

        constexpr std::string_view sFireTargetPrefix = "native.fire.target.";

        constexpr std::string_view sFireAgePrefix = "native.fire.age.";

        const ESM4::SpellEffect* weakFireballEffect(const ESM4::Spell& spell)
        {
            if ((spell.mFlags & ESM4::Rec_Deleted)
                || !spell.mData || spell.mData->mType != ESM4::SpellData::Spell || spell.mEffects.size() != 1)
                return nullptr;
            const auto& effect = spell.mEffects.front();
            if (effect.mId != ESM::fourCC("FIDG") || effect.mRange != ESM4::SpellEffect::Target || effect.mActorValue != ESM4::AV::Health
                || !effect.mMagnitude || !effect.mArea || !effect.mDuration || effect.mScriptEffect)
                return nullptr;
            return &effect;
        }

        const ESM4::EffectSetting* resolveTravenImmolation(const ESMStore& store, const ESM4::Spell& spell)
        {
            constexpr unsigned immolationFlags = 0x1b;
            if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::Spell
                || spell.mData->mFlags != immolationFlags || spell.mEffects.size() != 1)
                return nullptr;
            const auto& effect = spell.mEffects.front();
            if (effect.mId != ESM::fourCC("FIDG") || effect.mActorValue != ESM4::AV::Health || effect.mRange || effect.mArea
                || !effect.mMagnitude || !effect.mDuration || effect.mScriptEffect)
                return nullptr;
            const auto* definition = ingredientEffectDefinition(store, effect.mId);
            if (!definition || !definition->mData || definition->mData->mAssociatedData != ESM4::AV::Health
                || definition->mData->mSchool != ESM4::EffectProfile::Destruction
                || definition->mData->mResistanceActorValue != ESM4::AV::ResistFire)
                return nullptr;
            return definition;
        }

        std::optional<AreaFire> areaFire(const ESM4::Spell& spell)
        {
            if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::Spell
                || spell.mEffects.size() != 2) return {};
            const auto& a = spell.mEffects[0];
            const auto& b = spell.mEffects[1];
            for (const auto& effect : spell.mEffects)
                if (effect.mId != ESM::fourCC("FIDG") || effect.mRange != ESM4::SpellEffect::Target || effect.mActorValue != ESM4::AV::Health
                    || !effect.mMagnitude || !effect.mArea || effect.mScriptEffect) return {};
            if (a.mArea != b.mArea || (a.mDuration == 0) == (b.mDuration == 0)) return {};
            return a.mDuration ? AreaFire{b, a} : AreaFire{a, b};
        }

        bool isSpellMarker(const ESMStore& store, const ESM::FormKey& key)
        {
            const auto* placement = store.search<ESM4::Reference>(key);
            if (!placement || (placement->mFlags & ESM4::Rec_Deleted)) return false;
            const auto* marker = store.get<ESM4::Static>().search(placement->mBaseObj);
            return OblivionRole::classify(marker) != OblivionRole::Marker::Other;
        }

        const ESM4::SpellEffect* instantEnvironmentalArea(const ESM4::Spell& spell)
        {
            if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::Spell
                || spell.mEffects.size() != 1)
                return nullptr;
            const auto& effect = spell.mEffects.front();
            return (effect.mId == ESM::fourCC("FIDG") || effect.mId == ESM::fourCC("DGHE"))
                    && effect.mRange == ESM4::SpellEffect::Target && effect.mActorValue == ESM4::AV::Health
                    && effect.mMagnitude && effect.mArea && !effect.mDuration && !effect.mScriptEffect
                ? &effect : nullptr;
        }

        void validateFire(const OblivionEnvironmentalFire& fire)
        {
            if (!fire.mSpell.isContent() || ESM::FormKey::deserialize(fire.mSpell.serialize()) != fire.mSpell
                || !std::isfinite(fire.mMagnitude) || fire.mMagnitude <= 0
                || !std::isfinite(fire.mDuration) || fire.mDuration <= 0
                || !std::isfinite(fire.mElapsed) || fire.mElapsed < 0 || fire.mElapsed >= fire.mDuration)
                throw std::invalid_argument("invalid native environmental fire effect");
            for (const auto& [target, exposure] : fire.mTargets)
                if (target.isNull() || !std::isfinite(exposure.mScale) || exposure.mScale <= 0
                    || !std::isfinite(exposure.mElapsed) || exposure.mElapsed < 0 || exposure.mElapsed >= fire.mDuration)
                    throw std::invalid_argument("invalid native fire recipient");
        }
    }

    std::optional<OblivionEnvironmentalFire> resolveOblivionEnvironmentalFire(
        const ESMStore& store, const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::Spell
            || spell.mData->mFlags != sDisallowAbsorbReflect
            || spell.mEffects.size() != 1) return {};
        const auto& effect = spell.mEffects.front();
        if (effect.mId != ESM::fourCC("FIDG") || effect.mRange != ESM4::SpellEffect::Touch || !effect.mDuration
            || !effect.mMagnitude || effect.mArea || effect.mActorValue != ESM4::AV::Health || effect.mScriptEffect) return {};
        const ESM4::EffectSetting* definition = nullptr;
        std::set<ESM::FormId> seen;
        for (const auto& row : store.get<ESM4::EffectSetting>())
        {
            if (!seen.insert(row.mId).second) continue;
            const auto* winner = store.get<ESM4::EffectSetting>().search(row.mId);
            if (!winner || (winner->mFlags & ESM4::Rec_Deleted) || winner->mEffectCode != effect.mId) continue;
            if (definition) return {};
            definition = winner;
        }
        if (!definition || !definition->mData) return {};
        const auto& data = *definition->mData;
        if (data.mAssociatedData != ESM4::AV::Health || data.mSchool != ESM4::EffectProfile::Destruction
            || data.mResistanceActorValue != ESM4::AV::ResistFire
            || (data.mFlags & ESM4::EffectProfile::EnvironmentalFire) != ESM4::EffectProfile::EnvironmentalFire
            || (data.mFlags & (ESM4::EffectProfile::NoMagnitude | ESM4::EffectProfile::NoDuration)))
            return {};
        return OblivionEnvironmentalFire{spell.mFormKey, static_cast<float>(effect.mMagnitude),
            static_cast<float>(effect.mDuration), 0};
    }

    std::optional<OblivionEnvironmentalFire> readOblivionEnvironmentalFire(
        const ESM4::RuntimeReferenceState& reference)
    {
        const auto& values = reference.mCustomState;
        std::size_t count = 0;
        std::map<ESM::FormKey, OblivionEnvironmentalFire::Target> targets;
        std::size_t ages = 0;
        for (auto it = values.lower_bound("native.fire.");
             it != values.end() && it->first.starts_with("native.fire."); ++it)
        {
            if (it->first.starts_with(sFireAgePrefix))
            {
                ++ages;
                continue;
            }
            if (!it->first.starts_with(sFireTargetPrefix))
            {
                ++count;
                continue;
            }
            const auto id = it->first.substr(sFireTargetPrefix.size());
            const auto target = ESM::FormKey::deserialize(id);
            const auto* scale = std::get_if<double>(&it->second);
            const auto age = values.find(std::string(sFireAgePrefix) + id);
            const auto* elapsed = age == values.end() ? nullptr : std::get_if<double>(&age->second);
            if (!scale || !elapsed || target.serialize() != id)
                throw std::invalid_argument("invalid saved native fire recipient");
            targets.emplace(target, OblivionEnvironmentalFire::Target{static_cast<float>(*scale), static_cast<float>(*elapsed)});
        }
        if (ages != targets.size())
            throw std::invalid_argument("incomplete saved native fire recipient timer");
        if (!count && targets.empty()) return {};
        if (count != sFireFields.size()
            || std::any_of(sFireFields.begin(), sFireFields.end(), [&](auto key) { return !values.contains(key); }))
            throw std::invalid_argument("incomplete native environmental fire ownership");
        const auto* spell = std::get_if<std::string>(&values.find(sFireFields[0])->second);
        if (!spell) throw std::invalid_argument("invalid native environmental fire spell");
        const auto number = [&](std::size_t index) {
            const auto& value = values.find(sFireFields[index])->second;
            const auto* real = std::get_if<double>(&value);
            const auto* integer = std::get_if<std::int64_t>(&value);
            if (!real && !integer) throw std::invalid_argument("invalid native environmental fire number");
            const double result = real ? *real : static_cast<double>(*integer);
            if (!std::isfinite(result) || std::abs(result) > std::numeric_limits<float>::max())
                throw std::invalid_argument("nonfinite native environmental fire number");
            return static_cast<float>(result);
        };
        OblivionEnvironmentalFire result{ESM::FormKey::deserialize(*spell), number(1), number(2), number(3), std::move(targets)};
        validateFire(result);
        if (result.mSpell.serialize() != *spell)
            throw std::invalid_argument("noncanonical native environmental fire spell");
        return result;
    }

    void writeOblivionEnvironmentalFire(ESM4::RuntimeReferenceState& reference,
        const std::optional<OblivionEnvironmentalFire>& effect)
    {
        if (effect) validateFire(*effect);
        auto values = reference.mCustomState;
        std::erase_if(values, [](const auto& entry) { return entry.first.starts_with("native.fire."); });
        if (effect)
        {
            values.emplace(sFireFields[0], effect->mSpell.serialize());
            values.emplace(sFireFields[1], double(effect->mMagnitude));
            values.emplace(sFireFields[2], double(effect->mDuration));
            values.emplace(sFireFields[3], double(effect->mElapsed));
            for (const auto& [target, exposure] : effect->mTargets)
            {
                values.emplace(std::string(sFireTargetPrefix) + target.serialize(), double(exposure.mScale));
                values.emplace(std::string(sFireAgePrefix) + target.serialize(), double(exposure.mElapsed));
            }
        }
        reference.mCustomState.swap(values);
    }

    namespace SpellRules
    {
        std::optional<WizardsFury> resolveWizardsFury(const ESMStore& store, const ESM4::Spell& spell)
        {
            if ((spell.mFlags & ESM4::Rec_Deleted)
                || !spell.mData || spell.mData->mType != ESM4::SpellData::Spell || spell.mEffects.size() != 3)
                return std::nullopt;
            const auto& fire = spell.mEffects[0];
            const auto& frost = spell.mEffects[1];
            const auto& shock = spell.mEffects[2];
            if (fire.mId != ESM::fourCC("FIDG") || frost.mId != ESM::fourCC("FRDG")
                || shock.mId != ESM::fourCC("SHDG") || !fire.mDuration
                || !fire.mMagnitude || !frost.mMagnitude || !shock.mMagnitude)
                return std::nullopt;
            auto instantFire = fire;
            instantFire.mDuration = 0;
            const auto frostDamage = resolveTargetDamage(store, {frost});
            const auto shockDamage = resolveTargetDamage(store, {shock});
            if (!resolveTargetDamage(store, {instantFire}) || !frostDamage || !shockDamage)
                return std::nullopt;
            return WizardsFury{fire, *frostDamage, *shockDamage};
        }

        std::optional<OblivionTargetDamage> environmentalProjectile(const ESMStore& store, const ESM4::Spell& spell)
        {
            if (const auto fire = areaFire(spell))
                return resolveTargetDamage(store, {fire->mImpact}, false, true);
            if (const auto* impact = instantEnvironmentalArea(spell))
                return resolveTargetDamage(store, {*impact}, false, true);
            if (weakFireballEffect(spell) || resolveWizardsFury(store, spell))
                return {};
            const auto damage = resolveOblivionTargetSpellDamage(store, spell);
            if (!damage || (damage->mEffectCode != ESM::fourCC("FIDG") && damage->mEffectCode != ESM::fourCC("FRDG")
                               && damage->mEffectCode != ESM::fourCC("SHDG")))
                return {};
            return damage;
        }
    }

    bool supportsOblivionCaptivate(const ESMStore& store, const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData
            || spell.mData->mType != ESM4::SpellData::Spell || spell.mEffects.size() != 1) return false;
        if (const auto* winner = store.getFormKeyIndex().winner(spell.mFormKey);
            winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_SPEL)) return false;
        const auto& effect = spell.mEffects.front();
        return effect.mMagnitude && effect.mDuration
            && !effect.mArea && effect.mRange == ESM4::SpellEffect::Touch && charmDefinition(store, effect);
    }

    std::optional<OblivionTargetDamage> resolveOblivionOpenSpell(const ESMStore& store, const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData
            || spell.mData->mType != ESM4::SpellData::Spell || spell.mEffects.size() != 1)
            return {};
        return resolveOpenProjectile(store, spell.mEffects.front());
    }

    static const ESM4::EffectSetting* openDefinition(const ESMStore& store, const ESM4::SpellEffect& effect)
    {
        if (effect.mId != ESM::fourCC("OPEN") || effect.mDuration || effect.mScriptEffect)
            return nullptr;
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        if (!definition || !definition->mData || definition->mData->mSchool != ESM4::EffectProfile::Alteration
            || definition->mData->mResistanceActorValue != ESM4::EffectProfile::NoResistance)
            return nullptr;
        return definition;
    }

    std::optional<OblivionTargetDamage> SpellRules::resolveOpenProjectile(
        const ESMStore& store, const ESM4::SpellEffect& effect)
    {
        if (effect.mRange != ESM4::SpellEffect::Target || effect.mArea)
            return {};
        const auto* definition = openDefinition(store, effect);
        return definition ? resolveUtilityProjectile(*definition, effect, 0) : std::nullopt;
    }

    bool SpellRules::supportsOpenDelivery(const ESMStore& store, const ESM4::SpellEffect& effect)
    {
        // The Unwelcome Guest and Open Very Hard Lock use contact even
        // though the spellmaking definition only offers target delivery.
        const auto* definition = openDefinition(store, effect);
        return definition && effect.mMagnitude && (effect.mRange == ESM4::SpellEffect::Touch
            || (effect.mRange == ESM4::SpellEffect::Target && resolveUtilityProjectile(*definition, effect, 0)));
    }

    bool SpellRules::supportsCharmDelivery(const ESMStore& store, const ESM4::SpellEffect& effect)
    {
        if (!effect.mMagnitude || !effect.mDuration)
            return false;
        const auto* definition = charmDefinition(store, effect);
        return definition && (effect.mRange == ESM4::SpellEffect::Touch
            || (effect.mRange == ESM4::SpellEffect::Target
                && resolveUtilityProjectile(*definition, effect, ESM4::AV::ResistMagic)));
    }

    const ESM4::Enchantment* SpellRules::resolveDeliveredScroll(
        const ESMStore& store, const ESM4::Book& book, unsigned range)
    {
        if (const auto* scroll = resolveSingleScrollEnchantment(store, book))
        {
            const auto& effect = scroll->mEffects.front();
            if (effect.mRange != range)
                return nullptr;
            if ((range == ESM4::SpellEffect::Touch && supportsOpenDelivery(store, effect))
                || supportsCharmDelivery(store, effect))
                return scroll;
        }
        return resolveOblivionTimedScroll(store, book, range);
    }

    void writeOblivionCharm(ESM4::RuntimeReferenceState& reference, const std::optional<OblivionCharm>& effect)
    {
        auto& values = reference.mCustomState;
        if (!effect)
        {
            std::erase_if(values, [](const auto& entry) { return entry.first.starts_with(sCharmPrefix); });
            return;
        }
        validateCharm(*effect);
        const auto prefix = std::string(sCharmPrefix) + effect->mSource.serialize();
        values[prefix + ".magnitude"] = double(effect->mMagnitude);
        values[prefix + ".elapsed"] = double(effect->mElapsed);
    }

    namespace SpellRules
    {
        std::optional<AccessionSummon> readAccessionSummon(const ESM4::RuntimeReferenceState& reference)
        {
            const auto& custom = reference.mCustomState;
            const auto source = custom.find(sSummonSpell);
            const auto timer = custom.find(sSummonRemaining);
            if (source == custom.end() && timer == custom.end())
                return std::nullopt;
            const auto* key = source == custom.end() ? nullptr : std::get_if<std::string>(&source->second);
            const auto* remaining = timer == custom.end() ? nullptr : std::get_if<double>(&timer->second);
            if (!key || !remaining || !std::isfinite(*remaining) || *remaining <= 0)
                throw std::invalid_argument("invalid native accession summon state");
            const auto spell = ESM::FormKey::deserialize(*key);
            if (!spell.isContent() || spell.serialize() != *key || !reference.mKey.isDynamic())
                throw std::invalid_argument("invalid native accession summon identity");
            return AccessionSummon{spell, *remaining};
        }
    }

    void OblivionReferenceEffectIndex::refresh(const ESM4::RuntimeState& state)
    {
        if (mValid && mState == &state && mStorage == state.mReferences.data()
            && mSize == state.mReferences.size()) return;
        std::vector<ESM::FormKey> fire;
        std::vector<ESM::FormKey> charm;
        std::vector<ESM::FormKey> demoralized;
        std::vector<ESM::FormKey> summons;
        for (const auto& reference : state.mReferences)
        {
            if (readOblivionEnvironmentalFire(reference)) fire.push_back(reference.mKey);
            if (!readOblivionCharms(reference).empty()) charm.push_back(reference.mKey);
            if (hasDemoralize(reference)) demoralized.push_back(reference.mKey);
            if (readAccessionSummon(reference)) summons.push_back(reference.mKey);
        }
        mFire.swap(fire);
        mCharm.swap(charm);
        mDemoralized.swap(demoralized);
        mSummons.swap(summons);
        mState = &state;
        mStorage = state.mReferences.data();
        mSize = state.mReferences.size();
        mValid = true;
    }

    const std::vector<ESM::FormKey>& OblivionReferenceEffectIndex::fire(const ESM4::RuntimeState& state)
    {
        refresh(state);
        return mFire;
    }

    const std::vector<ESM::FormKey>& OblivionReferenceEffectIndex::charm(const ESM4::RuntimeState& state)
    {
        refresh(state);
        return mCharm;
    }

    const std::vector<ESM::FormKey>& OblivionReferenceEffectIndex::demoralized(const ESM4::RuntimeState& state)
    {
        refresh(state);
        return mDemoralized;
    }

    const std::vector<ESM::FormKey>& OblivionReferenceEffectIndex::summons(const ESM4::RuntimeState& state)
    {
        refresh(state);
        return mSummons;
    }

    void OblivionReferenceEffectIndex::forgetFire(const ESM::FormKey& key) { std::erase(mFire, key); }
    void OblivionReferenceEffectIndex::forgetCharm(const ESM::FormKey& key) { std::erase(mCharm, key); }
    void OblivionReferenceEffectIndex::forgetDemoralized(const ESM::FormKey& key) { std::erase(mDemoralized, key); }
    void OblivionReferenceEffectIndex::forgetSummon(const ESM::FormKey& key) { std::erase(mSummons, key); }

    bool World::Game::isDemoralized(const World& gameWorld, const ESM::FormKey& actor)
    {
        const auto* reference = MWWorld::Game::findSavedReference(gameWorld, actor);
        return reference && hasDemoralize(*reference);
    }

    std::optional<OblivionTargetDamage> resolveOblivionTargetSpellDamage(
        const ESMStore& store, const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::Spell) return {};
        if (const auto* fireball = weakFireballEffect(spell))
        {
            // The projectile carries the rate. Its recipient owns the duration after impact.
            auto launch = *fireball;
            launch.mDuration = 0;
            return resolveTargetDamage(store, {launch}, false, true);
        }
        if (const auto fury = resolveWizardsFury(store, spell))
            return fury->mShock;
        return resolveTargetDamage(store, spell.mEffects);
    }

    std::optional<OblivionCreatureCombatSpell> resolveOblivionCreatureCombatSpell(
        const ESMStore& store, const ESM::FormKey& creature, const ESM::FormKey& selected)
    {
        const auto* base = store.get<ESM4::Creature>().search(creature);
        if (!base || (base->mFlags & ESM4::Rec_Deleted)) return {};
        const auto& spells = store.get<ESM4::Spell>();
        for (const auto id : base->mSpell)
        {
            const auto* spell = spells.search(id);
            if (!spell || (spell->mFlags & ESM4::Rec_Deleted) || !spell->mData || spell->mData->mType != ESM4::SpellData::LesserPower
                || spell->mEffects.size() != 2 || (!selected.isNull() && spell->mFormKey != selected))
                continue;
            if (const auto* winner = store.getFormKeyIndex().winner(spell->mFormKey);
                winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_SPEL))
                continue;
            const auto frost = std::ranges::find(spell->mEffects, ESM::fourCC("FRDG"), &ESM4::SpellEffect::mId);
            const auto fatigue = std::ranges::find(spell->mEffects, ESM::fourCC("DGFA"), &ESM4::SpellEffect::mId);
            if (frost == spell->mEffects.end() || fatigue == spell->mEffects.end() || fatigue->mArea)
                continue;
            const auto frostDamage = resolveTargetDamage(store, {*frost});
            const auto fatigueDamage = resolveTargetDamage(store, {*fatigue}, true);
            if (frostDamage && fatigueDamage)
                return OblivionCreatureCombatSpell{spell->mFormKey, static_cast<float>(spell->mData->mCost),
                    *frostDamage, fatigueDamage->mMagnitude};
        }
        return {};
    }

    bool releaseOblivionSelfScroll(MWBase::World& world, const ESM::FormKey& scroll)
    {
        auto* native = dynamic_cast<World*>(&world);
        auto* combat = native ? MWMechanics::combatService(*native) : nullptr;
        const auto actor = ESM::FormKey::dynamic("player", 1);
        const auto* cast = combat ? combat->findSpellCast(actor) : nullptr;
        const auto* life = combat ? combat->findActorLife(actor) : nullptr;
        const auto* current = combat ? combat->findActorValues(actor) : nullptr;
        const auto* book = world.getStore().get<ESM4::Book>().search(scroll);
        if (!cast || cast->mSpell != scroll || cast->mReleased || cast->mCost != 0
            || !life || life->mPhase != ESM4::ActorLifePhase::Alive || !current || !book) return false;
        if (const auto* script = resolveOblivionScriptedScroll(world.getStore(), *book))
            return world.getScriptsEnabled() && scriptHost(*native)
                && scriptHost(*native)->supportsStartEffect(script->mScriptEffect->mScript);
        if (const auto* enchantment = resolveOblivionTimedScroll(world.getStore(), *book))
            return applyPlayerMagic(*native, world.getPlayerPtr(), scroll, ESM4::MagicOrigin::Scroll, enchantment->mEffects);
        if (const auto summon = resolvePlayerSummon(world.getStore(), scroll))
            return placePlayerSummon(*native, scroll, *summon);
        auto values = *current;
        if (supportsOblivionFrostShell(world.getStore(), *book))
        {
            const bool refresh = values.mFrostShell.has_value();
            const auto& effect = resolveSingleScrollEnchantment(world.getStore(), *book)->mEffects.front();
            const float magnitude = effect.mMagnitude;
            const float duration = effect.mDuration;
            // One shield slot. Replace both contributions together on recast.
            const float delta = magnitude - (refresh ? values.mFrostShell->mMagnitude : 0.f);
            for (const auto av : std::array<std::uint8_t, 2>{ESM4::AV::DefendBonus, ESM4::AV::ResistFrost})
                values.mValues[av] = ESM4::changeActorValueModifier(values.mValues[av], values.mOwner, av,
                    ESM4::ActorValueModifier::Maximum, delta);
            values.mFrostShell = ESM4::RuntimeTimedSpellMagnitude{scroll, magnitude, duration};
            combat->publishPlayerValues(world.getPlayer(), std::move(values),
                resolveOblivionPlayerDynamicBaseSettings(world.getStore()));
            Log(Debug::Info) << "M16 Frost Shell applied: scroll=" << scroll.serialize()
                << " armor=" << magnitude << " resist_frost=" << magnitude
                << " duration=" << duration << " refresh=" << refresh;
            return true;
        }
        const auto enchantment = resolveOblivionScrollChameleon(world.getStore(), *book);
        if (!enchantment)
            return MWWorld::Game::updatePlayerBoundSpells(*native, scroll, 0.0);
        auto& effects = values.mScrollChameleon;
        const auto previous = std::find_if(effects.begin(), effects.end(),
            [&](const auto& effect) { return effect.mEnchantment == *enchantment; });
        const bool refresh = previous != effects.end();
        const auto& authored = resolveSingleScrollEnchantment(world.getStore(), *book)->mEffects.front();
        const float delta = ESM4::applyScrollChameleon(effects,
            {scroll, *enchantment, float(authored.mMagnitude), 0.f, float(authored.mDuration)});
        if (delta != 0)
            values.mValues[ESM4::AV::Chameleon] = ESM4::changeActorValueModifier(values.mValues[ESM4::AV::Chameleon], values.mOwner, ESM4::AV::Chameleon,
                ESM4::ActorValueModifier::Maximum, delta);
        values.validate();
        combat->publishPlayerValues(world.getPlayer(), std::move(values),
            resolveOblivionPlayerDynamicBaseSettings(world.getStore()));
        Log(Debug::Info) << "M16 Chameleon applied: scroll=" << scroll.serialize()
            << " enchantment=" << enchantment->serialize() << " magnitude=" << authored.mMagnitude
            << " duration=" << authored.mDuration << " refresh=" << refresh;
        return true;
    }

    void validateOblivionSelfScrollEffects(const ESMStore& store, const ESM4::RuntimeState& state)
    {
        for (const auto& actor : state.mNativeActorValues)
        {
            if (const auto& effect = actor.mFrostShell)
            {
                const auto* book = store.get<ESM4::Book>().search(effect->mSpell);
                const auto* enchantment = book ? resolveSingleScrollEnchantment(store, *book) : nullptr;
                if (!enchantment || !supportsOblivionFrostShell(store, *book)
                    || effect->mMagnitude != enchantment->mEffects.front().mMagnitude
                    || effect->mRemaining > enchantment->mEffects.front().mDuration)
                    throw std::invalid_argument("saved Frost Shell differs from its winning scroll");
            }
            for (const auto& effect : actor.mScrollChameleon)
            {
                const auto* book = store.get<ESM4::Book>().search(effect.mScroll);
                const auto source = book ? resolveOblivionScrollChameleon(store, *book) : std::nullopt;
                const auto* enchantment = book ? resolveSingleScrollEnchantment(store, *book) : nullptr;
                if (!source || *source != effect.mEnchantment || !enchantment
                    || effect.mMagnitude != enchantment->mEffects.front().mMagnitude
                    || effect.mDuration != enchantment->mEffects.front().mDuration)
                    throw std::invalid_argument("saved native Chameleon source no longer resolves");
            }
        }
    }

    bool beginOblivionScrollCast(MWBase::World& world, const Ptr& item, ESM4::SpellCastState cast)
    {
        auto* native = dynamic_cast<World*>(&world);
        auto* combat = native ? MWMechanics::combatService(*native) : nullptr;
        const auto actor = world.getPlayerPtr();
        if (!combat || item.isEmpty() || item.getCellRef().getCount() < 1
            || item.getCellRef().getNativeBoundSource() || cast.mCost != 0) return false;
        const auto& store = world.getStore();
        const auto* book = store.get<ESM4::Book>().search(item.getCellRef().getRefId());
        const auto key = store.get<ESM4::Book>().findFormKey(item.getCellRef().getRefId());
        if (!book || !key || cast.mSpell != *key || !supportsOblivionScrollCast(store, *book)) return false;
        if (const auto* effect = resolveOblivionScriptedScroll(store, *book);
            effect && (!world.getScriptsEnabled() || !scriptHost(*native)
                || !scriptHost(*native)->supportsStartEffect(effect->mScriptEffect->mScript)))
            return false;
        auto& inventory = actor.getClass().getInventoryStore(actor);
        if (item.getContainerStore() != &inventory) return false;
        MWBase::Environment::get().getWorldModel()->registerPtr(item);
        auto debit = inventory.prepareItemRemoval(item, 1);
        if (debit->getCount() != 1 || !debit->isValid()) return false;
        if (!combat->beginSpellCast(ESM::FormKey::dynamic("player", 1), std::move(cast), false)) return false;
        // No callbacks between admitted cast ownership and its prepared debit.
        if (!debit->commit()) throw std::logic_error("native scroll debit changed during admission");
        Log(Debug::Info) << "M16 native scroll consumed: book=" << key->serialize() << " count=1 magicka_cost=0";
        const auto windows = MWBase::Environment::get().getWindowManager();
        if (windows->getSelectedEnchantItem() == item)
        {
            inventory.setSelectedEnchantItem(inventory.end());
            windows->unsetSelectedSpell();
        }
        MWBase::Environment::get().getLuaManager()->itemConsumed(item, actor);
        debit->notifyConsumed();
        return true;
    }

    const ESM4::SpellEffect* resolveOblivionVoiceOfSheogorath(const ESM4::Enchantment& enchantment)
    {
        if ((enchantment.mFlags & ESM4::Rec_Deleted) || !enchantment.mData
            || static_cast<MWWorld::OblivionEnchantmentType>(enchantment.mData->mType) != MWWorld::OblivionEnchantmentType::Staff || enchantment.mEffects.size() != 1)
            return nullptr;
        const auto& effect = enchantment.mEffects.front();
        return effect.mId == ESM::fourCC("SEFF") && effect.mRange == ESM4::SpellEffect::Target && effect.mArea > 0
                && effect.mDuration > 0 && effect.mMagnitude == 0 && effect.mScriptEffect
                && effect.mScriptEffect->mScript.isContent()
                && effect.mScriptEffect->mVisualEffect == ESM::fourCC("STRP")
                && effect.mScriptEffect->mFlags == 0 ? &effect : nullptr;
    }

    const ESM4::SpellEffect* resolveOblivionInstantScriptedStaff(const ESM4::Enchantment& enchantment)
    {
        if ((enchantment.mFlags & ESM4::Rec_Deleted) || !enchantment.mData
            || static_cast<OblivionEnchantmentType>(enchantment.mData->mType) != OblivionEnchantmentType::Staff
            || enchantment.mEffects.size() != 1)
            return nullptr;
        const auto& effect = enchantment.mEffects.front();
        // Sanguine Rose uses the hostile Destruction visual on a zero-duration actor hit.
        return effect.mId == ESM::fourCC("SEFF") && effect.mRange == ESM4::SpellEffect::Target
                && !effect.mArea && !effect.mDuration && !effect.mMagnitude && effect.mScriptEffect
                && effect.mScriptEffect->mScript.isContent()
                && effect.mScriptEffect->mVisualEffect == ESM::fourCC("DGAT")
                && effect.mScriptEffect->mFlags == 1 ? &effect : nullptr;
    }

    bool SpellRules::isTimedShockStaff(const ESM4::Enchantment& enchantment)
    {
        if (enchantment.mEffects.size() != 2 || !enchantment.mData
            || static_cast<OblivionEnchantmentType>(enchantment.mData->mType) != OblivionEnchantmentType::Staff)
            return false;
        const auto& shock = enchantment.mEffects.front();
        const auto& weakness = enchantment.mEffects.back();
        return shock.mId == ESM::fourCC("SHDG") && shock.mActorValue == ESM4::AV::Health
            && weakness.mId == ESM::fourCC("WKSH") && weakness.mActorValue == ESM4::AV::ResistShock
            && shock.mRange == ESM4::SpellEffect::Target && weakness.mRange == shock.mRange
            && shock.mArea && weakness.mArea == shock.mArea
            && shock.mMagnitude && weakness.mMagnitude && shock.mDuration && weakness.mDuration
            && !shock.mScriptEffect && !weakness.mScriptEffect;
    }

    std::optional<OblivionTargetDamage> SpellRules::resolveStaffProjectile(
        const ESMStore& store, const ESM4::Enchantment& enchantment, const OblivionScriptManager* scripts)
    {
        if (enchantment.mEffects.size() == 1 && enchantment.mEffects.front().mId == ESM::fourCC("STRP"))
        {
            const auto& trap = enchantment.mEffects.front();
            const auto* definition = ingredientEffectDefinition(store, trap.mId);
            if (!definition || trap.mRange != ESM4::SpellEffect::Target || !trap.mDuration
                || trap.mDuration > 65535 || trap.mScriptEffect || trap.mMagnitude || trap.mArea)
                return {};
            return resolveUtilityProjectile(*definition, trap, ESM4::AV::ResistMagic);
        }
        const auto* scripted = resolveOblivionVoiceOfSheogorath(enchantment);
        if (!scripted)
            scripted = resolveOblivionInstantScriptedStaff(enchantment);
        if (scripted)
        {
            const auto* visual = ingredientEffectDefinition(store, *scripted->mScriptEffect->mVisualEffect);
            const auto& script = scripted->mScriptEffect->mScript;
            if (visual && scripts && (scripts->supportsStartFinishEffect(script)
                    || (!scripted->mDuration && scripts->supportsStartEffect(script))))
                return resolveUtilityProjectile(*visual, *scripted, 0);
            return {};
        }
        if (isTimedShockStaff(enchantment))
        {
            const auto* weakness = ingredientEffectDefinition(store, ESM::fourCC("WKSH"));
            if (!weakness || !weakness->mData
                || weakness->mData->mAssociatedData != enchantment.mEffects.back().mActorValue
                || weakness->mData->mSchool != ESM4::EffectProfile::Destruction
                || weakness->mData->mResistanceActorValue != ESM4::AV::ResistMagic
                || (weakness->mData->mFlags & ESM4::EffectProfile::HostileProjectile)
                    != ESM4::EffectProfile::HostileProjectile)
                return {};
            // The flight carries the rate. Each recipient owns both durations after impact.
            auto launch = enchantment.mEffects.front();
            launch.mDuration = 0;
            return resolveTargetDamage(store, {launch}, true, true);
        }
        return resolveTargetDamage(store, enchantment.mEffects, true, true);
    }

    std::optional<OblivionStaffCastInputs> resolveOblivionStaffCastInputs(
        const ESMStore& store, const ESM4::Weapon& weapon, const OblivionScriptManager* scripts)
    {
        if ((weapon.mFlags & ESM4::Rec_Deleted) || weapon.mData.type != ESM4::WeaponType::Staff) return {};
        // Inventory-only acquisition and equip events do not own the attack.
        if (!weapon.mScriptId.isZeroOrUnset())
        {
            const auto key = store.get<ESM4::Weapon>().findFormKey(ESM::RefId(weapon.mId));
            if (!scripts || !key || !scripts->hasOnlyInventoryEvents(*key)) return {};
        }
        const auto* enchantment = store.get<ESM4::Enchantment>().search(weapon.mEnchantment);
        if (!enchantment || (enchantment->mFlags & ESM4::Rec_Deleted) || !enchantment->mData
            || static_cast<MWWorld::OblivionEnchantmentType>(enchantment->mData->mType) != MWWorld::OblivionEnchantmentType::Staff) return {};
        const auto damage = resolveStaffProjectile(store, *enchantment, scripts);
        if (!damage) return {};
        return OblivionStaffCastInputs{enchantment->mFormKey,
            static_cast<float>(enchantment->mData->mCost), static_cast<float>(weapon.mEnchantmentPoints), *damage};
    }

    bool supportsOblivionDefaultCombatParalysis(const ESMStore& store)
    {
        const auto key = MWWorld::OblivionRole::DefaultParalysis;
        const auto* metadata = store.getFormKeyIndex().winner(key);
        const ESM4::Spell* spell = nullptr;
        // Missing or non-spell forms use the fallback.
        if (!metadata || (!metadata->mDeleted && metadata->mRecordType == ESM4::REC_SPEL))
        {
            spell = store.get<ESM4::Spell>().search(key);
            if (metadata && !spell)
                return false; // Indexed winning Spell must have a typed definition.
        }
        const auto& effects = store.get<ESM4::EffectSetting>();
        const ESM4::EffectSetting* paralysis = nullptr;
        std::set<ESM::FormId> seen;
        for (const auto& record : effects)
        {
            if (!seen.insert(record.mId).second)
                continue;
            const auto* effect = effects.search(record.mId);
            if (!effect || effect->mEffectCode != ESM::fourCC("PARA"))
                continue;
            if (const auto identity = effects.findFormKey(ESM::RefId(effect->mId)))
                if (const auto* winner = store.getFormKeyIndex().winner(*identity);
                    winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_MGEF))
                    continue;
            if (paralysis)
                return false; // Do not guess an order between different keys with the same code.
            paralysis = effect;
        }
        return ESM4::supportsDefaultCombatParalysisProfile(spell, paralysis);
    }
}
