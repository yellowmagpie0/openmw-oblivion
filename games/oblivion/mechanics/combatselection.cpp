#include <games/oblivion/rules/sociallimits.hpp>
#include <components/esm4/weapontype.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <games/oblivion/world/magicitems.hpp>
#include <games/oblivion/world/oblivionroles.hpp>
#include <games/oblivion/rules/magicapplication.hpp>
#include "oblivionmelee.hpp"
#include <games/oblivion/mechanics/combatselection.hpp>

#include "oblivioncombat.hpp"
#include "oblivionai.hpp"
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwmechanics/movement.hpp>
#include <apps/openmw/mwmechanics/steering.hpp>
#include <games/oblivion/world/oblivioncombatdata.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <games/oblivion/world/oblivionactorupdatesettings.hpp>
#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/mechanicsmanager.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/soundmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwsound/nativeaudioutils.hpp>
#include <components/debug/debuglog.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwphysics/actor.hpp>
#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/cellstore.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include "../scripts/oblivionscriptmanager.hpp"
#include <components/esm3/loadarmo.hpp>
#include <components/esm4/ability.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/esm4/loadammo.hpp>
#include <components/esm4/loadench.hpp>
#include <components/esm4/loadmgef.hpp>
#include <components/esm4/loadspel.hpp>
#include <components/esm4/loadlvsp.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>
#include <games/oblivion/rules/stealthrules.hpp>
#include <games/oblivion/rules/weaponenchantment.hpp>
#include <games/oblivion/rules/weaponpoison.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <apps/openmw/mwrender/animation.hpp>
#include <components/sceneutil/keyframe.hpp>
#include <components/esm/records.hpp>
#include <games/oblivion/rules/combatsettings.hpp>
#include <games/oblivion/rules/combatstylepolicy.hpp>
#include <games/oblivion/rules/processcodes.hpp>
#include <components/misc/strings/algorithm.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <set>
#include <stdexcept>
#include <variant>
#include <vector>

namespace MWMechanics
{
    namespace
    {
        constexpr float facingToleranceDegrees = 15.f;
        constexpr float sightDistance = 1600.f;
        bool followsPlayer(const OblivionAiService& ai, ESM::FormKey actor, const ESM::FormKey& player)
        {
            std::set<ESM::FormKey> visited;
            while (const auto* state = ai.state(actor))
            {
                if (state->mPackageType != ESM4::AIPackageType::Follow
                    && state->mPackageType != ESM4::AIPackageType::Accompany)
                    return false;
                if (state->mTarget == player)
                    return true;
                if (!visited.insert(actor).second)
                    break;
                actor = state->mTarget;
            }
            return false;
        }

