#include "magicitems.hpp"

#include "alchemybench.hpp"
#include "combatservice.hpp"
#include "game.hpp"
#include "oblivionactorstats.hpp"
#include "oblivioncombatdata.hpp"
#include "oblivioninventoryidentity.hpp"

#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <games/oblivion/rules/crafting.hpp>
#include <games/oblivion/rules/ingredientuse.hpp>
#include <games/oblivion/rules/weaponpoison.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/luamanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/worldmodel.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm3/loadench.hpp>
#include <components/esm3/loadspel.hpp>
#include <components/esm4/loadbook.hpp>
#include <components/esm4/effectprofiles.hpp>
#include <components/esm4/loadench.hpp>
#include <components/esm4/loadingr.hpp>

#include <algorithm>
#include <ranges>

namespace MWWorld
{
    namespace
    {
        template <class T>
        const T* generated(const ESMStore& store, const ESM::RefId& id, const ESMStore* incoming)
        {
            return incoming ? store.searchForRestore<T>(id, *incoming) : store.get<T>().search(id);
        }

        bool harmful(const ESM4::SpellEffect& effect) { return ESM4::harmfulMagic(effect.mId); }
    }

    static const ESM4::EffectSettingData* edibleEffect(
        const ESMStore& store, const ESM4::Ingredient& ingredient)
    {
        if ((ingredient.mFlags & (ESM4::Rec_Deleted | ESM4::Rec_Persistent)) || !ingredient.mScriptId.isZeroOrUnset()
            || ingredient.mEffects.empty())
            return {};
        const auto key = store.get<ESM4::Ingredient>().findFormKey(ESM::RefId(ingredient.mId));
        if (!key)
            return {};
        if (const auto* winner = store.getFormKeyIndex().winner(*key);
            winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_INGR))
            return {};

