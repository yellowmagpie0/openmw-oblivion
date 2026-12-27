#include <components/esm4/randomdraw.hpp>
#include <games/oblivion/rules/movementdefaults.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <games/oblivion/world/magicitems.hpp>
#include "actors.hpp"

#include <apps/openmw/mwbase/windowmanager.hpp>
#include <games/oblivion/rules/playermechanics.hpp>
#include <games/oblivion/rules/inventorymechanics.hpp>

#include <apps/openmw/mwmechanics/actorupdate.hpp>
#include <apps/openmw/mwmechanics/actorqueries.hpp>
#include <apps/openmw/mwmechanics/mechanicsmanagerimp.hpp>
#include <games/oblivion/mechanics/oblivionai.hpp>
#include "oblivionaigait.hpp"
#include "oblivioncombat.hpp"
#include "oblivionmelee.hpp"
#include <games/oblivion/mechanics/combatselection.hpp>
#include <games/oblivion/world/oblivionactorupdatesettings.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <components/debug/debuglog.hpp>

#include <algorithm>
#include <cmath>

namespace Oblivion
{
    namespace
    {
        int barterOffer(MWBase::MechanicsManager& manager, const MWWorld::Ptr& playerPtr,
            const MWWorld::Ptr& ptr, int basePrice, bool buying)
        {
            const auto& playerStats = playerPtr.getClass().getNpcStats(playerPtr);
            const auto& sellerStats = ptr.getClass().getNpcStats(ptr);
            const ESM4::BarterActor playerActor{
                playerPtr.getClass().getSkill(playerPtr, ESM::Skill::Mercantile),
                playerStats.getAttribute(ESM::Attribute::Luck).getModified() };
            const ESM4::BarterActor merchantActor{ ptr.getClass().getSkill(ptr, ESM::Skill::Mercantile),
                sellerStats.getAttribute(ESM::Attribute::Luck).getModified() };
            int disposition;
            if (ptr.getType() == ESM::REC_NPC_4)
            {
                const auto* native = dynamic_cast<const MWWorld::World*>(MWBase::Environment::get().getWorldOrNull());
                const auto value = native ? MWWorld::Game::getDisposition(*native,
                    ptr.getCellRef().getFormKey(), ESM::FormKey::dynamic("player", 1)) : std::nullopt;
                if (!value) throw std::runtime_error("Native merchant disposition is not ready");
                disposition = *value;
            }
            else
                disposition = manager.getDerivedDisposition(ptr);
            return ESM4::barterOffer(basePrice, buying, playerActor, merchantActor, disposition);
        }

        struct ActorQueries
        {
            MWWorld::World& mWorld = dynamic_cast<MWWorld::World&>(*MWBase::Environment::get().getWorld());
            MWMechanics::OblivionAiService* mAi = MWMechanics::packageService(mWorld);

            bool handles(const MWWorld::Ptr& ptr) const { return mAi && mAi->handles(ptr); }

            std::optional<bool> detected(const MWWorld::Ptr& observer, const MWWorld::Ptr& actor) const
            {
                if (handles(observer))
                    return mAi->detection(observer, actor).mDetected;
                return std::nullopt;
            }

            std::optional<bool> fighting(const MWWorld::Ptr& actor, const MWWorld::Ptr& opponent) const
            {
                return MWWorld::Game::isInCombatWith(mWorld, actor, opponent);
            }

            void fastForward(double hours)
            {
                if (mAi)
                    mAi->fastForward(static_cast<float>(std::max(0.0, hours)));
            }

            static void playerFollowers(const MWMechanics::Actors& actors, std::vector<MWWorld::Ptr>& list)
            {
                const auto& world = dynamic_cast<MWWorld::World&>(*MWBase::Environment::get().getWorld());
                for (const auto& actor : actors)
                {
                    if (actor.isInvalid())
                        continue;
                    const auto& follower = actor.getPtr();
                    if (follower.isInCell() && follower.getRefData().isEnabled()
                        && MWWorld::isPlayerMagicFollower(world, follower)
                        && !follower.getClass().getCreatureStats(follower).isDead())
                        list.push_back(follower);
                }
            }

