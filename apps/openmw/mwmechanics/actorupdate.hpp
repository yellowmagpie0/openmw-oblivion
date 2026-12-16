#pragma once

#include "actoravoidance.hpp"
#include "actorutil.hpp"
#include "aipackage.hpp"
#include "character.hpp"
#include "creaturestats.hpp"
#include "movement.hpp"

#include "../mwbase/environment.hpp"
#include "../mwbase/luamanager.hpp"
#include "../mwbase/mechanicsmanager.hpp"
#include "../mwbase/world.hpp"
#include "../mwrender/vismask.hpp"
#include "../mwworld/class.hpp"
#include "../mwworld/scene.hpp"
#include "../mwworld/worldmodel.hpp"

#include <components/sceneutil/positionattitudetransform.hpp>
#include <components/settings/values.hpp>

namespace MWMechanics
{
    namespace ActorFrame
    {
        inline constexpr float sUpdateHelloInterval = 0.25f;
        void updateDrowning(
            const MWWorld::Ptr& ptr, float duration, bool isKnockedOut, bool isPlayer, float holdBreathTime);
        void updateEquippedLight(const MWWorld::Ptr& ptr, float duration, bool mayEquip);
        bool isConscious(const MWWorld::Ptr& ptr);
        void adjustCommandedActor(const MWWorld::Ptr& actor);
        void updateHeadTracking(
            const MWWorld::Ptr& ptr, const std::list<Actor>& actors, CharacterController& ctrl);
        void updateLuaControls(const MWWorld::Ptr& ptr, bool isPlayer, MWBase::LuaManager::ActorControls& controls);
    }

