#include <components/esm4/loadcont.hpp>
#include "oblivionroles.hpp"
#include "oblivioncombatdata.hpp"
#include <components/esm4/loadstat.hpp>
#include "oblivioncombatmagic.hpp"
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
    namespace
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

    namespace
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

    static std::optional<std::array<float, 3>> resolveInstantRestoration(
        const ESMStore& store, const std::vector<ESM4::SpellEffect>& effects, std::uint32_t range = 0,
        std::uint32_t area = 0)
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

    namespace
    {
        constexpr std::array<std::string_view, 4> sFireFields{
            "native.fire.spell", "native.fire.magnitude", "native.fire.duration", "native.fire.elapsed"};

        ESM4::MagicProjectileState makeSpellProjectile(const ESMStore& store, const Ptr& source,
            const ESM::FormKey& caster, const ESM::FormKey& spell, const OblivionTargetDamage& damage,
            float power, const osg::Vec3f& position, const osg::Vec3f& direction);

        constexpr std::string_view sFireTargetPrefix = "native.fire.target.";

        constexpr std::string_view sFireAgePrefix = "native.fire.age.";

        constexpr std::uint8_t sDisallowAbsorbReflect = 0x40;
        struct WizardsFury
        {
            const ESM4::SpellEffect& mFire;
            OblivionTargetDamage mFrost;
            OblivionTargetDamage mShock;
        };

        std::optional<WizardsFury> resolveWizardsFury(const ESMStore& store, const ESM4::Spell& spell);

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

        struct AreaFire
        {
            const ESM4::SpellEffect& mImpact;
            const ESM4::SpellEffect& mBurn;
        };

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

        std::optional<OblivionTargetDamage> environmentalProjectile(const ESMStore& store, const ESM4::Spell& spell);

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

    static ESM4::RuntimeReferenceState& fireEffectOwner(World& world, ESM4::RuntimeState& state,
        const ESM::FormKey& source)
    {
        auto& references = state.mReferences;
        const auto owner = std::ranges::find(references, source, &ESM4::RuntimeReferenceState::mKey);
        if (owner != references.end()) return *owner;
        // Import only this newly encountered source, preserving other script-owned state.
        auto live = world.captureOblivionRuntimeState();
        const auto found = std::ranges::find(live.mReferences, source, &ESM4::RuntimeReferenceState::mKey);
        if (found == live.mReferences.end()) throw std::runtime_error("fire effect owner not captured");
        references.push_back(std::move(*found));
        std::ranges::sort(references, std::less<>{}, &ESM4::RuntimeReferenceState::mKey);
        return *std::ranges::lower_bound(references, source, std::less<>{}, &ESM4::RuntimeReferenceState::mKey);
    }

    bool World::castOblivionEnvironmentalFire(const Ptr& source, const ESM::FormKey& spell,
        const ESM::FormKey& target)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || source.isEmpty() || source.mRef->isDeleted() || !getOblivionCombatService())
            return false;
        const auto key = source.getCellRef().getFormKey();
        const bool execution = isSpellMarker(mStore, key);
        if (source.getType() != ESM::REC_ACTI4 && !execution)
            return false;
        const auto targetKey = ESM4::runtimeReferenceKey(target);
        if (execution && !getOblivionCombatService()->findActorValues(targetKey))
            return false;
        const bool targetsPlayer = targetKey == ESM::FormKey::dynamic("player", 1);
        const bool targetsActor = targetsPlayer || execution;
        const auto recipient = targetsPlayer ? getPlayerPtr()
            : getActorPackages() ? getActorPackages()->resolveReference(targetKey) : Ptr();
        if (recipient.isEmpty() || (!targetsPlayer
                && (recipient.getType() != (execution ? ESM::REC_NPC_4 : ESM::REC_ACTI4) || recipient.mRef->isDeleted()
                    || !recipient.isInCell() || !source.isInCell() || source.getCell() != recipient.getCell())))
            return false;

        const auto* definition = mStore.get<ESM4::Spell>().search(spell);
        const auto effect = definition && targetsPlayer
            ? resolveOblivionEnvironmentalFire(mStore, *definition) : std::nullopt;
        if (!key.isContent()) return false;
        if (!effect)
        {
            const auto damage = definition ? environmentalProjectile(mStore, *definition) : std::nullopt;
            if (!damage || !mPhysics || !source.isInCell())
                return false;
            if (targetsActor && recipient.getClass().getCreatureStats(recipient).isDead()) return true;
            const auto origin = source.getRefData().getPosition().asVec3();
            auto direction = recipient.getRefData().getPosition().asVec3() - origin;
            if (targetsActor)
                direction.z() += mPhysics->getRenderingHalfExtents(recipient).z();
            const float targetDistance = direction.normalize();
            if (targetDistance == 0) return false;
            auto projectile = makeSpellProjectile(mStore, source, key, spell, *damage, 1.f, origin, direction);
            if (execution) projectile.mTarget = targetKey;
            if (!targetsActor)
                projectile.mMaximumDistance = std::min(projectile.mMaximumDistance, targetDistance);
            if (!activeSnapshot())
                mRuntime->mSnapshots.mActive = std::make_unique<ESM4::RuntimeState>(captureOblivionRuntimeState());
            const auto serial = activeSnapshot()->mNextMagicProjectile;
            if (!serial || serial == std::numeric_limits<std::uint64_t>::max())
                throw std::overflow_error("native magic projectile serial exhausted");
            if (!activeSnapshot()->mNativeMagicProjectiles.emplace(serial, std::move(projectile)).second)
                throw std::logic_error("native magic projectile serial reused");
            activeSnapshot()->mNextMagicProjectile = serial + 1;
            Log(Debug::Info) << "TES4 environmental projectile: source=" << key.serialize() << " id=" << serial
                << " spell=" << spell.serialize() << " target=" << targetKey.serialize();
            return true;
        }
        if (recipient.getClass().getCreatureStats(recipient).isDead()) return true;
        if (!activeSnapshot())
            mRuntime->mSnapshots.mActive = std::make_unique<ESM4::RuntimeState>(captureOblivionRuntimeState());
        writeOblivionEnvironmentalFire(fireEffectOwner(*this, *activeSnapshot(), key), effect);
        if (mOblivionReferenceEffects) mOblivionReferenceEffects->invalidate();
        Log(Debug::Info) << "TES4 environmental fire cast: source=" << key.serialize()
            << " spell=" << spell.serialize() << " magnitude=" << effect->mMagnitude << " duration=" << effect->mDuration;
        return true;
    }

    std::optional<float> resolveOblivionWornFireDamage(const ESMStore& store, const ESM4::Enchantment& enchantment)
    {
        if ((enchantment.mFlags & ESM4::Rec_Deleted) || !enchantment.mData
            || static_cast<MWWorld::OblivionEnchantmentType>(enchantment.mData->mType) != MWWorld::OblivionEnchantmentType::Apparel || enchantment.mEffects.size() != 1)
            return std::nullopt;
        if (const auto* winner = store.getFormKeyIndex().winner(enchantment.mFormKey);
            winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_ENCH))
            return std::nullopt;
        const auto& effect = enchantment.mEffects.front();
        if (effect.mId != ESM::fourCC("FIDG") || effect.mActorValue != 8 || effect.mRange
            || effect.mArea || effect.mDuration || !effect.mMagnitude || effect.mScriptEffect)
            return std::nullopt;
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        if (!definition || !definition->mData || definition->mData->mAssociatedData != 8
            || definition->mData->mResistanceActorValue != 61)
            return std::nullopt;
        return static_cast<float>(effect.mMagnitude);
    }

    void updateOblivionWornFireDamage(World& world, const Ptr& actor, const ESM::FormKey& key, bool player, float duration)
    {
        auto& combat = *world.getOblivionCombatService();
        const auto* life = combat.findActorLife(key);
        if (duration <= 0 || !life || life->mPhase != ESM4::ActorLifePhase::Alive
            || (!player && actor.getType() != ESM::REC_NPC_4) || (player && world.getGodModeState()))
            return;

        const auto& store = world.getStore();
        const auto& inventory = actor.getClass().getInventoryStore(actor);
        float damageRate = 0;
        for (int slot = 0; slot < InventoryStore::Slots; ++slot)
        {
            const auto worn = inventory.getSlot(slot);
            if (worn == inventory.end())
                continue;
            const auto id = OblivionProfileServices::nativeItemId(store, worn->getCellRef().getRefId());
            ESM::FormId enchantmentId;
            if (const auto* clothing = store.get<ESM4::Clothing>().search(id))
                enchantmentId = clothing->mEnchantment;
            else if (const auto* armor = store.get<ESM4::Armor>().search(id))
                enchantmentId = armor->mEnchantment;
            if (enchantmentId.isZeroOrUnset())
                continue;
            if (const auto* enchantment = store.get<ESM4::Enchantment>().search(ESM::RefId(enchantmentId)))
                damageRate += resolveOblivionWornFireDamage(store, *enchantment).value_or(0.f);
        }
        if (damageRate == 0)
            return;

        const auto currentValue = [&](std::uint8_t index) {
            return player ? combat.getPlayerValue(index) : combat.getNonPlayerValue(actor, index);
        };
        const float damage = damageRate * duration * std::max(0.f, 1.f - currentValue(61) / 100.f)
            * std::max(0.f, 1.f - currentValue(64) / 100.f);
        if (!std::isfinite(damage))
            throw std::invalid_argument("nonfinite worn fire damage");
        if (damage <= 0)
            return;
        const bool essential = actor.getClass().isEssential(actor);
        const auto recovery = essential ? resolveOblivionEssentialRecoverySettings(store) : ESM4::EssentialRecoverySettings{};
        if (player)
            combat.changePlayerHealth(world.getPlayer(), -damage, key, essential, recovery,
                resolveOblivionPlayerDynamicBaseSettings(store), false);
        else
            combat.changeNonPlayerHealth(actor, -damage, key, essential, recovery);
        Log(Debug::Verbose) << "TES4 worn fire tick: actor=" << key.serialize() << " damage=" << damage;
    }

    void World::updateOblivionEnvironmentalFire(float duration)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !activeSnapshot() || !getOblivionCombatService()) return;
        if (!std::isfinite(duration) || duration < 0) throw std::invalid_argument("invalid environmental fire frame");
        if (duration == 0) return;
        if (!mOblivionReferenceEffects)
            mOblivionReferenceEffects = std::make_unique<OblivionReferenceEffectIndex>();
        const auto sources = mOblivionReferenceEffects->fire(*activeSnapshot());
        if (sources.empty()) return;
        const auto player = getPlayerPtr();
        const auto playerKey = ESM::FormKey::dynamic("player", 1);
        const auto recovery = resolveOblivionEssentialRecoverySettings(mStore);
        const auto playerBase = resolveOblivionPlayerDynamicBaseSettings(mStore);
        for (const auto& source : sources)
        {
            const auto findOwner = [&]() {
                return findOblivionSavedReference(source);
            };
            const auto owner = findOwner();
            const auto current = owner ? readOblivionEnvironmentalFire(*owner) : std::nullopt;
            if (!current)
            {
                mOblivionReferenceEffects->forgetFire(source);
                continue;
            }
            auto effect = *current;
            if (!effect.mTargets.empty())
            {
                // Weak Fireball is stored on its recipient. Wizard's Fury and traps
                // store their recipient timers on the caster.
                const auto* spell = mStore.search<ESM4::Spell>(effect.mSpell);
                const auto& caster = spell && weakFireballEffect(*spell) ? playerKey : source;
                for (const auto& [key, exposure] : current->mTargets)
                {
                    const bool isPlayer = key == playerKey;
                    const Ptr actor = isPlayer ? player : getActorPackages()->resolveReference(key);
                    if (actor.isEmpty() || !actor.isInCell() || !mWorldScene->getActiveCells().contains(actor.getCell())) continue;
                    const float elapsed = std::min(effect.mDuration, exposure.mElapsed + duration);
                    const bool alive = !actor.getClass().getCreatureStats(actor).isDead();
                    if (!alive || elapsed == effect.mDuration) effect.mTargets.erase(key);
                    else effect.mTargets.at(key).mElapsed = elapsed;

                    // Prepare this actor's timer before committing its Health. A retry
                    // must not apply a completed recipient's slice again.
                    auto next = *findOwner();
                    const bool finished = effect.mTargets.empty();
                    writeOblivionEnvironmentalFire(next, finished ? std::nullopt : std::optional(effect));
                    if (alive)
                    {
                        const float damage = effect.mMagnitude * (elapsed - exposure.mElapsed) * exposure.mScale;
                        const bool essential = actor.getClass().isEssential(actor);
                        if (isPlayer)
                            getOblivionCombatService()->changePlayerHealth(*mPlayer, -damage, caster, essential,
                                recovery, playerBase, getGodModeState());
                        else
                            getOblivionCombatService()->changeNonPlayerHealth(actor, -damage, caster, essential, recovery);
                    }
                    findOwner()->mCustomState.swap(next.mCustomState);
                    if (finished) mOblivionReferenceEffects->forgetFire(source);
                }
                continue;
            }
            auto next = *owner;
            const float elapsed = static_cast<float>(std::min(double(effect.mDuration), double(effect.mElapsed) + duration));
            const float time = elapsed - effect.mElapsed;
            effect.mElapsed = elapsed;
            const bool dead = player.getClass().getCreatureStats(player).isDead();
            std::optional<OblivionEnvironmentalFire> pending = effect;
            if (dead || elapsed >= effect.mDuration) pending.reset();
            writeOblivionEnvironmentalFire(next, pending);
            float damage = 0;
            if (!dead)
            {
                damage = effect.mMagnitude * time
                    * std::max(0.f, 1.f - getOblivionCombatService()->getPlayerValue(61) / 100.f)
                    * std::max(0.f, 1.f - getOblivionCombatService()->getPlayerValue(64) / 100.f);
                if (!std::isfinite(damage)) throw std::invalid_argument("nonfinite environmental fire damage");
                getOblivionCombatService()->changePlayerHealth(*mPlayer, -damage, {}, player.getClass().isEssential(player),
                    recovery, playerBase, getGodModeState());
                if (player.getClass().getCreatureStats(player).isDead())
                    std::erase_if(next.mCustomState,
                        [](const auto& entry) { return entry.first.starts_with("native.fire."); });
            }
            // All timer allocation/validation precedes the atomic Health/life
            // write. Re-find after it: lifecycle preparation may grow references.
            findOwner()->mCustomState.swap(next.mCustomState);
            if (!pending || player.getClass().getCreatureStats(player).isDead())
                mOblivionReferenceEffects->forgetFire(source);
            Log(Debug::Verbose) << "TES4 environmental fire tick: source=" << source.serialize()
                << " damage=" << (getGodModeState() ? 0.f : damage) << " elapsed=" << elapsed
                << " health=" << getOblivionCombatService()->getPlayerValue(8);
        }
    }

    void World::validateOblivionEnvironmentalFire(const ESM4::RuntimeState& state) const
    {
        for (const auto& reference : state.mReferences)
        {
            const auto effect = readOblivionEnvironmentalFire(reference);
            if (!effect) continue;
            const auto* spell = mStore.get<ESM4::Spell>().search(effect->mSpell);
            if (spell && (weakFireballEffect(*spell) || resolveTravenImmolation(mStore, *spell)))
            {
                const ESM4::SpellEffect* authored = nullptr;
                if (weakFireballEffect(*spell) && resolveOblivionTargetSpellDamage(mStore, *spell))
                    authored = weakFireballEffect(*spell);
                else if (resolveTravenImmolation(mStore, *spell))
                    authored = &spell->mEffects.front();
                if (!authored
                    || effect->mMagnitude != authored->mMagnitude || effect->mDuration != authored->mDuration
                    || effect->mTargets.size() != 1 || !effect->mTargets.contains(reference.mKey)
                    || std::ranges::none_of(state.mNativeActorValues, [&](const auto& actor) {
                        return actor.mActor == reference.mKey && actor.mBase == reference.mBase
                            && actor.mOwner == ESM4::ActorValueOwner::NonPlayer;
                    }))
                    throw std::invalid_argument("saved NPC fire effect no longer resolves");
                continue;
            }
            if (const auto fury = spell ? resolveWizardsFury(mStore, *spell) : std::nullopt)
            {
                const auto player = ESM::FormKey::dynamic("player", 1);
                if (reference.mKey != player || effect->mTargets.empty()
                    || effect->mMagnitude != fury->mFire.mMagnitude || effect->mDuration != fury->mFire.mDuration
                    || std::ranges::any_of(effect->mTargets, [&](const auto& recipient) {
                        return std::ranges::none_of(state.mNativeActorValues, [&](const auto& actor) {
                            return actor.mActor == recipient.first && actor.mOwner == ESM4::ActorValueOwner::NonPlayer;
                        });
                    }))
                    throw std::invalid_argument("saved Wizard's Fury burn no longer resolves");
                continue;
            }
            const auto base = getOblivionReferenceBaseKey(reference.mKey);
            std::optional<OblivionEnvironmentalFire> expected;
            if (spell && effect->mTargets.empty())
                expected = resolveOblivionEnvironmentalFire(mStore, *spell);
            else if (spell)
            {
                const auto fire = areaFire(*spell);
                if (fire && environmentalProjectile(mStore, *spell))
                    expected = OblivionEnvironmentalFire{spell->mFormKey, static_cast<float>(fire->mBurn.mMagnitude),
                        static_cast<float>(fire->mBurn.mDuration), 0};
                for (const auto& [key, scale] : effect->mTargets)
                    if (std::ranges::none_of(state.mNativeActorValues, [&](const auto& actor) { return actor.mActor == key; }))
                        throw std::invalid_argument("saved fire recipient has no actor values");
            }
            if (!reference.mKey.isContent() || !base || *base != reference.mBase
                || !mStore.get<ESM4::Activator>().search(*base) || !expected
                || expected->mMagnitude != effect->mMagnitude || expected->mDuration != effect->mDuration)
                throw std::invalid_argument("saved environmental fire content no longer resolves");
        }
    }

    static int projectileDamageResistance(std::uint32_t effect)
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

    namespace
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

    static std::optional<OblivionTargetDamage> resolveUtilityProjectile(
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

    namespace
    {
        constexpr std::string_view sDemoralizedPrefix = "native.demoralize.";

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

    namespace
    {
        constexpr std::string_view sCharmPrefix = "native.charm.";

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

    static std::vector<ESM4::RuntimeReferenceState> prepareCharmRecipient(const ESM4::RuntimeState& state,
        const ESM::FormKey& target, const OblivionCharm& effect, const auto& captureState)
    {
        auto references = state.mReferences;
        auto owner = std::ranges::find(references, target, &ESM4::RuntimeReferenceState::mKey);
        if (owner == references.end())
        {
            const auto live = captureState();
            const auto found = std::ranges::find(live.mReferences, target, &ESM4::RuntimeReferenceState::mKey);
            if (found == live.mReferences.end()) throw std::runtime_error("Charm recipient not captured");
            references.push_back(*found);
            owner = std::prev(references.end());
        }
        writeOblivionCharm(*owner, effect);
        std::ranges::sort(references, [](const auto& left, const auto& right) { return left.mKey < right.mKey; });
        return references;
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

    namespace
    {
        constexpr std::string_view sSummonSpell = "native.summon.spell";
        constexpr std::string_view sSummonRemaining = "native.summon.remaining";

        struct AccessionSummon
        {
            ESM::FormKey mSpell;
            double mRemaining;
        };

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

    bool World::releaseOblivionAccessionSummon(const ESM4::Spell& spell)
    {
        const auto* definition = resolveOblivionAccessionSummon(mStore, spell);
        if (!definition || !getOblivionCombatService())
            return false;
        const auto playerKey = ESM::FormKey::dynamic("player", 1);
        const auto* cast = getOblivionCombatService()->findSpellCast(playerKey);
        const auto* owner = getOblivionCombatService()->findActorValues(playerKey);
        const auto player = getPlayerPtr();
        if (!cast || cast->mSpell != spell.mFormKey || cast->mReleased || cast->mCost != 0 || !owner
            || !player.isInCell())
            return false;
        const auto now = getTimeStamp();
        const double hours = double(now.getDay()) * 24 + now.getHour();
        if (!getOblivionCombatService()->canUsePlayerPower(spell.mFormKey, hours))
            return false;
        auto candidate = *owner;
        const auto previous = std::ranges::find(candidate.mUsedPowers, spell.mFormKey, &ESM4::PowerUseState::mSpell);
        const ESM4::PowerUseState use{spell.mFormKey, hours};
        if (previous == candidate.mUsedPowers.end())
            candidate.mUsedPowers.push_back(use);
        else
            *previous = use;
        auto position = player.getRefData().getPosition();
        constexpr float summonDistance = 96.f;
        position.pos[0] += summonDistance * std::sin(position.rot[2]);
        position.pos[1] += summonDistance * std::cos(position.rot[2]);
        const auto actor = placeOblivionActorAt(player, *definition->mData->mAssociatedForm, false, position);
        auto* reference = findOblivionSavedReference(actor);
        if (!reference)
            return false;
        reference->mCustomState.emplace(sSummonSpell, spell.mFormKey.serialize());
        const auto duration = spell.mEffects.front().mDuration;
        reference->mCustomState.emplace(sSummonRemaining, double(duration));
        if (mOblivionReferenceEffects)
            mOblivionReferenceEffects->invalidate();
        getOblivionCombatService()->publishPlayerValues(
            *mPlayer, std::move(candidate), resolveOblivionPlayerDynamicBaseSettings(mStore));
        if (const auto summoned = mWorldModel.getDynamicNativePtr(actor); !summoned.isEmpty())
            playOblivionSelfCastEffect(*this, summoned, *definition);
        Log(Debug::Info) << "M16 accession summon: spell=" << spell.mFormKey.serialize()
                         << " actor=" << actor.serialize() << " duration=" << duration;
        return true;
    }

    void World::updateOblivionAccessionSummons(float duration)
    {
        if (!activeSnapshot() || !getOblivionCombatService() || duration <= 0)
            return;
        if (!mOblivionReferenceEffects)
            mOblivionReferenceEffects = std::make_unique<OblivionReferenceEffectIndex>();
        const auto summons = mOblivionReferenceEffects->summons(*activeSnapshot());
        const auto* owner = getOblivionCombatService()->findActorLife(ESM::FormKey::dynamic("player", 1));
        for (const auto& key : summons)
        {
            auto* reference = findOblivionSavedReference(key);
            const auto effect = reference ? readAccessionSummon(*reference) : std::nullopt;
            if (!effect)
            {
                mOblivionReferenceEffects->forgetSummon(key);
                continue;
            }
            const auto* life = getOblivionCombatService()->findActorLife(key);
            if (owner && owner->mPhase == ESM4::ActorLifePhase::Alive
                && (!life || life->mPhase != ESM4::ActorLifePhase::Dead) && effect->mRemaining > duration)
            {
                reference->mCustomState.find(sSummonRemaining)->second = effect->mRemaining - duration;
                continue;
            }
            reference->mCustomState.erase(reference->mCustomState.find(sSummonSpell));
            reference->mCustomState.erase(reference->mCustomState.find(sSummonRemaining));
            reference->mEnabled = false;
            mOblivionReferenceEffects->forgetSummon(key);
            if (const auto actor = mWorldModel.getDynamicNativePtr(key); !actor.isEmpty())
            {
                executeOblivionStopCombat(actor);
                disable(actor);
            }
            Log(Debug::Info) << "M16 accession summon expired: actor=" << key.serialize();
        }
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

    static const ESM4::Enchantment* resolveSingleScrollEnchantment(const ESMStore& store, const ESM4::Book& book)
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

    static unsigned charmDuration(const ESMStore& store, const ESM::FormKey& source)
    {
        if (const auto* spell = store.search<ESM4::Spell>(source); spell && spell->mEffects.size() == 1)
            return spell->mEffects.front().mDuration;
        if (const auto* book = store.search<ESM4::Book>(source))
            if (const auto* enchantment = resolveSingleScrollEnchantment(store, *book))
                return enchantment->mEffects.front().mDuration;
        return 0;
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

    static std::optional<OblivionTargetDamage> resolveStaffProjectile(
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

    namespace
    {
        std::vector<const ESM4::GameSetting*> magicSettings(const ESMStore& store)
        {
            std::vector<const ESM4::GameSetting*> result;
            std::set<ESM::FormId> seen;
            for (const auto& row : store.get<ESM4::GameSetting>())
                if (seen.insert(row.mId).second)
                    if (const auto* winner = store.get<ESM4::GameSetting>().search(row.mId);
                        winner && !(winner->mFlags & ESM4::Rec_Deleted)) result.push_back(winner);
            return result;
        }

        float projectileSetting(const std::vector<const ESM4::GameSetting*>& settings,
            std::string_view name, float fallback)
        {
            bool found = false;
            for (const auto* setting : settings)
                if (setting->mEditorId == name)
                {
                    const auto* value = std::get_if<float>(&setting->mData);
                    if (found || !value || !std::isfinite(*value) || *value <= 0)
                        throw std::invalid_argument("invalid or ambiguous native projectile setting");
                    found = true; fallback = *value;
                }
            return fallback;
        }
    }

    bool World::releaseOblivionStaffProjectile(const Ptr& actor, const ESM::FormKey& enchantment, float chargeCost)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !getOblivionCombatService() || !mPhysics
            || actor.isEmpty() || !actor.isInCell() || !actor.getCell()->getCell()->isEsm4()) return false;
        auto& inventory = actor.getClass().getInventoryStore(actor);
        const auto item = inventory.getSlot(InventoryStore::Slot_CarriedRight);
        if (item == inventory.end()) return false;
        const auto id = OblivionProfileServices::nativeItemId(mStore, item->getCellRef().getRefId());
        const auto* weapon = mStore.get<ESM4::Weapon>().search(id);
        const auto inputs = weapon ? resolveOblivionStaffCastInputs(mStore, *weapon, getScriptRuntime())
                                   : std::nullopt;
        if (!inputs || inputs->mEnchantment != enchantment || !std::isfinite(chargeCost) || chargeCost < 0
            || inputs->mAuthoredChargeCost != chargeCost || !item->getCellRef().supportsNativeItemCondition()) return false;
        const float rawCharge = item->getCellRef().getEnchantmentCharge();
        const float charge = rawCharge == -1 ? inputs->mMaximumCharge : rawCharge;
        if (!std::isfinite(charge) || charge < chargeCost) return false;
        const bool player = actor == getPlayerPtr();
        if (inputs->mDamage.mEffectCode == ESM::fourCC("SEFF") && !player)
            return false;
        const auto casterKey = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        osg::Vec3f position = actor.getRefData().getPosition().asVec3();
        position.z() += mPhysics->getRenderingHalfExtents(actor).z() * 1.5f;
        osg::Vec3f direction;
        if (player)
        {
            const auto& rotation = actor.getRefData().getPosition().rot;
            direction = (osg::Quat(rotation[0], osg::Vec3f(-1, 0, 0))
                * osg::Quat(rotation[2], osg::Vec3f(0, 0, -1))) * osg::Vec3f(0, 1, 0);
        }
        else
        {
            const auto targetKey = getOblivionCombatTarget(casterKey);
            if (!targetKey || targetKey->isNull() || !getActorPackages()) return false;
            const auto target = *targetKey == ESM::FormKey::dynamic("player", 1)
                ? getPlayerPtr() : getActorPackages()->resolveReference(*targetKey);
            if (target.isEmpty() || !target.isInCell() || !mPhysics->getActor(target)
                || target.getClass().getCreatureStats(target).isDead()) return false;
            auto aim = target.getRefData().getPosition().asVec3();
            aim.z() += mPhysics->getRenderingHalfExtents(target).z() * 1.5f;
            direction = aim - position;
        }
        if (direction.normalize() == 0) return false;
        const auto settings = magicSettings(mStore);
        // Verified original compiled defaults; the installed master has no overrides.
        const float speed = projectileSetting(settings, "fMagicProjectileBaseSpeed", 1000.f)
            * inputs->mDamage.mProjectileSpeedFactor;
        ESM4::MagicProjectileState projectile;
        projectile.mCaster = casterKey; projectile.mSource = enchantment;
        projectile.mCell = actor.getCell()->getCell()->getEsm4().mFormKey;
        projectile.mEffectCode = inputs->mDamage.mEffectCode; projectile.mMagnitude = inputs->mDamage.mMagnitude;
        for (std::size_t i = 0; i < 3; ++i) { projectile.mPosition[i] = position[i]; projectile.mVelocity[i] = direction[i] * speed; }
        projectile.mMaximumDistance = projectileSetting(settings, "fMagicProjectileMaxDistance", 10000.f);
        projectile.mModel = inputs->mDamage.mModel;
        projectile.validate();
        if (!activeSnapshot()) mRuntime->mSnapshots.mActive = std::make_unique<ESM4::RuntimeState>(captureOblivionRuntimeState());
        const auto serial = activeSnapshot()->mNextMagicProjectile;
        if (!serial || serial == std::numeric_limits<std::uint64_t>::max())
            throw std::overflow_error("native magic projectile serial exhausted");
        auto projectiles = activeSnapshot()->mNativeMagicProjectiles;
        if (!projectiles.emplace(serial, std::move(projectile)).second)
            throw std::logic_error("native magic projectile serial reused");
        auto nextCharge = item->getCellRef();
        nextCharge.setEnchantmentCharge(charge - chargeCost);
        // All allocation/validation precedes this no-throw publication. The
        // controller publishes its released flag immediately after return.
        item->getCellRef().swapNativeEnchantmentCharge(nextCharge);
        activeSnapshot()->mNativeMagicProjectiles.swap(projectiles);
        activeSnapshot()->mNextMagicProjectile = serial + 1;
        return true;
    }

    static std::optional<Ptr> touchSpellContact(const MWBase::World& world, const Ptr& caster)
    {
        const auto* physics = world.getRayCasting();
        if (!physics) return std::nullopt;
        const float reach = projectileSetting(magicSettings(world.getStore()), "fMagicDefaultTouchDistance", 256.f);
        osg::Vec3f origin = caster.getRefData().getPosition().asVec3();
        origin.z() += world.getHalfExtents(caster, true).z() * 1.7f;
        const auto& rotation = caster.getRefData().getPosition().rot;
        osg::Vec3f direction = (osg::Quat(rotation[0], osg::Vec3f(-1, 0, 0))
            * osg::Quat(rotation[2], osg::Vec3f(0, 0, -1))) * osg::Vec3f(0, 1, 0);
        if (direction.normalize() == 0) return std::nullopt;
        const auto hit = physics->castRay(origin, origin + direction * reach, {caster}, {},
            0xff, MWPhysics::CollisionType_Projectile);
        return hit.mHit ? hit.mHitObject : Ptr{};
    }

    bool releaseOblivionTouchRestoration(World& world, const ESM4::Spell& spell, float cost, float power, Ptr& recipient)
    {
        auto* combat = world.getOblivionCombatService();
        const auto* restore = resolveOblivionTouchRestoration(spell);
        if (!combat || !restore || combat->getPlayerValue(9) < cost
            || (spell.mEffects.front().mScriptEffect && (!world.getScriptRuntime()
                || !world.getScriptRuntime()->supportsStartEffect(spell.mEffects.front().mScriptEffect->mScript))))
            return false;
        const auto player = world.getPlayerPtr();
        const auto contact = touchSpellContact(world, player);
        if (!contact)
            return false;

        const auto& store = world.getStore();
        combat->changePlayerValue(world.getPlayer(), 9, ESM4::ActorValueModifier::Damage, -cost,
            resolveOblivionPlayerDynamicBaseSettings(store));
        if (contact->isEmpty() || !contact->getClass().isActor())
            return true;
        const auto key = contact->getCellRef().getFormKey();
        const auto* life = combat->findActorLife(key);
        const auto* values = combat->findActorValues(key);
        if (!life || life->mPhase != ESM4::ActorLifePhase::Alive || !values)
            return true;

        const auto value = static_cast<std::uint8_t>(restore->mActorValue);
        const float before = combat->getNonPlayerValue(*contact, value);
        const auto damageSlot = static_cast<unsigned>(ESM4::ActorValueModifier::Damage);
        const float damage = -values->mValues[value].mModifiers[damageSlot].value_or(0.f);
        const float amount = std::min(std::max(0.f, damage), restore->mMagnitude * power);
        if (amount > 0.f)
            combat->changeNonPlayerValue(*contact, value, ESM4::ActorValueModifier::Damage, amount);
        recipient = *contact;
        Log(Debug::Info) << "TES4 restorative touch: spell=" << spell.mFormKey.serialize()
                         << " target=" << key.serialize() << " actor_value=" << unsigned(value)
                         << " before=" << before << " after=" << combat->getNonPlayerValue(recipient, value);
        if (const auto* definition = ingredientEffectDefinition(store, ESM::fourCC("REHE")))
        {
            const auto model = oblivionMagicEffectModel(*definition);
            if (auto* animation = world.getAnimation(recipient); animation && !model.empty()
                && MWBase::Environment::get().getResourceSystem()->getVFS()->exists(model))
                animation->addEffect(model.value(), "touch-restoration", false, {}, {}, false, false);
        }
        return true;
    }

    bool releaseOblivionTouchMagickaDamageScroll(
        World& world, const ESM::FormKey& scroll, ESM::FormKey& hitTarget, ESM::FormKey& hitEffect)
    {
        auto* combat = world.getOblivionCombatService();
        const auto caster = ESM::FormKey::dynamic("player", 1);
        const auto* cast = combat ? combat->findSpellCast(caster) : nullptr;
        const auto& store = world.getStore();
        const auto* book = store.get<ESM4::Book>().search(scroll);
        const auto* damage = book ? resolveOblivionTouchMagickaDamageScroll(store, *book) : nullptr;
        if (!cast || cast->mSpell != scroll || cast->mReleased || cast->mCost != 0 || !damage) return false;
        const auto contact = touchSpellContact(world, world.getPlayerPtr());
        if (!contact) return false;
        if (contact->isEmpty()) return true;
        const auto key = contact->getCellRef().getFormKey();
        if (contact->getClass().isActor())
        {
            const auto* life = combat->findActorLife(key);
            if (!life || life->mPhase != ESM4::ActorLifePhase::Alive) return true;
            const float resistance = combat->getNonPlayerValue(*contact, 64);
            const float magnitude = damage->mMagnitude * std::max(0.f, 1.f - resistance / 100.f);
            if (magnitude <= 0) return true;
            combat->changeNonPlayerValue(*contact, 9, ESM4::ActorValueModifier::Damage, -magnitude);
            world.recordOblivionPlayerFactionOffense(key, ESM4::FactionFlag::PlayerAttack);
        }
        hitTarget = key;
        hitEffect = ingredientEffectDefinition(store, damage->mId)->mFormKey;
        Log(Debug::Info) << "M16 Magicka damage touch: scroll=" << scroll.serialize()
            << " target=" << hitTarget.serialize();
        return true;
    }

    bool World::releaseOblivionPlayerAbsorbFatiguePower(const ESM::FormKey& spellKey, Ptr& hitTarget)
    {
        hitTarget = {};
        if (mGameProfile != ESM::GameProfile::Oblivion || !getOblivionCombatService() || !mPhysics) return false;
        const auto* spell = mStore.get<ESM4::Spell>().search(spellKey);
        if (!spell || !supportsOblivionStarOfWest(mStore, *spell)) return false;
        const auto actor = getPlayerPtr();
        const auto time = getTimeStamp();
        const double gameHours = double(time.getDay()) * 24. + time.getHour();
        if (!getOblivionCombatService()->canUsePlayerPower(spellKey, gameHours)) return false;
        const auto contact = touchSpellContact(*this, actor);
        if (!contact) return false;
        auto target = *contact;
        if (!target.isEmpty() && !target.getClass().isActor()) target = {};
        float magnitude = spell->mEffects.front().mMagnitude;
        if (!target.isEmpty())
        {
            const auto* values = getOblivionCombatService()->findActorValues(target.getCellRef().getFormKey());
            const auto* life = getOblivionCombatService()->findActorLife(target.getCellRef().getFormKey());
            if (!values || !life || life->mPhase != ESM4::ActorLifePhase::Alive) target = {};
            else magnitude *= 1.f - std::clamp(ESM4::composeActorValue(values->mValues[64],
                values->mOwner, values->mProcess), 0.f, 100.f) / 100.f;
        }
        const auto targetKey = target.isEmpty() ? ESM::FormKey{} : target.getCellRef().getFormKey();
        const auto before = getOblivionCombatService()->getPlayerValue(10);
        const auto targetBefore = target.isEmpty() ? 0.f : getOblivionCombatService()->getNonPlayerValue(target, 10);
        hitTarget = target;
        if (!getOblivionCombatService()->releasePlayerAbsorbFatiguePower(*mPlayer, target, spellKey, gameHours, magnitude,
                resolveOblivionPlayerDynamicBaseSettings(mStore))) return false;
        Log(Debug::Info) << "M16 Star of the West released: spell=" << spellKey.serialize()
            << " target=" << targetKey.serialize() << " magnitude=" << (target.isEmpty() ? 0.f : magnitude)
            << " caster_before=" << before << " caster_after=" << getOblivionCombatService()->getPlayerValue(10)
            << " target_before=" << targetBefore << " target_after="
            << (target.isEmpty() ? 0.f : getOblivionCombatService()->getNonPlayerValue(target, 10))
            << " used_at=" << gameHours;
        return true;
    }

    bool World::releaseOblivionPlayerTouchCharm(const ESM::FormKey& spellKey, float power, bool& applied)
    {
        applied = false;
        if (mGameProfile != ESM::GameProfile::Oblivion || !getOblivionCombatService() || !mPhysics
            || !std::isfinite(power) || power < 0) return false;
        const auto caster = ESM::FormKey::dynamic("player", 1);
        const auto* cast = getOblivionCombatService()->findSpellCast(caster);
        const auto* spell = mStore.get<ESM4::Spell>().search(spellKey);
        const auto* current = getOblivionCombatService()->findActorValues(caster);
        if (!cast || cast->mSpell != spellKey || cast->mReleased || !current
            || !spell || !supportsOblivionCaptivate(mStore, *spell)) return false;
        auto values = *current;
        if (ESM4::composeActorValue(values.mValues[9], values.mOwner, values.mProcess) < cast->mCost) return false;
        values.mValues[9] = ESM4::changeActorValueModifier(values.mValues[9], values.mOwner, 9,
            ESM4::ActorValueModifier::Damage, -cast->mCost);

        const auto contact = touchSpellContact(*this, getPlayerPtr());
        if (!contact) return false;
        const auto target = contact->isEmpty() || !contact->getClass().isActor()
            ? ESM::FormKey{} : contact->getCellRef().getFormKey();
        const auto* life = getOblivionCombatService()->findActorLife(target);
        const auto* recipient = getOblivionCombatService()->findActorValues(target);
        float magnitude = 0.f;
        std::optional<std::vector<ESM4::RuntimeReferenceState>> references;
        if (life && life->mPhase == ESM4::ActorLifePhase::Alive && recipient)
        {
            const float resistance = ESM4::composeActorValue(recipient->mValues[64], recipient->mOwner, recipient->mProcess);
            magnitude = spell->mEffects.front().mMagnitude * std::min(power, 1.f) * (1.f - std::clamp(resistance, 0.f, 100.f) / 100.f);
            if (magnitude > 0)
            {
                if (!activeSnapshot())
                    mRuntime->mSnapshots.mActive = std::make_unique<ESM4::RuntimeState>(captureOblivionRuntimeState());
                references = prepareCharmRecipient(*activeSnapshot(), target,
                    {spellKey, caster, magnitude, 0}, [&] { return captureOblivionRuntimeState(); });
            }
        }
        getOblivionCombatService()->publishPlayerValues(*mPlayer, std::move(values), resolveOblivionPlayerDynamicBaseSettings(mStore));
        if (references)
        {
            activeSnapshot()->mReferences.swap(*references);
            if (mOblivionReferenceEffects) mOblivionReferenceEffects->invalidate();
            applied = true;
        }
        Log(Debug::Info) << "M16 Captivate released: target=" << target.serialize() << " magnitude=" << magnitude
            << " duration=" << (applied ? spell->mEffects.front().mDuration : 0);
        return true;
    }

    namespace
    {
        ESM4::MagicProjectileState makeSpellProjectile(const ESMStore& store, const Ptr& source,
            const ESM::FormKey& caster, const ESM::FormKey& spell, const OblivionTargetDamage& damage,
            float power, const osg::Vec3f& position, const osg::Vec3f& direction)
        {
            const auto settings = magicSettings(store);
            const float speed = projectileSetting(settings, "fMagicProjectileBaseSpeed", 1000.f)
                * damage.mProjectileSpeedFactor;
            ESM4::MagicProjectileState projectile;
            projectile.mCaster = caster;
            projectile.mSource = spell;
            projectile.mCell = source.getCell()->getCell()->getEsm4().mFormKey;
            projectile.mEffectCode = damage.mEffectCode;
            projectile.mMagnitude = damage.mMagnitude * power;
            for (std::size_t i = 0; i < 3; ++i)
            {
                projectile.mPosition[i] = position[i];
                projectile.mVelocity[i] = direction[i] * speed;
            }
            projectile.mMaximumDistance = projectileSetting(settings, "fMagicProjectileMaxDistance", 10000.f);
            projectile.mModel = damage.mModel;
            projectile.validate();
            return projectile;
        }
    }

    bool World::releaseOblivionCreatureSpell(const Ptr& actor, const ESM::FormKey& spell)
    {
        if (!getOblivionCombatService() || !mPhysics || !getActorPackages() || actor.isEmpty() || actor.getType() != ESM::REC_CREA4
            || !actor.isInCell() || !actor.getCell()->getCell()->isEsm4())
            return false;
        const auto caster = actor.getCellRef().getFormKey();
        const auto* cast = getOblivionCombatService()->findSpellCast(caster);
        const auto* current = getOblivionCombatService()->findActorValues(caster);
        if (!cast || cast->mSpell != spell || cast->mReleased || !current) return false;
        const auto inputs = resolveOblivionCreatureCombatSpell(mStore, current->mBase, spell);
        const auto targetKey = getOblivionCombatTarget(caster);
        if (!inputs || cast->mCost != inputs->mCost || !targetKey || targetKey->isNull()
            || ESM4::composeActorValue(current->mValues[9], current->mOwner, current->mProcess) < cast->mCost)
            return false;
        const auto target = *targetKey == ESM::FormKey::dynamic("player", 1)
            ? getPlayerPtr() : getActorPackages()->resolveReference(*targetKey);
        if (target.isEmpty() || !target.isInCell() || !mPhysics->getActor(target)
            || target.getClass().getCreatureStats(target).isDead())
            return false;
        auto origin = actor.getRefData().getPosition().asVec3();
        origin.z() += mPhysics->getRenderingHalfExtents(actor).z();
        auto direction = target.getRefData().getPosition().asVec3() - origin;
        direction.z() += mPhysics->getRenderingHalfExtents(target).z();
        if (direction.normalize() == 0) return false;
        auto projectile = makeSpellProjectile(mStore, actor, caster, spell, inputs->mDamage, 1.f, origin, direction);
        auto values = *current;
        values.mValues[9] = ESM4::changeActorValueModifier(values.mValues[9], values.mOwner, 9,
            ESM4::ActorValueModifier::Damage, -cast->mCost);
        if (!activeSnapshot())
            mRuntime->mSnapshots.mActive = std::make_unique<ESM4::RuntimeState>(captureOblivionRuntimeState());
        auto& state = *activeSnapshot();
        const auto serial = state.mNextMagicProjectile;
        if (!serial || serial == std::numeric_limits<std::uint64_t>::max())
            throw std::overflow_error("native magic projectile serial exhausted");
        auto [flight, inserted] = state.mNativeMagicProjectiles.emplace(serial, std::move(projectile));
        if (!inserted) throw std::logic_error("native magic projectile serial reused");
        try
        {
            getOblivionCombatService()->publishNonPlayerValues(actor, std::move(values));
        }
        catch (...)
        {
            state.mNativeMagicProjectiles.erase(flight);
            throw;
        }
        ++state.mNextMagicProjectile;
        Log(Debug::Info) << "TES4 creature projectile: caster=" << caster.serialize() << " id=" << serial
                         << " spell=" << spell.serialize();
        return true;
    }

    namespace
    {
        struct ShrineBlessing
        {
            std::vector<ESM4::RuntimeFortifyEffect> mFortify;
            std::array<float, 11> mRestoration{};
            bool mCuresDisease = false;
            bool mCuresPoison = false;
            const ESM4::EffectSetting* mPresentation = nullptr;
        };

        std::optional<ShrineBlessing> resolveShrineBlessing(const ESMStore& store, const ESM::FormKey& key)
        {
            const auto* spell = store.search<ESM4::Spell>(key);
            if (!spell || (spell->mFlags & ESM4::Rec_Deleted) || !spell->mData || spell->mData->mType != ESM4::SpellData::Spell)
                return {};

            ShrineBlessing result;
            for (const auto& effect : spell->mEffects)
            {
                if (effect.mRange != ESM4::SpellEffect::Target || effect.mArea != 0 || effect.mScriptEffect)
                    return {};
                const auto* definition = ingredientEffectDefinition(store, effect.mId);
                if (!definition || !definition->mData)
                    return {};
                const auto& data = *definition->mData;
                if (data.mSchool != 5 || data.mResistanceActorValue != -1 || data.mAssociatedForm)
                    return {};

                const auto av = effect.mActorValue;
                if ((effect.mId == ESM::fourCC("FOAT") && av < 8)
                    || (effect.mId == ESM::fourCC("FOHE") && av == 8)
                    || (effect.mId == ESM::fourCC("FOSP") && av == 9))
                {
                    const bool attribute = av < 8;
                    if (data.mFlags != (attribute ? 0x00101c72u : 0x01001c72u)
                        || data.mAssociatedData != (attribute ? 0 : av)
                        || effect.mMagnitude == 0 || effect.mDuration == 0
                        || std::ranges::any_of(result.mFortify, [av](const auto& entry) { return entry.mActorValue == av; }))
                        return {};
                    if (result.mFortify.empty())
                        result.mPresentation = definition;
                    result.mFortify.push_back({ key, static_cast<std::uint8_t>(av),
                        static_cast<float>(effect.mMagnitude), static_cast<float>(effect.mDuration) });
                }
                else if (effect.mId == ESM::fourCC("CUDI") && effect.mMagnitude == 0 && effect.mDuration == 0
                    && data.mFlags == 0x9f0 && data.mAssociatedData == 0)
                    result.mCuresDisease = true;
                else if (effect.mId == ESM::fourCC("CUPO") && effect.mMagnitude == 0
                    && effect.mDuration == 0 && data.mFlags == 0x9f0 && data.mAssociatedData == 0)
                    result.mCuresPoison = true;
                else if (effect.mDuration == 0
                    && ((effect.mId == ESM::fourCC("REAT") && av < 8
                            && data.mFlags == 0x00100870 && data.mAssociatedData == 0)
                        || (data.mFlags == 0x01000870 && data.mAssociatedData == av
                            && ((effect.mId == ESM::fourCC("REHE") && av == 8)
                                || (effect.mId == ESM::fourCC("RESP") && av == 9)
                                || (effect.mId == ESM::fourCC("REFA") && av == 10)))))
                {
                    result.mRestoration[av] += static_cast<float>(effect.mMagnitude);
                    if (!result.mPresentation)
                        result.mPresentation = definition;
                }
                else
                    return {};
            }
            if (!result.mPresentation)
                return {};
            return result;
        }
    }

    void validateOblivionFortifyEffects(const ESMStore& store, const ESM4::RuntimeState& state)
    {
        for (const auto& actor : state.mNativeActorValues)
            for (const auto& effect : actor.mFortifyEffects)
            {
                const auto* power = store.search<ESM4::Spell>(effect.mSpell);
                if (power && resolveOblivionXeddefenEmbraceScript(*power)
                    && effect.mActorValue == 8
                    && effect.mMagnitude == static_cast<float>(power->mEffects.front().mMagnitude)
                    && effect.mRemaining <= static_cast<float>(power->mEffects.front().mDuration))
                    continue;
                if (power && supportsOblivionBlessingOfTalos(store, *power)
                    && std::ranges::any_of(std::span(power->mEffects).subspan(1), [&](const auto& authored) {
                        return effect.mActorValue == authored.mActorValue
                            && effect.mMagnitude == talosAttributeMagnitude(authored)
                            && effect.mRemaining <= static_cast<float>(authored.mDuration);
                    }))
                    continue;
                if (power && supportsOblivionPilgrimsGrace(store, *power))
                {
                    if (std::ranges::any_of(power->mEffects, [&](const auto& authored) {
                            return effect.mActorValue == authored.mActorValue
                                && effect.mMagnitude == static_cast<float>(authored.mMagnitude)
                                && effect.mRemaining <= static_cast<float>(authored.mDuration);
                        })
                        && std::ranges::any_of(actor.mUsedPowers, [&](const auto& use) {
                            return use.mSpell == effect.mSpell;
                        }))
                        continue;
                    throw std::invalid_argument("Saved Pilgrim's Grace effect differs from its winning power or use");
                }
                const auto spell = resolveShrineBlessing(store, effect.mSpell);
                if (!spell || !std::ranges::any_of(spell->mFortify, [&](const auto& authored) {
                    return effect.mActorValue == authored.mActorValue && effect.mMagnitude == authored.mMagnitude
                        && effect.mRemaining <= authored.mRemaining;
                }))
                    throw std::invalid_argument("Saved TES4 Fortify effect differs from the winning spell");
            }
    }

    static std::optional<OblivionTargetDamage> restorationBolt(const ESMStore& store, const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::Spell
            || spell.mEffects.size() != 3)
            return {};
        const auto amounts = resolveInstantRestoration(store, spell.mEffects,
            ESM4::SpellEffect::Target, spell.mEffects.front().mArea);
        if (!amounts || std::ranges::any_of(*amounts, [](float value) { return value <= 0; }))
            return {};
        const auto health = std::ranges::find(spell.mEffects, ESM::fourCC("REHE"), &ESM4::SpellEffect::mId);
        return resolveUtilityProjectile(*ingredientEffectDefinition(store, health->mId), *health, 0);
    }

    bool World::castOblivionScriptedUtilitySpell(const Ptr& source, const ESM::FormKey& spellKey, const Ptr& target)
    {
        const bool targetsPlayer = target == getPlayerPtr();
        if (!getOblivionCombatService() || source.isEmpty() || target.isEmpty()
            || !source.isInCell() || !target.isInCell())
            return false;
        if (source.getType() == ESM::REC_NPC_4
            && (!source.getRefData().isEnabled() || source.getClass().getCreatureStats(source).isDead()))
            return true;
        if (targetsPlayer && source.getType() == ESM::REC_CONT4 && source.getCell() == target.getCell())
        {
            const auto* spell = mStore.search<ESM4::Spell>(spellKey);
            const auto inputs = spell ? restorationBolt(mStore, *spell) : std::nullopt;
            if (!inputs || !mPhysics) return false;
            const auto origin = source.getRefData().getPosition().asVec3();
            auto direction = target.getRefData().getPosition().asVec3() - origin;
            direction.z() += mPhysics->getRenderingHalfExtents(target).z();
            if (!direction.normalize()) return false;
            auto projectile = makeSpellProjectile(mStore, source, source.getCellRef().getFormKey(),
                spellKey, *inputs, 1.f, origin, direction);
            if (!activeSnapshot())
                mRuntime->mSnapshots.mActive = std::make_unique<ESM4::RuntimeState>(captureOblivionRuntimeState());
            auto& state = *activeSnapshot();
            const auto id = state.mNextMagicProjectile;
            if (!id || id == std::numeric_limits<std::uint64_t>::max()
                || !state.mNativeMagicProjectiles.emplace(id, std::move(projectile)).second)
                throw std::runtime_error("Invalid restoration projectile serial");
            ++state.mNextMagicProjectile;
            return true;
        }
        if (source.getType() == ESM::REC_ACTI4 && targetsPlayer
            && (source.getCell() == target.getCell()
                || (source.getCell()->isExterior() && target.getCell()->isExterior()
                    && source.getCell()->getCell()->getWorldSpace() == target.getCell()->getCell()->getWorldSpace())))
        {
            const auto blessing = resolveShrineBlessing(mStore, spellKey);
            const auto player = ESM::FormKey::dynamic("player", 1);
            const auto* values = getOblivionCombatService()->findActorValues(player);
            const auto* life = getOblivionCombatService()->findActorLife(player);
            if (!blessing || !values || !life || life->mPhase != ESM4::ActorLifePhase::Alive)
                return false;

            std::vector<ESM4::RuntimePassiveAbility> diseases;
            if (blessing->mCuresDisease && values->mPassiveAbilities)
                for (const auto& ability : *values->mPassiveAbilities)
                    if (ability.mSpellType == 1)
                        diseases.push_back(ability);
            const auto removals = resolveOblivionPlayerPassiveRemovalOrder(mStore, diseases);
            getOblivionCombatService()->applyPlayerBlessing(*mPlayer, blessing->mFortify, blessing->mRestoration, removals,
                resolveOblivionPlayerDynamicBaseSettings(mStore), getGodModeState(), {}, blessing->mCuresPoison);
            const auto& presentation = *blessing->mPresentation;
            const auto model = oblivionMagicEffectModel(presentation);
            if (mRendering && !model.empty()
                && MWBase::Environment::get().getResourceSystem()->getVFS()->exists(model))
            {
                const auto* light = presentation.mData->mLight
                    ? mStore.search<ESM4::Light>(*presentation.mData->mLight) : nullptr;
                auto position = source.getRefData().getPosition().asVec3();
                position.z() += 16.f;
                mRendering->spawnOblivionCastEffect(model, position, light);
            }
            if (presentation.mData->mCastSound)
                if (const auto* sound = mStore.search<ESM4::Sound>(*presentation.mData->mCastSound))
                    MWBase::Environment::get().getSoundManager()->playSound3D(source, ESM::RefId(sound->mId), 1.f, 1.f);
            Log(Debug::Info) << "TES4 shrine blessing: source=" << source.getCellRef().getFormKey().serialize()
                             << " spell=" << spellKey.serialize();
            return true;
        }
        if (source.getType() != ESM::REC_NPC_4 || (target.getType() != ESM::REC_NPC_4 && !targetsPlayer)
            || source.getClass().getCreatureStats(source).isDead()
            || target.getClass().getCreatureStats(target).isDead())
            return false;
        const auto* spell = mStore.search<ESM4::Spell>(spellKey);
        const auto caster = source.getCellRef().getFormKey();
        const auto* current = getOblivionCombatService()->findActorValues(caster);
        if (!current || !spell)
            return false;

        if (source != target && getScriptRuntime())
            if (const auto* effect = resolveOblivionHerdirTorture(*spell))
            {
                const bool samePlace = source.getCell() == target.getCell()
                    || (source.getCell()->isExterior() && target.getCell()->isExterior()
                        && source.getCell()->getCell()->getWorldSpace() == target.getCell()->getCell()->getWorldSpace());
                constexpr float questioningReach = 1024.f;
                const auto offset = target.getRefData().getPosition().asVec3()
                    - source.getRefData().getPosition().asVec3();
                // Resolve the authored effect directly when Herdir has a clear shot.
                if (getScriptRuntime()->supportsStartFinishEffect(effect->mScriptEffect->mScript)
                    && samePlace && offset.length2() <= questioningReach * questioningReach && getLOS(source, target)
                    && getScriptRuntime()->dispatchTimedEffect(spellKey, caster, *effect, target))
                    if (const auto* visual = ingredientEffectDefinition(mStore, *effect->mScriptEffect->mVisualEffect))
                        playOblivionSelfCastEffect(*this, source, *visual);
                return true;
            }
        if (source.getCell() != target.getCell())
            return false;

        if (source == target && !(spell->mFlags & ESM4::Rec_Deleted) && spell->mData && spell->mData->mType == ESM4::SpellData::Spell
            && spell->mEffects.size() == 1)
        {
            const auto& effect = spell->mEffects.front();
            if (effect.mId == ESM::fourCC("DSPL") && effect.mRange == ESM4::SpellEffect::Self && effect.mArea == 0 && effect.mDuration == 0
                && effect.mMagnitude != 0 && !effect.mScriptEffect)
            {
                auto values = *current;
                float removedMagnitude = 0.f;
                if (values.mPassiveAbilities)
                {
                    std::erase_if(*values.mPassiveAbilities, [&](const ESM4::RuntimePassiveAbility& ability) {
                        if (ability.mSpellType != 4 || ability.mEffects.size() != 1
                            || ability.mEffects.front().mCode != ESM::fourCC("INVI"))
                            return false;
                        const auto* activeSpell = mStore.search<ESM4::Spell>(ability.mSpell);
                        if (!activeSpell || !activeSpell->mData || activeSpell->mData->mCost > effect.mMagnitude)
                            return false;
                        removedMagnitude += ability.mEffects.front().mStoredMagnitude;
                        return true;
                    });
                }
                if (removedMagnitude > 0.f)
                {
                    values.mValues[47] = ESM4::changeActorValueModifier(
                        values.mValues[47], values.mOwner, 47, ESM4::ActorValueModifier::Maximum, -removedMagnitude);
                    getOblivionCombatService()->publishNonPlayerValues(source, std::move(values));
                }
                Log(Debug::Info) << "TES4 scripted self Dispel: spell=" << spellKey.serialize()
                                 << " actor=" << caster.serialize() << " invisibility_removed=" << removedMagnitude;
                if (getScriptRuntime())
                    if (const auto* definition = ingredientEffectDefinition(mStore, effect.mId))
                        getScriptRuntime()->dispatchObjectEvent(caster, "onmagiceffecthit", caster, definition->mFormKey);
                return true;
            }
        }

        if (source == target && source != getPlayerPtr())
        {
            if (const auto* definition = resolveTravenImmolation(mStore, *spell))
            {
                const auto& effect = spell->mEffects.front();
                const auto resistanceScale = [&](std::uint8_t value) {
                    return std::max(0.f, 1.f - getOblivionCombatService()->getNonPlayerValue(source, value) / 100.f);
                };
                const float scale = resistanceScale(61) * resistanceScale(64);
                if (scale > 0.f)
                {
                    if (!activeSnapshot())
                        mRuntime->mSnapshots.mActive = std::make_unique<ESM4::RuntimeState>(captureOblivionRuntimeState());
                    const OblivionEnvironmentalFire fire{spellKey, static_cast<float>(effect.mMagnitude),
                        static_cast<float>(effect.mDuration), 0.f, {{caster, {scale, 0.f}}}};
                    writeOblivionEnvironmentalFire(fireEffectOwner(*this, *activeSnapshot(), caster), fire);
                    if (mOblivionReferenceEffects)
                        mOblivionReferenceEffects->invalidate();
                }
                // FIDG's model is projectile art. This cast applies directly to its caster.
                if (definition->mData->mCastSound)
                    if (const auto* sound = mStore.search<ESM4::Sound>(*definition->mData->mCastSound))
                        MWBase::Environment::get().getSoundManager()->playSound3D(source, ESM::RefId(sound->mId), 1.f, 1.f);
                Log(Debug::Info) << "TES4 scripted Immolation: actor=" << caster.serialize()
                                 << " magnitude=" << effect.mMagnitude << " duration=" << effect.mDuration
                                 << " scale=" << scale;
                return true;
            }
        }

        if (!mPhysics)
            return false;
        const auto inputs = resolveOblivionScriptedUtilitySpell(mStore, *spell);
        if (!inputs || (inputs->mEffectCode == ESM::fourCC("SEFF") && (!targetsPlayer || source == target
                || !getScriptRuntime()
                || !getScriptRuntime()->supportsStartEffect(spell->mEffects.front().mScriptEffect->mScript)))
            || (inputs->mEffectCode != ESM::fourCC("SEFF") && target.getType() != ESM::REC_NPC_4)
            || (inputs->mEffectCode == ESM::fourCC("FOHE") && (!getScriptRuntime()
                || !getScriptRuntime()->supportsFinishEffect(spell->mEffects.back().mScriptEffect->mScript))))
            return false;

        auto origin = source.getRefData().getPosition().asVec3();
        origin.z() += mPhysics->getRenderingHalfExtents(source).z() * 1.5f;
        auto destination = target.getRefData().getPosition().asVec3();
        destination.z() += mPhysics->getRenderingHalfExtents(target).z();
        auto direction = destination - origin;
        if (direction.normalize() == 0)
            return false;
        auto projectile = makeSpellProjectile(mStore, source, caster, spellKey, *inputs, 1.f, origin, direction);
        if (!activeSnapshot())
            mRuntime->mSnapshots.mActive = std::make_unique<ESM4::RuntimeState>(captureOblivionRuntimeState());
        auto& state = *activeSnapshot();
        const auto id = state.mNextMagicProjectile;
        if (!id || id == std::numeric_limits<std::uint64_t>::max()
            || !state.mNativeMagicProjectiles.emplace(id, std::move(projectile)).second)
            throw std::runtime_error("Invalid native scripted spell projectile serial");
        ++state.mNextMagicProjectile;
        return true;
    }

    bool World::releaseOblivionPlayerSpellProjectile(const ESM::FormKey& spellKey, float power)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !getOblivionCombatService() || !mPhysics) return false;
        const auto actor = getPlayerPtr();
        const auto caster = ESM::FormKey::dynamic("player", 1);
        const auto* cast = getOblivionCombatService()->findSpellCast(caster);
        const auto* spell = mStore.get<ESM4::Spell>().search(spellKey);
        const auto* scroll = spell ? nullptr : mStore.get<ESM4::Book>().search(spellKey);
        auto targetPower = spell ? resolveOblivionVoiceOfEmperor(mStore, *spell) : std::nullopt;
        if (spell && !targetPower)
            targetPower = resolveOblivionDementiaBlessing(mStore, *spell);
        const auto open = spell ? resolveOblivionOpenSpell(mStore, *spell) : std::nullopt;
        const auto damage = targetPower ? targetPower : open ? open : spell ? resolveOblivionTargetSpellDamage(mStore, *spell)
            : scroll ? resolveOblivionScrollProjectile(mStore, *scroll) : std::nullopt;
        if (!cast || cast->mSpell != spellKey || cast->mReleased || !damage
            || !std::isfinite(power) || power < 0 || actor.isEmpty() || !actor.isInCell()
            || !actor.getCell()->getCell()->isEsm4()) return false;
        // Cost belongs to the pending cast, even if equipment or selection changes
        // during windup. Prepare resource and projectile owners before publication.
        const auto* current = getOblivionCombatService()->findActorValues(caster);
        if (!current) return false;
        auto values = *current;
        const auto time = getTimeStamp();
        const double gameHours = double(time.getDay()) * 24. + time.getHour();
        if (targetPower)
        {
            if (cast->mCost != 0 || !getOblivionCombatService()->canUsePlayerPower(spellKey, gameHours)) return false;
            const auto use = std::find_if(values.mUsedPowers.begin(), values.mUsedPowers.end(),
                [&](const auto& entry) { return entry.mSpell == spellKey; });
            if (use == values.mUsedPowers.end()) values.mUsedPowers.push_back({spellKey, gameHours});
            else use->mUsedAt = gameHours;
        }
        if (scroll && cast->mCost != 0) return false;
        if (!scroll && ESM4::composeActorValue(values.mValues[9], values.mOwner, values.mProcess) < cast->mCost)
            return false;
        if (!scroll)
            values.mValues[9] = ESM4::changeActorValueModifier(values.mValues[9], values.mOwner, 9,
                ESM4::ActorValueModifier::Damage, -cast->mCost);
        osg::Vec3f position = actor.getRefData().getPosition().asVec3();
        position.z() += mPhysics->getRenderingHalfExtents(actor).z() * 1.5f;
        const auto& rotation = actor.getRefData().getPosition().rot;
        osg::Vec3f direction = (osg::Quat(rotation[0], osg::Vec3f(-1, 0, 0))
            * osg::Quat(rotation[2], osg::Vec3f(0, 0, -1))) * osg::Vec3f(0, 1, 0);
        if (direction.normalize() == 0) return false;
        auto projectile = makeSpellProjectile(mStore, actor, caster, spellKey, *damage,
            scroll ? 1.f : power, position, direction);
        if (!activeSnapshot()) mRuntime->mSnapshots.mActive = std::make_unique<ESM4::RuntimeState>(captureOblivionRuntimeState());
        const auto serial = activeSnapshot()->mNextMagicProjectile;
        if (!serial || serial == std::numeric_limits<std::uint64_t>::max())
            throw std::overflow_error("native magic projectile serial exhausted");
        auto projectiles = activeSnapshot()->mNativeMagicProjectiles;
        if (!projectiles.emplace(serial, std::move(projectile)).second)
            throw std::logic_error("native magic projectile serial reused");
        getOblivionCombatService()->publishPlayerValues(*mPlayer, std::move(values), resolveOblivionPlayerDynamicBaseSettings(mStore));
        // Resource publication is transactional; the remaining ownership swaps
        // cannot throw. advanceItemCast then publishes the released flag once.
        activeSnapshot()->mNativeMagicProjectiles.swap(projectiles);
        activeSnapshot()->mNextMagicProjectile = serial + 1;
        return true;
    }

    static std::vector<Ptr> areaRecipients(const ESMStore& store, const ESM::FormKey& cellKey,
        const osg::Vec3f& position, float radius, const Ptr& directHit, const Ptr& caster)
    {
        std::vector<Ptr> actors;
        if (radius > 0)
            MWBase::Environment::get().getMechanicsManager()->getActorsInRange(position, radius, actors);
        if (!directHit.isEmpty() && directHit.getClass().isActor()
            && std::ranges::find(actors, directHit) == actors.end()) actors.push_back(directHit);
        const auto* cell = store.get<ESM4::Cell>().search(cellKey);
        std::erase_if(actors, [&](const Ptr& actor) {
            if (actor == caster || !actor.isInCell() || !actor.getRefData().isEnabled()
                || actor.getClass().getCreatureStats(actor).isDead()) return true;
            const auto& location = *actor.getCell()->getCell();
            return !location.isEsm4() || (location.getEsm4().mFormKey != cellKey
                && !(cell && cell->isExterior() && location.isExterior() && location.getEsm4().mParentKey == cell->mParentKey));
        });
        return actors;
    }

    void World::updateOblivionMagicProjectiles(float duration)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !activeSnapshot() || !getOblivionCombatService()
            || !mPhysics || !mWorldScene || !mProjectileManager) return;
        if (!std::isfinite(duration) || duration < 0) throw std::invalid_argument("invalid native magic frame");
        if (duration > 0)
        {
            if (!mOblivionReferenceEffects)
                mOblivionReferenceEffects = std::make_unique<OblivionReferenceEffectIndex>();
            const auto recipients = mOblivionReferenceEffects->charm(*activeSnapshot());
            for (const auto& key : recipients)
            {
                auto* reference = findOblivionSavedReference(key);
                bool active = false;
                if (reference)
                {
                    const auto* life = getOblivionCombatService()->findActorLife(key);
                    for (auto effect : readOblivionCharms(*reference))
                    {
                        const auto prefix = std::string(sCharmPrefix) + effect.mSource.serialize();
                        effect.mElapsed += duration;
                        if (effect.mElapsed >= charmDuration(mStore, effect.mSource)
                            || (life && life->mPhase != ESM4::ActorLifePhase::Alive))
                        {
                            reference->mCustomState.erase(prefix + ".elapsed");
                            reference->mCustomState.erase(prefix + ".magnitude");
                            Log(Debug::Info) << "M16 Charm expired: target=" << key.serialize();
                            continue;
                        }
                        reference->mCustomState.at(prefix + ".elapsed") = double(effect.mElapsed);
                        active = true;
                    }
                }
                if (!active) mOblivionReferenceEffects->forgetCharm(key);
            }
            const auto demoralized = mOblivionReferenceEffects->demoralized(*activeSnapshot());
            for (const auto& key : demoralized)
            {
                auto* reference = findOblivionSavedReference(key);
                const auto* life = getOblivionCombatService()->findActorLife(key);
                if (reference)
                {
                    auto& values = reference->mCustomState;
                    auto it = values.lower_bound(sDemoralizedPrefix);
                    while (it != values.end() && it->first.starts_with(sDemoralizedPrefix))
                    {
                        auto& remaining = std::get<double>(it->second);
                        remaining -= duration;
                        if (remaining <= 0 || (life && life->mPhase != ESM4::ActorLifePhase::Alive))
                            it = values.erase(it);
                        else
                            ++it;
                    }
                }
                if (!reference || !hasDemoralize(*reference))
                    mOblivionReferenceEffects->forgetDemoralized(key);
            }
        }
        auto& projectiles = activeSnapshot()->mNativeMagicProjectiles;
        if (projectiles.empty() || duration == 0)
        {
            mProjectileManager->syncOblivionMagicProjectiles(projectiles);
            return;
        }
        const auto player = getPlayerPtr();
        const auto settings = magicSettings(mStore);
        const auto actorKey = [&](const Ptr& actor) {
            return actor == player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        };
        const auto actorValue = [&](const Ptr& actor, std::uint8_t value) {
            return actor == player ? getOblivionCombatService()->getPlayerValue(value)
                                   : getOblivionCombatService()->getNonPlayerValue(actor, value);
        };
        const auto reflects = [&](const Ptr& recipient, const Ptr& caster, const ESM::FormKey& source) {
            if (caster.isEmpty() || caster == recipient || !caster.getClass().isActor()
                || caster.getClass().getCreatureStats(caster).isDead())
                return false;
            const float chance = actorValue(recipient, 53);
            if (chance <= 0)
                return false;
            const auto* spell = mStore.get<ESM4::Spell>().search(source);
            if (spell && spell->mData && (spell->mData->mFlags & sDisallowAbsorbReflect))
                return false;
            if (static_cast<float>(getOblivionCombatService()->drawNativeRandom() % 100) >= chance)
                return false;
            Log(Debug::Info) << "TES4 reflected spell: spell=" << source.serialize()
                << " reflector=" << actorKey(recipient).serialize() << " caster=" << actorKey(caster).serialize();
            return true;
        };
        const auto absorbs = [&](const Ptr& recipient, const ESM::FormKey& source) {
            const float chance = actorValue(recipient, 52);
            if (chance <= 0)
                return false;
            float magicka = 0.f;
            if (const auto* spell = mStore.get<ESM4::Spell>().search(source); spell && spell->mData)
            {
                if (spell->mData->mFlags & sDisallowAbsorbReflect)
                    return false;
                magicka = static_cast<float>(spell->mData->mCost);
            }
            else
            {
                const auto* enchantment = mStore.get<ESM4::Enchantment>().search(source);
                if (const auto* scroll = mStore.get<ESM4::Book>().search(source))
                    enchantment = mStore.get<ESM4::Enchantment>().search(scroll->mEnchantment);
                if (!enchantment || !enchantment->mData)
                    return false;
                magicka = static_cast<float>(enchantment->mData->mCost);
            }
            if (static_cast<float>(getOblivionCombatService()->drawNativeRandom() % 100) >= chance)
                return false;
            if (magicka > 0.f)
            {
                if (recipient == player)
                    getOblivionCombatService()->changePlayerValue(*mPlayer, 9, ESM4::ActorValueModifier::Damage, magicka,
                        resolveOblivionPlayerDynamicBaseSettings(mStore));
                else
                    getOblivionCombatService()->changeNonPlayerValue(recipient, 9, ESM4::ActorValueModifier::Damage, magicka);
            }
            Log(Debug::Info) << "TES4 absorbed spell: spell=" << source.serialize()
                << " recipient=" << actorKey(recipient).serialize() << " magicka=" << magicka;
            return true;
        };
        const auto applyProjectileDamage = [&](const ESM4::MagicProjectileState& projectile, const Ptr& recipient,
                                              const Ptr& attacker, const ESM::FormKey& damageSource) {
            const auto resistance = projectileDamageResistance(projectile.mEffectCode);
            if (resistance < 0)
                throw std::logic_error("native projectile has no damage resistance rule");
            const float elementScale = resistance == 64 ? 1.f
                : std::max(0.f, 1.f - actorValue(recipient, static_cast<std::uint8_t>(resistance)) / 100.f);
            const float damage = projectile.mMagnitude * elementScale
                * std::max(0.f, 1.f - actorValue(recipient, 64) / 100.f);
            const bool recipientIsPlayer = recipient == player;
            const auto role = recipientIsPlayer ? ESM4::PlayerDamageRole::Victim
                : attacker == player ? ESM4::PlayerDamageRole::Attacker : ESM4::PlayerDamageRole::Unaffected;
            const float adjusted = ESM4::difficultyDamage(damage,
                MWMechanics::oblivionNormalizedDifficulty(Settings::game().mDifficulty),
                ESM4::buildDifficultyDamageMultiplier(settings), role);
            auto adoption = getOblivionCombatService()->guardLifeAdoption(recipient, recipientIsPlayer ? mPlayer.get() : nullptr);
            adoptOblivionActorLife(recipient);
            const auto recovery = resolveOblivionEssentialRecoverySettings(mStore);
            const bool essential = recipient.getClass().isEssential(recipient);
            if (recipientIsPlayer)
                getOblivionCombatService()->changePlayerHealth(*mPlayer, -adjusted, damageSource, essential, recovery,
                    resolveOblivionPlayerDynamicBaseSettings(mStore), getGodModeState());
            else
                getOblivionCombatService()->changeNonPlayerHealth(recipient, -adjusted, damageSource, essential, recovery);
            adoption.commit();
            return adjusted;
        };
        std::size_t destructionUses = 0;
        std::size_t alterationUses = 0;
        struct ObjectEffectHit
        {
            ESM::FormKey mTarget;
            ESM::FormKey mCaster;
            ESM::FormKey mEffect;
        };
        std::vector<ObjectEffectHit> objectEffectHits;
        for (auto it = projectiles.begin(); it != projectiles.end();)
        {
            auto& projectile = it->second;
            const bool active = std::any_of(mWorldScene->getActiveCells().begin(), mWorldScene->getActiveCells().end(),
                [&](const auto* cell) { return cell->getCell()->isEsm4()
                    && cell->getCell()->getEsm4().mFormKey == projectile.mCell; });
            if (!active) { it = projectiles.erase(it); continue; }
            const osg::Vec3f from(projectile.mPosition[0], projectile.mPosition[1], projectile.mPosition[2]);
            const auto caster = projectile.mCaster == ESM::FormKey::dynamic("player", 1) ? player
                : getActorPackages() ? getActorPackages()->resolveReference(projectile.mCaster) : Ptr();
            const bool execution = !projectile.mTarget.isNull();
            const bool scripted = projectile.mEffectCode == ESM::fourCC("SEFF");
            const bool staffScript = scripted && projectile.mCaster == ESM::FormKey::dynamic("player", 1);
            if ((scripted && !staffScript) || execution)
            {
                // These scripted scenes name their recipient explicitly. Keep
                // the visual flight aimed at that actor as the scene runs.
                const auto recipient = execution && getActorPackages() ? getActorPackages()->resolveReference(projectile.mTarget) : player;
                if (recipient.isEmpty() || !recipient.isInCell() || !recipient.getCell()->getCell()->isEsm4()
                    || recipient.getCell()->getCell()->getEsm4().mFormKey != projectile.mCell
                    || !recipient.getRefData().isEnabled() || recipient.getClass().getCreatureStats(recipient).isDead())
                {
                    it = projectiles.erase(it);
                    continue;
                }
                auto direction = recipient.getRefData().getPosition().asVec3() - from;
                direction.z() += mPhysics->getRenderingHalfExtents(recipient).z();
                const float distance = direction.normalize();
                const osg::Vec3f velocity(
                    projectile.mVelocity[0], projectile.mVelocity[1], projectile.mVelocity[2]);
                const float speed = velocity.length();
                const float remaining = projectile.mMaximumDistance - projectile.mDistance;
                if (distance <= std::min(speed * duration, remaining))
                {
                    const auto serial = it->first;
                    if (execution)
                    {
                        const auto target = projectile.mTarget;
                        const auto source = projectile.mSource;
                        const float damage = applyProjectileDamage(projectile, recipient, caster, projectile.mCaster);
                        it = projectiles.erase(it);
                        if (!recipient.getClass().getCreatureStats(recipient).isDead())
                            if (auto* state = findOblivionSavedReference(target))
                                state->mCustomState["obscript.hit." + source.serialize()] = true;
                        Log(Debug::Info) << "TES4 execution shock impact: id=" << serial
                                         << " target=" << target.serialize() << " damage=" << damage;
                        continue;
                    }
                    const auto spellKey = projectile.mSource;
                    it = projectiles.erase(it);
                    const auto* spell = mStore.search<ESM4::Spell>(spellKey);
                    const bool applied = getScriptRuntime() && spell
                        && resolveOblivionScriptedUtilitySpell(mStore, *spell).has_value();
                    if (applied)
                        getScriptRuntime()->dispatchEffect(
                            spell->mEffects.front().mScriptEffect->mScript, "scripteffectstart", player, caster);
                    Log(Debug::Info) << "TES4 scripted spell impact: id=" << serial
                                     << " spell=" << spellKey.serialize() << " applied=" << applied;
                }
                else if (speed * duration >= remaining)
                    it = projectiles.erase(it);
                else
                {
                    projectile.mVelocity = {direction.x() * speed, direction.y() * speed, direction.z() * speed};
                    projectile = ESM4::advanceMagicProjectile(projectile, duration);
                    ++it;
                }
                continue;
            }

            auto next = ESM4::advanceMagicProjectile(projectile, duration);
            const osg::Vec3f to(next.mPosition[0], next.mPosition[1], next.mPosition[2]);
            const auto hit = mPhysics->castRay(from, to, caster.isEmpty() ? std::vector<ConstPtr>{} : std::vector<ConstPtr>{caster},
                {}, 0xff, MWPhysics::CollisionType_Projectile);
            if (projectile.mEffectCode == ESM::fourCC("REHE") && hit.mHit)
            {
                const auto* spell = mStore.search<ESM4::Spell>(projectile.mSource);
                it = projectiles.erase(it);
                if (spell && hit.mHitObject == player && !player.getClass().getCreatureStats(player).isDead())
                    if (const auto amounts = resolveInstantRestoration(mStore, spell->mEffects,
                            ESM4::SpellEffect::Target, spell->mEffects.front().mArea))
                        getOblivionCombatService()->restorePotionResources(player, mPlayer.get(), *amounts,
                            resolveOblivionPlayerDynamicBaseSettings(mStore));
                continue;
            }
            if (staffScript && hit.mHit)
            {
                const auto serial = it->first;
                const auto cell = projectile.mCell;
                const auto* enchantment = mStore.get<ESM4::Enchantment>().search(projectile.mSource);
                const auto* effect = enchantment ? resolveOblivionVoiceOfSheogorath(*enchantment) : nullptr;
                it = projectiles.erase(it);
                if (effect && getScriptRuntime() && caster == player)
                    for (const auto& recipient : areaRecipients(mStore, cell, hit.mHitPos,
                             feetToGameUnits(static_cast<float>(effect->mArea)), hit.mHitObject, caster))
                        if (recipient != player && getScriptRuntime()->dispatchVoiceOfSheogorath(
                            enchantment->mFormKey, *effect, recipient))
                            Log(Debug::Info) << "TES4 Voice of Sheogorath impact: id=" << serial
                                             << " target=" << actorKey(recipient).serialize();
                continue;
            }
            if (projectile.mEffectCode == ESM::fourCC("FOHE") && hit.mHit)
            {
                const auto serial = it->first;
                const auto flight = projectile;
                it = projectiles.erase(it);
                const auto* spell = mStore.search<ESM4::Spell>(flight.mSource);
                const auto* script = spell ? resolveOblivionXeddefenEmbraceScript(*spell) : nullptr;
                if (!script)
                    continue;
                const auto& fortify = spell->mEffects.front();
                const ESM4::RuntimeFortifyEffect effect{
                    flight.mSource, 8, flight.mMagnitude, static_cast<float>(fortify.mDuration)};
                for (const auto& recipient : areaRecipients(mStore, flight.mCell, hit.mHitPos,
                         feetToGameUnits(static_cast<float>(fortify.mArea)), hit.mHitObject, caster))
                {
                    const auto key = actorKey(recipient);
                    const auto* life = getOblivionCombatService()->findActorLife(key);
                    if (!life || life->mPhase != ESM4::ActorLifePhase::Alive)
                        continue;
                    if (recipient == player)
                        getOblivionCombatService()->applyPlayerBlessing(*mPlayer, std::span(&effect, 1), {}, {},
                            resolveOblivionPlayerDynamicBaseSettings(mStore), getGodModeState());
                    else
                        getOblivionCombatService()->applyNonPlayerFortify(recipient, effect);
                    if (getScriptRuntime())
                        getScriptRuntime()->dispatchTimedEffect(flight.mSource, flight.mCaster, *script, recipient);
                    Log(Debug::Info) << "TES4 Jyggalag's Embrace impact: id=" << serial
                                     << " target=" << key.serialize() << " health=" << effect.mMagnitude;
                }
                continue;
            }
            const ESM4::SpellEffect* instantArea = nullptr;
            const bool environmental = !caster.isEmpty() && caster.getType() == ESM::REC_ACTI4;
            if (environmental)
            {
                if (const auto* spell = mStore.get<ESM4::Spell>().search(projectile.mSource))
                    instantArea = instantEnvironmentalArea(*spell);
            }
            else if (const auto* enchantment = mStore.get<ESM4::Enchantment>().search(projectile.mSource);
                enchantment && enchantment->mEffects.size() == 1 && enchantment->mEffects.front().mArea
                && projectileDamageResistance(projectile.mEffectCode) >= 0)
                instantArea = &enchantment->mEffects.front();

            // An activator can aim at a marker without a collision shape.
            // In that case the authored endpoint is the center of the area.
            if (instantArea && (hit.mHit || (environmental && next.mDistance >= next.mMaximumDistance)))
            {
                const auto serial = it->first;
                const auto recipients = areaRecipients(mStore, projectile.mCell, hit.mHit ? hit.mHitPos : to,
                    feetToGameUnits(static_cast<float>(instantArea->mArea)), hit.mHitObject, caster);
                const auto flight = projectile;
                it = projectiles.erase(it);
                for (const auto& recipient : recipients)
                {
                    const bool reflected = reflects(recipient, caster, flight.mSource);
                    if (!reflected && absorbs(recipient, flight.mSource))
                        continue;
                    const auto& affected = reflected ? caster : recipient;
                    const auto& attacker = reflected ? recipient : caster;
                    const auto damageSource = reflected ? actorKey(recipient) : flight.mCaster;
                    const float damage = applyProjectileDamage(flight, affected, attacker, damageSource);
                    if (damage > 0 && attacker == player && affected != player
                        && !affected.getClass().getCreatureStats(affected).isDead())
                        recordOblivionPlayerFactionOffense(affected.getCellRef().getFormKey(), ESM4::FactionFlag::PlayerAttack);
                    Log(Debug::Info) << (environmental ? "TES4 environmental area impact: id=" : "TES4 area staff impact: id=")
                        << serial << " target=" << actorKey(affected).serialize() << " damage=" << damage;
                }
                continue;
            }
            if (hit.mHit)
            {
                if (projectile.mEffectCode == ESM::fourCC("DEMO"))
                {
                    const auto flight = projectile;
                    it = projectiles.erase(it);
                    const auto* spell = mStore.search<ESM4::Spell>(flight.mSource);
                    if (caster != player || !spell || !resolveOblivionDementiaBlessing(mStore, *spell))
                        continue;
                    for (const auto& recipient : areaRecipients(mStore, flight.mCell, hit.mHitPos,
                             feetToGameUnits(spell->mEffects.front().mArea), hit.mHitObject, caster))
                    {
                        if (recipient.getType() != ESM::REC_NPC_4
                            && (recipient.getType() != ESM::REC_CREA4
                                || recipient.get<ESM4::Creature>()->mBase->mData.creatureType == static_cast<std::uint8_t>(MWWorld::OblivionRole::CreatureType::Undead)))
                            continue;
                        const auto key = recipient.getCellRef().getFormKey();
                        if (!getOblivionCombatService()->findActorValues(key)
                            || reflects(recipient, caster, flight.mSource) || absorbs(recipient, flight.mSource))
                            continue;
                        const float effectiveness = ESM4::nativeEffectResistanceMultiplier(
                            getOblivionCombatService()->getNonPlayerValue(recipient, 64), 0);
                        // Authored magnitude 50 reaches level 12 at full effectiveness.
                        const float levelLimit = flight.mMagnitude * effectiveness * 0.25f;
                        if (recipient.getClass().getCreatureStats(recipient).getLevel() > levelLimit)
                            continue;
                        auto* saved = findOblivionSavedReference(key);
                        if (!saved)
                        {
                            const auto live = captureOblivionRuntimeState();
                            const auto owner = std::ranges::find(live.mReferences, key, &ESM4::RuntimeReferenceState::mKey);
                            if (owner == live.mReferences.end())
                                continue;
                            activeSnapshot()->mReferences.push_back(*owner);
                            saved = &activeSnapshot()->mReferences.back();
                        }
                        saved->mCustomState.insert_or_assign(
                            std::string(sDemoralizedPrefix) + flight.mSource.serialize(),
                            double(spell->mEffects.front().mDuration));
                        mOblivionReferenceEffects->invalidate();
                        Log(Debug::Info) << "M16 Blessing of Dementia applied: target=" << key.serialize();
                    }
                    continue;
                }
                const auto serial = it->first;
                if (getScriptRuntime() && !hit.mHitObject.isEmpty() && !hit.mHitObject.getClass().isActor())
                {
                    const auto target = hit.mHitObject.getCellRef().getFormKey();
                    if (!target.isNull())
                        if (const auto* effect = ingredientEffectDefinition(mStore, projectile.mEffectCode))
                            objectEffectHits.push_back({target, projectile.mCaster, effect->mFormKey});
                }
                if (projectile.mEffectCode == ESM::fourCC("CHML") || projectile.mEffectCode == ESM::fourCC("DSPL"))
                {
                    const auto cast = projectile;
                    it = projectiles.erase(it);
                    const auto* spell = mStore.search<ESM4::Spell>(cast.mSource);
                    if (!spell || !resolveOblivionScriptedUtilitySpell(mStore, *spell))
                        continue;
                    const auto& effect = spell->mEffects.front();
                    const auto* definition = ingredientEffectDefinition(mStore, cast.mEffectCode);
                    const bool dispel = cast.mEffectCode == ESM::fourCC("DSPL");
                    for (const auto& target : areaRecipients(mStore, cast.mCell, hit.mHitPos,
                             feetToGameUnits(static_cast<float>(effect.mArea)), hit.mHitObject, caster))
                    {
                        if (target.getType() != ESM::REC_NPC_4)
                            continue;
                        const auto key = target.getCellRef().getFormKey();
                        const auto* current = getOblivionCombatService()->findActorValues(key);
                        if (!current)
                            continue;
                        auto values = *current;
                        auto& chameleon = values.mSpellChameleon;
                        float delta = 0;
                        if (dispel)
                        {
                            const float strength = cast.mMagnitude * ESM4::nativeEffectResistanceMultiplier(
                                getOblivionCombatService()->getNonPlayerValue(target, 64), 0);
                            std::erase_if(chameleon, [&](const auto& applied) {
                                const auto* active = mStore.search<ESM4::Spell>(applied.mSpell);
                                if (!active || !active->mData || strength <= 0 || active->mData->mCost > strength)
                                    return false;
                                delta -= applied.mMagnitude;
                                return true;
                            });
                        }
                        else
                        {
                            const auto existing = std::ranges::find(
                                chameleon, cast.mSource, &ESM4::RuntimeTimedSpellMagnitude::mSpell);
                            delta = cast.mMagnitude;
                            const ESM4::RuntimeTimedSpellMagnitude applied{
                                cast.mSource, cast.mMagnitude, static_cast<float>(effect.mDuration)};
                            if (existing == chameleon.end())
                                chameleon.push_back(applied);
                            else
                            {
                                delta -= existing->mMagnitude;
                                *existing = applied;
                            }
                        }
                        if (delta)
                            values.mValues[46] = ESM4::changeActorValueModifier(
                                values.mValues[46], values.mOwner, 46, ESM4::ActorValueModifier::Maximum, delta);
                        getOblivionCombatService()->publishNonPlayerValues(target, std::move(values));
                        Log(Debug::Info) << "TES4 scripted utility impact: spell=" << cast.mSource.serialize()
                                         << " target=" << key.serialize() << " chameleon_delta=" << delta;
                        if (getScriptRuntime() && definition)
                            getScriptRuntime()->dispatchObjectEvent(
                                key, "onmagiceffecthit", cast.mCaster, definition->mFormKey);
                    }
                    continue;
                }
                float appliedDamage = 0;
                bool trainDestruction = false;
                std::optional<std::pair<ESM::FormKey, float>> appliedCharm;
                auto target = hit.mHitObject;
                const auto* spell = projectile.mEffectCode == ESM::fourCC("FIDG")
                    ? mStore.get<ESM4::Spell>().search(projectile.mSource) : nullptr;
                const auto fire = spell ? areaFire(*spell) : std::nullopt;
                const auto* fireball = spell && caster == player ? weakFireballEffect(*spell) : nullptr;
                const auto* furySpell = caster == player
                    ? mStore.get<ESM4::Spell>().search(projectile.mSource) : nullptr;
                const auto fury = furySpell ? resolveWizardsFury(mStore, *furySpell) : std::nullopt;
                if (projectile.mEffectCode == ESM::fourCC("OPEN"))
                {
                    if (!target.isEmpty() && (target.getType() == ESM::REC_DOOR4 || target.getType() == ESM::REC_CONT4)
                        && target.getCellRef().isLocked())
                    {
                        const int level = target.getCellRef().getLockLevel();
                        const bool opened = level >= 0 && level <= 100 && static_cast<float>(level) <= projectile.mMagnitude;
                        if (opened)
                        {
                            const auto key = target.getCellRef().getFormKey();
                            if (auto* saved = findOblivionSavedReference(key))
                            {
                                saved->mCustomState["locked"] = false;
                                saved->mLockLevel = -level;
                            }
                            target.getCellRef().unlock();
                        }
                        ++alterationUses;
                        Log(Debug::Info) << "TES4 Open spell impact: target=" << target.getCellRef().getFormKey().serialize()
                            << " level=" << level << " magnitude=" << projectile.mMagnitude << " opened=" << opened;
                    }
                }
                else if (fury)
                {
                    const auto flight = projectile;
                    if (target.isEmpty() || !target.getClass().isActor()
                        || target.getClass().getCreatureStats(target).isDead())
                    {
                        it = projectiles.erase(it);
                        continue;
                    }
                    const auto value = [&](std::uint8_t index) {
                        return getOblivionCombatService()->getNonPlayerValue(target, index);
                    };
                    if (value(52) != 0 || value(53) != 0)
                    {
                        it = projectiles.erase(it);
                        throw std::runtime_error("native projectile absorption and reflection are not implemented");
                    }
                    const float scale = ESM4::difficultyDamage(
                        flight.mMagnitude / fury->mShock.mMagnitude * std::max(0.f, 1.f - value(64) / 100.f),
                        MWMechanics::oblivionNormalizedDifficulty(Settings::game().mDifficulty),
                        ESM4::buildDifficultyDamageMultiplier(settings), ESM4::PlayerDamageRole::Attacker);
                    const auto resistanceScale = [&](std::uint8_t index) {
                        return scale * std::max(0.f, 1.f - value(index) / 100.f);
                    };
                    const float frost = fury->mFrost.mMagnitude * resistanceScale(fury->mFrost.mResistanceActorValue);
                    const float shock = fury->mShock.mMagnitude * resistanceScale(fury->mShock.mResistanceActorValue);
                    const float fireScale = resistanceScale(61);
                    const auto key = target.getCellRef().getFormKey();
                    auto adoption = getOblivionCombatService()->guardLifeAdoption(target);
                    adoptOblivionActorLife(target);
                    std::optional<ESM4::RuntimeReferenceState> owner;
                    if (fireScale > 0)
                    {
                        owner = fireEffectOwner(*this, *activeSnapshot(), flight.mCaster);
                        OblivionEnvironmentalFire burn{flight.mSource, static_cast<float>(fury->mFire.mMagnitude),
                            static_cast<float>(fury->mFire.mDuration), 0};
                        if (auto pending = readOblivionEnvironmentalFire(*owner); pending && pending->mSpell == burn.mSpell)
                            burn.mTargets = std::move(pending->mTargets);
                        burn.mTargets.insert_or_assign(key, OblivionEnvironmentalFire::Target{fireScale});
                        writeOblivionEnvironmentalFire(*owner, burn);
                    }
                    const auto recovery = resolveOblivionEssentialRecoverySettings(mStore);
                    if (frost + shock > 0)
                        getOblivionCombatService()->changeNonPlayerHealth(target, -(frost + shock), flight.mCaster,
                            target.getClass().isEssential(target), recovery);
                    adoption.commit();
                    it = projectiles.erase(it);
                    if (owner && !target.getClass().getCreatureStats(target).isDead())
                    {
                        findOblivionSavedReference(flight.mCaster)->mCustomState.swap(owner->mCustomState);
                        if (mOblivionReferenceEffects) mOblivionReferenceEffects->invalidate();
                    }
                    if (frost + shock > 0 || fireScale > 0)
                    {
                        if (caster == player && !target.getClass().getCreatureStats(target).isDead())
                            recordOblivionPlayerFactionOffense(key, ESM4::FactionFlag::PlayerAttack);
                        ++destructionUses;
                    }
                    Log(Debug::Info) << "TES4 Wizard's Fury impact: target=" << key.serialize()
                        << " frost=" << frost << " shock=" << shock
                        << " fire_per_second=" << fury->mFire.mMagnitude * fireScale
                        << " fire_duration=" << fury->mFire.mDuration;
                    continue;
                }
                else if (fireball)
                {
                    const auto flight = projectile;
                    const auto recipients = areaRecipients(mStore, flight.mCell, hit.mHitPos,
                        feetToGameUnits(static_cast<float>(fireball->mArea)), target, caster);
                    it = projectiles.erase(it);
                    const auto hasUnsupportedProtection = [&](const Ptr& recipient) {
                        return getOblivionCombatService()->getNonPlayerValue(recipient, 52) != 0
                            || getOblivionCombatService()->getNonPlayerValue(recipient, 53) != 0;
                    };
                    if (std::ranges::any_of(recipients, hasUnsupportedProtection))
                        throw std::runtime_error("native projectile absorption and reflection are not implemented");
                    bool applied = false;
                    for (const auto& recipient : recipients)
                    {
                        const auto key = recipient.getCellRef().getFormKey();
                        const float scale = ESM4::difficultyDamage(
                            std::max(0.f, 1.f - getOblivionCombatService()->getNonPlayerValue(recipient, 61) / 100.f)
                                * std::max(0.f, 1.f - getOblivionCombatService()->getNonPlayerValue(recipient, 64) / 100.f)
                                * flight.mMagnitude / static_cast<float>(fireball->mMagnitude),
                            MWMechanics::oblivionNormalizedDifficulty(Settings::game().mDifficulty),
                            ESM4::buildDifficultyDamageMultiplier(settings), ESM4::PlayerDamageRole::Attacker);
                        if (scale <= 0) continue;
                        OblivionEnvironmentalFire burn{flight.mSource, static_cast<float>(fireball->mMagnitude),
                            static_cast<float>(fireball->mDuration), 0.f, {{key, {scale}}}};
                        auto adoption = getOblivionCombatService()->guardLifeAdoption(recipient);
                        adoptOblivionActorLife(recipient);
                        writeOblivionEnvironmentalFire(fireEffectOwner(*this, *activeSnapshot(), key), burn);
                        adoption.commit();
                        if (caster == player)
                            recordOblivionPlayerFactionOffense(key, ESM4::FactionFlag::PlayerAttack);
                        if (mOblivionReferenceEffects) mOblivionReferenceEffects->invalidate();
                        applied = true;
                        Log(Debug::Info) << "TES4 Weak Fireball impact: target=" << key.serialize()
                            << " damage_per_second=" << burn.mMagnitude * scale << " duration=" << burn.mDuration;
                    }
                    if (applied)
                        ++destructionUses;
                    continue;
                }
                else if (fire)
                {
                    const auto flight = projectile;
                    const auto recipients = areaRecipients(mStore, flight.mCell, hit.mHitPos,
                        feetToGameUnits(static_cast<float>(fire->mImpact.mArea)), target, caster);
                    const auto playerSettings = resolveOblivionPlayerDynamicBaseSettings(mStore);
                    OblivionEnvironmentalFire burn{spell->mFormKey, static_cast<float>(fire->mBurn.mMagnitude),
                        static_cast<float>(fire->mBurn.mDuration), 0};
                    // Consume contact once. Each recipient publishes its own instant wound and remaining burn.
                    it = projectiles.erase(it);
                    for (const auto& recipient : recipients)
                    {
                        const bool isPlayer = recipient == player;
                        if (isPlayer && getGodModeState()) continue;
                        const float resistance = isPlayer ? getOblivionCombatService()->getPlayerValue(64)
                            : getOblivionCombatService()->getNonPlayerValue(recipient, 64);
                        const auto key = isPlayer ? ESM::FormKey::dynamic("player", 1) : recipient.getCellRef().getFormKey();
                        const float resistFire = isPlayer ? getOblivionCombatService()->getPlayerValue(61)
                            : getOblivionCombatService()->getNonPlayerValue(recipient, 61);
                        const float scale = ESM4::difficultyDamage(std::max(0.f, 1.f - resistance / 100.f)
                                * std::max(0.f, 1.f - resistFire / 100.f),
                            MWMechanics::oblivionNormalizedDifficulty(Settings::game().mDifficulty),
                            ESM4::buildDifficultyDamageMultiplier(settings),
                            isPlayer ? ESM4::PlayerDamageRole::Victim : ESM4::PlayerDamageRole::Unaffected);
                        if (scale <= 0 || burn.mTargets.contains(key)) continue;
                        auto adoption = getOblivionCombatService()->guardLifeAdoption(recipient, isPlayer ? mPlayer.get() : nullptr);
                        adoptOblivionActorLife(recipient);
                        burn.mTargets.emplace(key, OblivionEnvironmentalFire::Target{scale});
                        auto saved = fireEffectOwner(*this, *activeSnapshot(), flight.mCaster);
                        writeOblivionEnvironmentalFire(saved, burn);
                        const float damage = flight.mMagnitude * scale;
                        const auto recovery = resolveOblivionEssentialRecoverySettings(mStore);
                        const bool essential = recipient.getClass().isEssential(recipient);
                        if (isPlayer)
                            getOblivionCombatService()->changePlayerHealth(*mPlayer, -damage, flight.mCaster,
                                essential, recovery, playerSettings, getGodModeState());
                        else
                            getOblivionCombatService()->changeNonPlayerHealth(recipient, -damage, flight.mCaster, essential, recovery);
                        adoption.commit();
                        findOblivionSavedReference(flight.mCaster)->mCustomState.swap(saved.mCustomState);
                        if (mOblivionReferenceEffects) mOblivionReferenceEffects->invalidate();
                        appliedDamage += damage;
                        Log(Debug::Info) << "TES4 area fire impact: id=" << serial << " target=" << key.serialize()
                            << " damage=" << damage << " burn=" << burn.mMagnitude * scale
                            << " duration=" << burn.mDuration;
                    }
                    Log(Debug::Info) << "M16 magic projectile impact: id=" << serial
                        << " actor=" << (!target.isEmpty() && target.getClass().isActor()) << " damage=" << appliedDamage
                        << " destruction_use=0";
                    continue;
                }
                float creatureFatigueDamage = 0.f;
                if (projectile.mEffectCode == ESM::fourCC("DGFA"))
                {
                    const auto* enchantment = mStore.get<ESM4::Enchantment>().search(projectile.mSource);
                    if (!enchantment || enchantment->mEffects.size() != 1)
                        throw std::logic_error("native fatigue projectile lost its staff enchantment");
                    const auto recipients = areaRecipients(mStore, projectile.mCell, hit.mHitPos,
                        feetToGameUnits(static_cast<float>(enchantment->mEffects.front().mArea)), target, caster);
                    const auto playerSettings = resolveOblivionPlayerDynamicBaseSettings(mStore);
                    for (const auto& recipient : recipients)
                    {
                        const auto& affected = reflects(recipient, caster, projectile.mSource) ? caster : recipient;
                        const bool isPlayer = affected == player;
                        if (isPlayer && getGodModeState()) continue;
                        const float resistance = actorValue(affected, 64);
                        const float amount = projectile.mMagnitude * std::max(0.f, 1.f - resistance / 100.f);
                        if (amount <= 0) continue;
                        if (isPlayer)
                            getOblivionCombatService()->changePlayerValue(*mPlayer, 10, ESM4::ActorValueModifier::Damage,
                                -amount, playerSettings);
                        else
                            getOblivionCombatService()->changeNonPlayerValue(affected, 10, ESM4::ActorValueModifier::Damage, -amount);
                        Log(Debug::Info) << "TES4 staff fatigue impact: id=" << serial
                            << " player=" << isPlayer << " amount=" << amount;
                    }
                }
                // Elevate Magicka uses the scripted object contact above.
                // Timed Fortify Magicka on actors needs an effect owner.
                else if (projectile.mEffectCode != ESM::fourCC("FOSP")
                    && !target.isEmpty() && target.getClass().isActor()
                    && !target.getClass().getCreatureStats(target).isDead())
                {
                    const bool reflected = projectileDamageResistance(projectile.mEffectCode) >= 0
                        && reflects(target, caster, projectile.mSource);
                    if (!reflected && absorbs(target, projectile.mSource))
                    {
                        it = projectiles.erase(it);
                        continue;
                    }
                    const auto damageSource = reflected ? actorKey(target) : projectile.mCaster;
                    if (reflected)
                        target = caster;
                    const bool targetPlayer = target == player;
                    const auto value = [&](std::uint8_t av) { return actorValue(target, av); };
                    if (projectile.mEffectCode == ESM::fourCC("CHRM"))
                    {
                        const float magnitude = projectile.mMagnitude * std::max(0.f, 1.f - value(64) / 100.f);
                        if (magnitude > 0)
                        {
                            if (projectile.mCaster != ESM::FormKey::dynamic("player", 1) || targetPlayer)
                                throw std::runtime_error("unsupported native Charm caster or recipient");
                            const auto key = target.getCellRef().getFormKey();
                            auto references = prepareCharmRecipient(*activeSnapshot(), key,
                                {projectile.mSource, projectile.mCaster, magnitude, 0},
                                [&] { return captureOblivionRuntimeState(); });
                            appliedCharm.emplace(key, magnitude);
                            activeSnapshot()->mReferences.swap(references);
                            if (mOblivionReferenceEffects) mOblivionReferenceEffects->invalidate();
                        }
                    }
                    else
                    {
                        // Resolve the learned-spell owner before publishing Health.
                        // Scrolls, powers and nonplayer sources do not train here.
                        const auto* source = !reflected && caster == player && !targetPlayer
                            ? mStore.get<ESM4::Spell>().search(projectile.mSource) : nullptr;
                        const auto* winner = source ? mStore.getFormKeyIndex().winner(projectile.mSource) : nullptr;
                        const bool ordinaryDestruction = source
                            && (!winner || (!winner->mDeleted && winner->mRecordType == ESM4::REC_SPEL))
                            && resolveOblivionTargetSpellDamage(mStore, *source).has_value();
                        const float damage = applyProjectileDamage(projectile, target,
                            reflected ? hit.mHitObject : caster, damageSource);
                        appliedDamage = damage;
                        trainDestruction = ordinaryDestruction && damage > 0;

                        const auto* casterValues = getOblivionCombatService()->findActorValues(projectile.mCaster);
                        if (projectile.mEffectCode == ESM::fourCC("FRDG") && casterValues && caster != player
                            && (!targetPlayer || !getGodModeState())
                            && !target.getClass().getCreatureStats(target).isDead())
                        {
                            if (const auto creatureSpell = resolveOblivionCreatureCombatSpell(
                                    mStore, casterValues->mBase, projectile.mSource))
                                creatureFatigueDamage = creatureSpell->mFatigueDamage * std::max(0.f, 1.f - value(64) / 100.f);
                        }
                    }
                }
                // Removal cannot throw after Health/death publication, so the
                // same contact is never retried even if a later frame fails.
                it = projectiles.erase(it);
                if (appliedDamage > 0 && caster == player && target != caster
                    && !target.getClass().getCreatureStats(target).isDead())
                    recordOblivionPlayerFactionOffense(target.getCellRef().getFormKey(), ESM4::FactionFlag::PlayerAttack);
                if (creatureFatigueDamage > 0)
                {
                    if (target == player)
                        getOblivionCombatService()->changePlayerValue(*mPlayer, 10, ESM4::ActorValueModifier::Damage,
                            -creatureFatigueDamage, resolveOblivionPlayerDynamicBaseSettings(mStore));
                    else
                        getOblivionCombatService()->changeNonPlayerValue(
                            target, 10, ESM4::ActorValueModifier::Damage, -creatureFatigueDamage);
                    Log(Debug::Info) << "TES4 creature spell fatigue: id=" << serial
                                     << " amount=" << creatureFatigueDamage;
                }
                if (trainDestruction) ++destructionUses;
                if (appliedCharm)
                    Log(Debug::Info) << "M16 Charm applied: target=" << appliedCharm->first.serialize()
                        << " caster=dynamic:player:0000000000000001 magnitude=" << appliedCharm->second
                        << " duration=" << charmDuration(mStore, next.mSource);
                Log(Debug::Info) << "M16 magic projectile impact: id=" << serial
                    << " actor=" << (!target.isEmpty() && target.getClass().isActor()) << " damage=" << appliedDamage
                    << " destruction_use=" << trainDestruction;
            }
            else if (next.mDistance >= next.mMaximumDistance) it = projectiles.erase(it);
            else { std::swap(it->second, next); ++it; }
        }
        // A script can change the world or launch another projectile. Dispatch
        // after consuming the contacts and leaving the projectile iteration.
        for (const auto& hit : objectEffectHits)
            getScriptRuntime()->dispatchObjectEvent(hit.mTarget, "onmagiceffecthit", hit.mCaster, hit.mEffect);
        // Every impact owner is consumed before progression or observers can
        // save. Loading a pending flight can award once; a completed hit cannot.
        for (std::size_t i = 0; i < destructionUses; ++i)
            useOblivionPlayerSkill(22, 1);
        for (std::size_t i = 0; i < alterationUses; ++i)
            useOblivionPlayerSkill(20, 1);
        mProjectileManager->syncOblivionMagicProjectiles(projectiles);
    }

    void World::validateOblivionMagicProjectiles(const ESM4::RuntimeState& state) const
    {
        std::set<ESM::FormKey> activeSummons;
        for (const auto& reference : state.mReferences)
        {
            for (auto it = reference.mCustomState.lower_bound(sDemoralizedPrefix);
                 it != reference.mCustomState.end() && it->first.starts_with(sDemoralizedPrefix); ++it)
            {
                const auto source = it->first.substr(sDemoralizedPrefix.size());
                const auto* remaining = std::get_if<double>(&it->second);
                const auto* spell = mStore.search<ESM4::Spell>(ESM::FormKey::deserialize(source));
                const auto* creature = mStore.get<ESM4::Creature>().search(reference.mBase);
                if (!spell || !resolveOblivionDementiaBlessing(mStore, *spell)
                    || spell->mFormKey.serialize() != source || !remaining || !std::isfinite(*remaining)
                    || *remaining <= 0 || *remaining > spell->mEffects.front().mDuration
                    || (!mStore.get<ESM4::Npc>().search(reference.mBase)
                        && (!creature || creature->mData.creatureType == static_cast<std::uint8_t>(MWWorld::OblivionRole::CreatureType::Undead))))
                    throw std::invalid_argument("saved native Demoralize recipient or source no longer resolves");
            }
            if (const auto summon = readAccessionSummon(reference))
            {
                const auto* spell = mStore.get<ESM4::Spell>().search(summon->mSpell);
                const auto* definition = spell ? resolveOblivionAccessionSummon(mStore, *spell) : nullptr;
                const auto source = reference.mCustomState.find("native.spawn.source");
                const auto* owner = source == reference.mCustomState.end() ? nullptr
                    : std::get_if<std::string>(&source->second);
                const auto requested = reference.mCustomState.find("native.spawn.requested_base");
                const auto* requestedBase = requested == reference.mCustomState.end() ? nullptr
                    : std::get_if<std::string>(&requested->second);
                // Spawn validation checks that the saved leaf was eligible at the recorded player level.
                const bool correctBase = definition && summon->mRemaining <= spell->mEffects.front().mDuration
                    && (mStore.search<ESM4::LevelledCreature>(*definition->mData->mAssociatedForm)
                    ? requestedBase && *requestedBase == definition->mData->mAssociatedForm->serialize()
                        && mStore.search<ESM4::Creature>(reference.mBase)
                    : definition->mData->mAssociatedForm == reference.mBase);
                if (!correctBase
                    || !owner || *owner != state.mPlayer.mReference.serialize()
                    || !reference.mEnabled || reference.mDeleted || !activeSummons.insert(summon->mSpell).second)
                    throw std::invalid_argument("saved native accession summon no longer resolves");
            }
            for (const auto& effect : readOblivionCharms(reference))
            {
                const auto* spell = mStore.get<ESM4::Spell>().search(effect.mSource);
                const auto* book = mStore.get<ESM4::Book>().search(effect.mSource);
                const auto scroll = book ? resolveOblivionScrollProjectile(mStore, *book) : std::nullopt;
                const bool validSource = (spell && (supportsOblivionCaptivate(mStore, *spell)
                        || resolveOblivionVoiceOfEmperor(mStore, *spell)))
                    || (scroll && scroll->mEffectCode == ESM::fourCC("CHRM"));
                const auto actor = std::find_if(state.mNativeActorValues.begin(), state.mNativeActorValues.end(),
                    [&](const auto& values) { return values.mActor == reference.mKey; });
                if (!validSource || effect.mElapsed >= charmDuration(mStore, effect.mSource)
                    || effect.mMagnitude > (spell ? spell->mEffects.front().mMagnitude : scroll->mMagnitude)
                    || actor == state.mNativeActorValues.end() || actor->mBase != reference.mBase
                    || (!mStore.get<ESM4::Npc>().search(reference.mBase)
                        && !mStore.get<ESM4::Creature>().search(reference.mBase)))
                    throw std::invalid_argument("saved native Charm recipient or source no longer resolves");
            }
        }
        for (const auto& actor : state.mNativeActorValues)
            for (const auto& use : actor.mUsedPowers)
            {
                const auto* spell = mStore.get<ESM4::Spell>().search(use.mSpell);
                if (!spell || (!supportsOblivionStarOfWest(mStore, *spell)
                        && !resolveOblivionVoiceOfEmperor(mStore, *spell) && !supportsOblivionPilgrimsGrace(mStore, *spell)
                        && !resolveOblivionDementiaBlessing(mStore, *spell)
                        && !resolveOblivionAccessionSummon(mStore, *spell)))
                    throw std::invalid_argument("saved native greater-power source no longer resolves");
            }
        for (const auto& [actor, cast] : state.mNativeSpellCasts)
        {
            if (const auto* spell = mStore.search<ESM4::Spell>(cast.mSpell);
                spell && resolveOblivionSummonHaskill(*spell))
            {
                if (actor != state.mPlayer.mReference
                    || cast.mCost != 0 || (cast.mAnimationGroup != "castself" && cast.mAnimationGroup != "onehandcastself"))
                    throw std::invalid_argument("saved Summon Haskill cast no longer resolves");
                continue;
            }
            if (const auto* spell = mStore.get<ESM4::Spell>().search(cast.mSpell);
                spell && spell->mData && spell->mData->mType == ESM4::SpellData::LesserPower)
            {
                if (resolveOblivionTouchRestoration(*spell))
                {
                    if (actor != ESM::FormKey::dynamic("player", 1)
                        || (cast.mAnimationGroup != "casttouch" && cast.mAnimationGroup != "onehandcasttouch"))
                        throw std::invalid_argument("saved restorative touch cast has the wrong caster or animation");
                    continue;
                }
                const auto values = std::ranges::find(state.mNativeActorValues, actor, &ESM4::RuntimeActorValues::mActor);
                const auto inputs = values == state.mNativeActorValues.end() ? std::nullopt
                    : resolveOblivionCreatureCombatSpell(mStore, values->mBase, cast.mSpell);
                if (!inputs || cast.mCost != inputs->mCost
                    || (cast.mAnimationGroup != "casttarget" && cast.mAnimationGroup != "casttarget_a"))
                    throw std::invalid_argument("saved creature cast no longer resolves");
            }
            if (const auto* spell = mStore.search<ESM4::Spell>(cast.mSpell);
                spell && supportsOblivionCaptivate(mStore, *spell) && actor != state.mPlayer.mReference)
                throw std::invalid_argument("saved touch Charm requires player caster");
            if (const auto* spell = mStore.get<ESM4::Spell>().search(cast.mSpell);
                spell && spell->mData && spell->mData->mType == ESM4::SpellData::Power)
            {
                const bool accessionSummon = resolveOblivionAccessionSummon(mStore, *spell);
                const bool dementiaBlessing = resolveOblivionDementiaBlessing(mStore, *spell).has_value();
                if (actor != ESM::FormKey::dynamic("player", 1) || cast.mCost != 0
                    || (!supportsOblivionStarOfWest(mStore, *spell)
                        && !resolveOblivionVoiceOfEmperor(mStore, *spell) && !supportsOblivionPilgrimsGrace(mStore, *spell)
                        && !accessionSummon && !dementiaBlessing)
                    || (dementiaBlessing && cast.mAnimationGroup != "casttarget" && cast.mAnimationGroup != "onehandcasttarget")
                    || (accessionSummon && cast.mAnimationGroup != "castself" && cast.mAnimationGroup != "onehandcastself"))
                    throw std::invalid_argument("saved native greater-power cast no longer resolves");
                if (cast.mReleased)
                {
                    const auto values = std::find_if(state.mNativeActorValues.begin(), state.mNativeActorValues.end(),
                        [&](const auto& entry) { return entry.mActor == actor; });
                    if (values == state.mNativeActorValues.end()
                        || std::none_of(values->mUsedPowers.begin(), values->mUsedPowers.end(),
                            [&](const auto& use) { return use.mSpell == cast.mSpell; }))
                        throw std::invalid_argument("released native power has no daily-use owner");
                }
            }
            const auto* book = mStore.get<ESM4::Book>().search(cast.mSpell);
            const auto* winner = mStore.getFormKeyIndex().winner(cast.mSpell);
            if (book || (winner && winner->mRecordType == ESM4::REC_BOOK))
                if (!book || actor != ESM::FormKey::dynamic("player", 1) || cast.mCost != 0
                    || !supportsOblivionScrollCast(mStore, *book))
                    throw std::invalid_argument("saved native scroll cast content no longer resolves");
        }
        for (const auto& [id, projectile] : state.mNativeMagicProjectiles)
        {
            if (const auto* spell = mStore.search<ESM4::Spell>(projectile.mSource);
                spell && (weakFireballEffect(*spell) || resolveWizardsFury(mStore, *spell))
                && projectile.mCaster != ESM::FormKey::dynamic("player", 1))
                throw std::invalid_argument("saved player spell flight requires a player caster");
            std::optional<OblivionTargetDamage> damage;
            if (std::none_of(state.mNativeActorValues.begin(), state.mNativeActorValues.end(),
                    [&](const auto& actor) { return actor.mActor == projectile.mCaster; }))
            {
                const auto* placement = mStore.get<ESM4::Reference>().search(projectile.mCaster);
                const auto* activator = placement ? mStore.get<ESM4::Activator>().search(placement->mBaseObj) : nullptr;
                const auto* spell = mStore.get<ESM4::Spell>().search(projectile.mSource);
                const auto* container = placement ? mStore.get<ESM4::Container>().search(placement->mBaseObj) : nullptr;
                const bool healing = container && !(container->mFlags & ESM4::Rec_Deleted)
                    && projectile.mEffectCode == ESM::fourCC("REHE");
                if (spell)
                    damage = healing ? restorationBolt(mStore, *spell) : environmentalProjectile(mStore, *spell);
                const bool executionMarker = isSpellMarker(mStore, projectile.mCaster)
                    && !projectile.mTarget.isNull()
                    && std::ranges::find(state.mNativeActorValues, projectile.mTarget,
                        &ESM4::RuntimeActorValues::mActor) != state.mNativeActorValues.end();
                if (!projectile.mTarget.isNull() && !executionMarker)
                    throw std::invalid_argument("saved explicit projectile target requires a marker caster");
                if ((!healing && !executionMarker && (!activator || (activator->mFlags & ESM4::Rec_Deleted))) || !damage
                    || projectile.mMagnitude != damage->mMagnitude)
                    throw std::invalid_argument("saved environmental projectile source no longer resolves");
            }
            else if (const auto* spell = mStore.get<ESM4::Spell>().search(projectile.mSource))
            {
                damage = resolveOblivionVoiceOfEmperor(mStore, *spell);
                if (!damage) damage = resolveOblivionDementiaBlessing(mStore, *spell);
                if (!damage) damage = resolveOblivionOpenSpell(mStore, *spell);
                if (!damage) damage = resolveOblivionTargetSpellDamage(mStore, *spell);
                if (!damage && projectile.mCaster != ESM::FormKey::dynamic("player", 1))
                    damage = resolveOblivionScriptedUtilitySpell(mStore, *spell);
                if (!damage && spell->mData && spell->mData->mType == ESM4::SpellData::LesserPower)
                {
                    const auto values = std::ranges::find(
                        state.mNativeActorValues, projectile.mCaster, &ESM4::RuntimeActorValues::mActor);
                    if (const auto inputs = resolveOblivionCreatureCombatSpell(mStore, values->mBase, projectile.mSource);
                        inputs && inputs->mDamage.mMagnitude == projectile.mMagnitude)
                        damage = inputs->mDamage;
                }
            }
            else if (const auto* scroll = mStore.get<ESM4::Book>().search(projectile.mSource))
                damage = resolveOblivionScrollProjectile(mStore, *scroll);
            else if (const auto* enchantment = mStore.get<ESM4::Enchantment>().search(projectile.mSource);
                enchantment && !(enchantment->mFlags & ESM4::Rec_Deleted)
                && enchantment->mData && static_cast<MWWorld::OblivionEnchantmentType>(enchantment->mData->mType) == MWWorld::OblivionEnchantmentType::Staff)
                damage = resolveStaffProjectile(mStore, *enchantment, getScriptRuntime());
            if (projectile.mEffectCode == ESM::fourCC("SEFF")
                && ((projectile.mCaster == state.mPlayer.mReference) != bool(mStore.search<ESM4::Enchantment>(projectile.mSource))))
                throw std::invalid_argument("saved scripted flight has the wrong source type");
            if (projectile.mEffectCode == ESM::fourCC("CHRM"))
            {
                const auto playerKey = ESM::FormKey::dynamic("player", 1);
                const auto values = std::find_if(state.mNativeActorValues.begin(), state.mNativeActorValues.end(),
                    [&](const auto& actor) { return actor.mActor == playerKey; });
                if (projectile.mCaster != playerKey || !damage || projectile.mMagnitude != damage->mMagnitude
                    || values == state.mNativeActorValues.end())
                    throw std::invalid_argument("saved native Charm flight has no player owner");
                if (mStore.search<ESM4::Spell>(projectile.mSource)
                    && std::none_of(values->mUsedPowers.begin(), values->mUsedPowers.end(),
                        [&](const auto& use) { return use.mSpell == projectile.mSource; }))
                    throw std::invalid_argument("saved native Charm power flight has no daily-use owner");
            }
            if (projectile.mEffectCode == ESM::fourCC("DEMO"))
            {
                const auto values = std::ranges::find(
                    state.mNativeActorValues, state.mPlayer.mReference, &ESM4::RuntimeActorValues::mActor);
                if (projectile.mCaster != state.mPlayer.mReference
                    || !damage || projectile.mMagnitude != damage->mMagnitude || values == state.mNativeActorValues.end()
                    || std::ranges::none_of(values->mUsedPowers,
                        [&](const auto& use) { return use.mSpell == projectile.mSource; }))
                    throw std::invalid_argument("saved native Demoralize flight has no daily-use owner");
            }
            const auto* cell = mStore.get<ESM4::Cell>().search(projectile.mCell);
            if (!damage || !cell || (cell->mFlags & ESM4::Rec_Deleted)
                || damage->mEffectCode != projectile.mEffectCode || damage->mModel != projectile.mModel
                || (projectile.mEffectCode == ESM::fourCC("FOSP") && damage->mMagnitude != projectile.mMagnitude))
                throw std::invalid_argument("saved native magic projectile content no longer resolves");
        }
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
