#include "enchanting.hpp"
#include "maintenance.hpp"

#include "combatservice.hpp"
#include "game.hpp"
#include "oblivionprofileservices.hpp"
#include "oblivionroles.hpp"
#include <games/oblivion/audio/menusound.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <games/oblivion/mechanics/services.hpp>
#include <games/oblivion/rules/maintenance.hpp>

#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwmechanics/servicerules.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadslgm.hpp>
#include <components/esm4/loadweap.hpp>

#include <limits>
#include <set>

namespace MWWorld
{
    namespace
    {
        template <class T>
        T setting(const ESMStore& store, std::string_view editorId, T fallback)
        {
            const auto key = store.findEsm4FormKey(editorId);
            const auto* record = key ? store.search<ESM4::GameSetting>(*key) : nullptr;
            const auto* value = record ? std::get_if<T>(&record->mData) : nullptr;
            return value ? *value : fallback;
        }

        bool enchanted(const ESMStore& store, const ESM::RefId& id)
        {
            if (itemEnchantment(store, id))
                return true;
            if (const auto* weapon = store.get<ESM4::Weapon>().search(id))
                return !weapon->mEnchantment.isZeroOrUnset();
            const auto* armor = store.get<ESM4::Armor>().search(id);
            return armor && !armor->mEnchantment.isZeroOrUnset();
        }

        bool paid(Maintenance mode)
        {
            return mode == Maintenance::Repair || mode == Maintenance::Recharge;
        }

        int soulValue(const ESMStore& store, unsigned level)
        {
            constexpr std::string_view levels[]{ "iSoulLevelValuePetty", "iSoulLevelValueLesser",
                "iSoulLevelValueCommon", "iSoulLevelValueGreater", "iSoulLevelValueGrand" };
            return level > 0 && level <= std::size(levels) ? setting(store, levels[level - 1], 0) : 0;
        }
    }

    int soulPoints(const ESMStore& store, const Ptr& gem)
    {
        if (gem.isEmpty())
            return 0;
        const auto* record = store.get<ESM4::SoulGem>().search(gem.getCellRef().getRefId());
        return record && record->mSoul <= record->mSoulCapacity ? soulValue(store, record->mSoul) : 0;
    }

    int soulCapacity(const ESMStore& store, const Ptr& gem)
    {
        if (gem.isEmpty())
            return 0;
        const auto* record = store.get<ESM4::SoulGem>().search(gem.getCellRef().getRefId());
        return record ? soulValue(store, record->mSoulCapacity) : 0;
    }

    std::optional<MaintenanceList> serviceItems(World& world, Maintenance mode, const Ptr& provider)
    {
        if (provider.isEmpty() || provider.getCellRef().getCount() <= 0)
            return {};
        const auto& store = world.getStore();
        const auto player = world.getPlayerPtr();
        auto& inventory = player.getClass().getInventoryStore(player);
        const bool repair = mode == Maintenance::Hammer || mode == Maintenance::Repair;
        MaintenanceList list;
        int armorer = 0;
        if (paid(mode))
        {
            const auto flag = repair ? ESM::NPC::Repair : ESM::NPC::Enchanting;
            if (provider.getType() != ESM::REC_NPC_4 || provider.getClass().getCreatureStats(provider).isDead()
                || !(provider.get<ESM4::Npc>()->mBase->mAIData.aiFlags & flag))
                return {};
            list.mFunds = inventory.count(ContainerStore::sGoldId);
        }
        else
        {
            if (provider.getContainerStore() != &inventory || provider.getCellRef().getNativeBoundSource()
                || Game::isInCombat(world, player).value_or(false))
                return {};
            list.mFunds = provider.getCellRef().getCount();
            if (repair)
            {
                const auto* hammer = store.get<ESM4::MiscItem>().search(provider.getCellRef().getRefId());
                const auto* combat = MWMechanics::combatService(world);
                if (!combat || !hammer || OblivionRole::classify(*hammer) != OblivionRole::MiscRole::RepairHammer)
                    return {};
                armorer = combat->getPlayerIntegerValue(ESM4::AV::Armorer);
            }
            else if ((list.mSoul = soulPoints(store, provider)) <= 0)
                return {};
        }

        const float rechargeGold = setting(store, "fRechargeGoldMult", 1.f);
        for (auto it = inventory.begin(); it != inventory.end(); ++it)
        {
            const auto item = *it;
            const auto& ref = item.getCellRef();
            const int count = ref.getCount();
            if (count < 1 || ref.getNativeBoundSource() || !ref.supportsNativeItemCondition())
                continue;
            const auto definition = OblivionProfileServices::itemDefinition(store, ref.getRefId());
            if (!definition || (definition->mType != ESM4::InventoryItemType::Weapon
                    && (!repair || definition->mType != ESM4::InventoryItemType::Armor)))
                continue;
            const auto& def = *definition;
            const float maximum = repair ? static_cast<float>(def.mMaxCondition) : def.mMaxCharge;
            const float current = repair ? ref.getItemCondition(maximum) : ref.getEnchantmentCharge();
            const float cap = repair ? static_cast<float>(ESM4::repairLimit(def.mMaxCondition, armorer)) : maximum;
            if (maximum <= 0 || current < 0 || current >= cap || !std::isfinite(current))
                continue;

            int price = 0;
            if (paid(mode))
            {
                price = repair ? ESM4::repairCost(std::max(1, def.mValue), static_cast<int>(current), def.mMaxCondition)
                               : ESM4::rechargeCost(current, maximum, rechargeGold);
                if (price <= 0 || price > std::numeric_limits<int>::max() / count)
                    continue;
                price *= count;
            }
            const bool available = mode != Maintenance::Hammer || (ref.getNativeScriptOwner().isNull()
                && (ESM4::canRepairEnchantment(armorer) || !enchanted(store, ref.getRefId())));
            list.mItems.push_back({ item, current, maximum, count, price, available });
        }
        return list;
    }

