#include <games/oblivion/world/combatservice.hpp>
#include <games/oblivion/world/runtimestorage.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/soundmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwmechanics/movement.hpp>
#include <games/oblivion/mechanics/oblivionai.hpp>
#include "oblivioncombat.hpp"
#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <apps/openmw/mwworld/cellstore.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <games/oblivion/world/oblivionhealthability.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <games/oblivion/world/oblivionspelloverrides.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/scene.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm4/loadsoun.hpp>
#include <components/esm4/loadspel.hpp>
#include <components/esm4/physicalcombat.hpp>
#include <components/esm4/runtimereferences.hpp>
#include <games/oblivion/state/runtimestate.hpp>

namespace MWWorld
{
    bool World::updateOblivionBreath(const Ptr& actor, float duration)
    {
        if (!MWMechanics::combatService(*this))
            return false;
        // Native high-process breath runs only for physically resident actors.
        if (!actor.isInCell() || !mPhysics->getActor(actor))
            return true;
        const auto* cell = actor.getCell();
        const float height = 2.f * mPhysics->getRenderingHalfExtents(actor).z();
        const bool deep = cell->getCell()->hasWater()
            && ESM4::actorWaterProbe(actor.getRefData().getPosition().pos[2], height, .875f, cell->getWaterLevel());
        // The shared character controller uses this same swimming predicate.
        const bool needsAir = ESM4::actorNeedsAir(actor.getClass().isPureWaterCreature(actor), deep, isSwimming(actor));
        const bool player = actor == getPlayerPtr();
        const bool essential = actor.getClass().isEssential(actor);
        const auto recovery = essential
            ? resolveOblivionEssentialRecoverySettings(mStore) : ESM4::EssentialRecoverySettings{};
        const auto settings = resolveOblivionSwimBreathSettings(mStore);
        auto adoption = MWMechanics::combatService(*this)->guardLifeAdoption(actor, player ? mPlayer.get() : nullptr);
        adoptOblivionActorLife(actor);
        const auto update = player
            ? MWMechanics::combatService(*this)->updatePlayerBreath(*mPlayer, duration, needsAir, essential, settings,
                recovery, resolveOblivionPlayerDynamicBaseSettings(mStore), getGodModeState())
            : MWMechanics::combatService(*this)->updateNonPlayerBreath(actor, duration, needsAir, essential, settings, recovery);
        adoption.commit(); // Audio/UI notifications run after the native transaction.
        if (update && update->mDamage > 0.f)
        {
            const auto sound = MWBase::Environment::get().getSoundManager();
            if (const auto key = mStore.findEsm4FormKey("NPCHumanDrowning"))
                if (const auto* record = mStore.search<ESM4::Sound>(*key))
                    if (!sound->getSoundPlaying(actor, record->mId))
                        sound->playSound3D(actor, record->mId, 1.f, 1.f);
            if (player)
                MWBase::Environment::get().getWindowManager()->activateHitOverlay(false);
        }
        return true;
    }

    std::optional<std::pair<float, float>> World::getOblivionBreath(const Ptr& actor) const
    {
        if (!MWMechanics::combatService(*this))
            return std::nullopt;
        const bool player = actor == mPlayer->getPlayer();
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto remaining = MWMechanics::combatService(*this)->findActorBreath(key);
        if (!remaining)
            return std::nullopt;
        const auto endurance = player ? MWMechanics::combatService(*this)->getPlayerIntegerValue(5)
            : MWMechanics::combatService(*this)->getNonPlayerIntegerValue(actor, 5);
        return std::pair{*remaining,
            ESM4::swimBreathMaximum(endurance, resolveOblivionSwimBreathSettings(mStore))};
    }

    void World::advanceOblivionActorClock(float duration)
    {
        if (MWMechanics::combatService(*this))
            MWMechanics::combatService(*this)->advanceFrameClock(duration);
    }

