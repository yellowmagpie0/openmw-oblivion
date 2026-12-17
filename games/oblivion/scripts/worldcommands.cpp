#include <games/oblivion/rules/processcodes.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <components/esm4/runtimelimits.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <components/esm3/loadmgef.hpp>
#include <components/esm4/loadachr.hpp>
#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include "oblivionscriptmanager.hpp"
#include "../mechanics/oblivionai.hpp"

#include <components/debug/eventrecorder.hpp>
#include <components/debug/debuglog.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>
#include <components/esm4/loadfact.hpp>
#include <components/esm4/loadgmst.hpp>
#include <games/oblivion/rules/referenceflags.hpp>
#include <games/oblivion/world/oblivionspawn.hpp>
#include <apps/openmw/mwrender/animation.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadcrea.hpp>
#include <games/oblivion/rules/factionrules.hpp>
#include <games/oblivion/state/playerfencing.hpp>
#include <games/oblivion/rules/playermiscstats.hpp>
#include <games/oblivion/rules/playermurderstate.hpp>
#include <games/oblivion/rules/combatsettings.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <games/oblivion/state/legacydeathmarker.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwbase/mechanicsmanager.hpp>
#include <apps/openmw/mwbase/luamanager.hpp>
#include <apps/openmw/mwworld/scene.hpp>
#include <apps/openmw/mwworld/cellstore.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <games/oblivion/world/oblivionroles.hpp>
#include <games/oblivion/world/oblivioninteraction.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <games/oblivion/world/oblivioncombatdata.hpp>
#include <games/oblivion/world/oblivionlevelled.hpp>
#include <games/oblivion/mechanics/oblivionbounditems.hpp>
#include <games/oblivion/world/oblivionownership.hpp>
#include <apps/openmw/mwmechanics/npcstats.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <games/oblivion/mechanics/oblivionmelee.hpp>
#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <apps/openmw/mwrender/renderingmanager.hpp>

namespace MWWorld
{
    std::optional<double> World::Game::getScriptKnockedState(const World& gameWorld, const ESM::FormKey& actor)
    {
        const auto key = ESM4::runtimeReferenceKey(actor);
        if (!MWMechanics::combatService(gameWorld) || !MWMechanics::combatService(gameWorld)->findActorValues(key))
            return std::nullopt;
        return ESM4::nativeScriptKnockedState(MWMechanics::combatService(gameWorld)->getProcessKnockedState(key)) ? 1.0 : 0.0;
    }

