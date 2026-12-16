#include "actors.hpp"

#include <apps/openmw/mwmechanics/actorupdate.hpp>
#include <apps/openmw/mwmechanics/mechanicsmanagerimp.hpp>
#include <apps/openmw/mwmechanics/oblivionai.hpp>
#include <apps/openmw/mwmechanics/oblivioncombat.hpp>
#include <apps/openmw/mwmechanics/oblivionmelee.hpp>
#include <apps/openmw/mwworld/oblivionactorupdatesettings.hpp>
#include <apps/openmw/mwworld/oblivionscriptmanager.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <components/debug/debuglog.hpp>

namespace Oblivion
{
    namespace
    {
        struct ActorFrame
        {
            static constexpr bool sAlwaysAvoidCollisions = true;
            // Physical Down/GetUp needs frame time even while paralyzed.
            static constexpr bool sFreezeParalysis = false;

            MWWorld::World& mWorld;
            std::optional<MWWorld::ScopedOblivionActorSettings> mSettings;
            std::optional<MWWorld::OblivionScriptManager::ScopedReferenceQueries> mQueries;
            std::vector<MWWorld::Ptr> mCandidates;

            static void pause(const auto& index, auto& actors)
            {
                auto* world = MWBase::Environment::get().getWorld().operator MWBase::World*();
                const auto player = world->getPlayerPtr();
                const auto it = index.find(player.mRef);
                if (it != index.end())
                    it->second->getCharacterController().cancelOblivionCombatInput();
                if (auto* nativeWorld = dynamic_cast<MWWorld::World*>(world))
                    if (auto* combat = nativeWorld->getOblivionCombatService())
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
                                actor.getCharacterController().cancelOblivionCombatInput();
                            }
                        }
            }

            ActorFrame(MWBase::World& world, float duration, bool aiActive, const std::list<MWMechanics::Actor>& actors)
                : mWorld(dynamic_cast<MWWorld::World&>(world))
            {
                if (mWorld.getOblivionCombatService())
                    mSettings.emplace(mWorld.getStore());
                mWorld.advanceOblivionActorClock(duration);

                // Unloaded actors have a single AI owner. Resident actors run in the shared pass.
                auto* ai = mWorld.getOblivionAiService();
                if (aiActive && ai)
                    ai->updateUnloaded(duration);
                if (auto* scripts = mWorld.getOblivionScriptManager())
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
                const auto* ai = mWorld.getOblivionAiService();
                return ai && ai->handles(ptr);
            }

            void updateDead(const MWWorld::Ptr& ptr, float duration)
            {
                if (ptr.getClass().getCreatureStats(ptr).getHealth().isNativeProjection())
                    mWorld.updateOblivionFrameResources(ptr, duration, false);
            }

            bool canDrown(const MWWorld::Ptr& ptr) const
            {
                return ptr.getClass().isNpc() || ptr.getClass().getCreatureStats(ptr).getHealth().isNativeProjection();
            }

            void updateAi(const MWWorld::Ptr& ptr, MWMechanics::CharacterController& ctrl, bool enabled,
                bool inRange, Misc::TimerStatus timer, float duration)
            {
                if (enabled)
                {
                    try
                    {
                        if (inRange && timer == Misc::TimerStatus::Elapsed)
                            MWMechanics::acquireOblivionCombat(mWorld, ptr, mCandidates);
                        if (!MWMechanics::updateOblivionMeleeAi(mWorld, ptr, inRange, duration))
                            mWorld.getOblivionAiService()->update(ptr, duration, inRange);
                        return;
                    }
                    catch (const std::exception& error)
                    {
                        Log(Debug::Error) << "TES4 AI update failed for " << ptr.toString() << ": " << error.what();
                    }
                }
                if (auto* combat = mWorld.getOblivionCombatService(); combat
                    && combat->clearMeleeAiIntent(ptr.getCellRef().getFormKey()))
                {
                    // Release intent before importing explicit Lua input.
                    ptr.getClass().getCreatureStats(ptr).setAttackingOrSpell(false);
                    ctrl.cancelOblivionCombatInput();
                }
            }

            void finishAi()
            {
                // Teleporting doors may invalidate the resident list. Commit between passes.
                if (auto* ai = mWorld.getOblivionAiService())
                    ai->commitPendingTransitions();
            }

            void beforePlayer()
            {
                if (auto* ai = mWorld.getOblivionAiService())
                    ai->updatePlayerMountedAttachment();
            }
        };
    }

    std::unique_ptr<MWMechanics::MechanicsManager> makeMechanicsManager()
    {
        return std::make_unique<MWMechanics::MechanicsManager>(&MWMechanics::Actors::updateFrame<ActorFrame>);
    }
}
