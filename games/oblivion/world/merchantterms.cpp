#include "merchantterms.hpp"
#include "combatservice.hpp"
#include "game.hpp"
#include "enchanting.hpp"
#include "oblivioncombatdata.hpp"
#include "oblivionprofileservices.hpp"

#include <apps/openmw/mwmechanics/npcstats.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <components/esm3/loadench.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <components/esm4/effectprofiles.hpp>
#include <components/esm4/loadalch.hpp>
#include <components/esm4/loadammo.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadclot.hpp>
#include <components/esm4/loadench.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadmgef.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/esm4/weapontype.hpp>
#include <games/oblivion/rules/crafting.hpp>
#include <games/oblivion/rules/itemvalue.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>

#include <algorithm>
#include <array>
#include <limits>
#include <stdexcept>

namespace MWWorld
{
    namespace
    {
        double apparelBonus(const ESMStore& store, std::span<const ESM4::SpellEffect> effects)
        {
            double bonus = 0;
            for (const auto& effect : effects)
            {
                const auto* definition = oblivionWeaponEffect(store, effect.mId);
                if (!definition || !definition->mData)
                    continue;
                bonus += ESM4::apparelEffectValue(enchantmentFactors(*definition).mBarter, effect.mMagnitude,
                    definition->mData->mFlags & ESM4::EffectProfile::NoMagnitude);
            }
            return bonus;
        }

        std::vector<const ESM4::GameSetting*> costSettings(const ESMStore& store)
        {
            constexpr std::array names{ "fMagicAreaBaseCostMult", "fMagicDurMagBaseCostMult",
                "fMagicCostScale", "fMagicRangeTargetCostMult" };
            std::vector<const ESM4::GameSetting*> settings;
            for (const auto* name : names)
                if (const auto key = store.findEsm4FormKey(name))
                    if (const auto* setting = store.search<ESM4::GameSetting>(*key))
                        settings.push_back(setting);
            return settings;
        }

        float autoCost(const ESMStore& store, std::span<const ESM4::SpellEffect> effects, float fallback)
        {
            try
            {
                return oblivionMagicItemCost(store, effects, costSettings(store)).value_or(fallback);
            }
            catch (const std::invalid_argument&)
            {
                return fallback;
            }
            catch (const std::overflow_error&)
            {
                return fallback;
            }
        }

        float strikeCost(const ESMStore& store, const ESM::FormId& id, bool staff)
        {
            const auto* enchantment = store.get<ESM4::Enchantment>().search(id);
            if (!enchantment || !enchantment->mData)
                return 0;
            const auto& data = *enchantment->mData;
            if (staff || data.mFlags || data.mType != static_cast<unsigned>(OblivionEnchantmentType::Weapon))
                return data.mCost;
            return autoCost(store, enchantment->mEffects, data.mCost);
        }
    }

    float oblivionChargePerUse(const ESMStore& store, const ESM::RefId& id, const ESM4::Weapon& weapon)
    {
        if (const auto* crafted = itemEnchantment(store, id))
            return crafted->mData.mCost;
        return strikeCost(store, weapon.mEnchantment, weapon.mData.type == ESM4::WeaponType::Staff);
    }

    int oblivionItemValue(const ESMStore& store, const ESM::RefId& id, int base)
    {
        const auto native = OblivionProfileServices::nativeItemId(store, id);
        if (const auto* potion = store.get<ESM4::Potion>().search(native))
        {
            if (potion->mEffects.empty()
                || (ESM4::EffectProfile::itemFlags(potion->mItem.flags) & ESM4::EffectProfile::ManualValue))
                return base;
            return ESM4::magicItemValue(0, autoCost(store, potion->mEffects, base));
        }
        if (const auto* weapon = store.get<ESM4::Weapon>().search(native))
        {
            if (const auto* crafted = itemEnchantment(store, id))
                return ESM4::chargedItemValue(base, crafted->mData.mCharge, crafted->mData.mCost);
            if (!weapon->mEnchantment.isZeroOrUnset())
                return ESM4::chargedItemValue(base, weapon->mEnchantmentPoints, oblivionChargePerUse(store, id, *weapon));
        }
        if (const auto* ammo = store.get<ESM4::Ammunition>().search(native); ammo && !ammo->mEnchantment.isZeroOrUnset())
            return ESM4::chargedItemValue(base, ammo->mEnchantmentPoints, strikeCost(store, ammo->mEnchantment, false));
        ESM::FormId enchantment{};
        if (const auto* armor = store.get<ESM4::Armor>().search(native))
            enchantment = armor->mEnchantment;
        else if (const auto* clothing = store.get<ESM4::Clothing>().search(native))
            enchantment = clothing->mEnchantment;
        else
            return base;
        if (const auto* crafted = itemEnchantment(store, id))
            return ESM4::magicItemValue(base, apparelBonus(store, ESM4::readCraftedEffects(crafted->mEffects)));
        if (!enchantment.isZeroOrUnset())
            if (const auto* record = store.get<ESM4::Enchantment>().search(enchantment))
                return ESM4::magicItemValue(base, apparelBonus(store, record->mEffects));
        return base;
    }