    bool World::Game::setPlayerCrimeLevel(World& gameWorld, int amount)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !MWMechanics::combatService(gameWorld) || gameWorld.getPlayerPtr().isEmpty()
            || !MWMechanics::combatService(gameWorld)->findActorValues(ESM::FormKey::dynamic("player", 1)))
            return false;
        MWMechanics::combatService(gameWorld)->setPlayerCrimeLevel(gameWorld.getPlayer(), amount,
            resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore));
        return true;
    }

    std::optional<double> World::Game::getScriptActorValue(World& gameWorld, const ESM::FormKey& actor,
        std::uint8_t value, bool base)
    {
        const auto key = ESM4::runtimeReferenceKey(actor);
        if (!MWMechanics::combatService(gameWorld) || !MWMechanics::combatService(gameWorld)->findActorValues(key))
            return std::nullopt;
        Ptr resident;
        if (key == ESM::FormKey::dynamic("player", 1))
            resident = gameWorld.getPlayerPtr();
        else if (key.isDynamic())
            resident = gameWorld.mWorldModel.getDynamicNativePtr(key);
        else if (const auto id = ESM::FormKeyResolver(gameWorld.mContentFiles).toFormId(key))
            resident = gameWorld.mWorldModel.getPtr(*id);
        bool disabled = false;
        if (!resident.isEmpty())
            disabled = !resident.getRefData().isEnabled();
        else
        {
            const ESM4::RuntimeReferenceState* saved = nullptr;
            if (activeSnapshot(gameWorld))
            {
                const auto reference = std::find_if(activeSnapshot(gameWorld)->mReferences.begin(),
                    activeSnapshot(gameWorld)->mReferences.end(), [&](const auto& ref) { return ref.mKey == key; });
                if (reference != activeSnapshot(gameWorld)->mReferences.end())
                    saved = &*reference;
            }
            if (saved)
                disabled = !saved->mEnabled;
            else if (const auto* reference = gameWorld.mStore.search<ESM4::ActorCharacter>(key))
                disabled = (reference->mFlags & ESM4::Rec_Disabled) != 0;
            else if (const auto* creatureRef = gameWorld.mStore.search<ESM4::ActorCreature>(key))
                disabled = (creatureRef->mFlags & ESM4::Rec_Disabled) != 0;
        }
        // Current Encumbrance is an inventory query, not a scalar AV ledger
        // entry. Preserve the separate base and disabled-reference dispatch.
        // The native weight query also applies worn-armor mastery reductions.
        if (value == ESM4::AV::Encumbrance && !base && !disabled && !resident.isEmpty())
            return resident == gameWorld.getPlayerPtr() ? MWWorld::Game::getPlayerEncumbrance(gameWorld)
                : resident.getType() == ESM::REC_NPC_4
                ? MWMechanics::oblivionNpcEncumbrance(gameWorld, resident)
                : MWMechanics::oblivionInventoryWeight(gameWorld, resident);
        if (value == ESM4::AV::Invisibility && !base && !disabled && !resident.isEmpty()
            && resident.getClass().getCreatureStats(resident).getMagicEffects()
                .getOrDefault(ESM::MagicEffect::Invisibility).getMagnitude() > 0.f)
            return 1.0;
        const double native = MWMechanics::combatService(gameWorld)->getScriptActorValue(key, value, base, disabled, gameWorld.mStore);
        if (value == ESM4::AV::WaterBreathing && !base && !disabled && key == ESM::FormKey::dynamic("player", 1))
            return native + oblivionPotionWaterBreathing(resident);
        return native;
    }

    namespace
    {
        void notifyReputationChange(std::string_view name, std::int32_t before, std::int32_t after)
        {
            if (before == after)
                return;
            if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
            {
                const auto delta = static_cast<std::int64_t>(after) - before;
                windows->showHudEvent(delta > 0 ? MWGui::HudEventKind::Gain : MWGui::HudEventKind::Loss,
                    std::string(name) + (delta > 0 ? " +" : " ") + std::to_string(delta) + "  (" + std::to_string(after) + ")");
            }
        }

        ESM4::PlayerReputationState legacyPlayerReputation(const Ptr& player, const ESM4::RuntimeState* state)
        {
            ESM4::PlayerReputationState result;
            result.mFame = player.getClass().getNpcStats(player).getReputation();
            result.mBountyAccumulator.reset(); // Legacy saves did not own this field.
            if (state)
                if (const auto found = state->mPlayer.mActorValues.find("infamy");
                    found != state->mPlayer.mActorValues.end())
                {
                    const double integer = std::trunc(found->second);
                    if (!std::isfinite(integer) || integer < std::numeric_limits<std::int32_t>::min()
                        || integer > std::numeric_limits<std::int32_t>::max())
                        throw std::invalid_argument("legacy Infamy cannot fit native int32 storage");
                    result.mInfamy = static_cast<std::int32_t>(integer);
                }
            return result;
        }
    }

    std::optional<std::int32_t> World::Game::getPlayerInfamy(const World& gameWorld)
    {
        if (MWMechanics::combatService(gameWorld))
            if (const auto reputation = MWMechanics::combatService(gameWorld)->playerReputation())
                return reputation->mInfamy;
        return std::nullopt;
    }

    bool World::Game::modifyPlayerInfamy(World& gameWorld, std::int32_t delta)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !MWMechanics::combatService(gameWorld) || !gameWorld.mPlayer || gameWorld.getPlayerPtr().isEmpty()
            || !MWMechanics::combatService(gameWorld)->findActorValues(ESM::FormKey::dynamic("player", 1)))
            return false;
        const auto owned = MWMechanics::combatService(gameWorld)->playerReputation();
        const auto reputation = owned ? *owned : legacyPlayerReputation(gameWorld.getPlayerPtr(), activeSnapshot(gameWorld));
        auto legacy = activeSnapshot(gameWorld) ? activeSnapshot(gameWorld)->mPlayer.mActorValues : decltype(ESM4::RuntimePlayerState::mActorValues){};
        if (const auto found = legacy.find("infamy"); found != legacy.end())
        {
            legacy.try_emplace("legacy.infamy", found->second);
            legacy.erase(found);
        }
        const auto updated = ESM4::modifyPlayerInfamy(reputation, delta);
        MWMechanics::combatService(gameWorld)->publishPlayerReputation(*gameWorld.mPlayer, updated,
            resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore));
        if (activeSnapshot(gameWorld))
            activeSnapshot(gameWorld)->mPlayer.mActorValues.swap(legacy);
        notifyReputationChange("Infamy", reputation.mInfamy, updated.mInfamy);
        return true;
    }

    bool World::Game::modifyPlayerFame(World& gameWorld, std::int32_t delta)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !MWMechanics::combatService(gameWorld) || !gameWorld.mPlayer || gameWorld.getPlayerPtr().isEmpty()
            || !MWMechanics::combatService(gameWorld)->findActorValues(ESM::FormKey::dynamic("player", 1)))
            return false;
        const auto owned = MWMechanics::combatService(gameWorld)->playerReputation();
        const auto reputation = owned ? *owned : legacyPlayerReputation(gameWorld.getPlayerPtr(), activeSnapshot(gameWorld));
        auto legacy = activeSnapshot(gameWorld) ? activeSnapshot(gameWorld)->mPlayer.mActorValues : decltype(ESM4::RuntimePlayerState::mActorValues){};
        if (const auto found = legacy.find("infamy"); found != legacy.end())
        {
            legacy.try_emplace("legacy.infamy", found->second);
            legacy.erase(found);
        }
        const auto updated = ESM4::modifyPlayerFame(reputation, delta);
        MWMechanics::combatService(gameWorld)->publishPlayerReputation(*gameWorld.mPlayer, updated,
            resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore));
        if (activeSnapshot(gameWorld))
            activeSnapshot(gameWorld)->mPlayer.mActorValues.swap(legacy);
        notifyReputationChange("Fame", reputation.mFame, updated.mFame);
        return true;
    }

    bool World::Game::requestReputation(World& gameWorld, const Ptr& actor, int amount)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !MWMechanics::combatService(gameWorld) || !gameWorld.mPlayer
            || actor.isEmpty() || !MWMechanics::combatService(gameWorld)->findActorValues(ESM::FormKey::dynamic("player", 1)))
            return false;
        if (actor != gameWorld.getPlayerPtr())
            throw std::invalid_argument("native nonplayer Fame has no writable reference counter");
        const auto owned = MWMechanics::combatService(gameWorld)->playerReputation();
        auto reputation = owned ? *owned : legacyPlayerReputation(actor, activeSnapshot(gameWorld));
        const auto oldFame = reputation.mFame;
        reputation.mFame = amount;
        auto legacy = activeSnapshot(gameWorld) ? activeSnapshot(gameWorld)->mPlayer.mActorValues : decltype(ESM4::RuntimePlayerState::mActorValues){};
        if (const auto found = legacy.find("infamy"); found != legacy.end())
        {
            legacy.try_emplace("legacy.infamy", found->second);
            legacy.erase(found);
        }
        MWMechanics::combatService(gameWorld)->publishPlayerReputation(*gameWorld.mPlayer, reputation,
            resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore));
        if (activeSnapshot(gameWorld))
            activeSnapshot(gameWorld)->mPlayer.mActorValues.swap(legacy);
        notifyReputationChange("Fame", oldFame, reputation.mFame);
        return true;
    }

    std::optional<bool> World::Game::getVampire(const World& gameWorld, const ESM::FormKey& actor)
    {
        const auto key = ESM4::runtimeReferenceKey(actor);
        if (!MWMechanics::combatService(gameWorld))
            return std::nullopt;
        const auto* values = MWMechanics::combatService(gameWorld)->findActorValues(key);
        if (!values)
            return std::nullopt;
        // Native 4F4830 -> 5E04C0 uses the signed integer AV69 getter even
        // for disabled actors. Its strictly-positive test differs from PARA.
        return values->mOwner == ESM4::ActorValueOwner::Player
            ? MWMechanics::combatService(gameWorld)->getPlayerIntegerValue(ESM4::AV::Vampirism) > 0
            : MWMechanics::combatService(gameWorld)->getNonPlayerIntegerValue(
                  key, ESM4::AV::Vampirism, gameWorld.mStore)
                > 0;
    }

    std::optional<bool> World::Game::isCombatTarget(const World& gameWorld, const ESM::FormKey& actor, const ESM::FormKey& target)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion) return std::nullopt;
        const auto owner = ESM4::runtimeReferenceKey(actor);
        const auto other = ESM4::runtimeReferenceKey(target);
        if (!MWWorld::Game::hasCombatController(gameWorld, owner).value_or(false)) return false;
        const auto base = MWWorld::Game::getReferenceBaseKey(gameWorld, other);
        if (!base || (!gameWorld.mStore.search<ESM4::Npc>(*base) && !gameWorld.mStore.search<ESM4::Creature>(*base))) return false;
        const auto& entries = activeSnapshot(gameWorld)->mCombatControllers.at(owner);
        return std::ranges::any_of(entries, [&](const auto& entry) { return entry.mTarget == other; });
    }

    std::optional<ESM::FormKey> World::Game::getCombatTarget(const World& gameWorld, const ESM::FormKey& actor)
    {
        if (!MWWorld::Game::hasCombatController(gameWorld, actor).value_or(false)) return std::nullopt;
        const auto& entries = activeSnapshot(gameWorld)->mCombatControllers.at(ESM4::runtimeReferenceKey(actor));
        return entries.empty() ? ESM::FormKey{} : entries.front().mTarget;
    }

    bool World::Game::executeStartCombat(World& gameWorld, const Ptr& actor, const Ptr& opponent)
    {
        if (!MWMechanics::combatService(gameWorld)) return false;
        if (gameWorld.mRetainedSimulation && !gameWorld.mRetainedSimulation->mDetached)
            throw std::logic_error("Outgoing World simulation is frozen before detachment");
        const auto keyOf = [&](const Ptr& ptr) {
            if (ptr.isEmpty() || (ptr != gameWorld.getPlayerPtr()
                    && ptr.getType() != ESM::REC_NPC_4 && ptr.getType() != ESM::REC_CREA4))
                throw std::invalid_argument("native StartCombat requires resident actor references");
            const auto key = ptr == gameWorld.getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
                : ESM4::runtimeReferenceKey(ptr.getCellRef().getFormKey());
            const auto* values = MWMechanics::combatService(gameWorld)->findActorValues(key);
            const auto* life = MWMechanics::combatService(gameWorld)->findActorLife(key);
            if (!values || !life || values->mBase != life->mBase)
                throw std::invalid_argument("native StartCombat requires initialized actor processes");
            return key;
        };
        const auto owner = keyOf(actor), target = keyOf(opponent);
        // The native command checks +198(false) on both actors before invoking
        // the process. Self rejection is later: an existing visible controller
        // still admits the script's spell-selection tail after that rejection.
        if (MWMechanics::combatService(gameWorld)->findActorLife(owner)->mPhase != ESM4::ActorLifePhase::Alive
            || MWMechanics::combatService(gameWorld)->findActorLife(target)->mPhase != ESM4::ActorLifePhase::Alive)
            return true;
        const bool player = actor == gameWorld.getPlayerPtr();
        const bool current = MWWorld::Game::hasCombatController(gameWorld, owner).value_or(false);
        ESM4::CombatControllerTargets targets(current
                ? activeSnapshot(gameWorld)->mCombatControllers.at(owner) : std::vector<ESM4::CombatControllerTarget>{});
        const auto priority = targets.nextScriptPriority();
        const bool existing = targets.contains(target);
        bool admitted = owner != target;
        if (!existing)
        {
            if (actor.getType() == ESM::REC_CREA4 && MWMechanics::packageService(gameWorld))
                if (const auto* ai = MWMechanics::packageService(gameWorld)->state(actor); ai && !ai->mRider.isNull())
                    admitted = false; // Creature+388 reads its actual rider pointer.
            const auto speed = player
                ? MWMechanics::combatService(gameWorld)->getPlayerIntegerValue(ESM4::AV::Speed)
                : MWMechanics::combatService(gameWorld)->getNonPlayerIntegerValue(actor, ESM4::AV::Speed);
            if (admitted && speed == 0)
            {
                const auto settings = [&] {
                    std::vector<const ESM4::GameSetting*> records;
                    std::set<ESM::FormId> seen;
                    for (const auto& setting : gameWorld.mStore.get<ESM4::GameSetting>())
                        if (seen.insert(setting.mId).second)
                            records.push_back(gameWorld.mStore.get<ESM4::GameSetting>().search(setting.mId));
                    return ESM4::buildMeleeReachSettings(records);
                }();
                // +26C is the unscaled natural reach. Weapon reach, body bounds
                // and placed/racial scale do not participate in this gate.
                float reach = ESM4::unarmedMeleeReach(1.f, settings);
                if (actor.getType() == ESM::REC_CREA4)
                {
                    const auto& creature = *actor.get<ESM4::Creature>()->mBase;
                    if (!creature.mAttackReach)
                        throw std::invalid_argument("native rooted Creature lacks RNAM reach");
                    reach = ESM4::creatureMeleeReach(*creature.mAttackReach, creature.mData.creatureType, 1.f, settings);
                }
                float distance = std::numeric_limits<float>::max();
                if (actor.isInCell() && opponent.isInCell() && opponent.getRefData().isEnabled()
                    && !opponent.getRefData().isDeletedByContentFile() && opponent.getCellRef().getCount() != 0)
                {
                    const auto* from = actor.getCell()->getCell();
                    const auto* to = opponent.getCell()->getCell();
                    const bool sameSpace = from == to || (from->isExterior() && to->isExterior()
                        && !from->getWorldSpace().empty() && from->getWorldSpace() == to->getWorldSpace());
                    if (sameSpace)
                    {
                        const auto& sourcePosition = actor.getRefData().getPosition();
                        const auto& targetPosition = opponent.getRefData().getPosition();
                        distance = ESM4::combatControllerDistance(
                            {sourcePosition.pos[0], sourcePosition.pos[1], sourcePosition.pos[2]},
                            {targetPosition.pos[0], targetPosition.pos[1], targetPosition.pos[2]});
                    }
                }
                // Computed +infinity is a native distance overflow, rather
                // than a malformed externally supplied geometry value.
                admitted = std::isfinite(distance)
                    && ESM4::admitsCombatControllerTarget(owner, target, {}, 0, reach, distance);
            }
        }
        // Player +330/+334 never expose or reuse the hidden process package.
        // Generic package queries still observe it, so persist each replacement.
        if (!admitted && !current) return true;
        if (admitted && !existing)
        {
            if (targets.entries().size() >= ESM4::sMaximumCollectionSize)
                throw std::length_error("native combat-controller target limit exceeded");
            targets.add({target, 200, 1, 0, 0});
        }
        // A new forced entry is marked 1, so the native default-priority branch
        // skips its single-target rewrite. Existing fronts supply the override.
        if (priority) targets.applyScriptPriority(target, *priority);
        auto initial = activeSnapshot(gameWorld) ? nullptr
            : std::make_unique<ESM4::RuntimeState>(MWWorld::Game::captureRuntimeState(gameWorld));
        auto controllers = activeSnapshot(gameWorld) ? activeSnapshot(gameWorld)->mCombatControllers : initial->mCombatControllers;
        if (!controllers.contains(owner) && controllers.size() >= ESM4::sMaximumCollectionSize)
            throw std::length_error("native combat-controller owner limit exceeded");
        controllers.insert_or_assign(owner,
            std::vector<ESM4::CombatControllerTarget>(targets.entries().begin(), targets.entries().end()));
        // Finish all allocations before publishing. Keep the combat service's
        // address and any active contact-continuation leases intact.
        if (!player && admitted && !existing) MWMechanics::combatService(gameWorld)->engage(owner, target);
        if (player || (!current && actor.getType() == ESM::REC_NPC_4)) MWMechanics::combatService(gameWorld)->drawNativeRandom();
        // Script tail 5148E2 queries the visible +330 controller, so hidden
        // Player packages skip it. In the current no-active-magic-item domain,
        // both CHML and INVI selections execute 5E91E0. Each consumes a random
        // word even when there are no matching spells. Existing targets and
        // allocated-empty controllers still execute this tail. Nonempty spell
        // selection and casting initialization require their own lifecycle owner;
        // these draws do not stand in for those unimplemented consequences.
        if (!player)
        {
            MWMechanics::combatService(gameWorld)->drawNativeRandom();
            MWMechanics::combatService(gameWorld)->drawNativeRandom();
        }
        if (initial) gameWorld.runtimeStorage()->mSnapshots.mActive.swap(initial);
        activeSnapshot(gameWorld)->mCombatControllers.swap(controllers);
        if (!current && admitted && !player)
        {
            MWWorld::Game::updateBoundEquipment(gameWorld, actor, true);
            // Publish the controller before running scripts. The handler may
            // query combat state or call StartCombat again on the same actor.
            if (scriptHost(gameWorld))
                scriptHost(gameWorld)->dispatchObjectEvent(owner, "onstartcombat", target);
        }
        return true;
    }

    bool World::Game::executeStopCombat(World& gameWorld, const Ptr& actor)
    {
        if (!MWMechanics::combatService(gameWorld)) return false;
        if (gameWorld.mRetainedSimulation && !gameWorld.mRetainedSimulation->mDetached)
            throw std::logic_error("Outgoing World simulation is frozen before detachment");
        const auto key = actor == gameWorld.getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
            : actor.isEmpty() ? ESM::FormKey{} : ESM4::runtimeReferenceKey(actor.getCellRef().getFormKey());
        if (!MWWorld::Game::hasCombatController(gameWorld, key).value_or(false)) return true;
        const auto* life = MWMechanics::combatService(gameWorld)->findActorLife(key);
        if (!life) throw std::invalid_argument("native StopCombat requires initialized life authority");
        auto controllers = activeSnapshot(gameWorld)->mCombatControllers;
        if (life->mPhase == ESM4::ActorLifePhase::Alive) controllers.erase(key);
        else controllers.at(key).clear(); // Direct native stop retains a nonliving actor's empty baseC.
        MWMechanics::combatService(gameWorld)->stopCombat(key);
        MWMechanics::combatService(gameWorld)->cancelActorActions(key);
        activeSnapshot(gameWorld)->mCombatControllers.swap(controllers);
        return true;
    }

    bool World::Game::executeStopCombatAlarmOnActor(World& gameWorld, const Ptr& actor)
    {
        if (!MWMechanics::combatService(gameWorld) || actor.isEmpty()) return false;
        if (gameWorld.mRetainedSimulation && !gameWorld.mRetainedSimulation->mDetached)
            throw std::logic_error("Outgoing World simulation is frozen before detachment");
        const auto player = ESM::FormKey::dynamic("player", 1);
        const auto subject = actor == gameWorld.getPlayerPtr() ? player
            : ESM4::runtimeReferenceKey(actor.getCellRef().getFormKey());
        if (!MWMechanics::combatService(gameWorld)->findActorValues(subject) || !MWMechanics::combatService(gameWorld)->findActorLife(subject))
            throw std::invalid_argument("native combat alarm stop requires initialized actor");
        if (!activeSnapshot(gameWorld)) return true;
        auto controllers = activeSnapshot(gameWorld)->mCombatControllers;
        std::vector<ESM::FormKey> cancelled, stopped;
        // Original501D80 ->675D50 visits all process lists. Active actors
        // receive a target-specific stop; Low actors reset their base package.
        // Player +340 is a no-op, including its hidden base combat package.
        // Alarm packages (native type15) have no producer in this profile yet;
        // process Alert and committed crime history are separate state owners.
        for (auto it = controllers.begin(); it != controllers.end();)
        {
            const auto owner = it->first;
            if (owner == player) { ++it; continue; }
            const auto* values = MWMechanics::combatService(gameWorld)->findActorValues(owner);
            const auto* life = MWMechanics::combatService(gameWorld)->findActorLife(owner);
            if (!values || !life) throw std::logic_error("combat controller has no actor authority");
            const bool full = owner == subject || values->mProcess == ESM4::ActorValueProcess::Low;
            const auto count = it->second.size();
            if (full) it->second.clear();
            else std::erase_if(it->second, [&](const auto& target) { return target.mTarget == subject; });
            if (full || it->second.size() != count) cancelled.push_back(owner);
            if (full || (count && it->second.empty()))
            {
                stopped.push_back(owner);
                if (values->mProcess == ESM4::ActorValueProcess::Low
                    || life->mPhase == ESM4::ActorLifePhase::Alive)
                { it = controllers.erase(it); continue; }
            }
            ++it;
        }
        // All preparation precedes publication. Released projectiles retain
        // their independent flight ownership when the caster stops combat.
        activeSnapshot(gameWorld)->mCombatControllers.swap(controllers);
        for (const auto& owner : cancelled)
        {
            MWMechanics::combatService(gameWorld)->cancelActorActions(owner);
            MWMechanics::combatService(gameWorld)->clearMeleeAiIntent(owner);
        }
        for (const auto& owner : stopped) MWMechanics::combatService(gameWorld)->stopCombat(owner);
        MWMechanics::combatService(gameWorld)->stopCombat(subject);
        return true;
    }

    std::optional<std::uint16_t> World::Game::getFriendHit(const World& gameWorld,
        const ESM::FormKey& actor, const ESM::FormKey& target)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion) return std::nullopt;
        const auto owner = ESM4::runtimeReferenceKey(actor);
        const auto other = ESM4::runtimeReferenceKey(target);
        for (const auto& key : {owner, other})
        {
            const auto base = MWWorld::Game::getReferenceBaseKey(gameWorld, key);
            if (!base || (!gameWorld.mStore.search<ESM4::Npc>(*base) && !gameWorld.mStore.search<ESM4::Creature>(*base))) return 0;
        }
        // The native getter does not allocate an absent extra or materialize
        // a process. It returns the first matching uint16 entry, even zero.
        if (activeSnapshot(gameWorld))
            if (const auto found = activeSnapshot(gameWorld)->mFriendHitCounters.find(owner);
                found != activeSnapshot(gameWorld)->mFriendHitCounters.end())
                for (const auto& entry : found->second)
                    if (entry.mTarget == other) return entry.mCount;
        return 0;
    }

    bool World::Game::setFactionRank(World& gameWorld, const ESM::FormKey& actor, const ESM::FormKey& faction, std::int32_t rank)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !MWMechanics::combatService(gameWorld)) return false;
        if (gameWorld.mRetainedSimulation && !gameWorld.mRetainedSimulation->mDetached)
            throw std::logic_error("Outgoing World simulation is frozen before detachment");
        const auto base = MWWorld::Game::getReferenceBaseKey(gameWorld, actor);
        const auto* definition = gameWorld.mStore.search<ESM4::Faction>(faction);
        if (!base || !definition || (definition->mFlags & ESM4::Rec_Deleted)) return false;
        const auto* npc = gameWorld.mStore.search<ESM4::Npc>(*base);
        const auto* creature = gameWorld.mStore.search<ESM4::Creature>(*base);
        if ((!npc && !creature) || (npc && (npc->mFlags & ESM4::Rec_Deleted))
            || (creature && (creature->mFlags & ESM4::Rec_Deleted))) return false;
        ESM::FormKeyResolver resolver(gameWorld.mContentFiles);
        const auto id = resolver.toFormId(faction);
        if (!id) return false;
        auto entries = MWWorld::Game::getReferenceFactions(gameWorld, actor);
        const auto found = std::ranges::find(entries, id->toUint32(), &ESM4::ActorFaction::faction);
        const auto stored = std::bit_cast<std::int8_t>(static_cast<std::uint8_t>(rank));
        if (found == entries.end()) entries.insert(entries.begin(), {id->toUint32(), stored, 0, 0, 0});
        else if (stored == -1) entries.erase(found);
        else found->rank = stored;
        std::vector<ESM4::RuntimeActorFaction> replacement;
        for (const auto& entry : entries)
            replacement.push_back({resolver.toFormKey(ESM::FormId::fromUint32(entry.faction)), entry.rank});
        if (activeSnapshot(gameWorld))
            for (auto& reference : activeSnapshot(gameWorld)->mReferences)
                if (reference.mKey == ESM4::runtimeReferenceKey(actor)
                    && reference.mCustomState.contains("native.spawn.factions"))
                {
                    setOblivionSpawnFactions(reference, replacement);
                    return true;
                }
        MWMechanics::combatService(gameWorld)->setBaseFactions(*base,
            creature ? ESM4::ActorBaseKind::Creature : ESM4::ActorBaseKind::Npc, std::move(replacement));
        return true;
    }

    bool World::Game::setEssential(World& gameWorld, const ESM::FormKey& base, bool essential)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !MWMechanics::combatService(gameWorld) || !base.isContent()) return false;
        if (gameWorld.mRetainedSimulation && !gameWorld.mRetainedSimulation->mDetached)
            throw std::logic_error("Outgoing World simulation is frozen before detachment");
        const auto* npc = gameWorld.mStore.get<ESM4::Npc>().searchStatic(base);
        const auto* creature = gameWorld.mStore.get<ESM4::Creature>().searchStatic(base);
        if ((!npc && !creature) || (npc && (npc->mFlags & ESM4::Rec_Deleted))
            || (creature && (creature->mFlags & ESM4::Rec_Deleted))) return false;
        MWMechanics::combatService(gameWorld)->setBaseEssential(base,
            creature ? ESM4::ActorBaseKind::Creature : ESM4::ActorBaseKind::Npc, essential);
        return true;
    }

    bool World::Game::setAlerted(World& gameWorld, const ESM::FormKey& actor, std::int32_t value)
    {
        return gameWorld.mGameProfile == ESM::GameProfile::Oblivion && MWMechanics::combatService(gameWorld)
            && MWMechanics::combatService(gameWorld)->setProcessAlerted(ESM4::runtimeReferenceKey(actor), value > 0);
    }

    bool World::Game::getAlerted(const World& gameWorld, const ESM::FormKey& actor)
    {
        return gameWorld.mGameProfile == ESM::GameProfile::Oblivion && MWMechanics::combatService(gameWorld)
            && MWMechanics::combatService(gameWorld)->getProcessAlerted(ESM4::runtimeReferenceKey(actor));
    }

    bool World::Game::setFactionReaction(World& gameWorld,
        const ESM::FormKey& from, const ESM::FormKey& to, std::int32_t value)
    {
        if (!MWWorld::Game::getFactionReaction(gameWorld, from, to)) return false;
        if (activeSnapshot(gameWorld) && !activeSnapshot(gameWorld)->mFactionReactions.contains({from, to})
            && activeSnapshot(gameWorld)->mFactionReactions.size() >= ESM4::sMaximumCollectionSize)
            throw std::length_error("Native faction reaction map exceeds the collection limit");
        auto prepared = std::make_unique<ESM4::RuntimeState>(
            activeSnapshot(gameWorld) ? *activeSnapshot(gameWorld) : MWWorld::Game::captureRuntimeState(gameWorld));
        prepared->mFactionReactions.insert_or_assign({from, to}, value);
        gameWorld.runtimeStorage()->mSnapshots.mActive.swap(prepared);
        return true;
    }

    std::optional<std::int32_t> World::Game::modifyDisposition(World& gameWorld,
        const ESM::FormKey& actor, const ESM::FormKey& target, std::int32_t delta)
    {
        return MWWorld::Game::modifyDispositionImpl(gameWorld, actor, target, static_cast<float>(delta), true);
    }

    std::optional<std::int32_t> World::Game::modifyDispositionModifier(World& gameWorld,
        const ESM::FormKey& actor, const ESM::FormKey& target, float delta)
    {
        return MWWorld::Game::modifyDispositionImpl(gameWorld, actor, target, delta, false);
    }

    std::optional<std::int32_t> World::Game::modifyDispositionImpl(World& gameWorld,
        const ESM::FormKey& actor, const ESM::FormKey& target, float delta, bool scriptResult)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !MWMechanics::combatService(gameWorld)) return std::nullopt;
        if (!std::isfinite(delta)) throw std::invalid_argument("nonfinite native disposition delta");
        const auto source = ESM4::runtimeReferenceKey(actor);
        const auto destination = ESM4::runtimeReferenceKey(target);
        for (const auto& key : {source, destination})
        {
            const auto base = MWWorld::Game::getReferenceBaseKey(gameWorld, key);
            if (!base || (!gameWorld.mStore.search<ESM4::Npc>(*base) && !gameWorld.mStore.search<ESM4::Creature>(*base))) return 0;
            if (!MWMechanics::combatService(gameWorld)->findActorValues(key)) return std::nullopt;
        }
        std::optional<std::int32_t> prior;
        if (activeSnapshot(gameWorld))
            if (const auto found = activeSnapshot(gameWorld)->mDispositionModifiers.find({source, destination});
                found != activeSnapshot(gameWorld)->mDispositionModifiers.end()) prior = found->second;
        // Missing entry creation does not clamp against the derived score.
        // Existing entries use the direct query, never the script frame cache.
        const auto current = prior ? MWWorld::Game::getDisposition(gameWorld, source, destination) : std::optional<std::int32_t>(0);
        if (!current) return std::nullopt;
        const auto modifier = ESM4::modifyDispositionModifierFloat(prior, *current, delta,
            ESM4::ActorValueConversionMode::Sse);
        const auto cached = scriptResult ? MWMechanics::combatService(gameWorld)->cachedScriptDisposition(source, destination) : std::nullopt;
        const auto next = cached ? cached : MWWorld::Game::getDispositionWithModifier(gameWorld, source, destination, modifier);
        if (!next) return std::nullopt;
        const auto result = *next;
        if (prior)
        {
            // Prepare the cache before publishing the nonthrowing scalar update.
            auto& entry = activeSnapshot(gameWorld)->mDispositionModifiers.at({source, destination});
            if (scriptResult && !cached) MWMechanics::combatService(gameWorld)->cacheScriptDisposition(source, destination, result);
            entry = modifier;
            return result;
        }
        // RuntimeState's wire format bounds every collection at one million.
        if (activeSnapshot(gameWorld)
            && activeSnapshot(gameWorld)->mDispositionModifiers.size() >= ESM4::sMaximumCollectionSize)
            throw std::length_error("native disposition modifier map exceeds the runtime collection limit");
        auto prepared = std::make_unique<ESM4::RuntimeState>(
            activeSnapshot(gameWorld) ? *activeSnapshot(gameWorld) : MWWorld::Game::captureRuntimeState(gameWorld));
        prepared->mDispositionModifiers.insert_or_assign({source, destination}, modifier);
        // Allocate the new cache pair before the no-throw authority swap.
        // A failed preparation cannot publish only part of the command.
        if (scriptResult && !cached) MWMechanics::combatService(gameWorld)->cacheScriptDisposition(source, destination, result);
        gameWorld.runtimeStorage()->mSnapshots.mActive.swap(prepared);
        return result;
    }

    std::optional<std::int32_t> World::Game::getScriptDisposition(World& gameWorld,
        const ESM::FormKey& actor, const ESM::FormKey& target)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !MWMechanics::combatService(gameWorld)) return std::nullopt;
        const auto source = ESM4::runtimeReferenceKey(actor);
        const auto destination = ESM4::runtimeReferenceKey(target);
        // 4F4E20 tests both reference/actor identities before consulting its
        // cache. A null/nonactor argument returns zero without replacing it.
        for (const auto& key : {source, destination})
        {
            const auto base = MWWorld::Game::getReferenceBaseKey(gameWorld, key);
            if (!base || (!gameWorld.mStore.search<ESM4::Npc>(*base) && !gameWorld.mStore.search<ESM4::Creature>(*base))) return 0;
        }
        if (MWMechanics::combatService(gameWorld))
            if (const auto value = MWMechanics::combatService(gameWorld)->cachedScriptDisposition(source, destination)) return value;
        const auto value = MWWorld::Game::getDisposition(gameWorld, source, destination);
        if (value) MWMechanics::combatService(gameWorld)->cacheScriptDisposition(source, destination, *value);
        return value;
    }

    bool World::Game::setIgnoreFriendlyHits(World& gameWorld, const ESM::FormKey& reference, std::int32_t value)
    {
        if (gameWorld.mRetainedSimulation && !gameWorld.mRetainedSimulation->mDetached)
            throw std::logic_error("Outgoing World simulation is frozen before detachment");
        const auto current = MWWorld::Game::getIgnoreFriendlyHits(gameWorld, reference);
        if (!current)
            return false;
        const auto flags = ESM4::ignoreFriendlyHitsFlags(*current ? ESM4::IgnoreFriendlyHitsMask : 0, value);
        if (!flags)
            return true; // Native -1 neither writes nor creates an override.
        const auto key = ESM4::runtimeReferenceKey(reference);
        if (!activeSnapshot(gameWorld))
        {
            auto state = std::make_unique<ESM4::RuntimeState>(MWWorld::Game::captureRuntimeState(gameWorld));
            state->mIgnoreFriendlyHits.emplace(key, ESM4::ignoresFriendlyHits(*flags));
            gameWorld.runtimeStorage()->mSnapshots.mActive = std::move(state);
        }
        else
            activeSnapshot(gameWorld)->mIgnoreFriendlyHits.insert_or_assign(key, ESM4::ignoresFriendlyHits(*flags));
        return true;
    }

    bool World::Game::activateActor(World& gameWorld, const Ptr& actor)
    {
        if (!MWMechanics::combatService(gameWorld) || actor.isEmpty())
            return false;
        if (actor == gameWorld.getPlayerPtr())
        {
            const auto key = ESM::FormKey::dynamic("player", 1);
            if (MWMechanics::combatService(gameWorld)->findActorValues(key) || activeSnapshot(gameWorld))
                return MWWorld::Game::initializePlayerActor(gameWorld);
            const auto* record = actor.get<ESM::NPC>()->mBase;
            if (!record)
                throw std::invalid_argument("native Player admission has no character record");
            return MWWorld::Game::replacePlayerCharacter(gameWorld, *record, gameWorld.mPlayer->getBirthSign());
        }
        return MWWorld::Game::initializeNonPlayerActor(gameWorld, actor, ESM4::ActorValueProcess::Active, true);
    }

    bool World::Game::pushActorAway(World& gameWorld, const Ptr& source, const Ptr& actor, std::int32_t magnitude)
    {
        if (!MWMechanics::combatService(gameWorld) || source.isEmpty() || actor.isEmpty() || !source.getClass().isActor()
            || !actor.getClass().isActor())
            return false;
        const bool player = actor == gameWorld.getPlayerPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        auto& combat = *MWMechanics::combatService(gameWorld);
        const auto* values = combat.findActorValues(key);
        const auto* life = combat.findActorLife(key);
        auto* animation = gameWorld.getAnimation(actor);
        if (!values || values->mProcess != ESM4::ActorValueProcess::Active
            || values->mProcessKnockedState != ESM4::Knocked::Upright || !life
            || life->mPhase != ESM4::ActorLifePhase::Alive || !animation)
            return false;

        const auto& native = gameWorld.mStore.get<ESM4::GameSetting>();
        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seen;
        for (const auto& record : native)
            if (seen.insert(record.mId).second)
                if (const auto* winner = native.search(record.mId); winner && !(winner->mFlags & ESM4::Rec_Deleted))
                    settings.push_back(winner);
        const auto integer = [&](std::uint8_t av) {
            return player ? combat.getPlayerIntegerValue(av) : combat.getNonPlayerIntegerValue(actor, av);
        };
        const float fatigue
            = player ? combat.getPlayerValue(ESM4::AV::Fatigue) : combat.getNonPlayerValue(actor, ESM4::AV::Fatigue);
        const auto baseFatigue = ESM4::combatBaseValue(values->mValues[ESM4::AV::Fatigue].mBase);
        const float ratio = baseFatigue > 0 ? ESM4::combatFatigueRatio(fatigue, baseFatigue) : 1.f;
        auto knockback = ESM4::buildKnockbackSettings(settings);
        // PushActorAway passes the result of 547690 to the process without the melee cap.
        knockback.mMaximumForce = std::numeric_limits<float>::max();
        const float force = ESM4::damageKnockback(integer(ESM4::AV::Agility), integer(ESM4::AV::Luck), ratio, magnitude,
            knockback, ESM4::buildPhysicalCombatSettings(settings));
        const auto origin = source.getRefData().getPosition().asVec3();
        if (animation->captureNativePhysicalSource(actor.getClass().getCorrectedModel(actor)))
        {
            MWMechanics::OblivionCombatService::GetUpPlaybackUpdate update;
            update.mPlayback = combat.getUpPlayback(key).value_or(ESM4::RuntimeGetUpPlayback{});
            update.mClock = combat.findAnimationClock(key);
            update.mKnockedState = ESM4::Knocked::HitEntry;
            update.mAction = ESM4::ProcessAction::Idle;
            update.mResetCombat = true;
            update.mScriptedPush = MWMechanics::OblivionCombatService::ScriptedPush{
                { origin.x(), origin.y(), origin.z() }, force, static_cast<float>(gameWorld.getTimeStamp().getHour()) };
            const auto random = combat.combatRandomState();
            update.mRandom = { random, random, 0 };
            auto push = combat.prepareGetUpPlayback(key, std::move(update));
            return push && push->commit();
        }

        const auto setting = [&](std::string_view name, float fallback) {
            const auto found = std::ranges::find(settings, name, &ESM4::GameSetting::mEditorId);
            if (found == settings.end())
                return fallback;
            const auto* value = std::get_if<float>(&(*found)->mData);
            if (!value || !std::isfinite(*value))
                throw std::invalid_argument("invalid native scripted shove setting");
            return *value;
        };
        const float powerMax = setting("fMagicExplosionPowerMax", 100.f);
        if (powerMax <= 0.f || force <= 0.f)
            return false;
        const float power = force / powerMax;
        const float duration = power * setting("fMagicExplosionIncorporealTime", 1.25f);
        if (duration <= 0.f)
            return false;
        const auto delta = actor.getRefData().getPosition().asVec3() - origin;
        const auto velocity = ESM4::nativeKnockbackVector(
            { delta.x(), delta.y(), 0.f }, power * setting("fMagicExplosionIncorporealMult", 600.f));
        return combat.applyTimedKnockback(key, velocity, duration);
    }

    bool World::Game::killActor(World& gameWorld, const Ptr& actor, const ESM::FormKey& killer)
    {
        if (!MWMechanics::combatService(gameWorld) || actor.isEmpty())
            return false;
        const bool player = actor == gameWorld.getPlayerPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        if (!MWMechanics::combatService(gameWorld)->findActorValues(key))
            return false;
        const bool essential = actor.getClass().isEssential(actor);
        const auto settings = essential
            ? resolveOblivionEssentialRecoverySettings(gameWorld.mStore) : ESM4::EssentialRecoverySettings{};
        auto adoption = MWMechanics::combatService(gameWorld)->guardLifeAdoption(actor, player ? gameWorld.mPlayer.get() : nullptr);
        auto* reference = MWWorld::Game::adoptActorLife(gameWorld, actor);
        const auto deadMarker = findLegacyDeathMarker(reference);
        if (player)
            MWMechanics::combatService(gameWorld)->killPlayer(*gameWorld.mPlayer, killer, essential, settings, gameWorld.getGodModeState());
        else
            MWMechanics::combatService(gameWorld)->killNonPlayer(actor, killer, essential, settings);
        if (deadMarker)
            reference->mCustomState.erase(*deadMarker);
        adoption.commit();
        return true;
    }

    bool World::Game::resurrectActor(World& gameWorld, const Ptr& actor, bool preserveState)
    {
        if (!MWMechanics::combatService(gameWorld) || actor.isEmpty())
            return false;
        const auto key = actor.getCellRef().getFormKey();
        const auto* values = MWMechanics::combatService(gameWorld)->findActorValues(key);
        const auto* life = MWMechanics::combatService(gameWorld)->findActorLife(key);
        if (!values || !life)
            return false;
        if (actor == gameWorld.getPlayerPtr())
            throw std::invalid_argument("native Player resurrection world reset is not implemented");
        const bool attached = actor.getRefData().getBaseNode() != nullptr && actor.isInCell()
            && gameWorld.mWorldScene && gameWorld.mWorldScene->isCellActive(*actor.getCell());
        // Original5F6020 only preserves the process when all three predicates
        // (body, cell, attached cell) hold. Inactive Resurrect1 is a full reset.
        if (preserveState && attached)
        {
            const bool wasDead = life->mPhase == ESM4::ActorLifePhase::Dead;
            const bool essential = actor.getClass().isEssential(actor);
            const auto settings = essential
                ? resolveOblivionEssentialRecoverySettings(gameWorld.mStore) : ESM4::EssentialRecoverySettings{};
            auto* reference = MWWorld::Game::adoptActorLife(gameWorld, actor);
            MWMechanics::combatService(gameWorld)->reviveNonPlayerPreservingState(actor, essential, settings);
            // The dead actor's directed controller can outlive its melee engagement in a saved game.
            if (wasDead)
            {
                MWWorld::Game::executeStopCombat(gameWorld, actor);
                if (MWMechanics::packageService(gameWorld))
                    MWMechanics::packageService(gameWorld)->clearCombatRoute(actor);
            }
            MWMechanics::combatService(gameWorld)->setProcessKnockedState(
                key, ESM4::Knocked::Incapacitated); // Continue through the existing GetUp controller.
            if (reference)
                reference->mCustomState.erase("obscript.dead");
            return true;
        }
        if (!values->mMeleeParalysis.empty())
            throw std::invalid_argument("native resurrection with owned paralysis requires effect reset support");

        const auto* npc = gameWorld.mStore.search<ESM4::Npc>(values->mBase);
        const auto* creature = gameWorld.mStore.search<ESM4::Creature>(values->mBase);
        if ((npc != nullptr) == (creature != nullptr))
            throw std::invalid_argument("native resurrection requires an unambiguous actor base");
        const auto& baseInventory = npc ? npc->mInventory : creature->mInventory;
        const ESM::FormKeyResolver resolver(gameWorld.mContentFiles);
        auto random = gameWorld.getPrng();
        const int level = gameWorld.getPlayerPtr().getClass().getCreatureStats(gameWorld.getPlayerPtr()).getLevel();
        const auto items = expandOblivionLevelledItems(gameWorld.mStore, baseInventory, level, random);
        const auto inventory = OblivionProfileServices::authoredInventory(gameWorld.mStore, resolver, items, false);
        // Preflight all definitions before changing inventory or lifecycle.
        auto contents = OblivionProfileServices::stageActorInventory(
            OblivionProfileServices::prepareActorInventory(gameWorld.mStore, resolver, inventory));
        OblivionProfileServices::equipNativeApparel(*contents, gameWorld.mStore);
        auto& target = actor.getClass().getInventoryStore(actor);
        std::vector<Ptr> removed, inserted;
        for (const auto& item : target)
            if (item.mRef->mWorldModel) removed.push_back(item);
        for (Ptr item : *contents)
        {
            item.setContainerStore(&target);
            inserted.push_back(item);
        }
        auto registry = gameWorld.mWorldModel.preparePtrReplacement(removed, inserted);
        if (!registry.isValid())
            throw std::logic_error("native resurrection inventory preparation is stale");
        // Remove/capture the old scene before discarding its authoritative pose.
        // Ordinary cell loading will create fresh animation/physics if inactive.
        if (attached) gameWorld.mWorldScene->removeObjectFromScene(actor);
        auto adoption = MWMechanics::combatService(gameWorld)->guardLifeAdoption(actor, nullptr);
        auto* reference = MWWorld::Game::adoptActorLife(gameWorld, actor);
        MWMechanics::combatService(gameWorld)->resetNonPlayerForResurrection(actor);
        registry.commit();
        target.swapPreparedContents(*contents);
        gameWorld.getPrng() = random;
        target.setPtr(actor);
        if (reference) reference->mCustomState.erase("obscript.dead");
        adoption.commit();
        if (MWMechanics::packageService(gameWorld)) MWMechanics::packageService(gameWorld)->clearCombatRoute(actor);
        actor.getClass().getCreatureStats(actor).setAttackingOrSpell(false);
        if (attached) gameWorld.mWorldScene->addObjectToScene(actor);
        target.notifyPreparedEquipmentChange();
        return true;
    }

    bool World::Game::executeActorValueCommand(World& gameWorld, const ESM::FormKey& actor, std::uint8_t value,
        ESM4::ActorValueCommand command, ESM4::ActorValueCommandSource source, std::int32_t requested)
    {
        if (!MWMechanics::combatService(gameWorld))
            return false;
        const auto key = ESM4::runtimeReferenceKey(actor);
        if (key == ESM::FormKey::dynamic("player", 1))
            return MWWorld::Game::executeActorValueCommand(gameWorld, gameWorld.getPlayerPtr(), value, command, source, requested);
        const auto* values = MWMechanics::combatService(gameWorld)->findActorValues(key);
        if (!values)
            return false;
        std::vector<Ptr> residents;
        for (const auto& ptr : gameWorld.mWorldModel.getResidentPtrs())
        {
            if (ptr.isEmpty() || ptr == gameWorld.getPlayerPtr())
                continue;
            if (ptr.getCellRef().getFormKey() == key)
                return MWWorld::Game::executeActorValueCommand(gameWorld, ptr, value, command, source, requested);
            if (command == ESM4::ActorValueCommand::Set)
                if (const auto* native = MWMechanics::combatService(gameWorld)->findActorValues(ptr.getCellRef().getFormKey());
                    native && native->mBase == values->mBase)
                    residents.push_back(ptr);
        }
        if (!MWMechanics::combatService(gameWorld)->findActorLife(key))
            throw std::invalid_argument("unloaded native command requires initialized lifecycle");
        const auto* npc = gameWorld.mStore.search<ESM4::Npc>(values->mBase);
        const auto* creature = gameWorld.mStore.search<ESM4::Creature>(values->mBase);
        if ((!npc && !creature) || (npc && creature))
            throw std::invalid_argument("unloaded native command requires an unambiguous actor base");
        const bool essential = npc ? (npc->mBaseConfig.tes4.flags & ESM4::Npc::TES4_Essential) != 0
                                  : (creature->mBaseConfig.tes4.flags & ESM4::Creature::TES4_Essential) != 0;
        const auto recovery = value == ESM4::AV::Health && essential
            ? resolveOblivionEssentialRecoverySettings(gameWorld.mStore) : ESM4::EssentialRecoverySettings{};
        MWMechanics::combatService(gameWorld)->executeUnloadedValueCommand(key, gameWorld.mStore, value, command, source, requested,
            {false, npc != nullptr}, residents, essential, recovery);
        if (activeSnapshot(gameWorld))
            for (auto& reference : activeSnapshot(gameWorld)->mReferences)
                if (reference.mKey == key)
                {
                    reference.mCustomState.erase("obscript.dead");
                    break;
                }
        return true;
    }

    bool World::Game::requestResourceCurrent(World& gameWorld, const Ptr& actor, std::uint8_t value, float requested)
    {
        if (!MWMechanics::combatService(gameWorld) || actor.isEmpty())
            return false;
        const bool player = actor == gameWorld.getPlayerPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        if (!MWMechanics::combatService(gameWorld)->findActorValues(key))
            return false;
        if (value < ESM4::AV::Health || value > ESM4::AV::Fatigue || !std::isfinite(requested))
            throw std::invalid_argument("native resource request requires a finite Health/Magicka/Fatigue value");
        const auto settings = resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore);
        const bool essential = actor.getClass().isEssential(actor);
        const auto recovery = value == ESM4::AV::Health && essential
            ? resolveOblivionEssentialRecoverySettings(gameWorld.mStore) : ESM4::EssentialRecoverySettings{};
        auto adoption = MWMechanics::combatService(gameWorld)->guardLifeAdoption(actor, player ? gameWorld.mPlayer.get() : nullptr);
        auto* reference = MWWorld::Game::adoptActorLife(gameWorld, actor);
        const auto deadMarker = findLegacyDeathMarker(reference);
        if (player)
            MWMechanics::combatService(gameWorld)->requestPlayerResourceCurrent(*gameWorld.mPlayer, value, requested, gameWorld.getGodModeState(),
                essential, recovery, settings);
        else
            MWMechanics::combatService(gameWorld)->requestNonPlayerResourceCurrent(actor, value, requested,
                {false, MWMechanics::OblivionCombatService::canSpendFatigue(actor)}, essential, recovery);
        if (deadMarker)
            reference->mCustomState.erase(*deadMarker);
        adoption.commit();
        return true;
    }

    bool World::Game::requestStatModifier(World& gameWorld, const Ptr& actor, std::uint8_t value, bool damage, float requested)
    {
        if (!MWMechanics::combatService(gameWorld) || actor.isEmpty())
            return false;
        const bool player = actor == gameWorld.getPlayerPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        if (!MWMechanics::combatService(gameWorld)->findActorValues(key))
            return false;
        const auto modifier = damage ? ESM4::ActorValueModifier::Damage : ESM4::ActorValueModifier::Maximum;
        // Lua damage is a positive debit; the native Damage channel is signed.
        const float target = damage ? -requested : requested;
        if (player)
            MWMechanics::combatService(gameWorld)->requestPlayerStatModifier(*gameWorld.mPlayer, value, modifier, target,
                resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore));
        else
            MWMechanics::combatService(gameWorld)->requestNonPlayerStatModifier(actor, value, modifier, target);
        return true;
    }

    bool World::Game::requestStatBase(World& gameWorld, const Ptr& actor, std::uint8_t value, float requested)
    {
        if (!MWMechanics::combatService(gameWorld) || actor.isEmpty())
            return false;
        const auto key = actor == gameWorld.getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
                                                : actor.getCellRef().getFormKey();
        if (!MWMechanics::combatService(gameWorld)->findActorValues(key))
            return false;
        // The native CRT selects SSE conversion when CPU and OS support SSE2.
        // Use that modern reference behavior explicitly on every host, rather
        // than depending on this port's floating-point cast implementation.
        const auto integer = ESM4::convertActorBaseFloat(requested, ESM4::ActorValueConversionMode::Sse);
        return MWWorld::Game::executeActorValueCommand(gameWorld, actor, value, ESM4::ActorValueCommand::Set,
            ESM4::ActorValueCommandSource::Script, integer);
    }
}
