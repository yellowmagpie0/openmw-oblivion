#include "enchanting.hpp"

#include "game.hpp"
#include "maintenance.hpp"
#include "oblivionprofileservices.hpp"

#include <games/oblivion/audio/menusound.hpp>
#include <games/oblivion/rules/crafting.hpp>
#include <games/oblivion/rules/magicapplication.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <apps/openmw/mwworld/manualref.hpp>
#include <apps/openmw/mwworld/worldmodel.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm3/loadarmo.hpp>
#include <components/esm3/loadclot.hpp>
#include <components/esm3/loadench.hpp>
#include <components/esm3/loadweap.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadclot.hpp>
#include <components/esm4/loadsgst.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/esm4/weapontype.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <components/misc/rng.hpp>

#include <algorithm>
#include <limits>

namespace MWWorld
{
    namespace
    {
        using Kind = ESM4::AltarKind;

        bool supportedEnchantment(const ESM4::SpellEffect& effect)
        {
            return ESM4::supportsTimedMagic(effect) || ESM4::isInstantEquipmentDamage(effect);
        }

        template <class T>
        const T* resolve(const ESMStore& store, const ESM::RefId& item, const ESMStore* incoming)
        {
            return incoming ? store.searchForRestore<T>(item, *incoming) : store.get<T>().search(item);
        }

        std::optional<Kind> eligible(const ESMStore& store, const ESM::RefId& id)
        {
            if (const auto* weapon = store.get<ESM4::Weapon>().search(id))
            {
                if ((ESM4::WeaponType::melee(weapon->mData.type) || weapon->mData.type == ESM4::WeaponType::Bow)
                    && weapon->mEnchantment.isZeroOrUnset())
                    return Kind::Weapon;
            }
            else if (const auto* armor = store.get<ESM4::Armor>().search(id))
            {
                if (armor->mEnchantment.isZeroOrUnset())
                    return Kind::Apparel;
            }
            else if (const auto* clothing = store.get<ESM4::Clothing>().search(id))
            {
                if (clothing->mEnchantment.isZeroOrUnset())
                    return Kind::Apparel;
            }
            return {};
        }
    }

    const ESM::Enchantment* itemEnchantment(const ESMStore& store, const ESM::RefId& id, const ESMStore* incoming)
    {
        if (!id.is<ESM::GeneratedRefId>())
            return nullptr;
        ESM::RefId enchantment;
        if (const auto* weapon = resolve<ESM::Weapon>(store, id, incoming))
            enchantment = weapon->mEnchant;
        else if (const auto* armor = resolve<ESM::Armor>(store, id, incoming))
            enchantment = armor->mEnchant;
        else if (const auto* clothing = resolve<ESM::Clothing>(store, id, incoming))
            enchantment = clothing->mEnchant;
        if (!enchantment.is<ESM::GeneratedRefId>())
            return nullptr;
        const auto* record = resolve<ESM::Enchantment>(store, enchantment, incoming);
        return record && record->mSourceItem.is<ESM::FormId>() ? record : nullptr;
    }

    ESM::RefId equipmentBase(const ESMStore& store, const ESM::RefId& id, const ESMStore* incoming)
    {
        if (const auto* enchantment = itemEnchantment(store, id, incoming))
            return enchantment->mSourceItem;
        return id;
    }

