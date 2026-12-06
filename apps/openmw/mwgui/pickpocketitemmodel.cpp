#include "pickpocketitemmodel.hpp"

#include <set>

#include <components/esm3/loadskil.hpp>
#include <components/esm4/combatsettings.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadclas.hpp>
#include <components/esm4/loadfact.hpp>
#include <components/esm4/loadclot.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadnpc.hpp>

#include "../mwworld/esmstore.hpp"
#include "../mwworld/inventorystore.hpp"
#include "../mwworld/worldimp.hpp"
#include "../mwmechanics/npcstats.hpp"
#include <components/misc/rng.hpp>

#include "../mwmechanics/actorutil.hpp"
#include "../mwmechanics/creaturestats.hpp"
#include "../mwmechanics/pickpocket.hpp"

#include "../mwworld/class.hpp"

#include "../mwbase/environment.hpp"
#include "../mwbase/mechanicsmanager.hpp"
#include "../mwbase/windowmanager.hpp"
#include "../mwbase/world.hpp"

namespace MWGui
{

    namespace
    {
        bool nativeItemAllowed(const ItemStack& stack, ESM4::PickpocketDirection direction, bool drawn = false)
        {
            const auto& item = stack.mBase;
            const auto& store = *MWBase::Environment::get().getESMStore();
            const auto id = item.getCellRef().getRefId();
            const auto* armor = store.get<ESM4::Armor>().search(id);
            const auto* clothing = store.get<ESM4::Clothing>().search(id);
            const bool playable = !(armor && (armor->mGeneralFlags & ESM4::Armor::TES4_NonPlayable))
                && !(clothing && ((clothing->mClothingFlags >> 16) & ESM4::Armor::TES4_NonPlayable));
            return ESM4::pickpocketItemDecision({ direction, playable, stack.mType == ItemStack::Type_Equipped,
                item.getCellRef().getNativeBoundSource().has_value(), bool(stack.mFlags & ItemStack::Flag_Quest),
                drawn, item.getClass().getWeight(item) }) == ESM4::PickpocketItemDecision::Allowed;
        }
    }

    PickpocketItemModel::PickpocketItemModel(
        const MWWorld::Ptr& actor, std::unique_ptr<ItemModel> sourceModel, bool hideItems)
        : mActor(actor)
        , mPickpocketDetected(false)
    {
        MWWorld::Ptr player = MWMechanics::getPlayer();
        mSourceModel = std::move(sourceModel);
        mNative = mActor.getType() == ESM::REC_NPC_4
            && MWBase::Environment::get().getWorld()->getGameProfile() == ESM::GameProfile::Oblivion;
        if (mNative)
            return;
        float chance = player.getClass().getSkill(player, ESM::Skill::Sneak);

        mSourceModel->update();
        // build list of items that player is unable to find when attempts to pickpocket.
        if (hideItems)
        {
            auto& prng = MWBase::Environment::get().getWorld()->getPrng();
            for (size_t i = 0; i < mSourceModel->getItemCount(); ++i)
            {
                if (Misc::Rng::roll0to99(prng) > chance)
                    mHiddenItems.push_back(mSourceModel->getItem(static_cast<ModelIndex>(i)));
            }
        }
    }

    bool PickpocketItemModel::allowedToUseItems() const
    {
        return false;
    }

    ItemStack PickpocketItemModel::getItem(ModelIndex index)
    {
        if (index < 0)
            throw std::runtime_error("Invalid index supplied");
        if (mItems.size() <= static_cast<size_t>(index))
            throw std::runtime_error("Item index out of range");
        return mItems[index];
    }

    size_t PickpocketItemModel::getItemCount()
    {
        return mItems.size();
    }

    void PickpocketItemModel::update()
    {
        mSourceModel->update();
        mItems.clear();
        for (size_t i = 0; i < mSourceModel->getItemCount(); ++i)
        {
            const ItemStack& item = mSourceModel->getItem(static_cast<ModelIndex>(i));

            if (mNative)
            {
                if (nativeItemAllowed(item, ESM4::PickpocketDirection::Take))
                    mItems.push_back(item);
                continue;
            }

            // Bound items may not be stolen
            if (item.mFlags & ItemStack::Flag_Bound)
                continue;

            if (std::find(mHiddenItems.begin(), mHiddenItems.end(), item) == mHiddenItems.end()
                && item.mType != ItemStack::Type_Equipped)
                mItems.push_back(item);
        }
    }

    bool PickpocketItemModel::onDropItem(const MWWorld::Ptr& item, int count)
    {
        if (mNative)
        {
            mUntouched = false;
            const auto player = MWMechanics::getPlayer();
            auto& inventory = player.getClass().getInventoryStore(player);
            const auto weapon = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
            const ItemStack stack(item, this, count);
            const bool drawn = player.getClass().getCreatureStats(player).getDrawState() == MWMechanics::DrawState::Weapon
                && weapon != inventory.end() && *weapon == item;
            return nativeItemAllowed(stack, ESM4::PickpocketDirection::Place, drawn);
        }
        // don't allow "reverse pickpocket" (it will be handled by scripts after 1.0)
        return false;
    }