        // The directed controller owns the target and the bow controller owns
        // playback. Keep an NPC's existing melee preference when both are owned.
        bool updateOwnedBow(MWWorld::World& world, const MWWorld::Ptr& actor,
            const MWWorld::Ptr& target, OblivionCombatService& combat,
            OblivionAiService& ai, const ESM4::CombatStyleStandard& style, float duration)
        {
            const bool npc = actor.getType() == ESM::REC_NPC_4;
            const bool weaponCreature = actor.getType() == ESM::REC_CREA4
                && (actor.get<ESM4::Creature>()->mBase->mBaseConfig.tes4.flags & ESM4::Creature::TES4_WeapAndShield);
            if (!npc && !weaponCreature)
                return false;
            const auto key = actor.getCellRef().getFormKey();
            auto& inventory = actor.getClass().getInventoryStore(actor);
            const auto bowDefinition = [&](const MWWorld::Ptr& item) -> const ESM4::Weapon* {
                if (item.getType() != ESM::REC_WEAP || item.getCellRef().getCount() <= 0) return nullptr;
                const auto id = MWWorld::OblivionProfileServices::nativeItemId(world.getStore(), item.getCellRef().getRefId());
                const auto* weapon = world.getStore().get<ESM4::Weapon>().search(id);
                return weapon && !(weapon->mFlags & ESM4::Rec_Deleted) && weapon->mData.type == ESM4::WeaponType::Bow
                    && weapon->mEnchantment.isZeroOrUnset()
                    && item.getCellRef().getItemCondition(weapon->mData.health) > 0 ? weapon : nullptr;
            };
            const auto current = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
            if (current != inventory.end() && !bowDefinition(*current)) return false;
            MWWorld::Ptr bow = current == inventory.end() ? MWWorld::Ptr{} : *current;
            if (bow.isEmpty())
            {
                if (npc && !selectUsablePhysicalWeapon(world, actor, {}, ESM4::WeaponType::BluntTwoHand).isEmpty())
                    return false;
                for (auto item = inventory.begin(); item != inventory.end(); ++item)
                    if (const auto* candidate = bowDefinition(*item);
                        candidate && (bow.isEmpty() || candidate->mData.damage > bowDefinition(bow)->mData.damage))
                        bow = *item;
            }
            if (bow.isEmpty()) return false;
            const auto usableAmmo = [&](const MWWorld::Ptr& item) {
                if (item.getCellRef().getCount() <= 0) return false;
                // AMMO shares an inventory WEAP facade. Resolve the native
                // identity before checking the winning ammunition definition.
                // Bit 0 bypasses normal weapon resistance on impact. Both bow
                // playback and projectile restoration accept that flag.
                const auto id = MWWorld::OblivionProfileServices::nativeItemId(world.getStore(), item.getCellRef().getRefId());
                const auto* definition = world.getStore().get<ESM4::Ammunition>().search(id);
                return definition && !(definition->mFlags & ESM4::Rec_Deleted) && (definition->mData.mFlags & ~1u) == 0
                    && definition->mEnchantment.isZeroOrUnset() && definition->mAmmoEffects.empty();
            };
            const auto selectedAmmo = inventory.getSlot(MWWorld::InventoryStore::Slot_Ammunition);
            MWWorld::Ptr ammo;
            if (selectedAmmo != inventory.end() && usableAmmo(*selectedAmmo))
                ammo = *selectedAmmo;
            else
                for (auto item = inventory.begin(); item != inventory.end(); ++item)
                    if (usableAmmo(*item))
                    {
                        ammo = *item;
                        break;
                    }
            if (ammo.isEmpty()) return false;
            if (const auto* melee = combat.findMeleeState(key); melee && (melee->mStrike || melee->mReaction))
                return false;
            combat.clearMeleeAiIntent(key);
            if (current == inventory.end())
            {
                inventory.equip(MWWorld::InventoryStore::Slot_CarriedRight, std::find(inventory.begin(), inventory.end(), bow));
                Log(Debug::Info) << (npc ? "M15 NPC bow equipped: actor=" : "M15 creature bow equipped: actor=")
                                 << key.serialize();
            }
            const auto equippedAmmo = inventory.getSlot(MWWorld::InventoryStore::Slot_Ammunition);
            if (equippedAmmo == inventory.end() || *equippedAmmo != ammo)
                inventory.equip(MWWorld::InventoryStore::Slot_Ammunition, std::find(inventory.begin(), inventory.end(), ammo));
            const auto targetKey = target == world.getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
                : target.getCellRef().getFormKey();
            if (MWWorld::Game::getCombatTarget(world, key) != targetKey) return true;
            combat.engage(key, targetKey);
            auto& stats = actor.getClass().getCreatureStats(actor);
            stats.setDrawState(DrawState::Weapon);
            auto delta = target.getRefData().getPosition().asVec3() - actor.getRefData().getPosition().asVec3();
            const bool facing = zTurn(actor, std::atan2(delta.x(), delta.y()));
            const float horizontal = std::hypot(delta.x(), delta.y());
            const bool pitched = smoothTurn(actor, -std::atan2(delta.z(), horizontal), 0);
            // NPCs can shoot even when their style switches to ranged combat
            // at almost any distance. The switch distance is not a shot limit.
            constexpr float defaultRange = 1000.f;
            const float range = !npc && style.mSwitchDistances ? (*style.mSwitchDistances)[1] : defaultRange;
            const bool visible = world.getLOS(actor, target);
            if (visible && delta.length() <= range)
            {
                ai.clearCombatRoute(actor);
                stats.setAttackingOrSpell(facing && pitched && style.mAttackChance != 0);
            }
            else ai.approachCombatTarget(actor, target, duration);
            return true;
        }

        void takeReachableMeleeWeapon(MWWorld::World& world, const MWWorld::Ptr& actor)
        {
            const auto* physics = MWWorld::Game::physics(world);
            if (!physics || !actor.isInCell())
                return;
            const auto origin = actor.getRefData().getPosition().asVec3();
            constexpr float reach = 160.f;
            const osg::Vec3f handHeight(0.f, 0.f, 64.f);
            const osg::Vec3f objectClearance(0.f, 0.f, 16.f);
            MWWorld::Ptr nearest;
            float bestDistance = reach * reach;
            actor.getCell()->forEachType<ESM4::Weapon>([&](const MWWorld::Ptr& item) {
                const auto& ref = item.getCellRef();
                const auto& dropper = ref.getNativeDropRelations().mDropper;
                if (!dropper || dropper->isNull() || ref.getCount() != 1 || !ref.getOwner().empty()
                    || !item.getRefData().isEnabled() || ref.getNativeBoundSource()
                    || ref.getNativeItemCondition().value_or(1.f) <= 0.f
                    || !ESM4::WeaponType::melee(item.get<ESM4::Weapon>()->mBase->mData.type))
                    return true;
                const auto position = item.getRefData().getPosition().asVec3();
                const float distance = (position - origin).length2();
                if (distance >= bestDistance
                    || physics->castRay(origin + handHeight, position + objectClearance,
                        MWPhysics::CollisionType_World | MWPhysics::CollisionType_Door).mHit)
                    return true;
                nearest = item;
                bestDistance = distance;
                return true;
            });
            if (!nearest.isEmpty())
                MWWorld::Game::takeReference(world, nearest, actor);
        }