        const auto& effect = ingredient.mEffects.front();
        if (effect.mRange || effect.mArea || !ESM4::supportsTimedMagic(effect))
            return {};
        const auto* definition = oblivionWeaponEffect(store, effect.mId);
        if (!definition || !definition->mData || definition->mData->mAssociatedForm)
            return {};
        return &*definition->mData;
    }

    std::optional<ESM4::SpellEffect> foodEffect(const ESMStore& store, const ESM4::Ingredient& ingredient)
    {
        if (ESM4::EffectProfile::itemFlags(ingredient.mEnchantment.flags) != ESM4::EffectProfile::ManualFood)
            return {};
        const auto* data = edibleEffect(store, ingredient);
        if (!data)
            return {};
        auto effect = ingredient.mEffects.front();
        switch (effect.mId)
        {
            case ESM::fourCC("CUDI"):
                if (effect.mDuration || effect.mMagnitude || data->mFlags != ESM4::EffectProfile::Cure)
                    return {};
                return effect;
            case ESM::fourCC("REFA"):
                // A zero EFIT duration on bread and several other foods
                // rules out the older saved Restore Fatigue profile.
                if (effect.mDuration || effect.mActorValue != ESM4::AV::Fatigue
                    || !ESM4::EffectProfile::matchesRestoration(
                        *data, ESM4::EffectProfile::RestoreResource, ESM4::AV::Fatigue))
                    return {};
                break;
            case ESM::fourCC("FOHE"):
            case ESM::fourCC("DTCT"):
            case ESM::fourCC("REHE"):
            case ESM::fourCC("RESP"):
                if (effect.mActorValue != data->mAssociatedData)
                    return {};
                break;
            case ESM::fourCC("REAT"):
                if (!ESM4::AV::isAttribute(effect.mActorValue)
                    || (effect.mActorValue == ESM4::AV::Endurance && effect.mDuration))
                    return {};
                break;
            default: return {};
        }
        if (!effect.mMagnitude && effect.mId != ESM::fourCC("REFA"))
            return {};
        // Eating uses the fixed food dose even at master Alchemy. The
        // authored magnitude and later effects belong to brewing.
        effect.mMagnitude = static_cast<unsigned>(ESM4::IngredientFatigueMagnitude);
        effect.mDuration = static_cast<unsigned>(ESM4::IngredientFatigueDuration);
        return effect;
    }

    static std::optional<ESM4::IngredientEffect> rawMaterial(
        const ESMStore& store, const ESM4::Ingredient& ingredient)
    {
        namespace Profile = ESM4::EffectProfile;
        const auto flags = Profile::itemFlags(ingredient.mEnchantment.flags);
        if (flags != 0 && flags != Profile::ManualValue)
            return {};
        const auto* data = edibleEffect(store, ingredient);
        if (!data || !(data->mFlags & Profile::AllowSelf))
            return {};
        const auto& first = ingredient.mEffects.front();
        if (data->mFlags & Profile::StaticActorValue)
        {
            if (first.mActorValue != data->mAssociatedData)
                return {};
        }
        else if (first.mId == ESM::fourCC("CUPO"))
        {
            if (data->mFlags != Profile::Cure || first.mMagnitude || first.mDuration || data->mAssociatedData)
                return {};
        }
        else if (first.mId != ESM::fourCC("LGHT") && first.mId != ESM::fourCC("REAT")
            && first.mId != ESM::fourCC("DGAT") && first.mId != ESM::fourCC("FOAT"))
            return {};
        return ESM4::IngredientEffect{ first.mId, first.mActorValue, data->mFlags, data->mBaseCost };
    }

    std::optional<ESM4::SpellEffect> rawIngredientEffect(
        const ESMStore& store, const ESM4::Ingredient& ingredient, float alchemy, float luck)
    {
        const auto first = rawMaterial(store, ingredient);
        if (!first)
            return {};
        auto bench = alchemySettings(store);
        bench.mSkill = alchemy;
        bench.mLuck = luck;
        return ESM4::wortcraftEffect(bench, *first);
    }

    std::vector<ESM4::SpellEffect> mixtureEffects(
        const ESMStore& store, const ESM::FormKey& source, bool poison, const ESMStore* incoming)
    {
        std::vector<ESM4::SpellEffect> effects;
        if (const auto id = OblivionInventory::sharedId(source))
        {
            const auto* record = generated<ESM::Potion>(store, *id, incoming);
            const auto flag = poison ? ESM::Potion::OblivionPoison : ESM::Potion::OblivionMixture;
            if (!record || record->mData.mFlags != flag || !record->mScript.empty() || record->mEffects.mList.empty())
                return {};
            if (!record->mEffects.mList.front().mData.mEffectID.is<ESM::IndexRefId>()
                && !ESM4::craftedWeaponPoison(*record))
                return {};
            effects = ESM4::readCraftedEffects(record->mEffects);
        }
        else if (source.isContent())
        {
            const auto* record = store.search<ESM4::Potion>(source);
            if (!record || (record->mFlags & ESM4::Rec_Deleted))
                return {};
            if (!record->mScriptId.isZeroOrUnset())
            {
                const auto* script = store.get<ESM4::Script>().search(record->mScriptId);
                if (poison || !script || (script->mFlags & ESM4::Rec_Deleted) || !script->mScript.hasHeader
                    || script->mScript.scriptHeader.type != 0)
                    return {};
            }
            effects = record->mEffects;
        }
        if (effects.empty() || std::ranges::all_of(effects, harmful) != poison
            || !std::ranges::all_of(effects, [](const auto& effect) {
                return effect.mRange == ESM4::SpellEffect::Self && effect.mArea == 0 && ESM4::supportsTimedMagic(effect);
            }))
            return {};
        return effects;
    }

    bool isPlayerMagicFollower(const World& world, const Ptr& actor)
    {
        if (actor.isEmpty() || (actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4))
            return false;
        const auto key = actor.getCellRef().getFormKey();
        if (Game::isPlayerSummon(world, key))
            return true;
        // A commanded actor keeps its own references, inventory and package.
        // Expiry resumes the package without invoking summon disposal.
        const auto* combat = MWMechanics::combatService(world);
        const auto* values = combat ? combat->findActorValues(key) : nullptr;
        return values && !values->mTimedMagic.empty() && ESM4::commandedByPlayerMagic(
            *values, actor.getType() == ESM::REC_NPC_4, actor.getClass().getCreatureStats(actor).getLevel());
    }

    bool applyActorMagic(const ESMStore& store, ESM4::RuntimeActorValues& values, const ESM::FormKey& source,
        ESM4::MagicOrigin origin, std::span<const ESM4::SpellEffect> effects, float strength)
    {
        // Abilities and cast spells both use SPEL records. Look up the
        // source type only when Dispel finds a candidate to remove.
        return ESM4::applyTimedMagic(values, source, origin, effects, strength, [&](const ESM::FormKey& key) {
            const auto* spell = store.search<ESM4::Spell>(key);
            return !spell || !spell->mData || spell->mData->mType != ESM4::SpellData::Ability;
        });
    }

    bool applyPlayerMagic(World& world, const Ptr& actor, const ESM::FormKey& source, ESM4::MagicOrigin origin,
        std::span<const ESM4::SpellEffect> effects, float strength)
    {
        auto* combat = MWMechanics::combatService(world);
        if (!combat || actor.isEmpty() || !actor.getClass().isActor() || actor.getClass().getCreatureStats(actor).isDead())
            return false;
        const bool player = actor == world.getPlayerPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto* before = combat->findActorValues(key);
        const auto* life = combat->findActorLife(key);
        if (!before || !life || life->mPhase != ESM4::ActorLifePhase::Alive)
            return false;
        auto candidate = *before;
        if (!applyActorMagic(world.getStore(), candidate, source, origin, effects, strength))
            return false;
        candidate.validate();
        if (player)
        {
            const auto settings = resolveOblivionPlayerDynamicBaseSettings(world.getStore());
            combat->publishPlayerValues(world.getPlayer(), std::move(candidate), settings);
            if (std::ranges::any_of(effects, [](const auto& entry) { return entry.mId == ESM::fourCC("CUDI"); }))
            {
                const auto diseases = resolveOblivionPlayerDiseaseRemovalOrder(world.getStore(), *combat->findActorValues(key));
                if (!diseases.empty())
                    combat->applyPlayerBlessing(world.getPlayer(), {}, {}, diseases, settings, world.getGodModeState());
            }
        }
        else
        {
            const auto commanded = [&](const auto& values) {
                return ESM4::commandedByPlayerMagic(values, actor.getType() == ESM::REC_NPC_4,
                    actor.getClass().getCreatureStats(actor).getLevel());
            };
            const bool newFollower = commanded(candidate) && !commanded(*before);
            // Stage both sides before publishing either one. A miss or full
            // resistance must not grant a bonus, and the caster receives the
            // actual post-resistance magnitude rather than the listed amount.
            std::vector<ESM4::SpellEffect> transfers;
            if (origin == ESM4::MagicOrigin::Spell || origin == ESM4::MagicOrigin::Scroll)
                for (const auto& effect : effects)
                    if (ESM4::isAbsorbMagic(effect.mId) && effect.mMagnitude)
                        transfers.push_back(effect);
            if (!transfers.empty())
            {
                const auto* current = combat->findActorValues(ESM::FormKey::dynamic("player", 1));
                if (!current)
                    return false;
                auto caster = *current;
                if (!ESM4::applyTimedMagic(caster, source, origin, transfers, strength))
                    return false;
                caster.validate();
                const auto settings = resolveOblivionPlayerDynamicBaseSettings(world.getStore());
                combat->publishPlayerValues(world.getPlayer(), std::move(caster), settings);
            }
            combat->publishNonPlayerValues(actor, std::move(candidate));
            // Interrupt an existing fight once. Subsequent target selection
            // uses the modified aggression until the active effect wears off.
            if (newFollower || (strength > 0 && std::ranges::any_of(effects, [](const auto& effect) {
                    return effect.mId == ESM::fourCC("CALM") && effect.mMagnitude;
                })))
                Game::executeStopCombat(world, actor);
        }
        Log(Debug::Info) << "Oblivion magic applied: source=" << source.serialize() << " recipient=" << key.serialize()
                         << " effects=" << effects.size() << " origin=" << static_cast<unsigned>(origin);
        return true;
    }

    bool drinkMixture(World& world, const Ptr& item, const Ptr& actor, const ESM::FormKey& key)
    {
        if (actor != world.getPlayerPtr())
            return false;
        const auto owner = item.getCellRef().getNativeScriptOwner();
        const auto* record = key.isContent() ? world.getStore().search<ESM4::Potion>(key) : nullptr;
        auto* scripts = scriptHost(world);
        if (record && !record->mScriptId.isZeroOrUnset())
        {
            if (!scripts || !scripts->hasPotionPickupScript(key) || (!owner.isNull()
                    && (item.getCellRef().getCount() != 1 || !scripts->canRetireConsumedInventoryOwner())))
                return false;
        }
        else if (!owner.isNull())
            return false;
        auto& inventory = actor.getClass().getInventoryStore(actor);
        const auto effects = mixtureEffects(world.getStore(), key, false);
        if (item.getContainerStore() != &inventory || effects.empty())
            return false;
        auto debit = inventory.prepareItemRemoval(item, 1);
        if (debit->getCount() != 1 || !debit->isValid())
            return false;
        MWBase::Environment::get().getWorldModel()->registerPtr(item);
        if (!applyPlayerMagic(world, actor, key, ESM4::MagicOrigin::Potion, effects))
            return false;
        if (!debit->commit())
            throw std::logic_error("Prepared potion debit changed during magic publication");
        if (!owner.isNull())
            scripts->retireConsumedInventoryOwner(owner);
        if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
            for (const auto& effect : effects | std::views::reverse)
                if (effect.mId == ESM::fourCC("DRAT"))
                {
                    const auto message = windows->getGameSettingString(
                        "Interface:DrainAttribute" + std::to_string(effect.mActorValue), {});
                    if (!message.empty())
                        windows->messageBox(std::string(message));
                }
        MWBase::Environment::get().getLuaManager()->itemConsumed(item, actor);
        debit->notifyConsumed();
        return true;
    }

    bool isScriptedPowerBuff(const ESM4::Spell& spell)
    {
        return !(spell.mFlags & ESM4::Rec_Deleted) && spell.mData
            && spell.mData->mType == ESM4::SpellData::Ability && !spell.mEffects.empty()
            && std::ranges::all_of(spell.mEffects, [](const auto& effect) {
                if (effect.mRange != ESM4::SpellEffect::Self || effect.mArea || effect.mDuration
                    || !effect.mMagnitude || !ESM4::supportsTimedMagic(effect))
                    return false;
                switch (effect.mId)
                {
                    case ESM::fourCC("DTCT"):
                    case ESM::fourCC("REHE"):
                    case ESM::fourCC("FOAT"):
                    case ESM::fourCC("CHML"):
                    case ESM::fourCC("SHLD"):
                    case ESM::fourCC("REDG"):
                    case ESM::fourCC("RFLC"): return true;
                    default: return false;
                }
            });
    }

    void validatePlayerMagic(const ESMStore& store, const ESM4::TimedMagic& effect, const ESMStore* incoming,
        std::span<const std::uint32_t> scriptedPowerDurations)
    {
        using Origin = ESM4::MagicOrigin;
        std::vector<ESM4::SpellEffect> effects;
        if (effect.mOrigin == Origin::Scroll)
        {
            const auto* book = store.search<ESM4::Book>(effect.mSource);
            if (book)
                for (auto range : { ESM4::SpellEffect::Self, ESM4::SpellEffect::Touch, ESM4::SpellEffect::Target })
                    if (const auto* scroll = resolveOblivionTimedScroll(store, *book, range))
                        if (std::ranges::any_of(scroll->mEffects,
                                [&](const auto& entry) { return ESM4::matchesScrollEffect(effect, entry); }))
                            return;
            throw std::invalid_argument("Saved scroll effect no longer resolves: " + effect.mSource.serialize());
        }
        if (effect.mOrigin == Origin::Potion || effect.mOrigin == Origin::Poison)
            effects = mixtureEffects(store, effect.mSource, effect.mOrigin == Origin::Poison, incoming);
        else if (const auto id = OblivionInventory::sharedId(effect.mSource))
        {
            if (effect.mOrigin == Origin::Spell)
            {
                if (const auto* spell = generated<ESM::Spell>(store, *id, incoming))
                    effects = ESM4::readCraftedEffects(spell->mEffects);
            }
            else if (const auto* enchantment = generated<ESM::Enchantment>(store, *id, incoming))
                effects = ESM4::readCraftedEffects(enchantment->mEffects);
        }
        else if (effect.mOrigin == Origin::Spell)
        {
            if (const auto* spell = store.search<ESM4::Spell>(effect.mSource))
            {
                if (spell->mData && spell->mData->mType == ESM4::SpellData::Ability)
                {
                    if (!(spell->mFlags & ESM4::Rec_Deleted)
                        && std::ranges::any_of(spell->mEffects, [&](const auto& line) {
                            return line.mRange == ESM4::SpellEffect::Self && !line.mArea && line.mDuration
                                && ESM4::matchesAppliedEffect(effect, line);
                        }))
                        return;
                    const auto duration = std::ranges::find_if(scriptedPowerDurations,
                        [&](auto seconds) { return static_cast<float>(seconds) == effect.mDuration; });
                    if (duration != scriptedPowerDurations.end() && isScriptedPowerBuff(*spell)
                        && std::ranges::any_of(spell->mEffects, [&](auto line) {
                            line.mDuration = *duration;
                            return ESM4::matchesAppliedEffect(effect, line);
                        }))
                        return;
                    throw std::invalid_argument("Saved timed ability no longer resolves: " + effect.mSource.serialize());
                }
                effects = spell->mEffects;
            }
        }
        else if (effect.mOrigin == Origin::Ingredient)
        {
            if (const auto* ingredient = store.search<ESM4::Ingredient>(effect.mSource))
            {
                if (const auto dose = foodEffect(store, *ingredient); dose && ESM4::matchesIngredientEffect(effect, *dose))
                    return;
                // Alchemy and Luck can change after eating. Check the saved
                // pair against every legal effective skill at consumption.
                if (const auto first = rawMaterial(store, *ingredient); first && first->mCode == effect.mCode)
                {
                    auto bench = alchemySettings(store);
                    for (int skill = 0; skill <= 100; ++skill)
                    {
                        bench.mSkill = static_cast<float>(skill);
                        if (const auto dose = ESM4::wortcraftEffect(bench, *first);
                            dose && ESM4::matchesIngredientEffect(effect, *dose))
                            return;
                    }
                }
            }
        }
        else if (const auto* enchantment = store.search<ESM4::Enchantment>(effect.mSource))
            effects = enchantment->mEffects;
        if (std::ranges::none_of(effects, [&](const auto& source) {
                return source.mId == effect.mCode && ESM4::supportsTimedMagic(source);
            }))
            throw std::invalid_argument("Saved magic effect no longer resolves: " + effect.mSource.serialize());
    }
}