            static bool engagedOnly(const MWWorld::Ptr& actor)
            {
                // The TES3 Fight calculation cannot interpret a native actor's disposition.
                const auto* world = dynamic_cast<const MWWorld::World*>(MWBase::Environment::get().getWorldOrNull());
                return world && MWWorld::Game::isInCombat(*world, actor).has_value();
            }
        };

        struct ActorFrame
        {
            struct Avoidance;
            static constexpr bool sAlwaysAvoidCollisions = true;
            // Physical Down/GetUp needs frame time even while paralyzed.
            static constexpr bool sFreezeParalysis = false;

            MWWorld::World& mWorld;
            std::optional<MWWorld::ScopedOblivionActorSettings> mSettings;
            std::optional<MWWorld::OblivionScriptManager::ScopedReferenceQueries> mQueries;
            std::vector<MWWorld::Ptr> mCandidates;
            ESM::FormKey mPlayerMount;

            static void activate(const MWWorld::Ptr& ptr)
            {
                auto& world = dynamic_cast<MWWorld::World&>(*MWBase::Environment::get().getWorld());
                MWWorld::Game::activateActor(world, ptr);
            }

            static void beforeController(const MWWorld::Ptr& ptr)
            {
                auto& world = dynamic_cast<MWWorld::World&>(*MWBase::Environment::get().getWorld());
                if (auto* service = MWMechanics::combatService(world))
                {
                    const auto actor = ptr == world.getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
                                                                   : ptr.getCellRef().getFormKey();
                    if (const auto* values = service->findActorValues(actor);
                        values && values->mProcess == ESM4::ActorValueProcess::Active)
                        service->initializeConstructedActorProcess(actor);
                }
            }

            static void pause(const auto& index, auto& actors)
            {
                auto* world = MWBase::Environment::get().getWorld().operator MWBase::World*();
                const auto player = world->getPlayerPtr();
                const auto it = index.find(player.mRef);
                if (it != index.end())
                    it->second->getCharacterController().cancelCombatInput();
                if (auto* nativeWorld = dynamic_cast<MWWorld::World*>(world))
                    if (auto* combat = MWMechanics::combatService(*nativeWorld))
                        for (auto& actor : actors)
                        {
                            const auto ptr = actor.getPtr();
                            if (actor.isInvalid() || ptr == player
                                || (ptr.getType() != ESM::REC_NPC_4 && ptr.getType() != ESM::REC_CREA4))
                                continue;
                            const auto* melee = combat->findMeleeState(ptr.getCellRef().getFormKey());
                            if (melee && melee->mAiIntent)
                            {
                                ptr.getClass().getCreatureStats(ptr).setAttackingOrSpell(false);
                                actor.getCharacterController().cancelCombatInput();
                            }
                        }
            }

            ActorFrame(MWBase::World& world, float duration, bool aiActive, const std::list<MWMechanics::Actor>& actors)
                : mWorld(dynamic_cast<MWWorld::World&>(world))
            {
                if (MWMechanics::combatService(mWorld))
                    mSettings.emplace(mWorld.getStore());
                MWWorld::Game::advanceActorClock(mWorld, duration);

                // Unloaded actors have a single AI owner. Resident actors run in the shared pass.
                auto* ai = MWMechanics::packageService(mWorld);
                if (ai)
                    if (const auto* rider = ai->state(mWorld.getPlayerPtr()))
                        mPlayerMount = rider->mMount;
                if (aiActive && ai)
                    ai->updateUnloaded(duration);
                if (auto* scripts = MWWorld::scriptHost(mWorld))
                    mQueries.emplace(*scripts);
                if (aiActive && ai)
                {
                    mCandidates.reserve(actors.size());
                    for (const auto& actor : actors)
                        if (!actor.isInvalid())
                            mCandidates.push_back(actor.getPtr());
                }
            }