        void equipMeleeWeapon(MWWorld::World& world, const MWWorld::Ptr& actor,
            OblivionCombatService& combat)
        {
            const bool weaponCreature = actor.getType() == ESM::REC_CREA4
                && (actor.get<ESM4::Creature>()->mBase->mBaseConfig.tes4.flags & ESM4::Creature::TES4_WeapAndShield);
            if (actor.getType() != ESM::REC_NPC_4 && !weaponCreature) return;
            auto& inventory = actor.getClass().getInventoryStore(actor);
            if (inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight) != inventory.end()) return;
            auto selected = selectUsablePhysicalWeapon(world, actor, {}, ESM4::WeaponType::BluntTwoHand);
            if (selected.isEmpty() && actor.getType() == ESM::REC_NPC_4)
            {
                takeReachableMeleeWeapon(world, actor);
                if (inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight) != inventory.end())
                    return;
                selected = selectUsablePhysicalWeapon(world, actor, {}, ESM4::WeaponType::BluntTwoHand);
            }
            if (selected.isEmpty()) return;
            const auto key = actor.getCellRef().getFormKey();
            auto* mechanics = MWBase::Environment::get().getMechanicsManagerOrNull();
            if (!mechanics || !mechanics->cancelCombatInput(actor))
            {
                combat.endBlocking(key);
                combat.clearMeleeInput(key);
            }
            // Cancellation observers may change the inventory. Re-find the
            // exact physical stack; never substitute another same-base unit.
            const auto found = std::find(inventory.begin(), inventory.end(), selected);
            if (found == inventory.end()
                || inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight) != inventory.end()
                || selectUsablePhysicalWeapon(world, actor, {}, ESM4::WeaponType::BluntTwoHand) != selected)
                return;
            std::unique_ptr<MWWorld::World::Game::PreparedOblivionEquipmentNotification> notification;
            if (!selected.getCellRef().getNativeScriptOwner().isNull())
            {
                // Run named OnEquip after actor updates, using the committed
                // singleton and its actual wielder. The callback may change
                // combat or remove the item.
                notification = MWWorld::Game::prepareEquipmentNotification(world,
                    [&world, owner = MWWorld::SafePtr(actor), item = MWWorld::SafePtr(selected)] {
                        if (auto* scripts = MWWorld::scriptHost(world))
                            scripts->dispatchInventoryEquip(owner.ptrOrEmpty(), item.ptrOrEmpty());
                    });
            }
            const auto itemId = selected.getCellRef().getRefId();
            inventory.equip(MWWorld::InventoryStore::Slot_CarriedRight, found);
            if (notification)
                static_cast<void>(notification->commit());
            Log(Debug::Info) << "M15 combat melee weapon equipped: actor=" << key.serialize()
                             << " item=" << itemId;
        }

        void updateNpcMeleeInput(MWWorld::World& world, OblivionCombatService& combat, const MWWorld::Ptr& actor,
            const MWWorld::OblivionCombatPolicy& policy, const ESM4::Weapon* weapon,
            std::span<const ESM4::GameSetting* const> settings, bool ready, float duration)
        {
            const auto key = actor.getCellRef().getFormKey();
            const auto* melee = combat.findMeleeState(key);
            if (!melee || !melee->mAiIntent || melee->mStrike || melee->mReaction || duration <= 0) return;
            const auto intent = *melee->mAiIntent;
            auto input = melee->mInput;
            // An AI-owned input holds a defensive decision for the remaining
            // seconds. It never charges a player button. Save/load retains the
            // interval, and changing the target or style clears the input.
            input.mHeldSeconds = std::max(0.f, input.mHeldSeconds - duration);
            input.mInputHeld = false;
            input.mQueued = ESM4::MeleeQueuedStrike::None;
            if (!ready || input.mHeldSeconds > 0 || combat.getProcessAction(key) != ESM4::ProcessAction::Idle
                || (!policy.mStandard.mAttackChance && !policy.mStandard.mBlockChance))
            {
                combat.setMeleeInput(key, input);
                return;
            }
            const auto* animation = world.getAnimation(actor);
            if (!animation)
            {
                // Physics can establish readiness before the animation
                // controller binds. Don't spend a decision on that frame.
                combat.setMeleeInput(key, input);
                actor.getClass().getCreatureStats(actor).setAttackingOrSpell(policy.mStandard.mAttackChance != 0);
                return;
            }
            const auto& inventory = actor.getClass().getInventoryStore(actor);
            const auto left = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedLeft);
            const bool shield = left != inventory.end() && left->getType() == ESM::REC_ARMO;
            const std::string family = !weapon ? "handtohand"
                : ESM4::WeaponType::oneHanded(weapon->mData.type) ? "onehand" : "twohand";
            const auto block = shield ? "blockidle" : family + "blockidle";
            const auto physical = ESM4::buildPhysicalCombatSettings(settings);
            const int luck = combat.getNonPlayerIntegerValue(actor, ESM4::AV::Luck);
            const auto skill = [&](ESM4::AV::Id id) {
                return ESM4::effectiveCombatSkill(combat.getNonPlayerIntegerValue(actor, id), luck, physical);
            };
            // Bare-hand blocks against a weapon still need the NPC/NPC
            // general-hit continuation. Don't select an unresolvable defense.
            const bool canBlock = (weapon || shield || intent.mTarget == ESM::FormKey::dynamic("player", 1))
                && animation->hasAnimation(block);
            const ESM4::MeleeTacticInput context{
                skill(weapon ? ESM4::WeaponType::meleeSkill(weapon->mData.type) : ESM4::AV::HandToHand),
                skill(ESM4::AV::Block),
                ESM4::combatFatigueRatio(combat.getNonPlayerValue(actor, ESM4::AV::Fatigue),
                    combat.getNonPlayerBaseValue(key, ESM4::AV::Fatigue, world.getStore())),
                combat.getProcessAction(intent.mTarget), combat.getProcessKnockedState(intent.mTarget) != 0,
                !weapon, canBlock, animation->hasAnimation(family + "attackpower") };
            const auto draw = combat.drawNativeRandom();
            const auto choice = ESM4::chooseMeleeTactic(
                policy.mStandard, policy.mAdvanced, context, draw, combat.drawNativeRandom());
            input.mHeldSeconds = choice.mDuration;
            if (choice.mAction == ESM4::MeleeTactic::Attack || choice.mAction == ESM4::MeleeTactic::Power)
            {
                if (choice.mAction == ESM4::MeleeTactic::Power) input.mQueued = ESM4::MeleeQueuedStrike::Power;
                actor.getClass().getCreatureStats(actor).setAttackingOrSpell(true);
            }
            else if (choice.mAction == ESM4::MeleeTactic::Block && MWWorld::Game::beginHeldBlock(world, actor, block))
            {
                // Block activation retires the previous attack input.
                combat.setMeleeAiIntent(key, intent, world.getStore());
            }
            combat.setMeleeInput(key, input);
            Log(Debug::Verbose) << "M15 NPC melee choice: actor=" << key.serialize()
                                << " action=" << choice.mAction << " duration=" << choice.mDuration;
        }
    }

    std::optional<std::int32_t> oblivionFightScore(
        MWWorld::World& world, const MWWorld::Ptr& actor, const MWWorld::Ptr& target,
        std::optional<std::int32_t> friendDisposition)
    {
        auto* combat = MWMechanics::combatService(world);
        if (world.getGameProfile() != ESM::GameProfile::Oblivion || !combat
            || actor.isEmpty() || target.isEmpty() || actor == target
            || (actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4))
            return std::nullopt;
        const auto key = actor.getCellRef().getFormKey();
        if (!combat->findActorValues(key)) return std::nullopt;
        const auto aggression = combat->getNonPlayerIntegerValue(actor, ESM4::AV::Aggression);
        if (aggression <= 0)
            return 0;
        const auto targetKey = target == world.getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
            : target.getCellRef().getFormKey();
        const auto disposition = MWWorld::Game::getDisposition(world, key, targetKey);
        if (!disposition)
            return std::nullopt;
        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seen;
        for (const auto& setting : world.getStore().get<ESM4::GameSetting>())
            if (seen.insert(setting.mId).second)
                settings.push_back(world.getStore().get<ESM4::GameSetting>().search(setting.mId));
        const auto distance = (actor.getRefData().getPosition().asVec3()
            - target.getRefData().getPosition().asVec3()).length();
        // Only positive fight scores are eligible.
        const ESM4::FightScoreInput input{*disposition, friendDisposition.value_or(0), aggression, distance,
            friendDisposition.has_value(), false, combat->getNonPlayerIntegerValue(actor, ESM4::AV::Responsibility)};
        return ESM4::fightScore(input, ESM4::buildFightScoreSettings(settings));
    }

    bool acquireOblivionCombat(MWBase::World& world, const MWWorld::Ptr& actor,
        std::span<const MWWorld::Ptr> candidates)
    {
        auto* nativeWorld = world.getGameProfile() == ESM::GameProfile::Oblivion
            ? dynamic_cast<MWWorld::World*>(&world) : nullptr;
        auto* combat = nativeWorld ? MWMechanics::combatService(*nativeWorld) : nullptr;
        auto* ai = nativeWorld ? packageService(*nativeWorld) : nullptr;
        if (!combat || !ai || actor.isEmpty()
            || (actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4))
            return false;
        if (!actor.isInCell() || !actor.getRefData().isEnabled() || actor.getBase()->isDeleted()
            || actor == world.getPlayerPtr())
            return false;
        const auto key = actor.getCellRef().getFormKey();
        if (const auto* scripts = MWWorld::scriptHost(*nativeWorld); scripts && scripts->isActorAiDisabled(key))
            return false;
        if (MWWorld::Game::hasCombatController(*nativeWorld, key).value_or(false))
            return false;
        const auto* values = combat->findActorValues(key);
        const auto* life = combat->findActorLife(key);
        if (!values || values->mProcess != ESM4::ActorValueProcess::Active
            || !life || life->mPhase != ESM4::ActorLifePhase::Alive
            || ai->isRestrained(actor) || ai->isRidingHorse(actor)
            || oblivionParalyzed(world, actor) || oblivionKnockedState(world, actor) != 0)
            return false;
        // Aggressive wildlife can detect an enemy without choosing to attack.
        // A zero-confidence actor keeps its package and cannot initiate melee.
        if (combat->getNonPlayerIntegerValue(actor, ESM4::AV::Confidence) <= 0)
            return false;
        const auto* state = ai->state(actor);
        if (state && state->mPackageType == ESM4::AIPackageType::Sleep
            && (state->mPhase == ESM4::PackagePhase::Act || state->mPhase == ESM4::PackagePhase::Wait))
            return false;
        const auto* find = state && state->mPackageType == ESM4::AIPackageType::Find
            ? world.getStore().search<ESM4::AIPackage>(state->mPackage)
            : nullptr;
        const bool creatureHunt = find && find->mTargetData.mKind == ESM4::PackageTargetKind::ObjectId
            && find->mTargetData.mDistance > 1;
        const auto player = world.getPlayerPtr();
        const auto playerKey = ESM::FormKey::dynamic("player", 1);
        const bool magicFollower = MWWorld::isPlayerMagicFollower(*nativeWorld, actor);
        const auto playerOpponents = magicFollower ? combat->combatOpponents(playerKey) : std::vector<ESM::FormKey>{};
        const auto* playerLife = combat->findActorLife(playerKey);
        const bool canDefendPlayer = actor.getType() == ESM::REC_NPC_4 && player.isInCell()
            && playerLife && playerLife->mPhase == ESM4::ActorLifePhase::Alive
            && combat->getNonPlayerIntegerValue(actor, ESM4::AV::Confidence) > 0
            && (actor.getCell() == player.getCell()
                || (actor.getCell()->isExterior() && player.getCell()->isExterior()
                    && !actor.getCell()->getCell()->getWorldSpace().empty()
                    && actor.getCell()->getCell()->getWorldSpace() == player.getCell()->getCell()->getWorldSpace()));
        bool queriedFriend = false;
        std::optional<std::int32_t> friendDisposition, selectedFriend;
        const auto candidateKey = [&](const MWWorld::Ptr& candidate) {
            return candidate == player ? ESM::FormKey::dynamic("player", 1)
                : candidate.getCellRef().getFormKey();
        };
        MWWorld::Ptr selected;
        float nearest = std::numeric_limits<float>::infinity();
        for (const auto& target : candidates)
        {
            if (target.isEmpty() || target == actor || !target.isInCell()
                || !target.getRefData().isEnabled() || target.getBase()->isDeleted()
                || (target != player && target.getType() != ESM::REC_NPC_4 && target.getType() != ESM::REC_CREA4)
                || (actor.getCell() != target.getCell()
                    && (!actor.getCell()->isExterior() || !target.getCell()->isExterior())))
                continue;
            const auto targetKey = candidateKey(target);
            const auto* targetValues = combat->findActorValues(targetKey);
            const auto* targetLife = combat->findActorLife(targetKey);
            if (!targetValues || targetValues->mProcess != ESM4::ActorValueProcess::Active
                || !targetLife || targetLife->mPhase != ESM4::ActorLifePhase::Alive)
                continue;
            const bool alliedTarget = target != player && MWWorld::isPlayerMagicFollower(*nativeWorld, target);
            if (magicFollower && (target == player || alliedTarget
                    || (MWWorld::Game::getCombatTarget(*nativeWorld, targetKey) != playerKey
                        && std::ranges::find(playerOpponents, targetKey) == playerOpponents.end())))
                continue;
            if (alliedTarget && MWWorld::Game::getCombatTarget(*nativeWorld, key) != playerKey
                && oblivionPlayerFightScore(*nativeWorld, actor).value_or(0) <= 0)
                continue;
            const float distance = (actor.getRefData().getPosition().asVec3()
                - target.getRefData().getPosition().asVec3()).length2();
            if (distance > nearest || (distance == nearest && !selected.isEmpty()
                    && !(targetKey < candidateKey(selected))))
                continue;
            std::optional<std::int32_t> defendingFriend;
            bool defendingEscort = false;
            if (canDefendPlayer && target != player
                && target.getCell()->getCell()->getWorldSpace() == player.getCell()->getCell()->getWorldSpace()
                && MWWorld::Game::getCombatTarget(*nativeWorld, targetKey) == playerKey)
            {
                defendingEscort = target.getType() == ESM::REC_NPC_4 && followsPlayer(*ai, key, playerKey)
                    && oblivionPlayerFightScore(*nativeWorld, target).value_or(0) > 0;
                if (target.getType() == ESM::REC_CREA4 || defendingEscort)
                {
                    // Use the current controller so StopCombat, retargeting and death revoke this context.
                    if (!queriedFriend)
                    {
                        friendDisposition = MWWorld::Game::getDisposition(*nativeWorld, key, playerKey);
                        queriedFriend = true;
                    }
                    defendingFriend = friendDisposition;
                }
            }
            // Find for a creature group owns this target. Hand off to combat
            // within sight and before the actors' collision bodies meet.
            constexpr float huntEngagementRange = 128.f;
            const bool huntingTarget = creatureHunt && target.getType() == ESM::REC_CREA4
                && state->mTarget == targetKey && state->mTargetBase == find->mTargetData.mReferenceKey
                && distance <= huntEngagementRange * huntEngagementRange
                && nativeWorld->getLOS(actor, target);
            if (magicFollower)
            {
                if (!nativeWorld->getLOS(actor, target))
                    continue;
            }
            else if (!huntingTarget)
            {
                const auto score = oblivionFightScore(*nativeWorld, actor, target, defendingFriend);
                if (!score || (*score <= 0 && !defendingEscort) || !ai->detection(actor, target).mDetected)
                    continue;
                if (*score <= 0
                    && (!defendingFriend || combat->getNonPlayerIntegerValue(actor, ESM4::AV::Aggression) <= 0
                        || MWWorld::Game::getDisposition(*nativeWorld, key, targetKey).value_or(ESM4::MaxDisposition)
                            >= *defendingFriend))
                    continue;
            }
            selected = target;
            nearest = distance;
            selectedFriend = defendingFriend;
        }
        // Practical nearest detected hostile policy, not original target ranking.
        // Publish only the selected controller; rejected candidates consume no RNG.
        if (selected.isEmpty() || !MWWorld::Game::executeStartCombat(*nativeWorld, actor, selected))
            return false;
        if (selectedFriend)
            Log(Debug::Info) << "M15 NPC Player defense: actor=" << key.serialize()
                << " target=" << candidateKey(selected).serialize() << " defended=" << playerKey.serialize()
                << " friend_disposition=" << *selectedFriend;
        return true;
    }

    std::optional<std::int32_t> oblivionPlayerFightScore(
        MWWorld::World& world, const MWWorld::Ptr& actor)
    {
        return oblivionFightScore(world, actor, world.getPlayerPtr());
    }

    bool acquireOblivionPlayerCombat(MWBase::World& world, const MWWorld::Ptr& actor)
    {
        const std::array candidates{world.getPlayerPtr()};
        return acquireOblivionCombat(world, actor, candidates);
    }

    bool updateOblivionMeleeAi(MWBase::World& world, const MWWorld::Ptr& actor, bool enabled, float duration)
    {
        auto* nativeWorld = world.getGameProfile() == ESM::GameProfile::Oblivion
            ? dynamic_cast<MWWorld::World*>(&world) : nullptr;
        auto* combat = nativeWorld ? MWMechanics::combatService(*nativeWorld) : nullptr;
        auto* ai = nativeWorld ? packageService(*nativeWorld) : nullptr;
        if (!combat || !ai || actor.isEmpty()
            || (actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4))
            return false;
        const auto key = actor.getCellRef().getFormKey();
        auto& stats = actor.getClass().getCreatureStats(actor);
        // This branch owns C++ AI controls. Lua disableAI is handled by the
        // caller before invoking it; Lua-controlled input is not cleared here.
        stats.setAttackingOrSpell(false);
        const auto currentTarget = MWWorld::Game::getCombatTarget(*nativeWorld, key);
        const bool engaged = currentTarget.has_value();
        const auto* values = combat->findActorValues(key);
        ESM::FormKey retreatCaster;
        if (values)
            for (const auto& effect : values->mMeleeEnchantmentModifiers)
                if (effect.mActorValue == ESM4::RuntimeMeleeEnchantmentModifier::TurnUndead)
                {
                    retreatCaster = effect.mOtherActor;
                    break;
                }
        if (retreatCaster.isNull() && values && !values->mTimedMagic.empty())
        {
            const bool undead = actor.getType() == ESM::REC_CREA4
                && actor.get<ESM4::Creature>()->mBase->mData.creatureType
                    == static_cast<std::uint8_t>(MWWorld::OblivionRole::CreatureType::Undead);
            if (ESM4::retreatsFromPlayerMagic(*values, undead, stats.getLevel()))
                retreatCaster = ESM::FormKey::dynamic("player", 1);
        }
        if (retreatCaster.isNull() && MWWorld::Game::isDemoralized(*nativeWorld, key))
            retreatCaster = ESM::FormKey::dynamic("player", 1);
        const bool retreating = !retreatCaster.isNull();
        auto& movement = actor.getClass().getMovementSettings(actor);
        if (engaged || retreating)
        {
            std::fill(std::begin(movement.mPosition), std::end(movement.mPosition), 0.f);
            std::fill(std::begin(movement.mRotation), std::end(movement.mRotation), 0.f);
        }
        const auto* life = combat->findActorLife(key);
        const auto* scripts = MWWorld::scriptHost(*nativeWorld);
        if (!enabled || (!engaged && !retreating) || !values || !life || life->mPhase != ESM4::ActorLifePhase::Alive
            || values->mProcess != ESM4::ActorValueProcess::Active || ai->isRestrained(actor)
            || (scripts && scripts->isActorAiDisabled(key))
            || ai->isRidingHorse(actor) || oblivionParalyzed(world, actor) || oblivionKnockedState(world, actor) != 0)
        {
            combat->clearMeleeAiIntent(key);
            ai->clearCombatRoute(actor);
            return engaged || retreating;
        }
        if (retreating)
        {
            const auto* melee = combat->findMeleeState(key);
            if ((melee && melee->mStrike) || combat->findSpellCast(key))
                combat->cancelActorActions(key);
            combat->clearMeleeAiIntent(key);
            const auto caster = retreatCaster == ESM::FormKey::dynamic("player", 1)
                ? world.getPlayerPtr() : ai->resolveReference(retreatCaster);
            if (!caster.isEmpty())
                ai->retreatFromCombatTarget(actor, caster, duration);
            return true;
        }
        // The controller can acquire a target while a scripted attack or a
        // counter is playing. Let its owner finish the strike before the AI
        // picks another action. Only an AI-owned strike can be retargeted.
        if (const auto* melee = combat->findMeleeState(key); melee && melee->mStrike
            && (!melee->mAiIntent || melee->mStrike->mKind == ESM4::MeleeStrikeKind::Counter))
            return true;
        if (currentTarget->isNull())
        {
            combat->clearMeleeAiIntent(key);
            ai->clearCombatRoute(actor);
            return true; // An allocated-empty controller has no attack target.
        }
        const auto policy = combat->resolveCombatPolicy(world.getStore(), values->mBase, key);
        const auto& style = policy.mStandard;
        const bool stationary = isOblivionStationaryMeleeStyle(style);
        const auto target = *currentTarget == ESM::FormKey::dynamic("player", 1)
            ? world.getPlayerPtr() : ai->resolveReference(*currentTarget);
        const auto* targetLife = combat->findActorLife(*currentTarget);
        if (target.isEmpty() || !target.isInCell() || !target.getRefData().isEnabled()
            || !targetLife || targetLife->mPhase != ESM4::ActorLifePhase::Alive)
        {
            combat->clearMeleeAiIntent(key);
            ai->clearCombatRoute(actor);
            return true;
        }
        const auto* physics = dynamic_cast<const MWPhysics::PhysicsSystem*>(world.getRayCasting());
        if (!physics || !physics->getActor(actor) || !physics->getActor(target))
        {
            combat->clearMeleeAiIntent(key);
            ai->clearCombatRoute(actor);
            return true; // Lost collision residence cannot turn into a substituted hit or cost.
        }
        const auto* priorMelee = combat->findMeleeState(key);
        auto& staffInventory = actor.getClass().getInventoryStore(actor);
        auto staffItem = staffInventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
        const auto staffInputs = [&](const MWWorld::Ptr& item) -> std::optional<MWWorld::OblivionStaffCastInputs> {
            if (item.getType() != ESM::REC_WEAP) return {};
            const auto id = MWWorld::OblivionProfileServices::nativeItemId(world.getStore(), item.getCellRef().getRefId());
            const auto* weapon = world.getStore().get<ESM4::Weapon>().search(id);
            if (!weapon || item.getCellRef().getItemCondition(weapon->mData.health) <= 0) return {};
            auto inputs = MWWorld::resolveOblivionStaffCastInputs(
                world.getStore(), *weapon, MWWorld::scriptHost(*nativeWorld));
            if (inputs && inputs->mDamage.mEffectCode == ESM::fourCC("STRP"))
                return {};
            return inputs;
        };
        if (staffItem == staffInventory.end() && !combat->findSpellCast(key)
            && (!priorMelee || (!priorMelee->mStrike && !priorMelee->mReaction)))
            for (auto item = staffInventory.begin(); item != staffInventory.end(); ++item)
                if (const auto inputs = staffInputs(*item))
                {
                    const float charge = item->getCellRef().getEnchantmentCharge();
                    if ((charge < 0 ? inputs->mMaximumCharge : charge) < inputs->mAuthoredChargeCost) continue;
                    staffInventory.equip(MWWorld::InventoryStore::Slot_CarriedRight, item);
                    staffItem = staffInventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
                    Log(Debug::Info) << "M16 staff equipped: actor=" << key.serialize();
                    break;
                }
        if (staffItem != staffInventory.end())
            if (const auto inputs = staffInputs(*staffItem))
            {
                const float charge = staffItem->getCellRef().getEnchantmentCharge();
                if ((charge < 0 ? inputs->mMaximumCharge : charge) >= inputs->mAuthoredChargeCost
                    || combat->findSpellCast(key))
                {
                    if (MWWorld::Game::getCombatTarget(*nativeWorld, key) != currentTarget) return true;
                    combat->engage(key, *currentTarget);
                    combat->clearMeleeAiIntent(key);
                    stats.setDrawState(DrawState::Weapon);
                    const auto delta = target.getRefData().getPosition().asVec3()
                        - actor.getRefData().getPosition().asVec3();
                    static_cast<void>(zTurn(actor, std::atan2(delta.x(), delta.y())));
                    const bool visible = world.getLOS(actor, target);
                    if (visible) ai->clearCombatRoute(actor);
                    else ai->approachCombatTarget(actor, target, duration);
                    stats.setAttackingOrSpell(visible && style.mAttackChance != 0);
                    return true;
                }
                // An exhausted staff cannot be treated as an ordinary melee weapon.
                staffInventory.unequipSlot(MWWorld::InventoryStore::Slot_CarriedRight);
            }
        if (actor.getType() == ESM::REC_CREA4)
        {
            auto* animation = nativeWorld->getAnimation(actor);
            if (animation && (animation->hasAnimation("casttarget") || animation->hasAnimation("casttarget_a")))
                if (const auto spell = MWWorld::resolveOblivionCreatureCombatSpell(world.getStore(), values->mBase))
                {
                    combat->engage(key, *currentTarget);
                    combat->clearMeleeAiIntent(key);
                    const auto delta = target.getRefData().getPosition().asVec3()
                        - actor.getRefData().getPosition().asVec3();
                    const bool facing
                        = zTurn(actor, std::atan2(delta.x(), delta.y()), osg::DegreesToRadians(facingToleranceDegrees));
                    const bool visible = delta.length2() < sightDistance * sightDistance && world.getLOS(actor, target);
                    if (visible || combat->findSpellCast(key)) ai->clearCombatRoute(actor);
                    else ai->approachCombatTarget(actor, target, duration);
                    stats.setAttackingOrSpell(visible && facing && style.mAttackChance != 0
                        && combat->getNonPlayerValue(actor, ESM4::AV::Magicka) >= spell->mCost);
                    return true;
                }
        }
        if (updateOwnedBow(*nativeWorld, actor, target, *combat, *ai, style, duration)) return true;
        if (const auto* afterEquipment = combat->findMeleeState(key); !afterEquipment || !afterEquipment->mStrike)
            equipMeleeWeapon(*nativeWorld, actor, *combat);
        // Equipment observers can stop combat or replace its target.
        if (MWWorld::Game::getCombatTarget(*nativeWorld, key) != currentTarget)
        {
            combat->clearMeleeAiIntent(key);
            ai->clearCombatRoute(actor);
            return MWWorld::Game::hasCombatController(*nativeWorld, key).value_or(false);
        }
        // StopCombat on the other actor clears symmetric bookkeeping, not
        // this actor's directed controller. Reconcile the live owned edge
        // before publishing an intent whose persistence requires that edge.
        combat->engage(key, *currentTarget);
        combat->setMeleeAiIntent(key, {*currentTarget, policy.mStyle}, world.getStore());
        stats.setDrawState(DrawState::Weapon);
        const auto* melee = combat->findMeleeState(key);
        if (melee && melee->mStrike)
            return true; // Release input while the actual controller owns playback.
        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seen;
        for (const auto& setting : world.getStore().get<ESM4::GameSetting>())
            if (seen.insert(setting.mId).second)
                settings.push_back(world.getStore().get<ESM4::GameSetting>().search(setting.mId));
        const auto reachSettings = ESM4::buildMeleeReachSettings(settings);
        const float placed = actor.getCellRef().getScale();
        osg::Vec3f scale(placed, placed, placed);
        actor.getClass().adjustScale(actor, scale, true);
        const bool creature = actor.getType() == ESM::REC_CREA4;
        const auto naturalReach = creature ? actor.get<ESM4::Creature>()->mBase->mAttackReach : std::nullopt;
        if (creature && !naturalReach)
            throw std::invalid_argument("native stationary Creature lacks RNAM reach");
        float reach = creature ? ESM4::creatureMeleeReach(*naturalReach,
            actor.get<ESM4::Creature>()->mBase->mData.creatureType, scale.z(), reachSettings)
            : ESM4::unarmedMeleeReach(scale.z(), reachSettings);
        auto& inventory = actor.getClass().getInventoryStore(actor);
        const ESM4::Weapon* weapon = nullptr;
        if (const auto equipped = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
            equipped != inventory.end())
        {
            const auto id = MWWorld::OblivionProfileServices::nativeItemId(world.getStore(), equipped->getCellRef().getRefId());
            const auto* form = id.getIf<ESM::FormId>();
            weapon = form ? world.getStore().get<ESM4::Weapon>().search(*form) : nullptr;
            if (!weapon || !ESM4::WeaponType::melee(weapon->mData.type))
            {
                combat->clearMeleeAiIntent(key);
                throw std::runtime_error("native stationary melee requires unarmed or ordinary melee WEAP equipment");
            }
            reach = ESM4::weaponMeleeReach(weapon->mData.reach, scale.z(), reachSettings);
        }
        // A mobile fighter can turn in place when its target is already within
        // reach. Testing the hit cone first can send it into a blocked approach
        // instead, especially for large creatures in contact with a smaller actor.
        const bool reachable = canReachOblivionMeleeTarget(world, actor, target, reach, stationary);
        bool facing = stationary;
        if (!stationary && reachable)
        {
            const auto delta = target.getRefData().getPosition().asVec3()
                - actor.getRefData().getPosition().asVec3();
            facing = zTurn(actor, std::atan2(delta.x(), delta.y()), osg::DegreesToRadians(facingToleranceDegrees));
        }
        if (!stationary && !reachable)
            ai->approachCombatTarget(actor, target, duration);
        else
            ai->clearCombatRoute(actor);
        if (creature || stationary)
            stats.setAttackingOrSpell(reachable && facing && style.mAttackChance != 0);
        else
            updateNpcMeleeInput(*nativeWorld, *combat, actor, policy, weapon, settings, reachable && facing, duration);
        return true;
    }
}
