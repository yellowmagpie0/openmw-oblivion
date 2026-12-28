#include "magicaltar.hpp"

#include "combatservice.hpp"
#include "game.hpp"
#include "maintenance.hpp"
#include "oblivioninventoryidentity.hpp"

#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <games/oblivion/rules/combatsettings.hpp>
#include <games/oblivion/rules/crafting.hpp>
#include <games/oblivion/rules/magicapplication.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm3/loadspel.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadmgef.hpp>
#include <components/esm4/oblivionfields.hpp>
#include <components/misc/strings/algorithm.hpp>

#include <algorithm>
#include <set>

namespace MWWorld
{
    ESM4::EnchantmentFactors enchantmentFactors(const ESM4::EffectSetting& record)
    {
        // The TES4 DATA tail stores both values after the four sound
        // IDs. Short forms have neither. Inventory and altar share them.
        for (const auto& field : record.mSubRecords)
            if (field.mType == ESM::fourCC("DATA") && field.mData.size() >= 64)
            {
                ESM4::OblivionFields factors(std::span(field.mData).subspan(56));
                return { factors.read<float>(), factors.read<float>() };
            }
        return {};
    }

    std::vector<ESM4::MagicDesign> magicDefinitions(const ESMStore& store)
    {
        std::vector<ESM4::MagicDesign> result;
        const auto& definitions = store.get<ESM4::EffectSetting>();
        for (const auto& record : definitions)
        {
            if (!record.mEffectCode || !record.mData || (record.mFlags & ESM4::Rec_Deleted)
                || definitions.search(record.mId) != &record)
                continue;
            const auto& data = *record.mData;
            const auto value = data.mFlags & ESM4::EffectProfile::StaticActorValue ? data.mAssociatedData : 0u;
            result.push_back({ *record.mEffectCode, data.mFlags, value, data.mSchool, data.mBaseCost,
                enchantmentFactors(record) });
        }
        return result;
    }

    ESM4::AltarSettings altarSettings(World& world)
    {
        ESM4::AltarSettings result;
        for (unsigned i = 0; i < result.mSoulValues.size(); ++i)
            result.mSoulValues[i] = std::max(0, soulValue(world.getStore(), i + 1));
        std::vector<const ESM4::GameSetting*> settings;
        const auto& records = world.getStore().get<ESM4::GameSetting>();
        for (const auto& record : records)
            if (records.search(record.mId) == &record && !(record.mFlags & ESM4::Rec_Deleted))
            {
                settings.push_back(&record);
                if (const auto* value = std::get_if<float>(&record.mData))
                {
                    if (Misc::StringUtils::ciEqual(record.mEditorId, "fSpellMakingGoldMult"))
                        result.mSpellGold = *value;
                    else if (Misc::StringUtils::ciEqual(record.mEditorId, "fEnchantmentGoldMult"))
                        result.mEnchantGold = *value;
                }
            }
        result.mSpells = ESM4::buildSpellCostSettings(settings);
        result.mEnchantments = ESM4::buildWeaponEnchantmentCostSettings(settings);
        if (const auto* combat = MWMechanics::combatService(world))
        {
            for (std::size_t i = 0; i < result.mSkills.size(); ++i)
                result.mSkills[i] = combat->getPlayerIntegerValue(static_cast<std::uint8_t>(ESM4::AV::Alteration + i));
            result.mLuck = combat->getPlayerIntegerValue(ESM4::AV::Luck);
        }
        return result;
    }

    const ESM::Spell* customSpell(const ESMStore& store, const ESM::FormKey& key, const ESMStore* incoming)
    {
        const auto id = OblivionInventory::sharedId(key);
        if (!id)
            return nullptr;
        const auto* record = incoming ? store.searchForRestore<ESM::Spell>(*id, *incoming)
                                      : store.get<ESM::Spell>().search(*id);
        if (!record || record->mData.mType != ESM::Spell::ST_Spell || record->mName.empty()
            || record->mData.mCost < 1 || record->mEffects.mList.empty() || record->mEffects.mList.size() > 8
            || !record->mEffects.mList.front().mData.mEffectID.is<ESM::IndexRefId>())
            return nullptr;
        const auto effects = ESM4::readCraftedEffects(record->mEffects);
        if (effects.empty() || !std::ranges::all_of(effects, ESM4::supportsTimedMagic))
            return nullptr;
        return record;
    }