    bool serviceInventory(World& world, Maintenance mode, const Ptr& provider, std::span<const ServiceItem> orders)
    {
        // The modal confirmation can outlive the quote. Validate each
        // physical stack again and reject duplicate rows before any payment.
        if (orders.empty() || (orders.size() > 1 && mode != Maintenance::Repair))
            return false;
        const auto list = serviceItems(world, mode, provider);
        if (!list)
            return false;
        std::set<const CellRef*> seen;
        int total = 0;
        for (const auto& order : orders)
        {
            if (!order.mEnabled || std::ranges::find(list->mItems, order) == list->mItems.end()
                || !seen.insert(&order.mItem.getCellRef()).second || order.mPrice > list->mFunds - total)
                return false;
            total += order.mPrice;
        }
        const auto player = world.getPlayerPtr();
        auto& inventory = player.getClass().getInventoryStore(player);
        const auto item = orders.front().mItem;
        if (!paid(mode) && orders.front().mCount > 1)
            inventory.unstack(item);
        if (mode == Maintenance::Hammer)
        {
            Oblivion::services().mRepair(world, player, provider, item);
            return item.getCellRef().getItemCondition(orders.front().mMaximum) > orders.front().mCurrent;
        }

        const bool repair = mode == Maintenance::Repair;
        std::vector<CellRef> prepared;
        prepared.reserve(orders.size());
        for (const auto& order : orders)
        {
            auto& staged = prepared.emplace_back(order.mItem.getCellRef());
            if (repair)
                staged.setNativeItemCondition(order.mMaximum);
            else if (mode == Maintenance::Soul)
            {
                const auto next = ESM4::applySoul(order.mCurrent, order.mMaximum, list->mSoul);
                if (!next)
                    return false;
                staged.setEnchantmentCharge(*next);
            }
            else
                staged.setEnchantmentCharge(order.mMaximum);
        }

        auto payment = paid(mode) ? inventory.prepareItemRemoval(ContainerStore::sGoldId, total)
                                  : inventory.prepareItemRemoval(provider, 1);
        if (payment->getCount() != (paid(mode) ? total : 1) || !payment->isValid() || !payment->commit())
            return false;
        for (std::size_t i = 0; i < orders.size(); ++i)
        {
            auto& ref = orders[i].mItem.getCellRef();
            if (!(repair ? ref.swapNativeItemCondition(prepared[i]) : ref.swapNativeEnchantmentCharge(prepared[i])))
                throw std::logic_error("Invalid prepared native item service");
        }
        Log(Debug::Info) << "TES4 equipment service: repair=" << repair << " stacks=" << orders.size()
                         << " price=" << total << " soul=" << list->mSoul;
        payment->notify();
        if (repair)
            Oblivion::playMenuSound(world.getStore(), "UIArmorWeaponRepair");
        return true;
    }
}