    void PickpocketItemModel::onClose()
    {
        // Make sure we were actually closed, rather than just temporarily hidden (e.g. console or main menu opened)
        if (MWBase::Environment::get().getWindowManager()->containsMode(GM_Container)
            // If it was already detected while taking an item, no need to check now
            || mPickpocketDetected)
            return;

        if (mNative)
        {
            nativeCheck(ESM4::PickpocketOperation::Exit, 0.f);
            return;
        }

        MWWorld::Ptr player = MWMechanics::getPlayer();
        MWMechanics::Pickpocket pickpocket(player, mActor);
        if (pickpocket.finish())
        {
            MWBase::Environment::get().getMechanicsManager()->commitCrime(
                player, mActor, MWBase::MechanicsManager::OT_Pickpocket, ESM::RefId(), 0, true);
            mPickpocketDetected = true;
            MWBase::Environment::get().getWindowManager()->removeGuiMode(MWGui::GM_Container);
        }
    }

    bool PickpocketItemModel::onTakeItem(const MWWorld::Ptr& item, int count)
    {
        if (mNative)
        {
            mUntouched = false;
            return nativeCheck(ESM4::PickpocketOperation::Take,
                ESM4::pickpocketAmount(item.getClass().getValue(item), count));
        }
        if (mActor.getClass().getCreatureStats(mActor).getKnockedDown())
            return mSourceModel->onTakeItem(item, count);

        bool success = stealItem(item, count);
        if (success)
        {
            MWWorld::Ptr player = MWMechanics::getPlayer();
            MWBase::Environment::get().getMechanicsManager()->itemTaken(player, item, mActor, count, false);
        }

        return success;
    }

    bool PickpocketItemModel::nativeCheck(ESM4::PickpocketOperation operation, float amount)
    {
        auto& world = dynamic_cast<MWWorld::World&>(*MWBase::Environment::get().getWorldOrNull());
        const auto target = mActor.getCellRef().getFormKey();
        const auto knocked = world.getOblivionScriptKnockedState(target);
        const auto plan = ESM4::planPickpocketCheck(operation, mUntouched,
            knocked.value_or(mActor.getClass().getCreatureStats(mActor).getKnockedDown()) != 0);
        if (!plan.mCheck)
            return true;

        const auto& store = world.getStore();
        const auto& gmsts = store.get<ESM4::GameSetting>();
        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seen;
        for (const auto& record : gmsts)
            if (seen.insert(record.mId).second)
                settings.push_back(gmsts.search(record.mId));
        const auto physical = ESM4::buildPhysicalCombatSettings(settings);
        const auto value = [&](const ESM::FormKey& key, std::uint8_t index) {
            return static_cast<int>(world.getOblivionScriptActorValue(key, index, false).value_or(0));
        };
        const auto skill = [&](const ESM::FormKey& key) {
            return ESM4::effectiveCombatSkill(value(key, 31), value(key, 7), physical);
        };
        const auto chance = ESM4::pickpocketChance(skill(ESM::FormKey::dynamic("player", 1)), skill(target),
            amount, ESM4::buildPickpocketSettings(settings));
        if (ESM4::pickpocketCheckSucceeds(*plan.mCheck, chance, Misc::Rng::roll0to99(world.getPrng())))
        {
            if (operation == ESM4::PickpocketOperation::Take)
                world.useOblivionPlayerSkill(31, 1);
            return true;
        }
        if (!plan.mFailureCanBeDetected)
            return true;

        mPickpocketDetected = true;
        world.recordOblivionPlayerFactionOffense(target, ESM4::FactionFlag::PlayerTheft);
        const auto* npcClass = store.get<ESM4::Class>().search(mActor.get<ESM4::Npc>()->mBase->mClass);
        if (ESM4::crimeReportEligible({ true, true, false, value(target, 36), npcClass && (npcClass->mData.mFlags & 2) }))
        {
            const auto player = world.getPlayerPtr();
            const int bounty = player.getClass().getNpcStats(player).getBounty();
            const float fine = ESM4::baseCrimeFine(ESM4::CrimeOffense::Pickpocket, 0, ESM4::buildCrimeFineSettings(settings));
            world.setOblivionPlayerCrimeLevel(bounty + static_cast<int>(fine));
        }
        const auto windows = MWBase::Environment::get().getWindowManager();
        windows->messageBox("#{Interface:PickpocketCaught}");
        if (operation != ESM4::PickpocketOperation::Exit)
            windows->removeGuiMode(GM_Container);
        return false;
    }

    bool PickpocketItemModel::stealItem(const MWWorld::Ptr& item, int count)
    {
        MWWorld::Ptr player = MWMechanics::getPlayer();
        MWMechanics::Pickpocket pickpocket(player, mActor);
        if (pickpocket.pick(item, count))
        {
            MWBase::Environment::get().getMechanicsManager()->commitCrime(
                player, mActor, MWBase::MechanicsManager::OT_Pickpocket, ESM::RefId(), 0, true);
            mPickpocketDetected = true;
            MWBase::Environment::get().getWindowManager()->removeGuiMode(MWGui::GM_Container);
            return false;
        }
        else
            player.getClass().skillUsageSucceeded(player, ESM::Skill::Sneak, ESM::Skill::Sneak_PickPocket);

        return true;
    }
}
