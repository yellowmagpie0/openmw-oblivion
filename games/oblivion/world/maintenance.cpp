#include "enchanting.hpp"
#include "maintenance.hpp"

#include "combatservice.hpp"
#include "game.hpp"
#include "oblivionprofileservices.hpp"
#include <games/oblivion/state/miscstats.hpp>
#include <games/oblivion/world/runtimestorage.hpp>
#include "oblivionroles.hpp"
#include <games/oblivion/audio/menusound.hpp>
#include <games/oblivion/classes/oblivionmiscconsumables.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <games/oblivion/mechanics/services.hpp>
#include <games/oblivion/rules/maintenance.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/luamanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwmechanics/servicerules.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/worldmodel.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadslgm.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/misc/strings/algorithm.hpp>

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

    }

    int soulValue(const ESMStore& store, unsigned level)
    {
        constexpr std::string_view levels[]{ "iSoulLevelValuePetty", "iSoulLevelValueLesser",
            "iSoulLevelValueCommon", "iSoulLevelValueGreater", "iSoulLevelValueGrand" };
        return level > 0 && level <= std::size(levels) ? setting(store, levels[level - 1], 0) : 0;
    }

    int soulPoints(const ESMStore& store, const Ptr& gem)
    {
        if (gem.isEmpty())
            return 0;
        const auto* record = store.get<ESM4::SoulGem>().search(gem.getCellRef().getRefId());
        if (!record)
            return 0;
        const auto level = record->mSoul ? record->mSoul : gem.getCellRef().getNativeSoulLevel();
        return level <= record->mSoulCapacity ? soulValue(store, level) : 0;
    }

    int soulCapacity(const ESMStore& store, const Ptr& gem)
    {
        if (gem.isEmpty())
            return 0;
        const auto* record = store.get<ESM4::SoulGem>().search(gem.getCellRef().getRefId());
        return record ? soulValue(store, record->mSoulCapacity) : 0;
    }

    bool reusableSoulGem(const ESMStore& store, const Ptr& gem)
    {
        if (gem.isEmpty() || !gem.getCellRef().getNativeSoulLevel())
            return false;
        const auto* record = store.get<ESM4::SoulGem>().search(gem.getCellRef().getRefId());
        return record && Misc::StringUtils::ciEqual(record->mEditorId, "AzurasStar");
    }

    void captureSoul(World& world, const ESM::FormKey& victimBase)
    {
        const auto& store = world.getStore();
        const auto* creature = store.search<ESM4::Creature>(victimBase);
        const bool npc = !creature && store.search<ESM4::Npc>(victimBase);
        const std::uint8_t level = creature ? creature->mData.soul : npc ? 5 : 0;
        if (!level || level > 5)
            return;

        const auto player = world.getPlayerPtr();
        auto& inventory = player.getClass().getInventoryStore(player);
        Ptr chosen;
        unsigned best = std::numeric_limits<unsigned>::max();
        for (auto it = inventory.begin(); it != inventory.end(); ++it)
        {
            const auto& ref = it->getCellRef();
            if (ref.getCount() <= 0 || ref.getNativeSoulLevel() || ref.getNativeBoundSource()
                || !ref.getNativeScriptOwner().isNull() || !ref.getRefId().is<ESM::FormId>())
                continue;
            const auto* gem = store.get<ESM4::SoulGem>().search(ref.getRefId());
            if (!gem || gem->mSoul || (gem->mFlags & ESM4::Rec_Deleted))
                continue;
            const auto def = OblivionProfileServices::itemDefinition(store, ref.getRefId(), &world);
            if (!def || def->mQuestItem)
                continue;
            const bool black = Misc::StringUtils::ciEqual(gem->mEditorId, "BlackSoulGem")
                || Misc::StringUtils::ciEqual(gem->mEditorId, "BlackSoulGemGrand");
            const auto priority = ESM4::soulGemPriority(level, npc, gem->mSoulCapacity, black,
                Misc::StringUtils::ciEqual(gem->mEditorId, "AzurasStar"));
            if (priority && *priority < best)
            {
                best = *priority;
                chosen = *it;
            }
        }
        auto* windows = MWBase::Environment::get().getWindowManagerOrNull();
        if (chosen.isEmpty())
        {
            const auto message = setting(store, "sSoulGemTooSmall", std::string{});
            if (windows && !message.empty())
                windows->messageBox(message);
            return;
        }

        // Keep the captured soul attached to one stack, including its owner.
        inventory.unstack(chosen, 1);
        chosen.getCellRef().setNativeSoulLevel(level);
        ESM4::incrementPlayerStat(activeSnapshot(world), ESM4::MiscStat::SoulsTrapped);
        Log(Debug::Info) << "Oblivion soul captured: victim=" << victimBase.serialize()
                         << " gem=" << chosen.getCellRef().getRefId() << " level=" << unsigned(level);
        inventory.restack(chosen);
        if (windows)
            Oblivion::playMenuSound(store, "ITMSoulTrap");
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
                || (repair && Game::isInCombat(world, player).value_or(false)))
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
            else if (mode == Maintenance::Varla)
            {
                if (ayleidStone(world, provider) != AyleidStone::Varla || player.getClass().getCreatureStats(player).isDead())
                    return {};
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
        const bool varla = mode == Maintenance::Varla;
        if (orders.empty() || (orders.size() > 1 && mode != Maintenance::Repair && !varla))
            return false;
        const auto list = serviceItems(world, mode, provider);
        if (!list || (varla && list->mItems.size() != orders.size()))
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
        // A hammer or gem targets one physical item. A Varla Stone
        // restores every eligible stack, including repeated weapons.
        if (!paid(mode) && !varla && orders.front().mCount > 1)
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

        std::unique_ptr<InventoryStore::PreparedItemRemoval> payment;
        if (mode == Maintenance::Soul && reusableSoulGem(world.getStore(), provider))
        {
            inventory.unstack(provider, 1);
            provider.getCellRef().setNativeSoulLevel(0);
        }
        else
        {
            payment = paid(mode) ? inventory.prepareItemRemoval(ContainerStore::sGoldId, total)
                                 : inventory.prepareItemRemoval(provider, 1);
            if (varla)
                MWBase::Environment::get().getWorldModel()->registerPtr(provider);
            if (payment->getCount() != (paid(mode) ? total : 1) || !payment->isValid() || !payment->commit())
                return false;
        }
        for (std::size_t i = 0; i < orders.size(); ++i)
        {
            auto& ref = orders[i].mItem.getCellRef();
            if (!(repair ? ref.swapNativeItemCondition(prepared[i]) : ref.swapNativeEnchantmentCharge(prepared[i])))
                throw std::logic_error("Invalid prepared native item service");
        }
        Log(Debug::Info) << "TES4 equipment service: repair=" << repair << " stacks=" << orders.size()
                         << " price=" << total << " soul=" << list->mSoul;
        if (varla)
            MWBase::Environment::get().getLuaManager()->itemConsumed(provider, player);
        if (payment)
            payment->notify();
        if (repair)
            Oblivion::playMenuSound(world.getStore(), "UIArmorWeaponRepair");
        return true;
    }
}
