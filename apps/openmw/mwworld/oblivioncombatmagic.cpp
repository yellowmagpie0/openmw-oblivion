#include <components/esm4/loadcont.hpp>
#include "oblivionroles.hpp"
#include "oblivioncombatdata.hpp"
#include <components/esm4/loadstat.hpp>
#include "oblivioncombatmagic.hpp"
#include "spellrules.hpp"
#include "oblivionhealthability.hpp"

#include "esmstore.hpp"
#include "../mwrender/animation.hpp"
#include "../mwbase/soundmanager.hpp"
#include <components/resource/resourcesystem.hpp>
#include <components/misc/resourcehelpers.hpp>
#include <components/esm4/loadsoun.hpp>
#include <components/esm4/loadfact.hpp>
#include "worldimp.hpp"
#include "timestamp.hpp"
#include "class.hpp"
#include "player.hpp"
#include "inventorystore.hpp"
#include "scene.hpp"
#include "worldmodel.hpp"
#include "../mwbase/environment.hpp"
#include "../mwbase/luamanager.hpp"
#include "../mwbase/mechanicsmanager.hpp"
#include "projectilemanager.hpp"
#include "oblivionprofileservices.hpp"
#include "scriptruntime.hpp"
#include "oblivionactorstats.hpp"
#include "../mwbase/world.hpp"
#include "../mwmechanics/oblivioncombat.hpp"
#include "../mwmechanics/actorpackages.hpp"
#include "../mwmechanics/oblivionmelee.hpp"
#include "../mwmechanics/creaturestats.hpp"
#include "../mwphysics/physicssystem.hpp"
#include "../mwphysics/collisiontype.hpp"
#include "../mwrender/renderingmanager.hpp"
#include <components/debug/debuglog.hpp>
#include <components/settings/values.hpp>

#include <components/esm4/combatmagicprofile.hpp>
#include <components/esm4/ability.hpp>
#include <components/esm4/common.hpp>
#include <components/esm3/loadalch.hpp>
#include <components/esm3/loadmgef.hpp>
#include <components/esm4/loadmgef.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadclot.hpp>
#include <components/esm4/loadligh.hpp>
#include <components/esm4/loadspel.hpp>
#include <components/esm4/combatsettings.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loadlvlc.hpp>
#include <components/esm4/loadench.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/esm4/loadacti.hpp>
#include <components/esm4/runtimestate.hpp>
#include <components/esm4/runtimereferences.hpp>

#include <bit>
#include <set>
#include <cmath>
#include <sstream>
#include <limits>
#include <algorithm>
#include <components/esm4/loadalch.hpp>
#include <components/esm4/loadingr.hpp>
#include <components/esm4/loadbook.hpp>
#include "../mwbase/windowmanager.hpp"
#include <components/esm4/ingredientuse.hpp>

namespace MWWorld
{
    using namespace SpellRules;

