#pragma once

#include <games/oblivion/mechanics/obliviondoorstate.hpp>
#include "../mechanics/oblivioncombatmagic.hpp"
#include <apps/openmw/mwworld/worldimp.hpp>

namespace MWMechanics { class OblivionAiService; class OblivionCombatService; }

namespace MWWorld
{
    class OblivionScriptManager;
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
        static void swapCombat(World& world, std::unique_ptr<MWMechanics::OblivionCombatService>& service) noexcept;

        RuntimeSnapshots mSnapshots;
        MWMechanics::OblivionSavedReferenceLookup mReferenceLookup;
        std::unique_ptr<OblivionReferenceEffectIndex> mReferenceEffects;
        std::unique_ptr<OblivionScriptManager> mScriptRuntime;
        std::unique_ptr<MWMechanics::OblivionAiService> mActorPackages;
        std::unique_ptr<MWMechanics::OblivionCombatService> mOblivionCombat;
        std::unique_ptr<Debug::EventRecorder> mEventRecorder;
    };

    inline ESM4::RuntimeState* activeSnapshot(const World& world) noexcept
    {
        const auto* storage = world.runtimeStorage();
        return storage ? storage->mSnapshots.mActive.get() : nullptr;
    }

    inline ESM4::RuntimeState* pendingSnapshot(const World& world) noexcept
    {
        const auto* storage = world.runtimeStorage();
        return storage ? storage->mSnapshots.mPending.get() : nullptr;
    }

    inline const ESM4::RuntimeState* incomingOrActive(const World& world) noexcept
    {
        if (const auto* pending = pendingSnapshot(world))
            return pending;
        return activeSnapshot(world);
    }
}
