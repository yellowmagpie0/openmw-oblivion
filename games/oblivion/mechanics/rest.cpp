#include <components/esm4/actorvalueids.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include "oblivionai.hpp"
#include "obliviondoorstate.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/mechanicsmanager.hpp>
#include "oblivioncombat.hpp"
#include <apps/openmw/mwworld/datetimemanager.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <games/oblivion/world/oblivionactorupdatesettings.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <games/oblivion/state/miscstats.hpp>
#include <games/oblivion/rules/actorclock.hpp>
#include <components/settings/values.hpp>

namespace MWWorld
{
    void World::Game::restHour(World& gameWorld, bool sleeping)
    {
        if (!MWMechanics::combatService(gameWorld))
            throw std::logic_error("native rest requires the native actor authority");
        if (gameWorld.isPlayerInJail())
            throw std::logic_error("native jail sentence requires its dedicated transition");
        MWMechanics::combatService(gameWorld)->getPlayerValue(
            ESM4::AV::Health); // Never silently skip an unregistered Player.
        const float timeScale = gameWorld.mTimeManager->getGameTimeScale();
        if (!std::isfinite(timeScale))
            throw std::invalid_argument("native hourly rest requires a finite time scale");
        // Compute without publishing: resources and every completed actor time
        // must commit together. The native setter resets overflow/nonfinite
        // division results, but retains a finite negative clock.
        const float nextManagerTime = ESM4::actorManagerTimeAfterHour(MWMechanics::combatService(gameWorld)->actorManagerTime(), timeScale);
        const auto frameSettings = resolveOblivionFrameSettings(gameWorld.mStore);
        const MWMechanics::OblivionRestorationSettings settings{
            frameSettings.mMagicka, frameSettings.mFatigue.mRegeneration, frameSettings.mFatigue.mPlayerBase};
        const auto player = gameWorld.getPlayerPtr();
        const bool chargen = gameWorld.getGlobalInt(Globals::sCharGenState) > 0;
        const bool dispatchActors = !chargen && MWBase::Environment::get().getMechanicsManager()->isAIActive();
        const auto playerPosition = player.getRefData().getPosition().asVec3();
        const float range = Settings::game().mActorsProcessingRange;
        ESM4::RuntimeState snapshot;
        MWMechanics::combatService(gameWorld)->capture(snapshot);
        std::map<ESM::FormKey, Ptr> residents;
        if (dispatchActors && snapshot.mNativeActorValues.size() > 1)
        {
            // Disabled actors may still reside in a loaded cell after leaving the public registry.
            for (const auto& ptr : gameWorld.mWorldModel.getResidentPtrs())
            {
                if (ptr == player)
                    continue;
                const auto key = ptr.getCellRef().getFormKey();
                if (MWMechanics::combatService(gameWorld)->findActorValues(key))
                    residents.emplace(key, ptr);
            }
        }
        // Most waits have only resident actors. Consult the saved world only
        // if one is unloaded, and borrow its key order during this read pass.
        std::optional<MWMechanics::OblivionSavedReferenceIndex> savedReferences;
        std::vector<MWMechanics::OblivionActorRestoration> updates;
        std::vector<Ptr> projections;
        for (const auto& values : snapshot.mNativeActorValues)
        {
            MWMechanics::OblivionActorRestoration update{values.mActor, {}};
            if (values.mOwner == ESM4::ActorValueOwner::Player)
            {
                update.mUpdates.push_back({static_cast<float>(ESM4::SecondsPerGameHour), true, false});
                // Ordinary rest restores Player resources even during chargen
                // or with AI disabled, then invokes the common actor update.
                update.mUpdates.push_back({MWMechanics::combatService(gameWorld)->elapsedSinceActorUpdate(values.mActor, nextManagerTime),
                    sleeping, false});
            }
            else
            {
                if (!dispatchActors)
                    continue;
                bool high = false;
                if (const auto found = residents.find(values.mActor); found != residents.end())
                {
                    const auto& ptr = found->second;
                    if (!ptr.getRefData().isEnabled() || ptr.getCellRef().getCount() <= 0)
                        continue;
                    high = ptr.getRefData().getBaseNode()
                        && (ptr.getRefData().getPosition().asVec3() - playerPosition).length2() <= range * range;
                    projections.push_back(ptr);
                }
                else
                {
                    if (!savedReferences && activeSnapshot(gameWorld))
                        savedReferences.emplace(activeSnapshot(gameWorld)->mReferences);
                    const auto* saved = savedReferences ? savedReferences->find(values.mActor) : nullptr;
                    if (!saved)
                        throw std::invalid_argument("native rest has no reference state for unloaded actor");
                    if (!saved->mEnabled || saved->mDeleted)
                        continue;
                }
                // The ordinary actor update runs even for distant actors. The
                // High dispatcher additionally restores H/M/F for two seconds.
                // No native casting item exists before M16's effect integration.
                update.mUpdates.push_back({MWMechanics::combatService(gameWorld)->elapsedSinceActorUpdate(values.mActor, nextManagerTime),
                    sleeping, false});
                if (high)
                    update.mUpdates.push_back({2.f, true, false});
            }
            if (!update.mUpdates.empty())
                updates.push_back(std::move(update));
        }
        gameWorld.ensureActiveSnapshot();
        MWMechanics::combatService(gameWorld)->restoreResourceBatch(*gameWorld.mPlayer, updates, projections, settings, nextManagerTime);
        // Each admitted Charm lasts 30 simulation seconds; a completed ordinary
        // hour expires it without touching permanent script disposition changes.
        if (activeSnapshot(gameWorld))
            for (auto& reference : activeSnapshot(gameWorld)->mReferences)
                std::erase_if(reference.mCustomState,
                    [](const auto& entry) { return entry.first.starts_with("native.charm."); });
        gameWorld.advanceTime(1);
        ESM4::incrementPlayerStat(activeSnapshot(gameWorld),
            sleeping ? ESM4::MiscStat::HoursSlept : ESM4::MiscStat::HoursWaited);
        if (MWMechanics::packageService(gameWorld) && MWBase::Environment::get().getMechanicsManager()->isAIActive())
            MWMechanics::packageService(gameWorld)->fastForward(1.f);
    }
}