    MagicAltar magicAltar(World& world)
    {
        MagicAltar altar;
        const auto player = world.getPlayerPtr();
        if (player.isEmpty())
            return altar;
        altar.mSettings = altarSettings(world);
        altar.mGold = player.getClass().getInventoryStore(player).count(ContainerStore::sGoldId);
        std::set<unsigned> learned;
        const auto& store = world.getStore();
        altar.mDefinitions = magicDefinitions(store);
        for (const auto& key : Game::getPlayerKnownSpells(world))
        {
            if (const auto* custom = customSpell(store, key))
            {
                const auto effects = ESM4::readCraftedEffects(custom->mEffects);
                const auto quote
                    = ESM4::designQuote(ESM4::AltarKind::Spell, 0, altar.mDefinitions, effects, altar.mSettings);
                if (quote && altar.mSettings.meetsSpellRank(quote->mSchool, quote->mRank))
                    for (const auto& effect : effects)
                        learned.insert(effect.mId);
                continue;
            }
            const auto* spell = store.search<ESM4::Spell>(key);
            if (!spell || !spell->mData || (spell->mFlags & ESM4::Rec_Deleted))
                continue;
            const auto type = spell->mData->mType;
            if (type == ESM4::SpellData::Spell)
            {
                if (spell->mEffects.empty())
                    continue;
                // Match the school used for a native cast. A purchased spell
                // above the player's rank does not unlock its effects yet.
                const auto primary
                    = std::ranges::find(altar.mDefinitions, spell->mEffects.front().mId, &ESM4::MagicDesign::mCode);
                if (primary == altar.mDefinitions.end()
                    || !altar.mSettings.meetsSpellRank(primary->mSchool, spell->mData->mLevel))
                    continue;
            }
            else if (type != ESM4::SpellData::Power && type != ESM4::SpellData::LesserPower)
                continue;
            for (const auto& effect : spell->mEffects)
                if (!effect.mScriptEffect)
                    learned.insert(effect.mId);
        }
        for (const auto& effect : altar.mDefinitions)
            if (learned.contains(effect.mCode) && ESM4::supportsTimedMagic(effect.initial(ESM4::AltarKind::Spell, 0)))
                altar.mKnown.push_back(effect);
        return altar;
    }

    bool makeSpell(World& world, std::string name, std::span<const ESM4::SpellEffect> effects,
        const ESM4::DesignQuote& expected)
    {
        Misc::StringUtils::trim(name);
        if (name.empty() || name.size() > 1024 || name.find('\0') != std::string::npos)
            return false;
        const auto altar = magicAltar(world);
        const auto quote = ESM4::designQuote(ESM4::AltarKind::Spell, 0, altar.mKnown, effects, altar.mSettings);
        if (!quote || *quote != expected || quote->mGold > altar.mGold)
            return false;
        auto player = world.getPlayerPtr();
        auto& inventory = player.getClass().getInventoryStore(player);
        auto payment = inventory.prepareItemRemoval(ContainerStore::sGoldId, quote->mGold);
        if (payment->getCount() != quote->mGold || !payment->isValid())
            return false;

        auto& state = world.runtimeStorage()->mSnapshots.mActive;
        if (!state)
            state = std::make_unique<ESM4::RuntimeState>(Game::captureRuntimeState(world));
        auto spells = state->mPlayerSpellOverrides;
        ESM::Spell spell;
        spell.blank();
        spell.mName = std::move(name);
        spell.mData = { ESM::Spell::ST_Spell, quote->mCost, 0 };
        spell.mEffects = ESM4::storeCraftedEffects(effects);
        const auto* stored = world.getStore().insert(spell);
        const auto key = *OblivionInventory::sharedKey(stored->mId);
        if (!spells.emplace(key, true).second || !payment->commit())
            throw std::logic_error("Spell ownership or payment changed while publishing an altar spell");
        state->mPlayerSpellOverrides.swap(spells);
        Log(Debug::Info) << "Oblivion spell created: id=" << key.serialize() << " cost=" << quote->mCost
                         << " gold=" << quote->mGold << " effects=" << effects.size();
        payment->notifyConsumed();
        MWBase::Environment::get().getWindowManager()->updateSpellWindow();
        return true;
    }
}
