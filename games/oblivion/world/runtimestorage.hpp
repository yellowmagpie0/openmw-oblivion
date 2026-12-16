#pragma once

#include <games/oblivion/mechanics/obliviondoorstate.hpp>
#include "../mechanics/oblivioncombatmagic.hpp"
#include <apps/openmw/mwworld/worldimp.hpp>

namespace MWWorld
{
    // Exchange the staged snapshot and its prepared services together with the
    // active snapshot. A rollback must never pair services with a different save.
    struct World::RuntimeSnapshots
    {
        std::unique_ptr<ESM4::RuntimeState> mActive;
        std::unique_ptr<ESM4::RuntimeState> mPending;
        PreparedServicesPtr mPrepared{ nullptr, nullptr };
    };

    struct World::RuntimeStorage
    {
        RuntimeSnapshots mSnapshots;
        MWMechanics::OblivionSavedReferenceLookup mReferenceLookup;
        std::unique_ptr<OblivionReferenceEffectIndex> mReferenceEffects;
        std::unique_ptr<ScriptRuntime> mScriptRuntime;
        std::unique_ptr<MWMechanics::ActorPackages> mActorPackages;
        std::unique_ptr<MWMechanics::OblivionCombatService> mOblivionCombat;
        std::unique_ptr<Debug::EventRecorder> mEventRecorder;
    };
}