    int merchantInvestment(const World& world, const ESM::FormKey& merchant)
    {
        if (const auto* state = Game::findSavedReference(world, merchant))
        {
            const auto it = state->mCustomState.find(InvestmentGoldKey);
            if (it != state->mCustomState.end())
                return static_cast<int>(std::get<std::int64_t>(it->second));
        }
        return 0;
    }

    namespace
    {
        int mercantileRank(const World& world)
        {
            const auto* combat = MWMechanics::combatService(world);
            return combat && combat->findActorValues(ESM::FormKey::dynamic("player", 1))
                ? combat->getPlayerBaseValue(ESM4::AV::Mercantile) : 0;
        }
    }

    int oblivionTradeValue(const World& world, const Ptr& item, bool playerBuys)
    {
        const auto& cls = item.getClass();
        const int price = oblivionItemValue(world.getStore(), item.getCellRef().getRefId(), cls.getValue(item));
        // Merchants ask full value even for damaged stock. Only the price
        // paid to a Novice for selling a damaged item uses its condition.
        if (playerBuys || !cls.hasItemHealth(item) || mercantileRank(world) >= 25)
            return price;
        return ESM4::magicItemValue(0, price * double(cls.getItemNormalizedHealth(item)));
    }

    bool playerTradesAllGoods(const World& world)
    {
        return mercantileRank(world) >= 50;
    }

    int merchantBudget(const World& world, const ESM::FormKey& merchant)
    {
        const auto base = Game::getReferenceBaseKey(world, merchant);
        const auto& store = world.getStore();
        const auto* npc = base ? store.search<ESM4::Npc>(*base) : nullptr;
        if (!npc)
            return 0;
        std::int64_t budget = npc->mBaseConfig.tes4.barterGold;
        budget += merchantInvestment(world, merchant);
        // The master perk follows the buyer. It never becomes part of
        // this shop's investment or the NPC's base barter gold.
        if (mercantileRank(world) >= ESM4::AV::SkillCap)
        {
            const auto id = store.findEsm4FormKey("iPerkExtraBarterGoldMaster");
            const auto* setting = id ? store.search<ESM4::GameSetting>(*id) : nullptr;
            if (const auto* extra = setting ? std::get_if<std::int32_t>(&setting->mData) : nullptr)
                budget += *extra;
        }
        return static_cast<int>(std::clamp<std::int64_t>(budget, 0, std::numeric_limits<int>::max()));
    }

    int merchantBudget(const World& world, const Ptr& merchant)
    {
        return merchant.isEmpty() ? 0 : merchantBudget(world, merchant.getCellRef().getFormKey());
    }

    std::optional<ESM4::BarterTerms> merchantTerms(World& world, const Ptr& merchant)
    {
        if (merchant.isEmpty() || merchant.getType() != ESM::REC_NPC_4)
            return std::nullopt;
        const auto disposition = Game::getDisposition(world, merchant.getCellRef().getFormKey(),
            ESM::FormKey::dynamic("player", 1));
        if (!disposition)
            return std::nullopt;
        const auto stats = [](const Ptr& ptr) {
            const auto& cls = ptr.getClass();
            return ESM4::BarterActor{ cls.getSkill(ptr, ESM::Skill::Mercantile),
                cls.getNpcStats(ptr).getAttribute(ESM::Attribute::Luck).getModified() };
        };
        return ESM4::BarterTerms{ stats(world.getPlayerPtr()), stats(merchant), float(*disposition),
            merchantBudget(world, merchant) };
    }
}
