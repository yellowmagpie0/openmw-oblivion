#include <components/esm4/actorvalueids.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/oblivioninteraction.hpp>
#include <games/oblivion/world/oblivionownership.hpp>
#include "windows.hpp"
#include "dialogue.hpp"
#include "recordlabels.hpp"
#include <apps/openmw/mwgui/container.hpp>
#include <games/oblivion/rules/stealthrules.hpp>

#include <format>
#include <set>

#include <games/oblivion/rules/combatsettings.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadclas.hpp>
#include <components/esm4/loadfact.hpp>
#include <components/esm4/loadclot.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadnpc.hpp>

#include "apps/openmw/mwworld/esmstore.hpp"
#include "apps/openmw/mwworld/inventorystore.hpp"
#include "apps/openmw/mwworld/worldimp.hpp"
#include "apps/openmw/mwmechanics/npcstats.hpp"
#include <components/misc/rng.hpp>

#include "apps/openmw/mwmechanics/actorutil.hpp"
#include "apps/openmw/mwmechanics/creaturestats.hpp"

#include "apps/openmw/mwworld/class.hpp"

#include "apps/openmw/mwbase/environment.hpp"
#include "apps/openmw/mwbase/mechanicsmanager.hpp"
#include "apps/openmw/mwbase/windowmanager.hpp"
#include "apps/openmw/mwbase/world.hpp"

namespace Oblivion
{
    using namespace MWGui;