            bool handles(const MWWorld::Ptr& ptr) const
            {
                const auto* ai = MWMechanics::packageService(mWorld);
                return ai && ai->handles(ptr);
            }

            void updateDead(const MWWorld::Ptr& ptr, float duration)
            {
                if (ptr.getClass().getCreatureStats(ptr).getHealth().isNativeProjection())
                    MWWorld::Game::updateFrameResources(mWorld, ptr, duration, false);
            }

            static bool restoreResources(MWWorld::World& world, const MWMechanics::Actors& actors,
                const MWWorld::Ptr& ptr, float duration)
            {
                const auto& stats = ptr.getClass().getCreatureStats(ptr);
                if (stats.isDead())
                    return true;
                if (!stats.getFatigue().isNativeProjection())
                    return false;
                if (!MWWorld::Game::updateFrameResources(world, ptr, duration, actors.isRunning(ptr)))
                    throw std::logic_error("native resource projection has no owning world authority");
                return true;
            }

            static void refresh(const MWMechanics::Actors& actors, const MWWorld::Ptr& ptr)
            {
                actors.updateEffects(ptr, 0.f);
                auto& world = dynamic_cast<MWWorld::World&>(*MWBase::Environment::get().getWorld());
                if (!restoreResources(world, actors, ptr, 0.f))
                    actors.calculateRestoration(ptr, 0.f);
            }

            bool restore(const MWMechanics::Actors& actors, const MWWorld::Ptr& ptr, float duration) const
            {
                return restoreResources(mWorld, actors, ptr, duration);
            }

            void updateBreath(const MWWorld::Ptr& ptr, float duration, bool knockedOut, bool player) const
            {
                const auto& cls = ptr.getClass();
                if (cls.getCreatureStats(ptr).getHealth().isNativeProjection())
                {
                    if (!MWWorld::Game::updateBreath(mWorld, ptr, duration))
                        throw std::logic_error("native breath authority unavailable");
                }
                else if (cls.isNpc())
                {
                    const auto& stats = cls.getNpcStats(ptr);
                    const float hold
                        = ESM4::Movement::breathSeconds(stats.getAttribute(ESM::Attribute::Endurance).getModified());
                    MWMechanics::ActorFrame::updateDrowning(ptr, duration, knockedOut, player, hold);
                }
            }

            void updateAi(const MWWorld::Ptr& ptr, MWMechanics::CharacterController& ctrl, bool enabled,
                bool inRange, Misc::TimerStatus timer, float duration)
            {
                if (!mPlayerMount.isNull() && ptr.getCellRef().getFormKey() == mPlayerMount)
                    return;
                if (enabled)
                {
                    try
                    {
                        if (inRange && timer == Misc::TimerStatus::Elapsed)
                            MWMechanics::acquireOblivionCombat(mWorld, ptr, mCandidates);
                        if (!MWMechanics::updateOblivionMeleeAi(mWorld, ptr, inRange, duration))
                            MWMechanics::packageService(mWorld)->update(ptr, duration, inRange);
                        return;
                    }
                    catch (const std::exception& error)
                    {
                        Log(Debug::Error) << "TES4 AI update failed for " << ptr.toString() << ": " << error.what();
                    }
                }
                if (auto* combat = MWMechanics::combatService(mWorld); combat
                    && combat->clearMeleeAiIntent(ptr.getCellRef().getFormKey()))
                {
                    // Release intent before importing explicit Lua input.
                    ptr.getClass().getCreatureStats(ptr).setAttackingOrSpell(false);
                    ctrl.cancelCombatInput();
                }
            }

            std::optional<MWWorld::Ptr> lookTarget(const MWWorld::Ptr& ptr) const
            {
                if (ptr.getClass().getType() == ESM::REC_NPC_4 || ptr.getClass().getType() == ESM::REC_CREA4)
                    if (const auto* scripts = MWWorld::scriptHost(mWorld))
                        return scripts->scriptedLookTarget(ptr);
                return std::nullopt;
            }