    void validateEquipment(const ESMStore& store, const Ptr& item, float charge, const ESMStore* incoming)
    {
        const bool weapon = item.getType() == ESM::REC_WEAP;
        if (!weapon && item.getType() != ESM::REC_CLOT && item.getType() != ESM::REC_ARMO)
            return;
        const auto id = item.getClass().getEnchantment(item);
        if (!id.is<ESM::GeneratedRefId>())
            return;
        const auto* record = resolve<ESM::Enchantment>(store, id, incoming);
        if (!record)
            throw std::invalid_argument("Missing generated item enchantment");
        if (record->mSourceItem.empty())
            return; // Shared equipment created without a native source.
        const auto& source = record->mSourceItem;
        const auto& data = record->mData;
        const auto effects = ESM4::readCraftedEffects(record->mEffects);
        if (!source.is<ESM::FormId>() || eligible(store, source) != (weapon ? Kind::Weapon : Kind::Apparel)
            || (item.getType() == ESM::REC_ARMO && !store.get<ESM4::Armor>().search(source))
            || (item.getType() == ESM::REC_CLOT && !store.get<ESM4::Clothing>().search(source))
            || data.mType != (weapon ? ESM::Enchantment::WhenStrikes : ESM::Enchantment::ConstantEffect)
            || data.mFlags != 0 || (weapon && (data.mCost < 1 || data.mCharge < data.mCost || data.mCharge > 65535))
            || (!weapon && (data.mCharge || data.mCost)) || charge > data.mCharge
            || effects.empty() || effects.size() > 8
            || !std::ranges::all_of(effects, [weapon](const ESM4::SpellEffect& effect) {
                   return effect.mRange == (weapon ? ESM4::SpellEffect::Touch : ESM4::SpellEffect::Self)
                       && supportedEnchantment(effect);
               }))
            throw std::invalid_argument("Invalid generated equipment source, charge or effects");
    }

    EnchantingMaterials enchantingMaterials(World& world)
    {
        EnchantingMaterials result;
        const auto player = world.getPlayerPtr();
        const auto& store = world.getStore();
        auto& inventory = player.getClass().getInventoryStore(player);
        for (auto it = inventory.begin(); it != inventory.end(); ++it)
        {
            const auto& ref = it->getCellRef();
            const auto& id = ref.getRefId();
            if (!id.is<ESM::FormId>() || ref.getCount() <= 0 || ref.getNativeBoundSource()
                || !ref.getNativeScriptOwner().isNull())
                continue;
            const auto definition = OblivionProfileServices::itemDefinition(store, id, &world);
            if (!definition || definition->mQuestItem)
                continue;
            if (const auto soul = soulPoints(store, *it); soul > 0)
                result.mGems.emplace_back(*it, soul);
            else if (const auto kind = eligible(store, id))
                result.mItems.push_back({ *it, *kind, inventory.isEquipped(*it) });
        }
        return result;
    }

    Sigil sigilStone(World& world, const Ptr& item)
    {
        const auto player = world.getPlayerPtr();
        if (item.isEmpty() || item.getContainerStore() != &player.getClass().getInventoryStore(player)
            || item.getCellRef().getCount() <= 0)
            return {};
        const auto& store = world.getStore();
        const auto* stone = store.get<ESM4::SigilStone>().search(item.getCellRef().getRefId());
        if (!stone || (stone->mFlags & ESM4::Rec_Deleted) || !stone->mData.uses)
            return {};
        return { stone->mEffects, stone->mData.uses };
    }

    std::vector<ESM4::SpellEffect> Sigil::forItem(Kind type) const
    {
        std::vector<ESM4::SpellEffect> result;
        if (type != Kind::Spell)
            for (const auto& entry : mEffects)
                if (entry.mRange == (type == Kind::Apparel ? ESM4::SpellEffect::Self : ESM4::SpellEffect::Touch))
                    result.push_back(entry);
        return result;
    }

    std::optional<ESM4::DesignQuote> sigilQuote(const MagicAltar& altar, const Sigil& stone, Kind type)
    {
        const auto effects = stone.forItem(type);
        if (!std::ranges::all_of(effects, supportedEnchantment))
            return {};
        return ESM4::stoneQuote(type, stone.mUses, altar.mDefinitions, effects, altar.mSettings.mEnchantments);
    }