    bool World::updateOblivionFrameResources(const Ptr& actor, float duration, bool running)
    {
        if (!MWMechanics::combatService(*this))
            return false;
        const auto settings = resolveOblivionFrameSettings(mStore);
        const bool player = actor == getPlayerPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1)
                                : ESM4::runtimeReferenceKey(actor.getCellRef().getFormKey());
        std::optional<std::vector<ESM4::FriendHitEntry>> friendHits;
        const auto* life = MWMechanics::combatService(*this)->findActorLife(key);
        // 5FAB5C..5FABB7 admits the living actor's current BASE controller,
        // including an allocated-empty controller. Engagement membership and
        // upper package intent do not satisfy that getter. Player +330 is null.
        // The original Player +6E5/+590 suppression state has no producer in
        // this profile; its constructed-zero branch is the supported state.
        if (!player && life && life->mPhase == ESM4::ActorLifePhase::Alive
            && runtimeStorage()->mSnapshots.mActive && runtimeStorage()->mSnapshots.mActive->mCombatControllers.contains(key))
        {
            const auto found = runtimeStorage()->mSnapshots.mActive->mFriendHitCounters.find(key);
            if (found != runtimeStorage()->mSnapshots.mActive->mFriendHitCounters.end() && !found->second.empty())
            {
                ESM4::FriendHitCounters counters(true, found->second);
                // 420E90/42AFF0 reads GLOBAL B33E9C, not the per-actor
                // clock used below. Prepare before publishing either update.
                counters.advance(duration, resolveOblivionFriendHitTimer(mStore));
                friendHits.emplace(counters.entries().begin(), counters.entries().end());
            }
        }
        // Original Character/Player virtual +278 returns true. The Creature
        // constructor initializes its separate expenditure flag to false.
        const bool canSpend = MWMechanics::OblivionCombatService::canSpendFatigue(actor)
            && (!player || !getGodModeState());
        const MWMechanics::OblivionActorMovement movement{
            ESM4::combatBaseValue(actor.getClass().getEncumbrance(actor)), running, canSpend};
        // Native spell/enchantment execution is an explicit M16 boundary below.
        // No native active casting item exists yet. M16 must wire its actual
        // item lifetime here; selected spell and animation flags are not that state.
        // The supported resident profile has the native constructed flag78=1.
        // Target6A2280 also requires a process, actor3D and attached cell3D.
        const bool processEffects = actor.isInCell() && actor.getRefData().getBaseNode()
            && mWorldScene && mWorldScene->isCellActive(*actor.getCell());
        const auto prepareParalysis = [&] {
            // 5EF930 clears voice channel0, not the body-animation controller.
            // FaceGen reset(.75,0,1,1,1,0) remains a renderer integration gap.
            MWBase::Environment::get().getSoundManager()->stopSay(actor);
        };
        if (player)
            MWMechanics::combatService(*this)->updatePlayerFrameResourcesFromClock(
                *mPlayer, movement, MWMechanics::combatService(*this)->findSpellCast(key) != nullptr, settings, prepareParalysis, processEffects,
                    resolveOblivionEssentialRecoverySettings(mStore), getGodModeState());
        else
            MWMechanics::combatService(*this)->updateNonPlayerFrameResourcesFromClock(
                actor, movement, MWMechanics::combatService(*this)->findSpellCast(key) != nullptr, settings, prepareParalysis, processEffects,
                    resolveOblivionEssentialRecoverySettings(mStore), getGodModeState());
        if (friendHits)
            runtimeStorage()->mSnapshots.mActive->mFriendHitCounters.at(key).swap(*friendHits);
        // Dead and disabled targets release combat intent so a living actor
        // can resume its package. Essential knockout keeps the target eligible.
        const auto* currentLife = MWMechanics::combatService(*this)->findActorLife(key);
        if (!player && currentLife && currentLife->mPhase == ESM4::ActorLifePhase::Alive
            && runtimeStorage()->mSnapshots.mActive)
        {
            const auto controller = runtimeStorage()->mSnapshots.mActive->mCombatControllers.find(key);
            if (controller != runtimeStorage()->mSnapshots.mActive->mCombatControllers.end() && !controller->second.empty())
            {
                auto remaining = controller->second;
                std::erase_if(remaining, [&](const auto& target) {
                    const auto* targetLife = MWMechanics::combatService(*this)->findActorLife(target.mTarget);
                    return (targetLife && targetLife->mPhase == ESM4::ActorLifePhase::Dead)
                        || getOblivionReferenceEnabled(target.mTarget) == false;
                });
                if (remaining.size() != controller->second.size())
                {
                    const bool retarget = remaining.empty()
                        || remaining.front().mTarget != controller->second.front().mTarget;
                    if (remaining.empty())
                        executeOblivionStopCombat(actor);
                    else
                    {
                        if (retarget)
                        {
                            MWMechanics::combatService(*this)->cancelActorActions(key);
                            MWMechanics::combatService(*this)->clearMeleeAiIntent(key);
                        }
                        controller->second.swap(remaining);
                    }
                    if (retarget)
                    {
                        actor.getClass().getCreatureStats(actor).setAttackingOrSpell(false);
                        auto& combatMovement = actor.getClass().getMovementSettings(actor);
                        std::fill(std::begin(combatMovement.mPosition), std::end(combatMovement.mPosition), 0.f);
                        std::fill(std::begin(combatMovement.mRotation), std::end(combatMovement.mRotation), 0.f);
                        if (mRuntime->mStorage->mActorPackages) MWMechanics::packageService(*this)->clearCombatRoute(actor);
                    }
                    Log(Debug::Info) << "M15 terminal combat targets retired: actor=" << key.serialize()
                                     << " remaining=" << (getOblivionCombatTarget(key).has_value()
                                             ? runtimeStorage()->mSnapshots.mActive->mCombatControllers.at(key).size() : 0);
                }
            }
        }
        if (processEffects)
        {
            updateOblivionWornFireDamage(*this, actor, key, player, duration);
            if (!player && duration > 0.f)
            {
                const auto* activeLife = MWMechanics::combatService(*this)->findActorLife(key);
                const bool alive = activeLife && activeLife->mPhase == ESM4::ActorLifePhase::Alive;
                if (mRuntime->mStorage->mScriptRuntime)
                    MWWorld::scriptHost(*this)->updateCreatureWaterHealing(actor, alive);
                const auto* state = MWMechanics::combatService(*this)->findActorValues(key);
                const auto damage = static_cast<std::size_t>(ESM4::ActorValueModifier::Damage);
                if (state && alive)
                {
                    const auto* reference = findOblivionSavedReference(key);
                    const double deficit = -state->mValues[8].mModifiers[damage].value_or(0.f);
                    double restore = 0;
                    double harm = 0;
                    if (reference)
                    {
                        for (auto it = reference->mCustomState.lower_bound(OblivionHealthAbilityPrefix);
                            it != reference->mCustomState.end() && it->first.starts_with(OblivionHealthAbilityPrefix); ++it)
                            restore += std::get<double>(it->second);
                        for (auto it = reference->mCustomState.lower_bound(OblivionMagicWeaknessAbilityPrefix);
                            it != reference->mCustomState.end()
                                && it->first.starts_with(OblivionMagicWeaknessAbilityPrefix); ++it)
                            harm += std::get<double>(it->second);
                    }
                    if (harm == 0 && deficit <= 0)
                        return true;
                    const auto& spells = mStore.get<ESM4::Spell>();
                    for (const auto id : oblivionActorBaseSpells(mStore, state->mBase))
                    {
                        const auto* spell = spells.search(id);
                        const auto health = spell ? resolveOblivionHealthAbility(*spell) : std::nullopt;
                        if (!health || health->mFortify != 0.f)
                            continue;
                        if (reference && (reference->mCustomState.contains(oblivionRemovedSpellKey(spell->mFormKey))
                                || reference->mCustomState.contains(
                                    std::string(OblivionHealthAbilityPrefix) + spell->mFormKey.serialize())))
                            continue;
                        restore += health->mRestorePerSecond;
                    }
                    const double change = (restore - harm) * duration;
                    if (change > 0 && deficit > 0)
                        MWMechanics::combatService(*this)->changeNonPlayerHealth(actor,
                            static_cast<float>(std::min(change, deficit)), {}, false, {});
                    else if (change < 0)
                    {
                        const bool essential = actor.getClass().isEssential(actor);
                        const auto recovery = essential ? resolveOblivionEssentialRecoverySettings(mStore)
                                                        : ESM4::EssentialRecoverySettings{};
                        MWMechanics::combatService(*this)->changeNonPlayerHealth(actor, static_cast<float>(change), {}, essential, recovery);
                    }
                }
            }
            if (player && !getGodModeState() && !actor.getClass().getCreatureStats(actor).isDead()
                && duration > 0 && mRuntime->mStorage->mScriptRuntime)
            {
                for (const auto& spellKey : MWWorld::scriptHost(*this)->playerScriptedAbilities())
                {
                    const auto* spell = mStore.search<ESM4::Spell>(spellKey);
                    if (!spell || !isOblivionFatigueDamageAbility(*spell))
                        continue;
                    const float damage = spell->mEffects.front().mMagnitude * duration;
                    MWMechanics::combatService(*this)->changePlayerValue(*mPlayer, 10, ESM4::ActorValueModifier::Damage,
                        -damage, settings.mFatigue.mPlayerBase);
                }
            }
        }
        return true;
    }
}
