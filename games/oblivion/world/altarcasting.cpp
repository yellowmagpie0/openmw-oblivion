#include "altarcasting.hpp"

#include "magicaltar.hpp"
#include "game.hpp"

#include <games/oblivion/mechanics/spellrules.hpp>
#include <games/oblivion/mechanics/oblivionbounditems.hpp>
#include <games/oblivion/rules/crafting.hpp>
#include <games/oblivion/rules/magicapplication.hpp>
#include <games/oblivion/rules/magicsource.hpp>
#include <components/esm3/loadspel.hpp>
#include <components/esm4/effectprofiles.hpp>
#include <components/esm4/loadbook.hpp>
#include <components/esm4/loadench.hpp>

#include <algorithm>

namespace MWWorld
{
    static bool validPower(const ESM4::Spell& spell)
    {
        if (!spell.mData || (spell.mFlags & ESM4::Rec_Deleted) || spell.mEffects.empty())
            return false;
        const auto& data = *spell.mData;
        return data.mType == ESM4::SpellData::LesserPower || (data.mType == ESM4::SpellData::Power && data.mCost == 0);
    }

    bool supportsPlayerTimedPower(const ESM4::Spell& spell)
    {
        return validPower(spell) && std::ranges::all_of(spell.mEffects, [](const auto& effect) {
            return (effect.mRange == ESM4::SpellEffect::Self || effect.mRange == ESM4::SpellEffect::Touch)
                && !effect.mArea && ESM4::supportsTimedMagic(effect);
        });
    }

    bool supportsPlayerPowerCast(const ESMStore& store, const ESM4::Spell& spell)
    {
        if (!validPower(spell))
            return false;
        if (supportsPlayerTimedPower(spell))
            return true;
        if (spell.mEffects.size() == 1)
        {
            const auto& effect = spell.mEffects.front();
            if (SpellRules::supportsOpenDelivery(store, effect) || SpellRules::supportsCharmDelivery(store, effect))
                return true;
            if ((effect.mId & 0xff) == 'Z')
            {
                const auto& spells = store.get<ESM4::Spell>();
                const auto key = spells.findFormKey(ESM::RefId(spell.mId));
                return key && spells.search(*key) == &spell && SpellRules::resolvePlayerSummon(store, *key);
            }
        }

        // Area effects and aimed powers need the winning MGEF, including
        // its projectile model and speed for ranged delivery.
        using Effect = ESM4::SpellEffect;
        using namespace ESM4::EffectProfile;
        return std::ranges::all_of(spell.mEffects, [&](const auto& effect) {
            if (!ESM4::supportsTimedMagic(effect) || effect.mRange > Effect::Target
                || (effect.mRange == Effect::Self && effect.mArea))
                return false;
            const auto* setting = SpellRules::ingredientEffectDefinition(store, effect.mId);
            if (!setting || !setting->mData)
                return false;
            const auto flags = setting->mData->mFlags;
            const auto range = effect.mRange == Effect::Target ? AllowTarget
                : effect.mRange == Effect::Touch ? AllowTouch : AllowSelf;
            return (flags & range) && (!effect.mArea || !(flags & NoArea))
                && (effect.mMagnitude || (flags & NoMagnitude))
                && (!requiresMagicProjectile(effect)
                    || SpellRules::resolveUtilityProjectile(*setting, effect, ESM4::AV::ResistMagic));
        });
    }

    namespace
    {
        std::vector<ESM4::SpellEffect> castEffects(
            const ESMStore& store, const ESM::FormKey& key, const ESMStore* incoming)
        {
            if (const auto* custom = customSpell(store, key, incoming))
                return ESM4::readCraftedEffects(custom->mEffects);
            if (const auto* book = store.search<ESM4::Book>(key))
                for (auto range : { ESM4::SpellEffect::Target, ESM4::SpellEffect::Touch })
                    if (const auto* scroll = SpellRules::resolveDeliveredScroll(store, *book, range))
                        return scroll->mEffects;
            const auto* spell = store.search<ESM4::Spell>(key);
            if (spell && supportsPlayerPowerCast(store, *spell))
                return spell->mEffects;
            if (spell && spell->mData && spell->mData->mType == ESM4::SpellData::Spell
                && !(spell->mFlags & ESM4::Rec_Deleted)
                && (std::ranges::all_of(spell->mEffects, [](const auto& effect) {
                        return ESM4::supportsTimedMagic(effect) || ESM4::isInstantEquipmentDamage(effect);
                    })
                    || (spell->mEffects.size() == 1 && (SpellRules::supportsCharmDelivery(store, spell->mEffects.front())
                        || SpellRules::supportsOpenDelivery(store, spell->mEffects.front())))
                    || supportsPlayerBoundSpell(store, key) || SpellRules::resolvePlayerSummon(store, key)))
                return spell->mEffects;
            return {};
        }
    }

