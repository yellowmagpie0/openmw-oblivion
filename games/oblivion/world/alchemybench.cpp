#include "alchemybench.hpp"

#include "combatservice.hpp"
#include "game.hpp"
#include "oblivionactorstats.hpp"
#include <games/oblivion/state/miscstats.hpp>
#include <games/oblivion/world/runtimestorage.hpp>

#include <games/oblivion/audio/menusound.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <apps/openmw/mwworld/manualref.hpp>
#include <apps/openmw/mwworld/worldmodel.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm3/loadalch.hpp>
#include <components/esm3/loadappa.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <components/esm4/effectprofiles.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadingr.hpp>
#include <components/misc/strings/algorithm.hpp>

#include <algorithm>
#include <map>

namespace MWWorld
{
    ESM4::AlchemyBench alchemySettings(const ESMStore& store)
    {
        ESM4::AlchemyBench bench;
        const auto readSetting = [&](std::string_view name, float& field) {
            const auto id = store.findEsm4FormKey(name);
            const auto* record = id ? store.search<ESM4::GameSetting>(*id) : nullptr;
            if (record && !(record->mFlags & ESM4::Rec_Deleted))
                if (const auto* value = std::get_if<float>(&record->mData))
                    field = *value;
        };
        readSetting("fMagicCostScale", bench.mCostScale);
        readSetting("fMagicDurMagBaseCostMult", bench.mDurationMultiplier);
        readSetting("fPotionGoldValueMult", bench.mGoldMultiplier);
        readSetting("fPotionT1AleMagMult", bench.mAlembicMagnitude);
        readSetting("fPotionT1AleDurMult", bench.mAlembicDuration);
        readSetting("fPotionT2AleDurMult", bench.mAlembicDurationOnly);
        readSetting("fPotionT3AleMagMult", bench.mAlembicMagnitudeOnly);
        readSetting("fPotionT1CalDurMult", bench.mCalcinatorDuration);
        readSetting("fPotionT1RetDurMult", bench.mRetortDuration);
        return bench;
    }

    AlchemyKit availableAlchemy(World& world)
    {
        AlchemyKit kit;
        auto* combat = MWMechanics::combatService(world);
        if (!combat)
            return kit;
        const auto& store = world.getStore();
        const auto player = world.getPlayerPtr();
        auto& inventory = player.getClass().getInventoryStore(player);
        auto& bench = kit.mBench;
        bench = alchemySettings(store);
        bench.mSkill = combat->getPlayerValue(ESM4::AV::Alchemy);
        bench.mLuck = combat->getPlayerValue(ESM4::AV::Luck);
        bench.mThresholds = resolveOblivionFatigueSettings(store).mMastery.mMinimumSkill;
        std::map<unsigned, const ESM4::EffectSettingData*> definitions;
        const auto& settings = store.get<ESM4::EffectSetting>();
        for (const auto& setting : settings)
            if (setting.mEffectCode && setting.mData && !(setting.mFlags & ESM4::Rec_Deleted)
                && settings.search(setting.mId) == &setting)
                definitions[*setting.mEffectCode] = &*setting.mData;
        for (auto item : inventory)
        {
            if (item.getCellRef().getCount() <= 0 || item.getCellRef().getNativeBoundSource())
                continue;
            if (item.getType() == ESM::REC_APPA)
            {
                const auto& data = item.get<ESM::Apparatus>()->mBase->mData;
                const auto index = static_cast<std::size_t>(data.mType);
                if (index < bench.mQuality.size() && data.mQuality > bench.mQuality[index])
                {
                    bench.mQuality[index] = data.mQuality;
                    kit.mApparatus[index] = item;
                }
                continue;
            }
            if (item.getType() != ESM::REC_INGR)
                continue;
            const auto id = item.getCellRef().getRefId();
            const auto* ingredient = store.get<ESM4::Ingredient>().search(id);
            if (!ingredient || (ingredient->mFlags & (ESM4::Rec_Deleted | ESM4::Rec_Persistent)))
                continue;
            ESM4::AlchemyIngredient source{ id, ingredient->mData.weight, {} };
            for (const auto& effect : ingredient->mEffects)
            {
                const auto setting = definitions.find(effect.mId);
                if (setting == definitions.end() || effect.mScriptEffect)
                {
                    // An unavailable effect still occupies its mastery slot.
                    source.mEffects.emplace_back();
                    continue;
                }
                const auto& data = *setting->second;
                const auto actor = data.mFlags & ESM4::EffectProfile::StaticActorValue
                    ? data.mAssociatedData : effect.mActorValue;
                source.mEffects.push_back({ effect.mId, actor, data.mFlags, data.mBaseCost });
            }
            kit.mIngredients.push_back({ item, std::move(source) });
        }
        return kit;
    }