    void damageEnchantedTargetEquipment(World& world, const Ptr& target, const ESM4::SpellEffect& effect)
    {
        if (!effect.mMagnitude || !ESM4::isInstantEquipmentDamage(effect)
            || !target.getClass().hasInventoryStore(target))
            return;
        auto& inventory = target.getClass().getInventoryStore(target);
        const bool weapon = effect.mId == ESM::fourCC("DIWE");
        // Select a worn item, counting multi-slot armor only once. The hit
        // has already committed any ordinary weapon and shield wear.
        std::vector<std::pair<Ptr, float>> items;
        for (auto it = inventory.begin(); it != inventory.end(); ++it)
        {
            const auto& ref = it->getCellRef();
            if (it->getType() != (weapon ? ESM::REC_WEAP : ESM::REC_ARMO) || !inventory.isEquipped(*it)
                || ref.getCount() != 1 || ref.getNativeBoundSource() || !ref.supportsNativeItemCondition())
                continue;
            const auto def = OblivionProfileServices::itemDefinition(world.getStore(), ref.getRefId(), &world);
            if (!def || !def->mMaxCondition)
                continue;
            if (const float condition = ref.getItemCondition(def->mMaxCondition); condition > 0)
                items.emplace_back(*it, condition);
        }
        if (items.empty())
            return;
        const auto& [gear, before] = items[items.size() == 1 ? 0 : Misc::Rng::rollDice(items.size(), world.getPrng())];
        const float after = std::max(0.f, before - effect.mMagnitude);
        gear.getCellRef().setNativeItemCondition(after);
        Log(Debug::Info) << "Oblivion disintegration: item=" << gear.getCellRef().getRefId()
                         << " condition=" << before << "->" << after;
        if (after == 0)
            inventory.unequipItem(gear);
    }