            static bool hasDyingWords(const MWWorld::Ptr& ptr)
            {
                // The player uses a TES3 NPC facade but has no Morrowind hit dialogue.
                return ptr != MWMechanics::getPlayer() && ptr.getType() != ESM::REC_NPC_4
                    && ptr.getType() != ESM::REC_CREA4;
            }

            void finishAi()
            {
                // Teleporting doors may invalidate the resident list. Commit between passes.
                auto* ai = MWMechanics::packageService(mWorld);
                if (!ai)
                    return;
                ai->commitPendingTransitions();
                if (mPlayerMount.isNull())
                    return;

                // All keyboard and gamepad controls have been applied by now.
                // Drive the horse through its normal movement controller, then
                // let beforePlayer attach the rider to the saddle.
                const auto player = mWorld.getPlayerPtr();
                const auto horse = ai->resolveReference(mPlayerMount);
                const auto* rider = ai->state(player);
                if (!rider || rider->mMount != mPlayerMount)
                    return;
                if (horse.isEmpty() || !horse.isInCell() || !horse.getRefData().isEnabled()
                    || !ai->isHorse(horse) || horse.getClass().getCreatureStats(horse).isDead())
                {
                    ai->dismountHorse(player);
                    return;
                }
                using MWMechanics::CreatureStats;
                const auto& riderStats = player.getClass().getCreatureStats(player);
                auto& horseStats = horse.getClass().getCreatureStats(horse);
                auto& movement = horse.getClass().getMovementSettings(horse);
                std::ranges::fill(movement.mPosition, 0.f);
                std::ranges::fill(movement.mRotation, 0.f);
                if (riderStats.isDead() || riderStats.getKnockedDown() || riderStats.isParalyzed()
                    || horseStats.isParalyzed() || horseStats.getKnockedDown())
                    return;
                const auto& input = player.getClass().getMovementSettings(player);
                horseStats.setMovementFlag(CreatureStats::Flag_Sneak, false);
                horseStats.setMovementFlag(CreatureStats::Flag_Run, riderStats.getStance(CreatureStats::Stance_Run));
                movement.mPosition[2] = input.mPosition[2];
                const float side = input.mPosition[0];
                const float forward = input.mPosition[1];
                const float speed = std::min(1.f, std::hypot(side, forward));
                if (speed > 0)
                {
                    const float heading = player.getRefData().getPosition().rot[2] + std::atan2(side, std::abs(forward));
                    MWMechanics::zTurn(horse, heading);
                    const float turn = heading - horse.getRefData().getPosition().rot[2];
                    movement.mPosition[1] = std::copysign(speed * std::max(0.f, std::cos(turn)), forward);
                }
            }

            void beforePlayer()
            {
                if (auto* ai = MWMechanics::packageService(mWorld))
                    ai->updatePlayerMountedAttachment();
            }
        };

        // One instance per observer. No policy lookup inside the pair loop.
        struct ActorFrame::Avoidance
        {
            const MWWorld::Ptr& mActor;
            const MWMechanics::OblivionAiService* mAi;
            const ESM4::RuntimeActorAiState* mState;
            std::optional<ESM::FormKey> mCombatTarget;
            std::optional<osg::Vec3f> mNearby;
            std::optional<osg::Vec3f> mDestination;
            float mDistance = std::numeric_limits<float>::max();

            Avoidance(const ActorFrame& frame, const MWWorld::Ptr& ptr)
                : mActor(ptr)
                , mAi(MWMechanics::packageService(frame.mWorld))
                , mState(mAi && mAi->handles(ptr) ? mAi->state(ptr) : nullptr)
                , mCombatTarget(MWWorld::Game::getCombatTarget(frame.mWorld, ptr.getCellRef().getFormKey()))
            {
            }