    ESM4::AlchemyResult AlchemyKit::mixture(std::span<const Ptr> selected) const
    {
        std::vector<ESM4::AlchemyIngredient> ingredients;
        for (const auto& item : selected)
        {
            if (item.isEmpty())
                continue;
            const auto it = std::ranges::find(mIngredients, item, &Ingredient::mItem);
            if (it == mIngredients.end())
                return {};
            ingredients.push_back(it->mRecipe);
        }
        return ESM4::mixIngredients(mBench, ingredients);
    }

    bool createMixture(World& world, std::span<const Ptr> selected, std::string name, const ESM4::AlchemyResult& quote)
    {
        Misc::StringUtils::trim(name);
        if (name.empty() || name.size() > 1024 || quote.mEffects.empty())
            return false;
        const auto mixture = availableAlchemy(world).mixture(selected);
        if (mixture.mEffects.empty() || mixture.mPoison != quote.mPoison
            || mixture.mWeight != quote.mWeight || mixture.mValue != quote.mValue)
            return false;
        ESM::Potion potion;
        potion.blank();
        potion.mName = std::move(name);
        potion.mData.mValue = mixture.mValue;
        potion.mData.mWeight = mixture.mWeight;
        potion.mData.mFlags = mixture.mPoison ? ESM::Potion::OblivionPoison : ESM::Potion::OblivionMixture;
        potion.mModel = mixture.mPoison ? "Clutter/Potions/PotionPoison.nif" : "Clutter/Potions/Potion01.nif";
        potion.mIcon = mixture.mPoison ? "Clutter/Potions/IconPotionPoison01.dds" : "Clutter/Potions/IconPotion01.dds";
        potion.mEffects = ESM4::storeCraftedEffects(mixture.mEffects);
        if (potion.mEffects.mList != ESM4::storeCraftedEffects(quote.mEffects).mList)
            return false;

        const auto player = world.getPlayerPtr();
        auto& inventory = player.getClass().getInventoryStore(player);
        std::vector<std::unique_ptr<InventoryStore::PreparedItemRemoval>> debits;
        for (const auto& item : selected)
        {
            if (item.isEmpty())
                continue;
            auto removal = inventory.prepareItemRemoval(item, 1);
            if (removal->getCount() != 1 || removal->depletesEquipment() || !removal->isValid())
                return false;
            debits.emplace_back(std::move(removal));
        }

        auto& store = world.getStore();
        const ESM::Potion* record = nullptr;
        for (const auto& existing : store.get<ESM::Potion>())
            if (existing.mId.is<ESM::GeneratedRefId>() && existing.mScript.empty()
                && existing.mName == potion.mName && existing.mData.mFlags == potion.mData.mFlags
                && existing.mData.mValue == potion.mData.mValue && existing.mData.mWeight == potion.mData.mWeight
                && existing.mEffects.mList == potion.mEffects.mList)
            {
                record = &existing;
                break;
            }
        if (!record)
            record = store.insert(potion);
        ManualRef prototype(store, record->mId);
        auto addition = inventory.prepareItemAddition(prototype.getPtr(), 1);
        std::vector<Ptr> inserted;
        if (addition->needsRegistration())
            inserted.push_back(addition->getItem());
        auto registration = MWBase::Environment::get().getWorldModel()->preparePtrReplacement({}, inserted);
        if (!registration.isValid() || !addition->isValid()
            || !std::ranges::all_of(debits, [](const auto& debit) { return debit->isValid(); }))
            return false;
        // Mixing rejects repeated bases and equipment. All of these tokens
        // therefore refer to disjoint stacks, and no listeners run mid-batch.
        for (const auto& debit : debits)
            if (!debit->commit())
                throw std::logic_error("Ingredient stack changed during prepared alchemy transaction");
        if (addition->commit().isEmpty())
            throw std::logic_error("Mixture changed during prepared alchemy transaction");
        registration.commit();
        ESM4::incrementPlayerStat(activeSnapshot(world), ESM4::MiscStat::PotionsMade);
        Log(Debug::Info) << "Oblivion mixture created: " << record->mId << " ingredients=" << debits.size()
                         << " effects=" << mixture.mEffects.size() << " poison=" << mixture.mPoison;
        Game::usePlayerSkill(world, ESM4::AV::Alchemy, 0);
        for (const auto& debit : debits)
            debit->notifyConsumed();
        addition->notify();
        Oblivion::playMenuSound(store, "UIPotionCreate");
        return true;
    }
}