    bool requiresMagicProjectile(const ESM4::SpellEffect& effect)
    {
        // TELE is aimed at a world object. The caster owns the reach timer.
        return effect.mRange == ESM4::SpellEffect::Target && effect.mId != ESM::fourCC("TELE");
    }

    std::optional<OblivionTargetDamage> altarProjectile(
        const ESMStore& store, const ESM::FormKey& key, const ESMStore* incoming)
    {
        const auto effects = castEffects(store, key, incoming);
        const auto& definitions = store.get<ESM4::EffectSetting>();
        for (const auto& effect : effects)
            if (requiresMagicProjectile(effect))
                for (const auto& definition : definitions)
                    if (definition.mEffectCode == effect.mId && !(definition.mFlags & ESM4::Rec_Deleted)
                        && definitions.search(definition.mId) == &definition)
                        if (auto projectile = SpellRules::resolveUtilityProjectile(definition, effect, ESM4::AV::ResistMagic))
                        {
                            projectile->mEffectCode = ESM4::SpellProjectile;
                            projectile->mMagnitude = 1.f;
                            return projectile;
                        }
        return {};
    }

    std::optional<AltarCast> resolveAltarDelivery(const ESMStore& store, const ESM::FormKey& key, bool checkProjectile)
    {
        AltarCast result;
        result.mEffects = castEffects(store, key, nullptr);
        if (result.mEffects.empty())
            return {};
        for (const auto& effect : result.mEffects)
            result.mRange = std::max(result.mRange, effect.mRange);
        result.mScroll = store.search<ESM4::Book>(key) != nullptr;
        if (const auto* spell = store.search<ESM4::Spell>(key); spell && spell->mData
            && spell->mData->mType != ESM4::SpellData::Spell)
        {
            result.mCost = static_cast<float>(spell->mData->mCost);
            result.mDailyPower = spell->mData->mType == ESM4::SpellData::Power;
        }
        if (result.mRange > ESM4::SpellEffect::Target
            || (checkProjectile && std::ranges::any_of(result.mEffects, requiresMagicProjectile) && !altarProjectile(store, key)))
            return {};
        return result;
    }

    std::optional<AltarCast> resolveAltarCast(World& world, const ESM::FormKey& key, bool price)
    {
        const auto& store = world.getStore();
        auto delivery = resolveAltarDelivery(store, key, price);
        if (!delivery || !price || delivery->mScroll)
            return delivery;
        if (const auto* spell = store.search<ESM4::Spell>(key); spell && spell->mData
            && spell->mData->mType != ESM4::SpellData::Spell)
            return delivery;
        auto& result = *delivery;
        const auto definitions = magicDefinitions(store);
        if (key.isDynamic())
        {
            const auto quote = ESM4::designQuote(
                ESM4::AltarKind::Spell, 0, definitions, result.mEffects, altarSettings(world));
            if (!quote)
                return {};
            result.mCost = static_cast<float>(quote->mCost);
            result.mRank = quote->mRank;
            result.mSkill = static_cast<std::uint8_t>(ESM4::AV::Alteration + quote->mSchool);
        }
        else
        {
            const auto* spell = store.search<ESM4::Spell>(key);
            const auto description = describeOblivionPlayerSpell(world, *spell);
            const auto primary = std::ranges::find(definitions, result.mEffects.front().mId, &ESM4::MagicDesign::mCode);
            if (primary == definitions.end() || primary->mSchool > ESM4::EffectProfile::Restoration)
                return {};
            result.mCost = description.mCost.value_or(static_cast<float>(spell->mData->mCost));
            result.mRank = spell->mData->mLevel;
            result.mSkill = static_cast<std::uint8_t>(ESM4::AV::Alteration + primary->mSchool);
        }
        return delivery;
    }
}
