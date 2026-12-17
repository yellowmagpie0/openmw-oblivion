#include <components/esm4/actorvalueids.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include "services.hpp"

#include <apps/openmw/mwmechanics/servicerules.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <games/oblivion/rules/inventorymechanics.hpp>
#include <games/oblivion/world/oblivionroles.hpp>

#include <components/misc/rng.hpp>
#include <components/misc/strings/format.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/common.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadmisc.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/esm4/repair.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwbase/world.hpp>

#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/containerstore.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <games/oblivion/world/oblivionskilltraining.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <apps/openmw/mwworld/worldmodel.hpp>

#include <apps/openmw/mwmechanics/actorutil.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwmechanics/npcstats.hpp>
#include "oblivioncombat.hpp"

#include <array>

namespace
{
    ESM4::RepairSettings nativeRepairSettings(const MWWorld::ESMStore& store)
    {
        ESM4::RepairSettings settings;
        const std::array names{"fRepairArmorerBase", "fRepairArmorerMult", "fRepairStrengthMult",
            "fRepairSkillBreakBase", "fRepairSkillBreakMult", "fRepairBreakApprenticeMult", "fActorLuckSkillMult"};
        const std::array targets{&settings.mArmorerBase, &settings.mArmorerMultiplier,
            &settings.mStrengthMultiplier, &settings.mBreakBase, &settings.mBreakSkillMultiplier,
            &settings.mApprenticeBreakMultiplier, &settings.mLuckSkillMultiplier};
        for (const auto& entry : store.get<ESM4::GameSetting>())
        {
            const auto* winning = store.get<ESM4::GameSetting>().search(entry.mId);
            if (!winning || (winning->mFlags & ESM4::Rec_Deleted)) continue;
            for (std::size_t i = 0; i < names.size(); ++i)
                if (Misc::StringUtils::ciEqual(winning->mEditorId, names[i]))
                {
                    const auto* value = std::get_if<float>(&winning->mData);
                    if (!value) throw std::invalid_argument("native repair setting must be float");
                    *targets[i] = *value;
                }
            for (const auto& [name, target] : std::array{
                     std::pair{"iSkillApprenticeMin", &settings.mApprenticeMinimum},
                     std::pair{"iSkillMasterMin", &settings.mMasterMinimum}})
                if (Misc::StringUtils::ciEqual(winning->mEditorId, name))
                {
                    const auto* value = std::get_if<std::int32_t>(&winning->mData);
                    if (!value) throw std::invalid_argument("native repair mastery setting must be integer");
                    *target = *value;
                }
        }
        settings.validate();
        return settings;
    }