    bool enchantItem(World& world, const Ptr& item, const Ptr& material, std::string name,
        std::span<const ESM4::SpellEffect> effects, const ESM4::DesignQuote& expected)
    {
        Misc::StringUtils::trim(name);
        const auto player = world.getPlayerPtr();
        if (name.empty() || name.size() > 1024 || name.find('\0') != std::string::npos || item.isEmpty()
            || material.isEmpty())
            return false;

        const auto materials = enchantingMaterials(world);
        const auto selected = std::ranges::find(materials.mItems, item, &Enchantable::mItem);
        if (selected == materials.mItems.end())
            return false;
        const auto kind = selected->mKind;
        const auto altar = magicAltar(world);
        const auto stone = sigilStone(world, material);
        const auto gem = std::ranges::find_if(materials.mGems, [&](const auto& pair) { return pair.first == material; });
        const int soul = gem == materials.mGems.end() ? 0 : gem->second;
        if (soul && Game::isInCombat(world, player).value_or(false))
            return false;
        const auto quote = soul ? ESM4::designQuote(kind, soul, altar.mKnown, effects, altar.mSettings)
                                : sigilQuote(altar, stone, kind);
        if (!quote || *quote != expected || !quote->mAffordableCharge || quote->mGold > altar.mGold
            || effects.empty() || effects.size() > 8)
            return false;
        auto saved = ESM4::storeCraftedEffects(effects);
        if (!soul && saved.mList != ESM4::storeCraftedEffects(stone.forItem(kind)).mList)
            return false;

        const auto& source = item.getCellRef();
        auto& inventory = player.getClass().getInventoryStore(player);
        std::optional<int> previousSlot;
        if (selected->mEquipped)
        {
            for (int i = 0; i != InventoryStore::Slots; ++i)
            {
                const auto it = inventory.getSlot(i);
                if (it != inventory.end() && *it == item)
                {
                    previousSlot = i;
                    break;
                }
            }
        }
        const auto hotkeys = Game::playerItemHotkeys(world);
        std::vector<std::unique_ptr<InventoryStore::PreparedItemRemoval>> debits;
        auto& store = world.getStore();
        const bool reusable = soul && reusableSoulGem(store, material);
        if (reusable)
            inventory.unstack(material, 1);
        debits.push_back(inventory.prepareItemRemoval(item, 1));
        if (!reusable)
            debits.push_back(inventory.prepareItemRemoval(material, 1));
        const auto itemDebits = debits.size();
        if (quote->mGold)
            debits.push_back(inventory.prepareItemRemoval(ContainerStore::sGoldId, quote->mGold));
        const auto valid = [&] {
            if (reusable && (material.getContainerStore() != &inventory || material.getCellRef().getCount() != 1
                    || soulPoints(store, material) != soul))
                return false;
            for (std::size_t i = 0; i < debits.size(); ++i)
                if (debits[i]->getCount() != (i < itemDebits ? 1 : quote->mGold) || !debits[i]->isValid()
                    || (i && debits[i]->depletesEquipment()))
                    return false;
            return true;
        };
        if (!valid())
            return false;

        ESM::Enchantment enchantment{};
        enchantment.mSourceItem = source.getRefId();
        enchantment.mData.mType = kind == Kind::Weapon ? ESM::Enchantment::WhenStrikes : ESM::Enchantment::ConstantEffect;
        enchantment.mData.mCost = quote->mCost;
        enchantment.mData.mCharge = kind == Kind::Weapon ? (soul ? soul : quote->mCost * quote->mUses) : 0;
        enchantment.mEffects = std::move(saved);
        const auto enchantmentId = store.insert(enchantment)->mId;
        const auto copyItem = [&]<class T>() {
            auto record = *item.get<T>()->mBase;
            record.mName = name;
            record.mEnchant = enchantmentId;
            record.mData.mEnchant = enchantment.mData.mCharge;
            return store.insert(record)->mId;
        };
        const auto id = item.getType() == ESM::REC_WEAP ? copyItem.template operator()<ESM::Weapon>()
            : item.getType() == ESM::REC_ARMO ? copyItem.template operator()<ESM::Armor>()
                                              : copyItem.template operator()<ESM::Clothing>();
        ManualRef prototype(store, id);
        auto& ref = prototype.getPtr().getCellRef();
        if (const auto condition = source.getNativeItemCondition())
            ref.setNativeItemCondition(*condition);
        if (kind == Kind::Weapon)
        {
            ref.setEnchantmentCharge(enchantment.mData.mCharge);
            ref.setNativeWeaponPoison(source.getNativeWeaponPoison());
        }
        ref.setOwner(source.getOwner());
        ref.setNativeOwnershipGlobal(source.getNativeOwnershipGlobal());
        ref.setNativeOwnershipRank(source.getNativeOwnershipRank());
        ref.setNativeItemScale(source.getNativeItemScale());
        auto addition = inventory.prepareItemAddition(prototype.getPtr(), 1);
        std::vector<Ptr> inserted{ addition->getItem() };
        auto registration = MWBase::Environment::get().getWorldModel()->preparePtrReplacement({}, inserted);
        if (!registration.isValid() || !addition->isValid() || !valid())
            return false;
        // Every prepared removal guards the same equipment slots. Only the
        // first debit can clear one, so consume it last, before any callbacks.
        for (auto debit = debits.rbegin(); debit != debits.rend(); ++debit)
            if (!(*debit)->commit())
                throw std::logic_error("Enchanting debit changed during publication");
        if (reusable)
            material.getCellRef().setNativeSoulLevel(0);
        const auto created = addition->commit();
        if (created.isEmpty())
            throw std::logic_error("Enchanted item changed during publication");
        registration.commit();
        if (previousSlot)
            for (auto it = inventory.begin(); it != inventory.end(); ++it)
                if (*it == created)
                {
                    inventory.equip(*previousSlot, it);
                    break;
                }
        if (hotkeys && (previousSlot || !inventory.count(enchantment.mSourceItem)))
            for (std::size_t i = 0; i < hotkeys->size(); ++i)
                if ((*hotkeys)[i] == enchantment.mSourceItem)
                    Game::setPlayerHotkey(world, id, static_cast<int>(i));
        Log(Debug::Info) << "Oblivion item enchanted: id=" << id << " source=" << enchantment.mSourceItem
                         << " charge=" << enchantment.mData.mCharge << " cost=" << quote->mCost
                         << " gold=" << quote->mGold << " effects=" << effects.size() << " sigil=" << !soul;
        for (const auto& debit : debits)
            debit->notifyConsumed();
        addition->notify();
        Oblivion::playMenuSound(store, "UIItemEnchant");
        return true;
    }
}