            void configure(const MWWorld::Ptr& player, bool moving, MWWorld::Ptr& target, bool& giveWay, bool& turn) const
            {
                if (mCombatTarget)
                {
                    target = *mCombatTarget == ESM::FormKey::dynamic("player", 1) ? player
                        : mAi ? mAi->resolveReference(*mCombatTarget) : MWWorld::Ptr{};
                    giveWay = false;
                    turn = false;
                }
                else if (!moving && mState
                    && MWMechanics::oblivionActorCanProactivelyYield(*mState, mAi->isEscortRecipient(mActor)))
                    giveWay = true;
            }

            bool follows(const MWWorld::Ptr& other, const MWWorld::Ptr& player) const
            {
                return !mCombatTarget && mState && mState->mPhase != ESM4::PackagePhase::Complete
                    && !mState->mTarget.isNull()
                    && ((other == player && mState->mTarget == ESM::FormKey::dynamic("player", 1))
                        || other.getCellRef().getFormKey() == mState->mTarget);
            }

            void consider(const MWWorld::Ptr& other, MWMechanics::Movement& movement, float distance,
                const osg::Vec3f& delta)
            {
                if (!mState || distance >= mDistance)
                    return;
                const auto* state = mAi->handles(other) ? mAi->state(other) : nullptr;
                if ((movement.asVec3().length2() > 0.01f || (state && MWMechanics::oblivionActorHasMovingIntent(*state)))
                    && other.getRefData().isEnabled() && !other.mRef->isDeleted()
                    && !other.getClass().getCreatureStats(other).isDead() && mAi->getLOS(other, mActor))
                {
                    mNearby = delta;
                    mDestination = state && state->mDestinationCell == state->mCell
                        ? std::optional<osg::Vec3f>(state->mDestinationPosition.asVec3()) : std::nullopt;
                    mDistance = distance;
                }
            }

            bool detects(const MWWorld::Ptr& other, const MWWorld::Ptr& ptr) const
            {
                if (mAi && (mAi->handles(ptr) || mAi->handles(other)))
                    return mAi->getLOS(other, ptr);
                return MWMechanics::ActorFrame::DefaultAvoidance::detects(other, ptr);
            }

            bool yield(const osg::Vec3f& base, MWMechanics::Movement& movement) const
            {
                if (!mNearby)
                    return false;
                const auto idle = mState->mHasDestination && mState->mDestinationCell == mState->mCell
                    ? std::optional<osg::Vec3f>(mState->mDestinationPosition.asVec3()) : std::nullopt;
                const auto direction = MWMechanics::oblivionProactiveYieldDirection(base, base + *mNearby, mDestination, idle);
                if (!direction)
                    return false;
                const float desired = std::atan2(direction->x(), direction->y());
                MWMechanics::zTurn(mActor, desired);
                const float relative = desired - mActor.getRefData().getPosition().rot[2];
                movement.mPosition[0] = std::sin(relative);
                movement.mPosition[1] = std::max(std::cos(relative), 0.f);
                return true;
            }
        };
    }

    MWMechanics::ActorRules actorRules()
    {
        return {
            .mUpdate = &MWMechanics::Actors::updateFrame<ActorFrame>,
            .mRefresh = &ActorFrame::refresh,
            .mActivate = &ActorFrame::activate,
            .mBeforeController = &ActorFrame::beforeController,
            .mDetect = &MWMechanics::Actors::isActorDetected<ActorQueries>,
            .mFastForward = &MWMechanics::Actors::fastForwardAi<ActorQueries>,
            .mFighting = &MWMechanics::Actors::getActorsFighting<ActorQueries>,
            .mPlayerFollowers = &ActorQueries::playerFollowers,
            .mEngagedOnly = &ActorQueries::engagedOnly,
            .mFixedSpellChance = ESM4::FullPercent,
            .mBarterOffer = &barterOffer,
            .mSleepCombatError = [] {
                return MWBase::Environment::get().getWindowManager()->getGameSettingString(
                    "sNoSleepCombat", "You cannot sleep with enemies nearby.");
            },
            .mTheft = [](const MWWorld::Ptr& source) {
                if (auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorldOrNull()))
                    MWWorld::Game::recordFactionTheft(*world, source);
            },
            .mExternalCrimeHandling = true,
        };
    }
}