    namespace
    {
        ESM4::PickpocketItemDecision nativeItemDecision(
            const ItemStack& stack, ESM4::PickpocketDirection direction, bool drawn = false)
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
                drawn, item.getClass().getWeight(item) });
        }

        class Pockets final : public ProxyItemModel
        {
            MWWorld::Ptr mActor;
            bool mPickpocketDetected = false;
            bool mUntouched = true;
            std::vector<ItemStack> mItems;

        public:
            Pockets(const MWWorld::Ptr& actor, std::unique_ptr<ItemModel> source)
                : mActor(actor)
            {
                mSourceModel = std::move(source);
            }

            bool allowedToUseItems() const override
            {
                return false;
            }

            ItemStack getItem(ModelIndex index) override
            {
                if (index < 0)
                    throw std::runtime_error("Invalid index supplied");
                if (mItems.size() <= static_cast<size_t>(index))
                    throw std::runtime_error("Item index out of range");
                return mItems[index];
            }

            size_t getItemCount() override
            {
                return mItems.size();
            }

            void update() override
            {
                mSourceModel->update();
                mItems.clear();
                for (size_t i = 0; i < mSourceModel->getItemCount(); ++i)
                {
                    const ItemStack& item = mSourceModel->getItem(static_cast<ModelIndex>(i));

                    if (nativeItemDecision(item, ESM4::PickpocketDirection::Take) == ESM4::PickpocketItemDecision::Allowed)
                        mItems.push_back(item);
                }
            }

            bool onDropItem(const MWWorld::Ptr& item, int count) override
            {
                mUntouched = false;
                const auto player = MWMechanics::getPlayer();
                auto& inventory = player.getClass().getInventoryStore(player);
                const auto weapon = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
                const ItemStack stack(item, this, count);
                const bool drawn = player.getClass().getCreatureStats(player).getDrawState() == MWMechanics::DrawState::Weapon
                    && weapon != inventory.end() && *weapon == item;
                const auto result = nativeItemDecision(stack, ESM4::PickpocketDirection::Place, drawn);
                if (result == ESM4::PickpocketItemDecision::PositiveWeight)
                {
                    const auto windows = MWBase::Environment::get().getWindowManager();
                    const auto message = windows->getGameSettingString("Interface:PickpocketPlacement", {});
                    if (!message.empty())
                        windows->interactiveMessageBox(message, { "#{sOK}" }, true, 0);
                }
                return result == ESM4::PickpocketItemDecision::Allowed;
            }

            void onClose() override
            {
                // Make sure we were actually closed, rather than just temporarily hidden (e.g. console or main menu opened)
                if (MWBase::Environment::get().getWindowManager()->containsMode(GM_Container)
                    // If it was already detected while taking an item, no need to check now
                    || mPickpocketDetected)
                    return;

                check(ESM4::PickpocketOperation::Exit, 0.f);
            }

            bool onTakeItem(const MWWorld::Ptr& item, int count) override
            {
                mUntouched = false;
                const auto& world = dynamic_cast<const MWWorld::World&>(*MWBase::Environment::get().getWorldOrNull());
                const int value = MWWorld::oblivionBaseItemValue(world, item.getCellRef().getRefId(), item.getClass().getValue(item));
                return check(ESM4::PickpocketOperation::Take, ESM4::pickpocketAmount(value, count));
            }

            bool check(ESM4::PickpocketOperation operation, float amount)
            {
                auto& world = dynamic_cast<MWWorld::World&>(*MWBase::Environment::get().getWorldOrNull());
                const auto target = mActor.getCellRef().getFormKey();
                const auto knocked = MWWorld::Game::getScriptKnockedState(world, target);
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
                    return static_cast<int>(MWWorld::Game::getScriptActorValue(world, key, index, false).value_or(0));
                };
                const auto skill = [&](const ESM::FormKey& key) {
                    return ESM4::effectiveCombatSkill(
                        value(key, ESM4::AV::Sneak), value(key, ESM4::AV::Luck), physical);
                };
                const auto chance = ESM4::pickpocketChance(skill(ESM::FormKey::dynamic("player", 1)), skill(target),
                    amount, ESM4::buildPickpocketSettings(settings));
                if (ESM4::pickpocketCheckSucceeds(*plan.mCheck, chance, Misc::Rng::roll0to99(world.getPrng())))
                {
                    if (operation == ESM4::PickpocketOperation::Take)
                        MWWorld::Game::usePlayerSkill(world, ESM4::AV::Sneak, 1);
                    return true;
                }
                if (!plan.mFailureCanBeDetected)
                    return true;

                mPickpocketDetected = true;
                MWWorld::recordOblivionPickpocketDetection(world, mActor);
                MWWorld::Game::recordPlayerFactionOffense(world, target, ESM4::FactionFlag::PlayerTheft);
                const auto* npcClass = store.get<ESM4::Class>().search(mActor.get<ESM4::Npc>()->mBase->mClass);
                if (ESM4::crimeReportEligible({ true, true, false, value(target, ESM4::AV::Responsibility),
                        npcClass && (npcClass->mData.mFlags & 2) }))
                {
                    const auto player = world.getPlayerPtr();
                    const int bounty = player.getClass().getNpcStats(player).getBounty();
                    const float fine = ESM4::baseCrimeFine(ESM4::CrimeOffense::Pickpocket, 0, ESM4::buildCrimeFineSettings(settings));
                    MWWorld::Game::setPlayerCrimeLevel(world, bounty + static_cast<int>(fine));
                }
                const auto windows = MWBase::Environment::get().getWindowManager();
                if (!playMenuResponse(mActor, "Pickpocket", true))
                    playMenuResponse(mActor, "PickpocketNoCrime", true);
                if (operation != ESM4::PickpocketOperation::Exit)
                    windows->removeGuiMode(GM_Container);
                return false;
            }
        };

        void afterLoot(const MWWorld::Ptr& actor)
        {
            // TES4 Take All also removes NonPlayable armor, without transferring it.
            // Ordinary single-item looting and raw/script inventories keep these stacks.
            auto& inventory = actor.getClass().getContainerStore(actor);
            const auto& records = MWBase::Environment::get().getESMStore()->get<ESM4::Armor>();
            std::vector<MWWorld::Ptr> hiddenArmor;
            for (auto it = inventory.begin(MWWorld::ContainerStore::Type_Armor); it != inventory.end(); ++it)
            {
                const auto* native = records.search(it->getCellRef().getRefId());
                if (native && (native->mGeneralFlags & 0xf000) == ESM4::Armor::TYPE_TES4
                    && (native->mGeneralFlags & ESM4::Armor::TES4_NonPlayable))
                    hiddenArmor.push_back(*it);
            }
            for (const auto& item : hiddenArmor)
                inventory.remove(item, item.getCellRef().getCount());
        }
    }

    std::string pickpocketRefusal(const MWWorld::ESMStore& store, std::string_view name)
    {
        const Ui::RecordLabels words{ store };
        const auto already = words.book(0x2b458, "has already");
        const auto caught = words.reply(0x3c2a7, "caught");
        const auto you = words.reply(0x3c2a7, "you");
        if (already.empty() || caught.empty() || you.empty())
            return unavailableItem(name);
        return std::format("{} {} {} {}.", name, Misc::StringUtils::lowerCase(already),
            Misc::StringUtils::lowerCase(caught), Misc::StringUtils::lowerCase(you));
    }

    const ContainerRules& containerRules()
    {
        static const ContainerRules rules{
            .mUsePickpocketModel = [](const MWWorld::Ptr& actor) { return actor.getType() == ESM::REC_NPC_4; },
            .mPickpocket = [](const MWWorld::Ptr& actor, std::unique_ptr<ItemModel> source) -> std::unique_ptr<ItemModel> {
                return std::make_unique<Pockets>(actor, std::move(source));
            },
            .mDirectTransfer = [](const MWWorld::Ptr& ptr, bool canTakeAll) {
                return ptr.getType() == ESM::REC_CONT4 || (ptr.getType() == ESM::REC_NPC_4 && !canTakeAll);
            },
            .mAfterLoot = &afterLoot,
        };
        return rules;
    }
}