    bool nativeRepair(MWBase::World& world, const MWWorld::Ptr& player,
        const MWWorld::Ptr& tool, const MWWorld::Ptr& item)
    {
        const auto reject = [](const char* reason) {
            Log(Debug::Info) << "M13 repair rejected: reason=" << reason;
            return false;
        };
        Log(Debug::Info) << "M13 repair requested";
        auto* native = dynamic_cast<MWWorld::World*>(&world);
        auto* combat = native ? MWMechanics::combatService(*native) : nullptr;
        const auto* life = combat ? combat->findActorLife(ESM::FormKey::dynamic("player", 1)) : nullptr;
        if (!life || life->mPhase != ESM4::ActorLifePhase::Alive || tool.isEmpty() || item.isEmpty())
            return reject("actor-or-pointer");
        auto& inventory = player.getClass().getInventoryStore(player);
        if (tool.getContainerStore() != &inventory || item.getContainerStore() != &inventory)
            return reject("inventory-owner");
        if (tool.getCellRef().getCount() < 1 || item.getCellRef().getCount() != 1
            || tool.getCellRef().getNativeBoundSource() || item.getCellRef().getNativeBoundSource()
            || !tool.getCellRef().getNativeScriptOwner().isNull()
            || !item.getCellRef().getNativeScriptOwner().isNull()
            || !item.getClass().getEnchantment(item).empty()) return reject("item-admission");
        const auto& store = world.getStore();
        const auto* hammerRecord = store.get<ESM4::MiscItem>().search(tool.getCellRef().getRefId());
        if (!hammerRecord || (hammerRecord->mFlags & ESM4::Rec_Deleted)
            || !hammerRecord->mScriptId.isZeroOrUnset()) return reject("hammer-record");
        const auto hammer = MWWorld::OblivionProfileServices::itemDefinition(store, tool.getCellRef().getRefId());
        const auto hammerKey = store.get<ESM4::MiscItem>().findFormKey(tool.getCellRef().getRefId());
        auto definition = MWWorld::OblivionProfileServices::itemDefinition(store, item.getCellRef().getRefId());
        if (!hammer || !hammerKey || MWWorld::OblivionRole::classify(*hammerRecord) != MWWorld::OblivionRole::MiscRole::RepairHammer || !definition
            || (definition->mType != ESM4::InventoryItemType::Weapon
                && definition->mType != ESM4::InventoryItemType::Armor)
            || definition->mMaxCondition < 1) return reject("winning-definition");
        const auto supported = [](const auto* record) {
            return record && !(record->mFlags & ESM4::Rec_Deleted)
                && record->mEnchantment.isZeroOrUnset();
        };
        if (definition->mType == ESM4::InventoryItemType::Armor
                ? !supported(store.get<ESM4::Armor>().search(item.getCellRef().getRefId()))
                : !supported(store.get<ESM4::Weapon>().search(item.getCellRef().getRefId())))
            return reject("enchanted-or-deleted-item");
        const auto itemKey = definition->mType == ESM4::InventoryItemType::Armor
            ? store.get<ESM4::Armor>().findFormKey(item.getCellRef().getRefId())
            : store.get<ESM4::Weapon>().findFormKey(item.getCellRef().getRefId());
        if (!itemKey) return reject("item-identity");
        const auto winning = [&](const ESM::FormKey& key, ESM4::RecordTypes type) {
            const auto* winner = store.getFormKeyIndex().winner(key);
            return !winner || (!winner->mDeleted && winner->mRecordType == type);
        };
        if (!winning(*hammerKey, ESM4::REC_MISC)
            || !winning(*itemKey, definition->mType == ESM4::InventoryItemType::Armor
                ? ESM4::REC_ARMO : ESM4::REC_WEAP)) return reject("deleted-or-retyped-winner");
        definition->mBase = *itemKey;
        const auto settings = nativeRepairSettings(store);
        const int skill = combat->getPlayerIntegerValue(ESM4::AV::Armorer);
        const int amount = ESM4::repairAmount(skill, combat->getPlayerIntegerValue(ESM4::AV::Strength), settings);
        const float before = item.getCellRef().getNativeItemCondition().value_or(definition->mMaxCondition);
        const auto after = ESM4::repairedCondition(before, definition->mMaxCondition, amount);
        if (!after) return reject("condition-or-amount");
        const float chance
            = ESM4::repairHammerBreakChance(skill, combat->getPlayerIntegerValue(ESM4::AV::Luck), settings);
        MWWorld::oblivionPlayerSkillProgressRequirement(store, player, ESM4::AV::Armorer);
        auto debit = inventory.prepareItemRemoval(tool, 1);
        if (debit->getCount() != 1 || !debit->isValid()) return reject("hammer-debit");
        MWWorld::CellRef condition(item.getCellRef());
        condition.setNativeItemCondition(*after);
        MWBase::Environment::get().getWorldModel()->registerPtr(item);
        world.breakInvisibility(player);
        const int roll = chance > 0.f ? Misc::Rng::roll0to99(world.getPrng()) : -1;
        const bool broken = roll >= 0 && roll < chance;
        if (broken && !debit->commit()) throw std::logic_error("native repair hammer debit changed");
        if (!item.getCellRef().swapNativeItemCondition(condition))
            throw std::logic_error("native repaired condition cannot publish");
        MWWorld::Game::usePlayerSkill(*native, ESM4::AV::Armorer, 0);
        Log(Debug::Info) << "M13 repair committed: item=" << definition->mBase.serialize()
            << " condition=" << before << "->" << *after << " amount=" << amount
            << " roll=" << roll << " break_chance=" << chance << " hammer_broken=" << broken
            << " experience=" << player.getClass().getNpcStats(player).getSkill(ESM::Skill::Armorer).getProgress();
        if (broken)
        {
            debit->notify();
            MWBase::Environment::get().getWindowManager()->messageBox("Repair Hammer broke");
        }
        return true;
    }
}

namespace Oblivion
{
    const MWMechanics::ServiceRules& services()
    {
        static constexpr MWMechanics::ServiceRules rules{
            [](MWBase::World& world, const MWWorld::Ptr& player, const MWWorld::Ptr& tool, const MWWorld::Ptr& item) {
                if (!nativeRepair(world, player, tool, item))
                    MWBase::Environment::get().getWindowManager()->messageBox("This item cannot be repaired");
            },
            [](int price, int condition, int maximum) { return ESM4::repairCost(price, condition, maximum); },
            [](int skill) { return ESM4::trainingCost(skill); },
            [](const MWWorld::Ptr& player, const ESM::RefId& skillId) {
                const auto& ids = MWWorld::oblivionSkillIds();
                const auto found = std::find(ids.begin(), ids.end(), skillId);
                if (found == ids.end())
                    throw std::invalid_argument("unknown native Player skill");
                return MWWorld::oblivionPlayerSkillProgressRequirement(*MWBase::Environment::get().getESMStore(),
                    player, ESM4::AV::skillId(static_cast<unsigned>(found - ids.begin())));
            },
        };
        return rules;
    }
}
