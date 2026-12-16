#include <apps/openmw/mwworld/oblivionscriptmanager.hpp>

#include <apps/openmw/mwmechanics/oblivioncombat.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm4/loadfact.hpp>

namespace MWWorld
{
    void OblivionScriptManager::runPhase(double secondsPassed)
    {
        mWorld.advanceOblivionBoundEquipment(secondsPassed);
        update(secondsPassed);
        if (mWorld.mDispatchingOblivionDeathEvents)
            return;
        mWorld.mDispatchingOblivionDeathEvents = true;
        try
        {
            while (mWorld.mOblivionCombat)
            {
                mWorld.advanceOblivionBoundEquipment(0);
                const auto event = mWorld.mOblivionCombat->takeNextDeathEvent();
                if (!event)
                    break;
                // Consumption precedes loot and callback execution. Callback-created
                // deaths append behind existing work; callback saves cannot
                // replay this event after a restart.
                mWorld.addOblivionDeathItems(event->mActor);
                if (event->mKiller == ESM::FormKey::dynamic("player", 1) && event->mKiller != event->mActor)
                    mWorld.recordOblivionPlayerFactionOffense(event->mActor, ESM4::FactionFlag::PlayerMurder);
                if (mWorld.isOblivionPlayerMurder(*event))
                    notifyPlayerMurder();
                const bool handled = dispatchObjectEvent(
                    event->mActor, "ondeath", event->mKiller);
                Log(Debug::Info) << "M15 native death callback: id=" << event->mId
                    << " actor=" << event->mActor.serialize() << " killer=" << event->mKiller.serialize()
                    << " handled=" << (handled ? "true" : "false");
            }
        }
        catch (...)
        {
            mWorld.mDispatchingOblivionDeathEvents = false;
            throw;
        }
        mWorld.mDispatchingOblivionDeathEvents = false;
    }
}