    // Each session supplies a compiled batch. Keep the frame alive across both
    // passes so temporary state also unwinds on a mid-update cell change.
    template <class Frame>
    void Actors::updateFrame(float duration, bool paused)
    {
        if (paused)
        {
            Frame::pause(mIndex, mActors);
            return;
        }

        const float updateEquippedLightInterval = 1.0f;

        if (mTimerUpdateHeadTrack >= 0.3f)
            mTimerUpdateHeadTrack = 0;
        if (mTimerUpdateHello >= ActorFrame::sUpdateHelloInterval)
            mTimerUpdateHello = 0;

        if (mTimerDisposeSummonsCorpses >= 0.2f)
            mTimerDisposeSummonsCorpses = 0;

        if (mTimerUpdateEquippedLight >= updateEquippedLightInterval)
            mTimerUpdateEquippedLight = 0;

        // show torches only when there are darkness and no precipitations
        MWBase::World* const world = MWBase::Environment::get().getWorld();
        const bool showTorches = world->useTorches();

        const MWWorld::Ptr player = getPlayer();
        const osg::Vec3f playerPos = player.getRefData().getPosition().asVec3();

        /// \todo move update logic to Actor class where appropriate

        SidingCache cachedAllies{ *this, true }; // will be filled as engageCombat iterates

        const bool aiActive = MWBase::Environment::get().getMechanicsManager()->isAIActive();
        const ESM::RefNum attackedByPlayerNum = player.getClass().getCreatureStats(player).getHitAttemptActor();
        if (attackedByPlayerNum.isSet())
        {
            const MWWorld::Ptr playerHitAttemptActor
                = MWBase::Environment::get().getWorldModel()->getPtr(attackedByPlayerNum);

            if (!playerHitAttemptActor.isInCell())
                player.getClass().getCreatureStats(player).setHitAttemptActor({});
        }
        const int actorsProcessingRange = Settings::game().mActorsProcessingRange;
        Frame frame(*world, duration, aiActive, mActors);

        // AI and magic effects update
        for (Actor& actor : mActors)
        {
            if (actor.isInvalid())
                continue;
            const bool isPlayer = actor.getPtr() == player;

            CharacterController& ctrl = actor.getCharacterController();
            MWBase::LuaManager::ActorControls* luaControls
                = MWBase::Environment::get().getLuaManager()->getActorControls(actor.getPtr());

            const float distSqr = (playerPos - actor.getPtr().getRefData().getPosition().asVec3()).length2();
            // AI processing is only done within given distance to the player.
            const bool inProcessingRange = distSqr <= actorsProcessingRange * actorsProcessingRange;
            const bool customAi = !isPlayer && frame.handles(actor.getPtr());

            // If dead or no longer in combat, no longer store any actors who attempted to hit us. Also remove for
            // the player.
            if (!isPlayer
                && (actor.getPtr().getClass().getCreatureStats(actor.getPtr()).isDead()
                    || !actor.getPtr().getClass().getCreatureStats(actor.getPtr()).getAiSequence().isInCombat()
                    || !inProcessingRange))
            {
                actor.getPtr().getClass().getCreatureStats(actor.getPtr()).setHitAttemptActor({});
                ESM::RefNum playerHitNum = player.getClass().getCreatureStats(player).getHitAttemptActor();
                if (playerHitNum.isSet() && playerHitNum == actor.getPtr().getCellRef().getRefNum())
                    player.getClass().getCreatureStats(player).setHitAttemptActor({});
            }

            const Misc::TimerStatus engageCombatTimerStatus = actor.updateEngageCombatTimer(duration);

            // For dead actors we need to update looping spell particles
            if (actor.getPtr().getClass().getCreatureStats(actor.getPtr()).isDead())
            {
                frame.updateDead(actor.getPtr(), duration);
                // They can be added during the death animation
                if (!actor.getPtr().getClass().getCreatureStats(actor.getPtr()).isDeathAnimationFinished())
                    adjustMagicEffects(actor.getPtr(), duration);
                ctrl.updateContinuousVfx();
            }
            else
            {
                MWWorld::Scene* worldScene = MWBase::Environment::get().getWorldScene();
                const bool cellChanged = worldScene->hasCellChanged();
                const MWWorld::Ptr actorPtr = actor.getPtr(); // make a copy of the map key to avoid it being
                // invalidated when the player teleports
                updateEffects(actorPtr, duration);
                if (!frame.restore(*this, actorPtr, duration))
                    calculateRestoration(actorPtr, duration);
                if (customAi)
                    frame.updateAi(actorPtr, ctrl, aiActive && !(luaControls && luaControls->mDisableAI),
                        inProcessingRange, engageCombatTimerStatus, duration);

                // Looping magic VFX update
                // Note: we need to do this before any of the animations are updated.
                // Reaching the text keys may trigger Hit / Spellcast (and as such, particles),
                // so updating VFX immediately after that would just remove the particle effects instantly.
                // There needs to be a magic effect update in between.
                ctrl.updateContinuousVfx();

                if (!cellChanged && worldScene->hasCellChanged())
                {
                    return; // for now abort update of the old cell when cell changes by teleportation magic effect
                            // a better solution might be to apply cell changes at the end of the frame
                }
                if (aiActive && inProcessingRange && !customAi)
                {
                    if (engageCombatTimerStatus == Misc::TimerStatus::Elapsed)
                    {

                        if (!isPlayer)
                            ActorFrame::adjustCommandedActor(actor.getPtr());

                        for (const Actor& otherActor : mActors)
                        {
                            if (otherActor.isInvalid())
                                continue;
                            if (otherActor.getPtr() == actor.getPtr() || isPlayer) // player is not AI-controlled
                                continue;
                            engageCombat(
                                actor.getPtr(), otherActor.getPtr(), cachedAllies, otherActor.getPtr() == player);
                        }
                    }
                    if (mTimerUpdateHeadTrack == 0)
                    {
                        const auto& stats = actor.getPtr().getClass().getCreatureStats(actor.getPtr());
                        if (stats.getKnockedDown() || (isPlayer && world->isFirstPerson()))
                            ctrl.setHeadTrackTarget({});
                        else if (const auto target = frame.lookTarget(actor.getPtr()))
                            ctrl.setHeadTrackTarget(*target);
                        else
                            ActorFrame::updateHeadTracking(actor.getPtr(), mActors, ctrl);
                    }

                    if (actor.getPtr().getClass().isNpc() && !isPlayer)
                        updateCrimePursuit(actor.getPtr(), duration, cachedAllies);

                    if (!isPlayer)
                    {
                        CreatureStats& stats = actor.getPtr().getClass().getCreatureStats(actor.getPtr());
                        if (ActorFrame::isConscious(actor.getPtr()) && !(luaControls && luaControls->mDisableAI))
                        {
                            stats.getAiSequence().execute(actor.getPtr(), ctrl, duration);
                            updateGreetingState(actor.getPtr(), actor, mTimerUpdateHello > 0);
                            playIdleDialogue(actor.getPtr());
                            updateMovementSpeed(actor.getPtr());
                        }
                    }
                }
                else if (aiActive && !isPlayer && !customAi && ActorFrame::isConscious(actor.getPtr())
                    && !(luaControls && luaControls->mDisableAI))
                {
                    CreatureStats& stats = actor.getPtr().getClass().getCreatureStats(actor.getPtr());
                    stats.getAiSequence().execute(actor.getPtr(), ctrl, duration, /*outOfRange*/ true);
                }
                // Actors outside AI range cannot resurface.
                if (inProcessingRange)
                    frame.updateBreath(actor.getPtr(), duration, ctrl.isKnockedOut(), isPlayer);

                if (mTimerUpdateEquippedLight == 0 && actor.getPtr().getClass().hasInventoryStore(actor.getPtr()))
                    ActorFrame::updateEquippedLight(actor.getPtr(), updateEquippedLightInterval, showTorches);
                if (luaControls != nullptr && ActorFrame::isConscious(actor.getPtr()))
                    ActorFrame::updateLuaControls(actor.getPtr(), isPlayer, *luaControls);
            }
        }
        frame.finishAi();
        if (Settings::game().mNPCsAvoidCollisions || Frame::sAlwaysAvoidCollisions)
            predictAndAvoidCollisions(duration, frame);

        mTimerUpdateHeadTrack += duration;
        mTimerUpdateEquippedLight += duration;
        mTimerUpdateHello += duration;
        mTimerDisposeSummonsCorpses += duration;

        // Animation/movement update
        CharacterController* playerCharacter = nullptr;
        for (Actor& actor : mActors)
        {
            if (actor.isInvalid())
                continue;
            const float dist = (playerPos - actor.getPtr().getRefData().getPosition().asVec3()).length();
            const bool isPlayer = actor.getPtr() == player;
            CreatureStats& stats = actor.getPtr().getClass().getCreatureStats(actor.getPtr());
            // Actors with active AI should be able to move.
            bool alwaysActive = false;
            if (!isPlayer && ActorFrame::isConscious(actor.getPtr()) && !stats.isParalyzed())
            {
                MWMechanics::AiSequence& seq = stats.getAiSequence();
                alwaysActive = !seq.isEmpty() && seq.getActivePackage().alwaysActive();
            }
            const bool inRange = isPlayer || dist <= actorsProcessingRange || alwaysActive;
            const int activeFlag = isPlayer ? 2 : 1; // Can be changed back to '2' to keep updating bounding boxes
                                                     // off screen (more accurate, but slower)
            const int active = inRange ? activeFlag : 0;

            CharacterController& ctrl = actor.getCharacterController();
            ctrl.setActive(active);

            if (!inRange)
            {
                actor.getPtr().getRefData().getBaseNode()->setNodeMask(0);
                world->setActorActive(actor.getPtr(), false);
                continue;
            }

            world->setActorActive(actor.getPtr(), true);

            const bool isDead = actor.getPtr().getClass().getCreatureStats(actor.getPtr()).isDead();
            if (!isDead && stats.isParalyzed() && Frame::sFreezeParalysis)
                ctrl.skipAnim();

            // Handle player last, in case a cell transition occurs by casting a teleportation spell
            // (would invalidate the iterator)
            if (isPlayer)
            {
                playerCharacter = &ctrl;
                continue;
            }

            actor.getPtr().getRefData().getBaseNode()->setNodeMask(MWRender::Mask_Actor);
            world->setActorCollisionMode(actor.getPtr(), true,
                !actor.getPtr().getClass().getCreatureStats(actor.getPtr()).isDeathAnimationFinished());

            if (!actor.getPositionAdjusted())
            {
                actor.getPtr().getClass().adjustPosition(actor.getPtr(), false);
                actor.setPositionAdjusted(true);
            }

            ctrl.update(duration);

            updateVisibility(actor.getPtr(), ctrl);
        }

        if (playerCharacter)
        {
            frame.beforePlayer();
            MWBase::Environment::get().getWorld()->applyDeferredPreviewRotationToPlayer(duration);
            playerCharacter->update(duration);
            playerCharacter->setVisibility(1.f);
            MWBase::LuaManager::ActorControls* luaControls
                = MWBase::Environment::get().getLuaManager()->getActorControls(player);
            if (luaControls && player.getClass().getMovementSettings(player).mPosition[2] < 1)
                luaControls->mJump = false;
        }

        for (auto it = mActors.begin(); it != mActors.end();)
        {
            if (it->isInvalid())
            {
                it = mActors.erase(it);
                continue;
            }
            const Actor& actor = *it;
            it++;
            const MWWorld::Class& cls = actor.getPtr().getClass();
            CreatureStats& stats = cls.getCreatureStats(actor.getPtr());

            // KnockedOutOneFrameLogic
            // Used for "OnKnockedOut" command
            // Put here to ensure that it's run for PRECISELY one frame.
            if (stats.getKnockedDown() && !stats.getKnockedDownOneFrame() && !stats.getKnockedDownOverOneFrame())
            { // Start it for one frame if necessary
                stats.setKnockedDownOneFrame(true);
            }
            else if (stats.getKnockedDownOneFrame() && !stats.getKnockedDownOverOneFrame())
            { // Turn off KnockedOutOneframe
                stats.setKnockedDownOneFrame(false);
                stats.setKnockedDownOverOneFrame(true);
            }
        }

        killDeadActors(&Frame::hasDyingWords);
        updateSneaking(playerCharacter, duration);
    }
}