    namespace SpellRules
    {
        const ESM4::EffectSetting* ingredientEffectDefinition(const ESMStore& store, std::uint32_t code)
        {
            const ESM4::EffectSetting* result = nullptr;
            std::set<ESM::FormId> seen;
            for (const auto& row : store.get<ESM4::EffectSetting>())
            {
                if (!seen.insert(row.mId).second) continue;
                const auto* definition = store.get<ESM4::EffectSetting>().search(row.mId);
                if (!definition || (definition->mFlags & ESM4::Rec_Deleted) || definition->mEffectCode != code) continue;
                if (const auto key = store.get<ESM4::EffectSetting>().findFormKey(ESM::RefId(definition->mId)))
                    if (const auto* winner = store.getFormKeyIndex().winner(*key);
                        winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_MGEF)) continue;
                if (result) return nullptr;
                result = definition;
            }
            return result;
        }
    }

    VFS::Path::Normalized oblivionMagicEffectModel(const ESM4::EffectSetting& effect)
    {
        const auto model = std::ranges::find(effect.mSubRecords, ESM::fourCC("MODL"), &ESM4::RawSubRecord::mType);
        if (model == effect.mSubRecords.end() || model->mData.empty() || model->mData.front() == 0)
            return {};
        const auto end = std::ranges::find(model->mData, std::uint8_t{0});
        return Misc::ResourceHelpers::correctMeshPath(VFS::Path::Normalized(
            std::string(model->mData.begin(), end)));
    }

    const ESM4::EffectSetting* resolveOblivionSelfFireWeakness(const ESMStore& store, const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::Spell
            || spell.mData->mCost != 0 || !(spell.mData->mFlags & 1) || spell.mEffects.size() != 1)
            return nullptr;
        const auto& effect = spell.mEffects.front();
        if (effect.mId != ESM::fourCC("WKFI") || effect.mActorValue != 61 || effect.mArea || effect.mRange
            || !effect.mMagnitude || !effect.mDuration || effect.mScriptEffect)
            return nullptr;
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        if (!definition || !definition->mData || definition->mData->mAssociatedData != 61
            || definition->mData->mResistanceActorValue != 64)
            return nullptr;
        return definition;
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
            || effect.mActorValue != 10 || effect.mScriptEffect) return {};
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        if (!definition || !definition->mData) return {};
        const auto& data = *definition->mData;
        if (data.mAssociatedForm || data.mAssociatedData != 10) return {};
        // ENIT's upper three bytes are padding in original records. Food and
        // non-food ingestion have different potency; never infer one from EFIT.
        const auto flags = ingredient.mEnchantment.flags & 0xff;
        if (effect.mId == ESM::fourCC("REFA") && flags == 3
            && data.mFlags == 0x01000870 && data.mSchool == 5 && data.mResistanceActorValue == -1)
            return ESM4::IngredientFatigueProfile{};
        if (effect.mId == ESM::fourCC("DGFA") && flags == 1
            && data.mFlags == 0x01001c75 && data.mBaseCost == 4.4f
            && data.mSchool == 2 && data.mResistanceActorValue == 64)
            return ESM4::NoviceIngredientFatigueDamage;
        return {};
    }

    std::optional<ESM4::IngredientFatigueProfile> resolveOblivionIngredientHealthRestoration(
        const ESMStore& store, const ESM4::Ingredient& ingredient)
    {
        if ((ingredient.mFlags & ESM4::Rec_Deleted) || !ingredient.mScriptId.isZeroOrUnset()
            || ingredient.mEffects.empty() || (ingredient.mEnchantment.flags & 0xff) != 1) return {};
        const auto key = store.get<ESM4::Ingredient>().findFormKey(ESM::RefId(ingredient.mId));
        if (!key) return {};
        if (const auto* winner = store.getFormKeyIndex().winner(*key);
            winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_INGR)) return {};
        const auto& effect = ingredient.mEffects.front();
        if (effect.mId != ESM::fourCC("REHE") || !effect.mMagnitude || effect.mDuration
            || effect.mRange || effect.mArea || effect.mActorValue != 8 || effect.mScriptEffect) return {};
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        if (!definition || !definition->mData) return {};
        const auto& data = *definition->mData;
        if (data.mFlags != 0x01000870 || data.mBaseCost != 10.f || data.mAssociatedForm
            || data.mAssociatedData != 8 || data.mSchool != 5 || data.mResistanceActorValue != -1) return {};
        return ESM4::NoviceIngredientHealthRestoration;
    }

    static bool supportsEnduranceFood(const ESMStore& store, const ESM4::Ingredient& ingredient)
    {
        const auto key = store.get<ESM4::Ingredient>().findFormKey(ESM::RefId(ingredient.mId));
        if (!key
            || (ingredient.mFlags & ESM4::Rec_Deleted) || !ingredient.mScriptId.isZeroOrUnset()
            || ingredient.mEffects.empty() || (ingredient.mEnchantment.flags & 0xff) != 3) return false;
        if (const auto* winner = store.getFormKeyIndex().winner(*key);
            winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_INGR)) return false;
        const auto& effect = ingredient.mEffects.front();
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        if (effect.mId != ESM::fourCC("REAT") || !effect.mMagnitude || !effect.mDuration
            || effect.mRange || effect.mArea || effect.mActorValue != 5 || effect.mScriptEffect
            || !definition || !definition->mData) return false;
        const auto& data = *definition->mData;
        return data.mFlags == 0x00100870 && data.mBaseCost == 38.f && !data.mAssociatedForm
            && data.mAssociatedData == 0 && data.mSchool == 5 && data.mResistanceActorValue == -1;
    }

    namespace
    {
        // Food uses Wortcraft potency independently of the authored EFIT values.
        bool supportsDrainHealthFood(const ESMStore& store, const ESM4::Ingredient& ingredient)
        {
            const auto key = store.get<ESM4::Ingredient>().findFormKey(ESM::RefId(ingredient.mId));
            if (!key
                || (ingredient.mFlags & ESM4::Rec_Deleted) || ingredient.mEffects.empty()
                || (ingredient.mEnchantment.flags & 0xff) != 3) return false;
            if (const auto* winner = store.getFormKeyIndex().winner(*key);
                winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_INGR)) return false;
            const auto& effect = ingredient.mEffects.front();
            const auto* definition = ingredientEffectDefinition(store, effect.mId);
            return effect.mId == ESM::fourCC("DRHE") && effect.mRange == ESM4::SpellEffect::Self && !effect.mArea
                && effect.mMagnitude && effect.mDuration && effect.mActorValue == 8
                && !effect.mScriptEffect && definition && definition->mData
                && !definition->mData->mAssociatedForm && definition->mData->mAssociatedData == 8
                && definition->mData->mFlags == 0x01001c77 && definition->mData->mSchool == 2
                && definition->mData->mResistanceActorValue == 64;
        }
    }

    std::string describeOblivionIngredient(MWBase::World& world, const ConstPtr& item)
    {
        const auto& store = world.getStore();
        const auto* ingredient = store.get<ESM4::Ingredient>().search(item.getCellRef().getRefId());
        const auto* native = dynamic_cast<const World*>(&world);
        const auto* combat = native ? native->getOblivionCombatService() : nullptr;
        if (!ingredient || !combat) return {};
        const auto skill = combat->getPlayerIntegerValue(19); // Native Alchemy.
        const auto mastery = resolveOblivionFatigueSettings(store).mMastery;
        std::size_t known = 1;
        for (std::size_t i = 0; i < 3; ++i)
            if (skill >= mastery.mMinimumSkill[i]) ++known;
        std::string result;
        for (std::size_t i = 0; i < std::min(known, ingredient->mEffects.size()); ++i)
            if (const auto* effect = ingredientEffectDefinition(store, ingredient->mEffects[i].mId))
                result += "\n" + effect->mFullName;
        return result;
    }

    bool consumeOblivionIngredient(MWBase::World& world, const Ptr& item, const Ptr& actor)
    {
        auto* native = dynamic_cast<World*>(&world);
        auto* combat = native ? native->getOblivionCombatService() : nullptr;
        if (!combat || item.isEmpty() || actor.isEmpty() || actor != world.getPlayerPtr()
            || item.getCellRef().getCount() < 1 || item.getCellRef().getNativeBoundSource()
            || actor.getClass().getCreatureStats(actor).isDead()) return false;
        auto& inventory = actor.getClass().getInventoryStore(actor);
        if (item.getContainerStore() != &inventory) return false;
        const auto& store = world.getStore();
        const auto* ingredient = store.get<ESM4::Ingredient>().search(item.getCellRef().getRefId());
        auto* scripts = native->getScriptRuntime();
        if (ingredient && scripts && scripts->consumeInstantScriptedIngredient(item, actor, *ingredient))
            return true;
        const bool attributeRestoration = ingredient && supportsEnduranceFood(store, *ingredient);
        const bool healthDrain = ingredient && supportsDrainHealthFood(store, *ingredient);
        const auto healthRestoration = ingredient
            ? resolveOblivionIngredientHealthRestoration(store, *ingredient) : std::nullopt;
        auto profile = attributeRestoration ? std::optional<ESM4::IngredientFatigueProfile>{{5.f, 1.f}}
            : healthDrain ? std::optional<ESM4::IngredientFatigueProfile>{{-5.f, 1.f}}
            : healthRestoration ? healthRestoration
            : ingredient ? resolveOblivionIngredientFatigue(store, *ingredient) : std::nullopt;
        if (!profile) return false;
        const bool fatigueDamage = *profile == ESM4::NoviceIngredientFatigueDamage;
        if ((healthDrain || fatigueDamage) && combat->getPlayerValue(64) != 0.f)
            return false;
        if (fatigueDamage || healthRestoration)
        {
            const auto rank = ESM4::combatMastery(combat->getPlayerIntegerValue(19),
                resolveOblivionFatigueSettings(store).mMastery);
            profile = (fatigueDamage ? ESM4::WortcraftFatigueDamage : ESM4::WortcraftHealthRestoration)
                          .at(static_cast<std::size_t>(rank));
        }
        const auto scriptOwner = item.getCellRef().getNativeScriptOwner();
        if (!scriptOwner.isNull() && (item.getCellRef().getCount() != 1
                || !scripts || !scripts->canRetireConsumedInventoryOwner())) return false;
        const auto key = store.get<ESM4::Ingredient>().findFormKey(item.getCellRef().getRefId());
        const auto* before = combat->findActorValues(ESM::FormKey::dynamic("player", 1));
        const auto* life = combat->findActorLife(ESM::FormKey::dynamic("player", 1));
        if (!key || !before || !life || life->mPhase != ESM4::ActorLifePhase::Alive) return false;
        auto candidate = *before;
        candidate.mIngredientRestoration.push_back(
            {*key, 0.f, profile->mMagnitude, profile->mDuration,
                std::uint8_t(attributeRestoration ? 5 : healthDrain || healthRestoration ? 8 : 10)});
        if (healthDrain)
            candidate.mValues[8] = ESM4::changeActorValueModifier(candidate.mValues[8], candidate.mOwner, 8,
                ESM4::ActorValueModifier::Maximum, profile->mMagnitude);
        candidate.validate();
        const auto settings = resolveOblivionPlayerDynamicBaseSettings(store);
        auto debit = inventory.prepareItemRemoval(item, 1);
        if (debit->getCount() != 1 || !debit->isValid()) return false;
        // Allocate/validate before publication. publishPlayerValues prepares the
        // facade before its no-callback swap; the already validated debit then
        // commits without allocation or callbacks. Observers see both owners.
        MWBase::Environment::get().getWorldModel()->registerPtr(item);
        combat->publishPlayerValues(world.getPlayer(), std::move(candidate), settings);
        if (!debit->commit()) throw std::logic_error("native ingredient debit changed during publication");
        if (!scriptOwner.isNull()) scripts->retireConsumedInventoryOwner(scriptOwner);
        if (!(ingredient->mEnchantment.flags & 2))
        {
            native->useOblivionPlayerSkill(19, 1);
            Log(Debug::Info) << "M16 Alchemy ingredient use: ingredient=" << key->serialize();
        }
        Log(Debug::Info) << "TES4 ingredient consumed: ingredient=" << key->serialize()
            << " magnitude=" << profile->mMagnitude << " duration=" << profile->mDuration;
        MWBase::Environment::get().getLuaManager()->itemConsumed(item, actor);
        debit->notify();
        return true;
    }

    void validateOblivionIngredientRestoration(const ESMStore& store, const ESM4::RuntimeState& state)
    {
        for (const auto& actor : state.mNativeActorValues)
            for (const auto& effect : actor.mIngredientRestoration)
            {
                const auto* ingredient = store.get<ESM4::Ingredient>().search(effect.mIngredient);
                const auto profile = ingredient && effect.mActorValue == 8 && supportsDrainHealthFood(store, *ingredient)
                    ? std::optional<ESM4::IngredientFatigueProfile>{{-5.f, 1.f}}
                    : ingredient && effect.mActorValue == 8
                        ? resolveOblivionIngredientHealthRestoration(store, *ingredient)
                    : ingredient && effect.mActorValue == 5 && supportsEnduranceFood(store, *ingredient)
                        ? std::optional<ESM4::IngredientFatigueProfile>{{5.f, 1.f}}
                    : ingredient && effect.mActorValue == 10 ? resolveOblivionIngredientFatigue(store, *ingredient)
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

    bool supportsOblivionStarOfWest(const ESMStore& store, const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData
            || spell.mData->mType != ESM4::SpellData::Power || spell.mData->mCost != 0
            || (spell.mData->mFlags & 0xff) != 1 || spell.mEffects.size() != 1) return false;
        if (const auto* winner = store.getFormKeyIndex().winner(spell.mFormKey);
            winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_SPEL)) return false;
        const auto& effect = spell.mEffects.front();
        if (effect.mId != ESM::fourCC("ABFA") || !effect.mMagnitude || effect.mArea
            || effect.mDuration || effect.mRange != ESM4::SpellEffect::Touch || effect.mActorValue != 10 || effect.mScriptEffect)
            return false;
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        if (!definition || !definition->mData) return false;
        const auto& data = *definition->mData;
        return data.mFlags == 0x01003825 && !data.mAssociatedForm
            && data.mAssociatedData == 10 && data.mSchool == 5 && data.mResistanceActorValue == 64;
    }

    namespace SpellRules
    {
        constexpr std::array sAttributeNames{ "Strength", "Intelligence", "Willpower", "Agility",
            "Speed", "Endurance", "Personality", "Luck" };

        const ESM4::EffectSetting* resolvePilgrimsGrace(const ESMStore& store, const ESM4::Spell& spell)
        {
            if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData
                || spell.mData->mType != ESM4::SpellData::Power || spell.mData->mCost != 0 || spell.mEffects.empty() || spell.mEffects.size() > sAttributeNames.size())
                return nullptr;
            const auto* definition = ingredientEffectDefinition(store, ESM::fourCC("FOAT"));
            if (!definition || !definition->mData)
                return nullptr;
            const auto& data = *definition->mData;
            if (data.mFlags != 0x00101c72 || data.mAssociatedData != 0 || data.mAssociatedForm
                || data.mSchool != 5 || data.mResistanceActorValue != -1)
                return nullptr;

            std::array<bool, sAttributeNames.size()> seen{};
            for (const auto& effect : spell.mEffects)
            {
                if (effect.mId != ESM::fourCC("FOAT") || effect.mRange != ESM4::SpellEffect::Self || effect.mArea != 0 || effect.mScriptEffect
                    || !effect.mMagnitude || !effect.mDuration || effect.mActorValue >= seen.size()
                    || seen[effect.mActorValue])
                    return nullptr;
                seen[effect.mActorValue] = true;
            }
            return definition;
        }

        float talosAttributeMagnitude(const ESM4::SpellEffect& effect)
        {
            return static_cast<float>(effect.mMagnitude) * (effect.mId == ESM::fourCC("DRAT") ? -1.f : 1.f);
        }

        const ESM4::EffectSetting* resolveBlessingOfTalos(const ESMStore& store, const ESM4::Spell& spell)
        {
            if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData
                || spell.mData->mType != ESM4::SpellData::LesserPower || spell.mData->mCost != 0 || spell.mEffects.size() < 2)
                return nullptr;
            const auto& scripted = spell.mEffects.front();
            if (scripted.mId != ESM::fourCC("SEFF") || scripted.mRange || scripted.mArea || scripted.mMagnitude
                || !scripted.mDuration || !scripted.mScriptEffect || !scripted.mScriptEffect->mScript.isContent())
                return nullptr;

            std::array<bool, sAttributeNames.size()> seen{};
            for (std::size_t i = 1; i < spell.mEffects.size(); ++i)
            {
                const auto& effect = spell.mEffects[i];
                if ((effect.mId != ESM::fourCC("DRAT") && effect.mId != ESM::fourCC("FOAT"))
                    || effect.mActorValue >= seen.size() || seen[effect.mActorValue] || effect.mRange
                    || effect.mArea || !effect.mDuration || effect.mScriptEffect || !effect.mMagnitude
                    || !ingredientEffectDefinition(store, effect.mId))
                    return nullptr;
                seen[effect.mActorValue] = true;
            }
            return ingredientEffectDefinition(store, ESM::fourCC("FOAT"));
        }
    }

    bool supportsOblivionPilgrimsGrace(const ESMStore& store, const ESM4::Spell& spell)
    {
        return resolvePilgrimsGrace(store, spell) != nullptr;
    }

    bool releaseOblivionPilgrimsGrace(World& world, const ESM4::Spell& spell)
    {
        const auto& store = world.getStore();
        const auto* presentation = resolvePilgrimsGrace(store, spell);
        auto* combat = world.getOblivionCombatService();
        const auto player = ESM::FormKey::dynamic("player", 1);
        const auto* cast = combat ? combat->findSpellCast(player) : nullptr;
        const auto time = world.getTimeStamp();
        const double gameHours = double(time.getDay()) * 24. + time.getHour();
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

    bool supportsOblivionBlessingOfTalos(const ESMStore& store, const ESM4::Spell& spell)
    {
        return resolveBlessingOfTalos(store, spell) != nullptr;
    }

    bool releaseOblivionBlessingOfTalos(World& world, const ESM4::Spell& spell)
    {
        const auto& store = world.getStore();
        const auto* presentation = resolveBlessingOfTalos(store, spell);
        auto* combat = world.getOblivionCombatService();
        const auto* cast = combat ? combat->findSpellCast(ESM::FormKey::dynamic("player", 1)) : nullptr;
        if (!presentation || !cast || cast->mSpell != spell.mFormKey || cast->mReleased || cast->mCost != 0.f
            || !world.getScriptRuntime()
            || !world.getScriptRuntime()->supportsStartEffect(spell.mEffects.front().mScriptEffect->mScript))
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

    const ESM4::SpellEffect* resolveOblivionSummonHaskill(const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData
            || spell.mData->mType != ESM4::SpellData::LesserPower || spell.mData->mCost || spell.mEffects.size() != 1)
            return nullptr;
        const auto& effect = spell.mEffects.front();
        if (effect.mId != ESM::fourCC("SEFF") || effect.mRange || effect.mArea || effect.mMagnitude
            || effect.mActorValue != 8 || !effect.mDuration || !effect.mScriptEffect)
            return nullptr;
        const auto& script = *effect.mScriptEffect;
        if (!script.mScript.isContent() || script.mVisualEffect != ESM::fourCC("ZDRL")
            || script.mFlags != 0)
            return nullptr;
        return &effect;
    }

    const ESM4::EffectSetting* resolveOblivionAccessionSummon(const ESMStore& store, const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::Power
            || spell.mData->mCost != 0 || spell.mData->mFlags != 1 || spell.mEffects.size() != 1)
            return nullptr;
        const auto& effect = spell.mEffects.front();
        // Only summon codes with supported spawn and expiry semantics.
        if ((effect.mId != ESM::fourCC("Z004") && effect.mId != ESM::fourCC("Z009")
                && effect.mId != ESM::fourCC("Z010"))
            || effect.mRange || effect.mArea || effect.mMagnitude || !effect.mDuration || effect.mScriptEffect)
            return nullptr;
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        if (!definition || !definition->mData || definition->mData->mFlags != 0x00042112
            || !definition->mData->mAssociatedForm || definition->mData->mSchool != 1
            || definition->mData->mResistanceActorValue != -1)
            return nullptr;
        const auto& base = *definition->mData->mAssociatedForm;
        if (effect.mId == ESM::fourCC("Z004"))
        {
            const auto* list = store.search<ESM4::LevelledCreature>(base);
            return list && !(list->mFlags & ESM4::Rec_Deleted) && list->chanceNone() == 0
                && !list->mLvlObject.empty() ? definition : nullptr;
        }
        const auto* npc = store.search<ESM4::Npc>(base);
        return npc && npc->mIsTES4 && !(npc->mFlags & ESM4::Rec_Deleted) ? definition : nullptr;
    }

    const ESM4::SpellEffect* resolveOblivionHerdirTorture(const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData
            || spell.mData->mType != ESM4::SpellData::Spell || spell.mData->mCost || spell.mEffects.size() != 1)
            return nullptr;
        const auto& effect = spell.mEffects.front();
        if (effect.mId != ESM::fourCC("SEFF") || effect.mRange != ESM4::SpellEffect::Target || effect.mArea || effect.mMagnitude
            || effect.mActorValue != 8 || !effect.mDuration || !effect.mScriptEffect)
            return nullptr;
        const auto& script = *effect.mScriptEffect;
        if (!script.mScript.isContent() || script.mVisualEffect != ESM::fourCC("SHDG")
            || script.mFlags != 0)
            return nullptr;
        return &effect;
    }

    const ESM4::SpellEffect* resolveOblivionXeddefenEmbraceScript(const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData
            || spell.mData->mType != ESM4::SpellData::Spell || spell.mEffects.size() != 2)
            return nullptr;
        const auto& fortify = spell.mEffects.front();
        const auto& script = spell.mEffects.back();
        if (fortify.mId != ESM::fourCC("FOHE") || fortify.mActorValue != 8 || fortify.mRange != ESM4::SpellEffect::Target
            || !fortify.mMagnitude || !fortify.mDuration || !fortify.mArea || fortify.mScriptEffect
            || script.mId != ESM::fourCC("SEFF") || script.mRange != ESM4::SpellEffect::Target || script.mMagnitude
            || !script.mDuration || script.mArea != fortify.mArea || !script.mScriptEffect
            || !script.mScriptEffect->mScript.isContent())
            return nullptr;
        return &script;
    }

    void playOblivionSummonHaskillCastSound(World& world, const ESM4::SpellEffect& effect)
    {
        if (const auto* visual = ingredientEffectDefinition(world.getStore(), *effect.mScriptEffect->mVisualEffect))
            playOblivionCastSound(world, world.getPlayerPtr(), *visual);
    }

    OblivionSpellPresentation describeOblivionPlayerSpell(MWBase::World& world, const ESM4::Spell& spell)
    {
        const auto* native = dynamic_cast<const World*>(&world);
        const auto* combat = native ? native->getOblivionCombatService() : nullptr;
        if (!combat) throw std::logic_error("native spell display requires actor authority");
        std::array<std::int32_t, 6> skills;
        for (std::size_t i = 0; i < skills.size(); ++i)
            skills[i] = combat->getPlayerIntegerValue(static_cast<std::uint8_t>(20 + i));
        return describeOblivionSpell(world.getStore(), spell, skills, combat->getPlayerIntegerValue(7));
    }

    bool isOblivionNonPlayerPassiveAbility(const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::Ability || spell.mEffects.empty())
            return false;
        if (const auto health = resolveOblivionHealthAbility(spell); health && health->mHasParalysisResistance)
            return true;
        const auto& first = spell.mEffects.front();
        if (spell.mEffects.size() == 1 && !first.mRange && !first.mArea && !first.mDuration && !first.mScriptEffect
            && ((first.mId == ESM::fourCC("WKFI") && first.mActorValue == 61)
                || (first.mId == ESM::fourCC("FOSP") && first.mActorValue == 9)
                || (first.mId == ESM::fourCC("RFLC") && first.mActorValue == 53)
                || (first.mId == ESM::fourCC("REDG") && first.mActorValue == 59)
                || (first.mId == ESM::fourCC("FISH") && first.mActorValue == 61)
                || (first.mId == ESM::fourCC("FRSH") && first.mActorValue == 62)
                || (first.mId == ESM::fourCC("LISH") && first.mActorValue == 68)))
            return true;
        if (spell.mEffects.size() == 1 && (first.mId == ESM::fourCC("CHML") || first.mId == ESM::fourCC("INVI")))
            return true;
        if (std::ranges::all_of(spell.mEffects, [](const ESM4::SpellEffect& effect) {
                return !effect.mRange && !effect.mArea && !effect.mDuration && !effect.mScriptEffect
                    && ((effect.mId == ESM::fourCC("RSMA") && effect.mActorValue == 64)
                        || (effect.mId == ESM::fourCC("RSPA") && effect.mActorValue == 66));
            }))
            return true;
        return std::ranges::all_of(spell.mEffects, [](const ESM4::SpellEffect& effect) {
            return !effect.mRange && !effect.mArea && !effect.mDuration && !effect.mScriptEffect
                && ((effect.mId == ESM::fourCC("FOAT") && effect.mActorValue < 8)
                    || (effect.mId == ESM::fourCC("FOSK") && effect.mActorValue >= 12 && effect.mActorValue <= 32));
        });
    }

    bool isOblivionFatigueDamageAbility(const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::Ability || spell.mEffects.size() != 1)
            return false;
        const auto& effect = spell.mEffects.front();
        return effect.mId == ESM::fourCC("DGFA") && effect.mActorValue == 10 && !effect.mRange
            && !effect.mArea && !effect.mDuration && effect.mMagnitude && !effect.mScriptEffect;
    }

    const ESM4::SpellEffect* resolveOblivionTouchRestoration(const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::LesserPower || spell.mEffects.empty())
            return nullptr;
        const auto& restore = spell.mEffects.back();
        if (restore.mRange != ESM4::SpellEffect::Touch || restore.mArea || restore.mDuration || !restore.mMagnitude || restore.mScriptEffect)
            return nullptr;
        if (spell.mEffects.size() == 1)
            return restore.mId == ESM::fourCC("REHE") && restore.mActorValue == 8 ? &restore : nullptr;
        if (spell.mEffects.size() != 2)
            return nullptr;
        const auto& script = spell.mEffects.front();
        if (script.mId != ESM::fourCC("SEFF") || script.mRange != ESM4::SpellEffect::Touch || script.mActorValue != 8
            || script.mMagnitude || script.mArea || script.mDuration || !script.mScriptEffect
            || !script.mScriptEffect->mScript.isContent()
            || script.mScriptEffect->mVisualEffect != ESM::fourCC("REHE") || script.mScriptEffect->mFlags != 0)
            return nullptr;
        return restore.mId == ESM::fourCC("REFA") && restore.mActorValue == 10 ? &restore : nullptr;
    }

    OblivionSpellPresentation describeOblivionSpell(const ESMStore& store, const ESM4::Spell& spell,
        const std::array<std::int32_t, 6>& schoolSkills, std::int32_t luck)
    {
        OblivionSpellPresentation result;
        if (!spell.mData || (spell.mFlags & ESM4::Rec_Deleted)) return result;
        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seenSettings;
        for (const auto& record : store.get<ESM4::GameSetting>())
            if (seenSettings.insert(record.mId).second)
                if (const auto* winner = store.get<ESM4::GameSetting>().search(record.mId);
                    winner && !(winner->mFlags & ESM4::Rec_Deleted)) settings.push_back(winner);
        const auto costs = ESM4::buildSpellCostSettings(settings);
        bool knownCost = spell.mData->mType == ESM4::SpellData::Spell && !spell.mEffects.empty();
        const bool manualCost = (spell.mData->mFlags & 1) != 0;
        std::optional<std::uint32_t> manualSchool;
        float total = 0;
        std::ostringstream description;
        for (const auto& effect : spell.mEffects)
        {
            const ESM4::EffectSetting* definition = nullptr;
            std::set<ESM::FormId> seen;
            for (const auto& record : store.get<ESM4::EffectSetting>())
            {
                if (!seen.insert(record.mId).second) continue;
                const auto* winner = store.get<ESM4::EffectSetting>().search(record.mId);
                if (!winner || winner->mEffectCode != effect.mId || (winner->mFlags & ESM4::Rec_Deleted)) continue;
                if (definition) throw std::invalid_argument("ambiguous native spell effect definition");
                definition = winner;
            }
            if (!definition || !definition->mData || effect.mRange > 2)
            {
                knownCost = false;
                continue;
            }
            if (result.mIcon.empty())
                for (const auto& sub : definition->mSubRecords)
                    if (sub.mType == ESM::fourCC("ICON") && !sub.mData.empty())
                    {
                        result.mIcon.assign(reinterpret_cast<const char*>(sub.mData.data()), sub.mData.size());
                        if (const auto end = result.mIcon.find('\0'); end != std::string::npos) result.mIcon.resize(end);
                    }
            if (effect.mScriptEffect)
            {
                if (description.tellp() > 0) description << '\n';
                description << effect.mScriptEffect->mName.value_or(definition->mFullName);
                knownCost = false;
                continue;
            }
            const auto& data = *definition->mData;
            if (description.tellp() > 0) description << '\n';
            if (effect.mId == ESM::fourCC("FOAT") && effect.mActorValue < sAttributeNames.size())
                description << "Fortify " << sAttributeNames[effect.mActorValue];
            else
                description << definition->mFullName;
            if (!(data.mFlags & 0x100)) description << " " << effect.mMagnitude << " pts";
            if (!(data.mFlags & 0x80) && effect.mDuration) description << " for " << effect.mDuration << " sec";
            if (!(data.mFlags & 0x200) && effect.mRange && effect.mArea)
                description << " in " << effect.mArea << " ft";
            description << (effect.mRange == ESM4::SpellEffect::Self ? " on Self" : effect.mRange == ESM4::SpellEffect::Touch ? " on Touch" : " on Target");
            if (data.mSchool >= schoolSkills.size()) { knownCost = false; continue; }
            if (manualCost)
            {
                // A common school makes the effect-cost ordering immaterial.
                if (manualSchool && *manualSchool != data.mSchool) knownCost = false;
                manualSchool = data.mSchool;
            }
            else if (!(data.mFlags & 0x400000))
                total += ESM4::spellEffectMagickaCost({data.mBaseCost,
                    data.mFlags & 0x100 ? 0u : effect.mMagnitude,
                    data.mFlags & 0x80 ? 0u : effect.mDuration,
                    (data.mFlags & 0x200) || !effect.mRange ? 0u : effect.mArea,
                    effect.mRange == ESM4::SpellEffect::Target}, schoolSkills[data.mSchool], luck, costs);
        }
        result.mDescription = description.str();
        if (knownCost && manualSchool)
            total = ESM4::manualSpellMagickaCost(spell.mData->mCost, schoolSkills[*manualSchool], luck, costs);
        if (knownCost && std::isfinite(total)) result.mCost = total;
        if (supportsOblivionStarOfWest(store, spell) || resolveOblivionVoiceOfEmperor(store, spell)
            || resolveOblivionDementiaBlessing(store, spell)
            || supportsOblivionPilgrimsGrace(store, spell) || supportsOblivionBlessingOfTalos(store, spell)
            || resolveOblivionSummonHaskill(spell) || resolveOblivionAccessionSummon(store, spell))
            result.mCost = 0.f;
        if (resolveOblivionTouchRestoration(spell))
            result.mCost = manualSpellMagickaCost(spell.mData->mCost, schoolSkills[5], luck, costs);
        return result;
    }

    std::optional<OblivionBuoyancy> resolveOblivionBuoyancy(const ESMStore& store, const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::Spell
            || spell.mEffects.size() != 2)
            return {};
        if (const auto* winner = store.getFormKeyIndex().winner(spell.mFormKey);
            winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_SPEL))
            return {};
        const auto& breath = spell.mEffects[0];
        const auto& feather = spell.mEffects[1];
        if (breath.mId != ESM::fourCC("WABR") || breath.mActorValue != 55 || breath.mMagnitude != 0
            || feather.mId != ESM::fourCC("FTHR") || feather.mActorValue != 11 || feather.mMagnitude == 0
            || breath.mDuration != feather.mDuration || breath.mDuration == 0)
            return {};
        const auto admits = [&](const ESM4::SpellEffect& effect, std::uint32_t flags, int resistance) {
            if (effect.mRange || effect.mArea || effect.mScriptEffect) return false;
            const auto* definition = ingredientEffectDefinition(store, effect.mId);
            return definition && definition->mData && definition->mData->mFlags == flags
                && !definition->mData->mAssociatedForm && definition->mData->mAssociatedData == effect.mActorValue
                && definition->mData->mSchool == 0 && definition->mData->mResistanceActorValue == resistance;
        };
        if (!admits(breath, 0x01001972, -1) || !admits(feather, 0x01001876, 64)) return {};
        return OblivionBuoyancy{static_cast<float>(feather.mMagnitude), static_cast<float>(breath.mDuration)};
    }

    bool releaseOblivionBuoyancy(World& world, const ESM4::Spell& spell, float power)
    {
        auto* combat = world.getOblivionCombatService();
        const auto player = ESM::FormKey::dynamic("player", 1);
        const auto* cast = combat ? combat->findSpellCast(player) : nullptr;
        const auto* before = combat ? combat->findActorValues(player) : nullptr;
        const auto profile = resolveOblivionBuoyancy(world.getStore(), spell);
        if (!profile || !before || !cast || cast->mSpell != spell.mFormKey || cast->mReleased
            || !std::isfinite(power) || power < 0 || combat->getPlayerValue(9) < cast->mCost)
            return false;

        auto values = *before;
        const auto change = [&](std::uint8_t av, ESM4::ActorValueModifier category, float delta) {
            values.mValues[av] = ESM4::changeActorValueModifier(values.mValues[av], values.mOwner, av, category, delta);
        };
        const float previous = values.mBuoyancy ? values.mBuoyancy->mMagnitude : 0.f;
        const float weight = world.getOblivionPlayerInventoryWeight();
        const float feather = -ESM4::clampValueModifierDelta(11, ESM::fourCC("FTHR"), -profile->mFeather * power,
            weight);
        change(9, ESM4::ActorValueModifier::Damage, -cast->mCost);
        change(11, ESM4::ActorValueModifier::Maximum, previous - feather);
        if (!values.mBuoyancy)
            change(55, ESM4::ActorValueModifier::Maximum, 1.f);
        values.mBuoyancy = ESM4::RuntimeTimedSpellMagnitude{spell.mFormKey, feather, profile->mDuration};
        combat->publishPlayerValues(world.getPlayer(), std::move(values),
            resolveOblivionPlayerDynamicBaseSettings(world.getStore()));
        Log(Debug::Info) << "M16 Buoyancy applied: feather=" << feather << " duration=" << profile->mDuration;
        return true;
    }

    std::optional<std::array<float, 3>> SpellRules::resolveInstantRestoration(
        const ESMStore& store, const std::vector<ESM4::SpellEffect>& effects, std::uint32_t range,
        std::uint32_t area)
    {
        if (effects.empty()) return std::nullopt;
        std::array<float, 3> amounts{};
        for (const auto& effect : effects)
        {
            const int resource = effect.mId == ESM::fourCC("REHE") ? 0
                : effect.mId == ESM::fourCC("RESP") ? 1 : effect.mId == ESM::fourCC("REFA") ? 2 : -1;
            if (resource < 0 || effect.mDuration || effect.mArea != area || effect.mRange != range || effect.mScriptEffect)
                return std::nullopt;
            const auto& definitions = store.get<ESM4::EffectSetting>();
            const ESM4::EffectSetting* definition = nullptr;
            std::set<ESM::FormId> seen;
            for (const auto& record : definitions)
            {
                if (!seen.insert(record.mId).second) continue;
                const auto* candidate = definitions.search(record.mId);
                if (!candidate || candidate->mEffectCode != effect.mId) continue;
                if (const auto key = definitions.findFormKey(ESM::RefId(candidate->mId)))
                    if (const auto* winner = store.getFormKeyIndex().winner(*key);
                        winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_MGEF)) continue;
                if (definition) return std::nullopt;
                definition = candidate;
            }
            // Admit the original restoration definition. Altered effect classes
            // need their own execution semantics, not a guessed resource write.
            if (!definition || !definition->mData || (definition->mFlags & ESM4::Rec_Deleted))
                return std::nullopt;
            const auto& data = *definition->mData;
            if (data.mFlags != 0x01000870 || data.mAssociatedForm
                || data.mAssociatedData != static_cast<unsigned>(resource + 8)
                || data.mSchool != 5 || data.mResistanceActorValue != -1)
                return std::nullopt;
            amounts[resource] += static_cast<float>(effect.mMagnitude);
        }
        return amounts;
    }

    std::optional<std::array<float, 3>> resolveOblivionPotionRestoration(
        const ESMStore& store, const ESM4::Potion& potion)
    {
        if ((potion.mFlags & ESM4::Rec_Deleted) || !potion.mScriptId.isZeroOrUnset()) return {};
        return resolveInstantRestoration(store, potion.mEffects);
    }

    std::optional<ESM4::PotionAttributeState> resolveOblivionPotionAttributes(
        const ESMStore& store, const ESM4::Potion& potion)
    {
        if ((potion.mFlags & ESM4::Rec_Deleted) || !potion.mScriptId.isZeroOrUnset()) return {};
        const auto key = store.get<ESM4::Potion>().findFormKey(ESM::RefId(potion.mId));
        if (!key) return {};
        if (const auto* winner = store.getFormKeyIndex().winner(*key);
            winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_ALCH)) return {};

        const auto flags = potion.mItem.flags & 0xffu;
        if (flags == 0 && potion.mEffects.size() == 1)
        {
            const auto& effect = potion.mEffects.front();
            if (effect.mId != ESM::fourCC("FOAT") || effect.mActorValue != 6
                || !effect.mMagnitude || !effect.mDuration || effect.mArea || effect.mRange || effect.mScriptEffect)
                return {};
            const auto* fortify = ingredientEffectDefinition(store, effect.mId);
            if (!fortify || !fortify->mData) return {};
            const auto& data = *fortify->mData;
            if (data.mFlags != 0x00101c72 || data.mAssociatedForm || data.mAssociatedData != 0
                || data.mSchool != 5 || data.mResistanceActorValue != -1) return {};
            ESM4::PotionAttributeState result{.mPotion = *key, .mDuration = static_cast<float>(effect.mDuration),
                .mModifiers = {{static_cast<std::uint8_t>(effect.mActorValue), static_cast<float>(effect.mMagnitude)}}};
            result.validate();
            return result;
        }

        if (flags != 3) return {};
        // Attribute changes share one timer per drink. Reject mixed lifetimes
        // and duplicate attributes before consuming anything.
        std::array<bool, 8> seen{};
        unsigned lifetime = 0;
        bool restores = false;
        for (const auto& effect : potion.mEffects)
        {
            if (effect.mRange || effect.mArea || effect.mScriptEffect || !effect.mMagnitude) return {};
            if (effect.mId == ESM::fourCC("REFA") && effect.mActorValue == 10 && !effect.mDuration && !restores)
                restores = true;
            else if (effect.mId == ESM::fourCC("DRAT") && effect.mActorValue < seen.size()
                && !seen[effect.mActorValue] && effect.mDuration && (!lifetime || lifetime == effect.mDuration))
            {
                seen[effect.mActorValue] = true;
                lifetime = effect.mDuration;
            }
            else return {};
        }
        if (!restores || !lifetime) return {};
        const auto restoration = std::find_if(potion.mEffects.begin(), potion.mEffects.end(),
            [](const auto& effect) { return effect.mId == ESM::fourCC("REFA"); });
        const auto* drain = ingredientEffectDefinition(store, ESM::fourCC("DRAT"));
        if (!drain || !drain->mData) return {};
        const auto& data = *drain->mData;
        if (data.mFlags != 0x00101c77 || data.mAssociatedForm || data.mAssociatedData != 0
            || data.mSchool != 2 || data.mResistanceActorValue != 64) return {};
        if (!resolveInstantRestoration(store, {*restoration})) return {};
        ESM4::PotionAttributeState result{*key, 0.f, 0.f, {}};
        for (const auto& effect : potion.mEffects)
            if (effect.mId == ESM::fourCC("DRAT"))
            {
                result.mDuration = effect.mDuration;
                result.mModifiers.push_back({static_cast<std::uint8_t>(effect.mActorValue),
                    -static_cast<float>(effect.mMagnitude)});
            }
        result.validate();
        return result;
    }

    bool consumeOblivionPotionAttributes(MWBase::World& world, const Ptr& item, const Ptr& actor)
    {
        auto* native = dynamic_cast<World*>(&world);
        auto* combat = native ? native->getOblivionCombatService() : nullptr;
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
        const float fatigueDamage = candidate.mValues[10].mModifiers[2].value_or(0.f);
        if (fatigueAmount)
            candidate.mValues[10] = ESM4::changeActorValueModifier(candidate.mValues[10], candidate.mOwner,
                10, ESM4::ActorValueModifier::Damage, static_cast<float>(fatigueAmount));
        const float restored = candidate.mValues[10].mModifiers[2].value_or(0.f) - fatigueDamage;
        candidate.validate();
        const auto settings = resolveOblivionPlayerDynamicBaseSettings(store);
        auto debit = inventory.prepareItemRemoval(item, 1);
        if (debit->getCount() != 1 || !debit->isValid()) return false;
        MWBase::Environment::get().getWorldModel()->registerPtr(item);
        combat->publishPlayerValues(world.getPlayer(), std::move(candidate), settings);
        if (!debit->commit()) throw std::logic_error("native potion debit changed during publication");
        Log(Debug::Info) << "M16 potion attributes applied: potion=" << effect->mPotion.serialize()
            << " duration=" << effect->mDuration << " modifiers=" << effect->mModifiers.size()
            << " fatigue_amount=" << fatigueAmount << " fatigue_restored=" << restored << " count=1";
        MWBase::Environment::get().getLuaManager()->itemConsumed(item, actor);
        debit->notify();
        return true;
    }

    namespace
    {
        struct SharedPotionEffect
        {
            ESM::RefId mId;
            std::string_view mName;
            std::uint32_t mDuration;
        };

        std::optional<SharedPotionEffect> resolveSharedPotionEffect(const ESMStore& store, const ESM4::Potion& potion)
        {
            if ((potion.mFlags & ESM4::Rec_Deleted) || !potion.mScriptId.isZeroOrUnset()
                || potion.mEffects.size() != 1)
                return {};
            const auto& effect = potion.mEffects.front();
            if (effect.mMagnitude || !effect.mDuration || effect.mArea || effect.mRange || effect.mScriptEffect)
                return {};

            SharedPotionEffect profile;
            if (effect.mId == ESM::fourCC("INVI") && effect.mActorValue == 47)
                profile = {ESM::MagicEffect::Invisibility, "Invisibility", effect.mDuration};
            else if (effect.mId == ESM::fourCC("WABR") && effect.mActorValue == 55)
                profile = {ESM::MagicEffect::WaterBreathing, "Water Breathing", effect.mDuration};
            else
                return {};
            const auto* definition = ingredientEffectDefinition(store, effect.mId);
            if (!definition || !definition->mData || definition->mData->mAssociatedData != effect.mActorValue
                || !store.get<ESM::MagicEffect>().search(profile.mId))
                return {};
            if (effect.mId == ESM::fourCC("WABR") && (definition->mData->mFlags != 0x01001972
                || definition->mData->mAssociatedForm || definition->mData->mResistanceActorValue != -1))
                return {};
            return profile;
        }

        std::optional<ESM4::RuntimePotionLight> resolvePotionLight(const ESMStore& store, const ESM4::Potion& potion)
        {
            if ((potion.mFlags & ESM4::Rec_Deleted) || !potion.mScriptId.isZeroOrUnset()
                || potion.mEffects.size() != 1)
                return {};
            const auto& effect = potion.mEffects.front();
            if (effect.mId != ESM::fourCC("LGHT") || effect.mMagnitude <= 0 || effect.mDuration <= 0
                || effect.mArea || effect.mRange || effect.mActorValue != 8 || effect.mScriptEffect)
                return {};
            const auto key = store.get<ESM4::Potion>().findFormKey(ESM::RefId(potion.mId));
            if (!key || !key->isContent()) return {};
            if (const auto* winner = store.getFormKeyIndex().winner(*key);
                winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_ALCH))
                return {};
            const auto* definition = ingredientEffectDefinition(store, effect.mId);
            if (!definition || !definition->mData) return {};
            const auto& data = *definition->mData;
            if (data.mFlags != 0x80001872 || data.mAssociatedForm || data.mAssociatedData != 0
                || data.mSchool != 3 || data.mResistanceActorValue != -1 || !data.mLight || !data.mLight->isContent())
                return {};
            const auto* light = store.get<ESM4::Light>().search(*data.mLight);
            if (!light || (light->mFlags & ESM4::Rec_Deleted) || (light->mData.flags & ESM4::Light::Negative))
                return {};
            if (const auto* winner = store.getFormKeyIndex().winner(*data.mLight);
                winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_LIGH))
                return {};
            return ESM4::RuntimePotionLight{
                *key, *data.mLight, static_cast<float>(effect.mMagnitude), static_cast<float>(effect.mDuration), 0.f};
        }
    }

    bool consumeOblivionPotionLight(World& world, const Ptr& item, const Ptr& actor, const ESM4::Potion& potion)
    {
        auto* combat = world.getOblivionCombatService();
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
        debit->notify();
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
        Log(Debug::Info) << "M16 potion " << profile->mName << " applied: potion="
                         << item.getCellRef().getRefId().toDebugString() << " duration=" << profile->mDuration
                         << " count=1";
        MWBase::Environment::get().getLuaManager()->itemConsumed(item, actor);
        debit->notify();
        return true;
    }

    float oblivionPotionWaterBreathing(const Ptr& player)
    {
        if (player.isEmpty())
            return 0.f;
        return player.getClass().getCreatureStats(player).getMagicEffects()
            .getOrDefault(ESM::MagicEffect::WaterBreathing).getMagnitude();
    }

    std::string describeOblivionPotion(MWBase::World& world, const ConstPtr& item)
    {
        if (item.getCellRef().getRefId().is<ESM::GeneratedRefId>())
        {
            const auto* generated = world.getStore().get<ESM::Potion>().search(item.getCellRef().getRefId());
            if (generated && generated->mData.mFlags == ESM::Potion::OblivionPoison
                && generated->mEffects.mList.size() == 1)
            {
                const auto& effect = generated->mEffects.mList.front().mData;
                if (effect.mEffectID == ESM::MagicEffect::DamageHealth && effect.mMagnMin == effect.mMagnMax)
                    return "Poison: Damage Health " + std::to_string(effect.mMagnMin)
                        + " pt for " + std::to_string(effect.mDuration) + "s";
            }
        }
        const auto* potion = world.getStore().get<ESM4::Potion>().search(item.getCellRef().getRefId());
        if (!potion) return {};
        if (const auto effect = resolveSharedPotionEffect(world.getStore(), *potion))
            return std::string(effect->mName) + " for " + std::to_string(effect->mDuration) + "s on Self";
        if (resolvePotionLight(world.getStore(), *potion))
        {
            const auto& light = potion->mEffects.front();
            return "Light " + std::to_string(light.mMagnitude) + " ft for " + std::to_string(light.mDuration)
                + "s on Self";
        }
        if (!resolveOblivionPotionAttributes(world.getStore(), *potion)) return {};
        std::ostringstream result;
        for (const auto& effect : potion->mEffects)
        {
            if (result.tellp() > 0) result << "\n";
            if (effect.mId == ESM::fourCC("DRAT"))
                result << "Drain " << sAttributeNames[effect.mActorValue];
            else if (effect.mId == ESM::fourCC("FOAT"))
                result << "Fortify " << sAttributeNames[effect.mActorValue];
            else
                result << "Restore Fatigue";
            result << " " << effect.mMagnitude << (effect.mMagnitude == 1 ? " pt" : " pts");
            if (effect.mDuration) result << " for " << effect.mDuration << "s";
            result << " on Self";
        }
        return result.str();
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
            if (effect.mId != ESM::fourCC("FIDG") || effect.mRange != ESM4::SpellEffect::Target || effect.mActorValue != 8
                || !effect.mMagnitude || !effect.mArea || !effect.mDuration || effect.mScriptEffect)
                return nullptr;
            return &effect;
        }

        const ESM4::EffectSetting* resolveTravenImmolation(const ESMStore& store, const ESM4::Spell& spell)
        {
            if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData
                || spell.mData->mType != ESM4::SpellData::Spell || spell.mData->mFlags != 0x1b || spell.mEffects.size() != 1)
                return nullptr;
            const auto& effect = spell.mEffects.front();
            if (effect.mId != ESM::fourCC("FIDG") || effect.mActorValue != 8 || effect.mRange || effect.mArea
                || !effect.mMagnitude || !effect.mDuration || effect.mScriptEffect)
                return nullptr;
            const auto* definition = ingredientEffectDefinition(store, effect.mId);
            if (!definition || !definition->mData || definition->mData->mAssociatedData != 8
                || definition->mData->mSchool != 2 || definition->mData->mResistanceActorValue != 61)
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
                if (effect.mId != ESM::fourCC("FIDG") || effect.mRange != ESM4::SpellEffect::Target || effect.mActorValue != 8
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
                    && effect.mRange == ESM4::SpellEffect::Target && effect.mActorValue == 8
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
            || !effect.mMagnitude || effect.mArea || effect.mActorValue != 8 || effect.mScriptEffect) return {};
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
        if (data.mAssociatedData != 8 || data.mSchool != 2 || data.mResistanceActorValue != 61
            || (data.mFlags & 0x51) != 0x51 || (data.mFlags & 0x180)) return {};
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

    int SpellRules::projectileDamageResistance(std::uint32_t effect)
    {
        switch (effect)
        {
            case ESM::fourCC("FIDG"): return 61;
            case ESM::fourCC("FRDG"): return 62;
            case ESM::fourCC("DGHE"): return 64;
            case ESM::fourCC("SHDG"): return 68;
            default: return -1;
        }
    }

    static std::optional<OblivionTargetDamage> resolveTargetDamage(
        const ESMStore& store, const std::vector<ESM4::SpellEffect>& effects, bool staff = false, bool areaImpact = false)
    {
        if (effects.size() != 1) return {};
        const auto& effect = effects.front();
        const bool fatigue = staff && effect.mId == ESM::fourCC("DGFA");
        if (effect.mId == ESM::fourCC("DGHE") && (staff || !areaImpact || !effect.mArea))
            return {};
        const unsigned actorValue = fatigue ? 10 : 8;
        const int resistance = fatigue ? 64 : projectileDamageResistance(effect.mId);
        if (resistance < 0 || effect.mRange != ESM4::SpellEffect::Target || effect.mDuration || (!fatigue && !areaImpact && effect.mArea)
            || effect.mActorValue != actorValue || effect.mScriptEffect) return {};
        const ESM4::EffectSetting* definition = nullptr;
        std::set<ESM::FormId> seen;
        for (const auto& row : store.get<ESM4::EffectSetting>())
        {
            if (!seen.insert(row.mId).second) continue;
            const auto* winner = store.get<ESM4::EffectSetting>().search(row.mId);
            if (!winner || (winner->mFlags & ESM4::Rec_Deleted) || winner->mEffectCode != effect.mId) continue;
            if (definition) return {}; // Ambiguous codes cannot select an arbitrary asset or rule.
            definition = winner;
        }
        if (!definition || !definition->mData) return {};
        const auto& data = *definition->mData;
        if (data.mAssociatedData != actorValue || data.mSchool != 2 || data.mResistanceActorValue != resistance
            || (data.mFlags & 0x41) != 0x41 || (data.mFlags & 0x100)) return {};
        std::optional<float> speed;
        std::optional<std::string> model;
        for (const auto& sub : definition->mSubRecords)
        {
            if (sub.mType == ESM::fourCC("DATA"))
            {
                if (speed || sub.mData.size() < 32) return {};
                const auto& bytes = sub.mData;
                const std::uint32_t bits = std::uint32_t(bytes[28]) | (std::uint32_t(bytes[29]) << 8)
                    | (std::uint32_t(bytes[30]) << 16) | (std::uint32_t(bytes[31]) << 24);
                speed = std::bit_cast<float>(bits);
            }
            else if (sub.mType == ESM::fourCC("MODL"))
            {
                if (model || sub.mData.size() < 2 || sub.mData.back() != 0) return {};
                model.emplace(reinterpret_cast<const char*>(sub.mData.data()), sub.mData.size() - 1);
                if (model->find('\0') != std::string::npos) return {};
            }
        }
        if (!speed || !std::isfinite(*speed) || *speed <= 0 || !model || model->empty()) return {};
        return OblivionTargetDamage{effect.mId, static_cast<float>(effect.mMagnitude),
            static_cast<std::uint8_t>(resistance), *speed, std::move(*model)};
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
            if (!damage || (damage->mEffectCode != ESM::fourCC("FIDG") && damage->mEffectCode != ESM::fourCC("SHDG")))
                return {};
            return damage;
        }
    }

    std::optional<OblivionTargetDamage> SpellRules::resolveUtilityProjectile(
        const ESM4::EffectSetting& definition, const ESM4::SpellEffect& effect, std::uint8_t resistance)
    {
        std::optional<float> speed;
        std::optional<std::string> model;
        for (const auto& sub : definition.mSubRecords)
        {
            if (sub.mType == ESM::fourCC("DATA"))
            {
                if (speed || sub.mData.size() < 32) return {};
                const auto& bytes = sub.mData;
                const std::uint32_t bits = std::uint32_t(bytes[28]) | (std::uint32_t(bytes[29]) << 8)
                    | (std::uint32_t(bytes[30]) << 16) | (std::uint32_t(bytes[31]) << 24);
                speed = std::bit_cast<float>(bits);
            }
            else if (sub.mType == ESM::fourCC("MODL"))
            {
                if (model || sub.mData.size() < 2 || sub.mData.back() != 0) return {};
                model.emplace(reinterpret_cast<const char*>(sub.mData.data()), sub.mData.size() - 1);
                if (model->find('\0') != std::string::npos) return {};
            }
        }
        if (!speed || !std::isfinite(*speed) || *speed <= 0 || !model || model->empty()) return {};
        return OblivionTargetDamage{
            effect.mId, static_cast<float>(effect.mMagnitude), resistance, *speed, std::move(*model)};
    }

    namespace SpellRules
    {

        bool hasDemoralize(const ESM4::RuntimeReferenceState& reference)
        {
            const auto& values = reference.mCustomState;
            auto it = values.lower_bound(sDemoralizedPrefix);
            return it != values.end() && it->first.starts_with(sDemoralizedPrefix);
        }

        const ESM4::EffectSetting* charmDefinition(const ESMStore& store, const ESM4::SpellEffect& effect)
        {
            if (effect.mId != ESM::fourCC("CHRM") || effect.mArea || effect.mActorValue != 6
                || effect.mScriptEffect) return nullptr;
            const auto* definition = ingredientEffectDefinition(store, effect.mId);
            if (!definition || !definition->mData) return nullptr;
            const auto& data = *definition->mData;
            if (data.mFlags != 0x01000c62 || data.mAssociatedData != 6
                || data.mSchool != 3 || data.mResistanceActorValue != 64) return nullptr;
            return definition;
        }

        std::optional<OblivionTargetDamage> resolveCharmProjectile(
            const ESMStore& store, const ESM4::SpellEffect& effect)
        {
            if (!effect.mMagnitude || !effect.mDuration || effect.mRange != ESM4::SpellEffect::Target) return {};
            const auto* definition = charmDefinition(store, effect);
            return definition ? resolveUtilityProjectile(*definition, effect, 64) : std::nullopt;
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
            && effect.mRange == ESM4::SpellEffect::Touch && charmDefinition(store, effect);
    }

    std::optional<OblivionTargetDamage> resolveOblivionVoiceOfEmperor(
        const ESMStore& store, const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData
            || spell.mData->mType != ESM4::SpellData::Power || spell.mData->mCost != 0
            || spell.mData->mFlags != 1 || spell.mEffects.size() != 1) return {};
        if (const auto* winner = store.getFormKeyIndex().winner(spell.mFormKey);
            winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_SPEL)) return {};
        return resolveCharmProjectile(store, spell.mEffects.front());
    }

    std::optional<OblivionTargetDamage> resolveOblivionDementiaBlessing(
        const ESMStore& store, const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData
            || spell.mData->mType != ESM4::SpellData::Power || spell.mData->mCost != 0 || spell.mData->mFlags != 1
            || spell.mEffects.size() != 1)
            return {};
        if (const auto* winner = store.getFormKeyIndex().winner(spell.mFormKey);
            winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_SPEL))
            return {};
        const auto& effect = spell.mEffects.front();
        if (effect.mId != ESM::fourCC("DEMO") || !effect.mMagnitude || !effect.mArea || !effect.mDuration
            || effect.mRange != ESM4::SpellEffect::Target || effect.mActorValue != 34 || effect.mScriptEffect)
            return {};
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        if (!definition || !definition->mData || definition->mData->mAssociatedData != 34
            || definition->mData->mSchool != 3 || definition->mData->mResistanceActorValue != 64)
            return {};
        return resolveUtilityProjectile(*definition, effect, 64);
    }

    std::optional<OblivionTargetDamage> resolveOblivionOpenSpell(const ESMStore& store, const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData
            || spell.mData->mType != ESM4::SpellData::Spell || spell.mEffects.size() != 1)
            return {};
        const auto& effect = spell.mEffects.front();
        if (effect.mId != ESM::fourCC("OPEN") || effect.mRange != ESM4::SpellEffect::Target || effect.mArea
            || effect.mDuration || effect.mScriptEffect)
            return {};
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        if (!definition || !definition->mData || definition->mData->mSchool != 0
            || definition->mData->mResistanceActorValue != -1)
            return {};
        return resolveUtilityProjectile(*definition, effect, 0);
    }

    std::optional<OblivionTargetDamage> resolveOblivionScriptedUtilitySpell(
        const ESMStore& store, const ESM4::Spell& spell)
    {
        if (resolveOblivionXeddefenEmbraceScript(spell))
        {
            const auto& fortify = spell.mEffects.front();
            const auto* definition = ingredientEffectDefinition(store, fortify.mId);
            if (!definition || !definition->mData || definition->mData->mSchool != 5
                || definition->mData->mAssociatedData != 8 || definition->mData->mResistanceActorValue != -1)
                return {};
            return resolveUtilityProjectile(*definition, fortify, 0);
        }
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::Spell
            || spell.mEffects.size() != 1)
            return {};
        const auto& effect = spell.mEffects.front();
        if (effect.mId == ESM::fourCC("SEFF"))
        {
            if (spell.mData->mFlags != 0x3a
                || effect.mRange != ESM4::SpellEffect::Target || effect.mArea || effect.mDuration || effect.mMagnitude || !effect.mScriptEffect)
                return {};
            const auto& script = *effect.mScriptEffect;
            if (!script.mScript.isContent() || script.mVisualEffect != ESM::fourCC("PARA") || script.mFlags != 1)
                return {};
            const auto* visual = ingredientEffectDefinition(store, *script.mVisualEffect);
            return visual ? resolveUtilityProjectile(*visual, effect, 0) : std::nullopt;
        }
        const bool chameleon = effect.mId == ESM::fourCC("CHML") && effect.mActorValue == 46
            && !effect.mArea && effect.mDuration && effect.mMagnitude;
        const bool dispel = effect.mId == ESM::fourCC("DSPL") && effect.mMagnitude && !effect.mDuration;
        if ((!chameleon && !dispel) || effect.mRange != ESM4::SpellEffect::Target || effect.mScriptEffect)
            return {};
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        if (!definition || !definition->mData || definition->mData->mSchool != (chameleon ? 3u : 4u))
            return {};
        return resolveUtilityProjectile(*definition, effect, chameleon ? 0 : 64);
    }

    namespace SpellRules
    {

        void validateCharm(const OblivionCharm& effect)
        {
            if (effect.mCaster != ESM::FormKey::dynamic("player", 1)
                || !std::isfinite(effect.mMagnitude) || effect.mMagnitude <= 0
                || !std::isfinite(effect.mElapsed) || effect.mElapsed < 0
                || !effect.mSource.isContent())
                throw std::invalid_argument("invalid native Charm ownership or timer");
        }
    }

    std::vector<OblivionCharm> readOblivionCharms(const ESM4::RuntimeReferenceState& reference)
    {
        // Only player casts are supported. Spell and scroll sources each own
        // one pair of values. Recasting refreshes just that pair.
        const auto& values = reference.mCustomState;
        std::vector<OblivionCharm> effects;
        for (auto it = values.lower_bound(sCharmPrefix); it != values.end() && it->first.starts_with(sCharmPrefix);)
        {
            if (!it->first.ends_with(".elapsed"))
                throw std::invalid_argument("incomplete native Charm ownership");
            const auto prefix = it->first.substr(0, it->first.size() - std::string_view(".elapsed").size());
            const auto* elapsed = std::get_if<double>(&it->second);
            ++it;
            if (!elapsed || it == values.end() || it->first != prefix + ".magnitude")
                throw std::invalid_argument("incomplete native Charm pair");
            const auto* magnitude = std::get_if<double>(&it->second);
            const auto source = ESM::FormKey::deserialize(prefix.substr(sCharmPrefix.size()));
            if (!magnitude || source.serialize() != prefix.substr(sCharmPrefix.size()))
                throw std::invalid_argument("invalid native Charm source or strength");
            effects.push_back({source, ESM::FormKey::dynamic("player", 1),
                static_cast<float>(*magnitude), static_cast<float>(*elapsed)});
            validateCharm(effects.back());
            ++it;
        }
        return effects;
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

    std::int32_t oblivionCharmModifier(const ESM4::RuntimeState& state,
        const ESM::FormKey& actor, const ESM::FormKey& viewer)
    {
        const auto owner = std::find_if(state.mReferences.begin(), state.mReferences.end(),
            [&](const auto& ref) { return ref.mKey == actor; });
        if (owner == state.mReferences.end()) return 0;
        double total = 0;
        for (const auto& effect : readOblivionCharms(*owner))
            if (effect.mCaster == viewer)
                total += effect.mMagnitude;
        return static_cast<std::int32_t>(std::min(total, double(std::numeric_limits<std::int32_t>::max())));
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

    bool World::isOblivionPlayerSummon(const ESM::FormKey& actor) const
    {
        if (!actor.isDynamic() || actor.mNamespace != "native-reference")
            return false;
        const auto* reference = findOblivionSavedReference(actor);
        return reference && reference->mCustomState.contains(sSummonSpell);
    }

    bool World::isOblivionDemoralized(const ESM::FormKey& actor) const
    {
        const auto* reference = findOblivionSavedReference(actor);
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

    const ESM4::Enchantment* SpellRules::resolveSingleScrollEnchantment(const ESMStore& store, const ESM4::Book& book)
    {
        if ((book.mFlags & ESM4::Rec_Deleted) || !(book.mData.flags & ESM4::Book::Flag_Scroll)
            || !book.mScriptId.isZeroOrUnset()) return nullptr;
        if (const auto key = store.get<ESM4::Book>().findFormKey(ESM::RefId(book.mId)))
            if (const auto* winner = store.getFormKeyIndex().winner(*key);
                winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_BOOK)) return nullptr;
        const auto* enchantment = store.get<ESM4::Enchantment>().search(book.mEnchantment);
        if (!enchantment || (enchantment->mFlags & ESM4::Rec_Deleted) || !enchantment->mData
            || static_cast<MWWorld::OblivionEnchantmentType>(enchantment->mData->mType) != MWWorld::OblivionEnchantmentType::Scroll || enchantment->mEffects.size() != 1) return nullptr;
        if (const auto* winner = store.getFormKeyIndex().winner(enchantment->mFormKey);
            winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_ENCH)) return nullptr;
        return enchantment;
    }

    std::optional<OblivionTargetDamage> resolveOblivionScrollProjectile(const ESMStore& store, const ESM4::Book& book)
    {
        const auto* enchantment = resolveSingleScrollEnchantment(store, book);
        if (!enchantment) return {};
        const auto& effect = enchantment->mEffects.front();
        if (effect.mId == ESM::fourCC("CHRM"))
            return resolveCharmProjectile(store, effect);
        if (effect.mMagnitude && (effect.mId == ESM::fourCC("FRDG") || effect.mId == ESM::fourCC("FIDG")))
            return resolveTargetDamage(store, enchantment->mEffects);
        if (effect.mId == ESM::fourCC("FOSP") && effect.mRange == ESM4::SpellEffect::Target && !effect.mArea && !effect.mScriptEffect
            && effect.mMagnitude && effect.mDuration)
        {
            const auto* definition = ingredientEffectDefinition(store, effect.mId);
            if (!definition || !definition->mData) return {};
            const auto& data = *definition->mData;
            // The effect definition owns the actor value. The shipped
            // scroll's EFIT value is Health rather than Magicka.
            if (data.mAssociatedData != 9 || data.mSchool != 5 || data.mResistanceActorValue != -1
                || (data.mFlags & 0x42) != 0x42 || (data.mFlags & 0x101)) return {};
            return resolveUtilityProjectile(*definition, effect, 0);
        }
        return {};
    }

    const ESM4::SpellEffect* resolveOblivionTouchMagickaDamageScroll(const ESMStore& store, const ESM4::Book& book)
    {
        const auto* enchantment = resolveSingleScrollEnchantment(store, book);
        if (!enchantment) return nullptr;
        const auto& effect = enchantment->mEffects.front();
        if (effect.mId != ESM::fourCC("DGSP") || effect.mRange != ESM4::SpellEffect::Touch || effect.mDuration || effect.mArea
            || effect.mActorValue != 9 || effect.mScriptEffect) return nullptr;
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        if (!definition || !definition->mData) return nullptr;
        const auto& data = *definition->mData;
        if (data.mAssociatedData != 9 || data.mSchool != 2 || data.mResistanceActorValue != 64
            || (data.mFlags & 0x21) != 0x21 || (data.mFlags & 0x100)) return nullptr;
        return &effect;
    }

    std::optional<ESM::FormKey> resolveOblivionScrollChameleon(const ESMStore& store, const ESM4::Book& book)
    {
        const auto* enchantment = resolveSingleScrollEnchantment(store, book);
        if (!enchantment) return {};
        const auto& effect = enchantment->mEffects.front();
        if (effect.mId != ESM::fourCC("CHML") || !effect.mMagnitude
            || !effect.mDuration || effect.mArea || effect.mRange
            || effect.mActorValue != 46 || effect.mScriptEffect) return {};
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        if (!definition || !definition->mData) return {};
        const auto& data = *definition->mData;
        // Fixed associated AV46, Recover, percentage magnitude and Self support.
        // Hostile/detrimental/NoDuration/NoMagnitude profiles are not substituted.
        if (data.mAssociatedData != 46 || data.mSchool != 3 || data.mResistanceActorValue != -1
            || (data.mFlags & 0x0100001a) != 0x0100001a || (data.mFlags & 0x185)) return {};
        return enchantment->mFormKey;
    }

    bool supportsOblivionFrostShell(const ESMStore& store, const ESM4::Book& book)
    {
        const auto* enchantment = resolveSingleScrollEnchantment(store, book);
        if (!enchantment) return false;
        const auto& effect = enchantment->mEffects.front();
        if (effect.mId != ESM::fourCC("FRSH") || !effect.mMagnitude
            || !effect.mDuration || effect.mArea || effect.mRange
            || effect.mActorValue != 62 || effect.mScriptEffect) return false;
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        return definition && definition->mData && definition->mData->mFlags == 0x01001c7a
            && definition->mData->mAssociatedData == 62 && definition->mData->mSchool == 0
            && definition->mData->mResistanceActorValue == -1;
    }

    bool supportsOblivionSelfScroll(const ESMStore& store, const ESM4::Book& book)
    {
        return supportsOblivionFrostShell(store, book) || resolveOblivionScrollChameleon(store, book).has_value();
    }

    bool supportsOblivionScrollCast(const ESMStore& store, const ESM4::Book& book)
    {
        return resolveOblivionScrollProjectile(store, book) || supportsOblivionSelfScroll(store, book)
            || resolveOblivionTouchMagickaDamageScroll(store, book);
    }

    bool releaseOblivionSelfScroll(MWBase::World& world, const ESM::FormKey& scroll)
    {
        auto* native = dynamic_cast<World*>(&world);
        auto* combat = native ? native->getOblivionCombatService() : nullptr;
        const auto actor = ESM::FormKey::dynamic("player", 1);
        const auto* cast = combat ? combat->findSpellCast(actor) : nullptr;
        const auto* life = combat ? combat->findActorLife(actor) : nullptr;
        const auto* current = combat ? combat->findActorValues(actor) : nullptr;
        const auto* book = world.getStore().get<ESM4::Book>().search(scroll);
        if (!cast || cast->mSpell != scroll || cast->mReleased || cast->mCost != 0
            || !life || life->mPhase != ESM4::ActorLifePhase::Alive || !current || !book) return false;
        auto values = *current;
        if (supportsOblivionFrostShell(world.getStore(), *book))
        {
            const bool refresh = values.mFrostShell.has_value();
            const auto& effect = resolveSingleScrollEnchantment(world.getStore(), *book)->mEffects.front();
            const float magnitude = effect.mMagnitude;
            const float duration = effect.mDuration;
            // One shield slot. Replace both contributions together on recast.
            const float delta = magnitude - (refresh ? values.mFrostShell->mMagnitude : 0.f);
            for (const auto av : std::array<std::uint8_t, 2>{43, 62})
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
        if (!enchantment) return false;
        auto& effects = values.mScrollChameleon;
        const auto previous = std::find_if(effects.begin(), effects.end(),
            [&](const auto& effect) { return effect.mEnchantment == *enchantment; });
        const bool refresh = previous != effects.end();
        const auto& authored = resolveSingleScrollEnchantment(world.getStore(), *book)->mEffects.front();
        const float delta = ESM4::applyScrollChameleon(effects,
            {scroll, *enchantment, float(authored.mMagnitude), 0.f, float(authored.mDuration)});
        if (delta != 0)
            values.mValues[46] = ESM4::changeActorValueModifier(values.mValues[46], values.mOwner, 46,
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

    std::string describeOblivionScroll(MWBase::World& world, const ConstPtr& item)
    {
        const auto& store = world.getStore();
        const auto* book = store.get<ESM4::Book>().search(item.getCellRef().getRefId());
        if (book && supportsOblivionFrostShell(world.getStore(), *book))
        {
            const auto* effect = ingredientEffectDefinition(world.getStore(), ESM::fourCC("FRSH"));
            const auto& shield = resolveSingleScrollEnchantment(store, *book)->mEffects.front();
            return effect->mFullName + " " + std::to_string(shield.mMagnitude) + " pts for "
                + std::to_string(shield.mDuration) + "s on Self";
        }
        const auto damage = book ? resolveOblivionScrollProjectile(world.getStore(), *book) : std::nullopt;
        if (!damage)
        {
            if (const auto* touch = book ? resolveOblivionTouchMagickaDamageScroll(store, *book) : nullptr)
            {
                const auto* effect = ingredientEffectDefinition(store, touch->mId);
                return effect->mFullName + " " + std::to_string(touch->mMagnitude) + " pts on Touch";
            }
            if (!book || !resolveOblivionScrollChameleon(world.getStore(), *book)) return {};
            const auto* effect = ingredientEffectDefinition(world.getStore(), ESM::fourCC("CHML"));
            const auto& authored = resolveSingleScrollEnchantment(store, *book)->mEffects.front();
            return effect->mFullName + " " + std::to_string(authored.mMagnitude) + " pts for "
                + std::to_string(authored.mDuration) + "s on Self";
        }
        const auto* effect = ingredientEffectDefinition(world.getStore(), damage->mEffectCode);
        if (!effect) return {};
        const auto* enchantment = world.getStore().get<ESM4::Enchantment>().search(book->mEnchantment);
        const auto& applied = enchantment->mEffects.front();
        auto description = effect->mFullName + " " + std::to_string(applied.mMagnitude) + " pts";
        if (applied.mDuration)
            description += " for " + std::to_string(applied.mDuration) + "s";
        return description + " on Target";
    }

    bool selectOblivionScroll(MWBase::World& world, const Ptr& item, const Ptr& actor)
    {
        if (actor.isEmpty() || actor != world.getPlayerPtr() || item.isEmpty()
            || item.getCellRef().getCount() < 1 || item.getCellRef().getNativeBoundSource()) return false;
        auto& inventory = actor.getClass().getInventoryStore(actor);
        if (item.getContainerStore() != &inventory) return false;
        const auto* book = world.getStore().get<ESM4::Book>().search(item.getCellRef().getRefId());
        const auto key = world.getStore().get<ESM4::Book>().findFormKey(item.getCellRef().getRefId());
        if (!book || !key || !supportsOblivionScrollCast(world.getStore(), *book)) return false;
        for (auto it = inventory.begin(); it != inventory.end(); ++it)
            if (*it == item)
            {
                MWBase::Environment::get().getWindowManager()->setSelectedEnchantItem(item);
                inventory.setSelectedEnchantItem(it);
                Log(Debug::Info) << "M16 native scroll selected: book="
                    << key->serialize();
                return true;
            }
        return false;
    }

    bool beginOblivionScrollCast(MWBase::World& world, const Ptr& item, ESM4::SpellCastState cast)
    {
        auto* native = dynamic_cast<World*>(&world);
        auto* combat = native ? native->getOblivionCombatService() : nullptr;
        const auto actor = world.getPlayerPtr();
        if (!combat || item.isEmpty() || item.getCellRef().getCount() < 1
            || item.getCellRef().getNativeBoundSource() || cast.mCost != 0) return false;
        const auto& store = world.getStore();
        const auto* book = store.get<ESM4::Book>().search(item.getCellRef().getRefId());
        const auto key = store.get<ESM4::Book>().findFormKey(item.getCellRef().getRefId());
        if (!book || !key || cast.mSpell != *key || !supportsOblivionScrollCast(store, *book)) return false;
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
        debit->notify();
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

    std::optional<OblivionTargetDamage> SpellRules::resolveStaffProjectile(
        const ESMStore& store, const ESM4::Enchantment& enchantment, const ScriptRuntime* scripts)
    {
        if (const auto* effect = resolveOblivionVoiceOfSheogorath(enchantment))
        {
            const auto* visual = ingredientEffectDefinition(store, *effect->mScriptEffect->mVisualEffect);
            if (visual && scripts && scripts->supportsStartFinishEffect(effect->mScriptEffect->mScript))
                return resolveUtilityProjectile(*visual, *effect, 0);
            return {};
        }
        return resolveTargetDamage(store, enchantment.mEffects, true, true);
    }

    std::optional<OblivionStaffCastInputs> resolveOblivionStaffCastInputs(
        const ESMStore& store, const ESM4::Weapon& weapon, const ScriptRuntime* scripts)
    {
        if ((weapon.mFlags & ESM4::Rec_Deleted) || weapon.mData.type != 4) return {};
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
        // Original41C81B dynamically casts the lookup result to SpellItem;
        // absent, deleted or other-type forms select the fallback constructor.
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
