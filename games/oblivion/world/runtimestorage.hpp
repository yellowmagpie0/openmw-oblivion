#pragma once

#include <set>

#include <games/oblivion/mechanics/obliviondoorstate.hpp>
#include "../mechanics/oblivioncombatmagic.hpp"
#include <apps/openmw/mwworld/worldimp.hpp>

namespace MWMechanics { class OblivionAiService; class OblivionCombatService; }

namespace MWRender { class NativeIdleResourceCache; }

namespace Oblivion::Ui { struct EffectLabels; }

namespace MWWorld
{
    struct LockpickRequest;
    struct LockpickResult;
    struct OblivionFurnitureResources;
    struct OblivionEquipmentNotifications;
    struct PreparedOblivionServices;
    // The load module supplies destruction along with the opaque service bundle.
    using PreparedServicesPtr = std::unique_ptr<PreparedOblivionServices, void (*)(PreparedOblivionServices*)>;
    using EnableChildren = std::map<ESM::FormKey, std::vector<std::pair<ESM::FormKey, bool>>>;
    using NativeAnimatedReferenceStates = std::map<ESM::FormKey, ESM4::RuntimeActorRagdoll>;
    using NativeLooseWeaponStates = std::map<ESM::FormKey, ESM4::RuntimeLooseWeapon>;
    struct OblivionGetUpResources;
    struct OblivionGetUpLoads;

    class OblivionScriptManager;
    // Exchange the staged snapshot and its prepared services together with the
    // active snapshot. A rollback must never pair services with a different save.
    struct World::RuntimeSnapshots
    {
        std::unique_ptr<ESM4::RuntimeState> mActive;
        std::unique_ptr<ESM4::RuntimeState> mPending;
        PreparedServicesPtr mPrepared{ nullptr, nullptr };

        MWMechanics::OblivionSavedReferenceIndex* referenceIndex()
        {
            if (!mActive)
            {
                mReferenceIndex.reset();
                return nullptr;
            }
            // The live snapshot preserves reference identities on value
            // edits. Insertion, removal and replacement change the view.
            if (mIndexedState != mActive.get() || !mReferenceIndex || !mReferenceIndex->matches(mActive->mReferences))
            {
                mReferenceIndex.emplace(mActive->mReferences);
                mReferenceIndex->cacheLookups();
                mIndexedState = mActive.get();
            }
            return &*mReferenceIndex;
        }

        void recordScriptHit(ESM4::RuntimeReferenceState& victim, const ESM::FormKey& spell);
        void clearScriptHits(World& world);
        const std::vector<std::size_t>& inventoryContainers(const ESMStore& store);

        void resetReferenceQueries()
        {
            mReferenceIndex.reset();
            mScriptHitState = nullptr;
            mScriptHitOwners.clear();
            mContainerState = nullptr;
            mContainers.clear();
        }

    private:
        const ESM4::RuntimeState* mIndexedState = nullptr;
        std::optional<MWMechanics::OblivionSavedReferenceIndex> mReferenceIndex;
        const ESM4::RuntimeState* mScriptHitState = nullptr;
        std::set<ESM::FormKey> mScriptHitOwners;
        const ESM4::RuntimeState* mContainerState = nullptr;
        std::span<const ESM4::RuntimeReferenceState> mContainerSource;
        std::vector<std::size_t> mContainers;
    };

    struct World::RuntimeStorage
    {
        static void swapCombat(World& world, std::unique_ptr<MWMechanics::OblivionCombatService>& service) noexcept;

        RuntimeSnapshots mSnapshots;
        bool mUpdatingOblivionBoundEquipment = false;
        bool mSynchronizingOblivionEnableParents = false;
        std::optional<EnableChildren> mOblivionEnableChildren;
        std::shared_ptr<const NativeAnimatedReferenceStates> mOblivionAnimatedReferenceStates;
        // Immutable retained projection also identifies the cache version to
        // detached scene admissions across reentrant callbacks.
        std::shared_ptr<const NativeLooseWeaponStates> mOblivionLooseWeaponStates;
        std::shared_ptr<const OblivionFurnitureResources> mOblivionFurnitureResources;
        std::shared_ptr<const OblivionGetUpResources> mOblivionGetUpResources;
        std::shared_ptr<OblivionGetUpLoads> mOblivionGetUpLoads;
        float mOblivionPhysicalFrameSeconds = 0;
        mutable std::shared_ptr<MWRender::NativeIdleResourceCache> mOblivionIdleResourceCache;
        std::vector<std::pair<std::string, std::string>> mOblivionContentIdentities;
        std::uint64_t mNextOblivionDynamicSerial = 1;
        std::shared_ptr<const char> mOblivionDynamicReferenceIdentity;
        std::unique_ptr<ESM4::PhysicalBlendProfilesConfiguration> mOblivionPhysicalBlendConfiguration;
        double mLastOblivionScriptSeconds = 0;
        std::function<LockpickResult(const LockpickRequest&)> mLockpickPrompt;
        bool mOblivionDefaultActivation = false;
        std::unique_ptr<OblivionEquipmentNotifications> mOblivionEquipmentNotifications;
        bool mDispatchingOblivionDeathEvents = false;

        MWMechanics::OblivionSavedReferenceLookup mReferenceLookup;
        std::unique_ptr<OblivionReferenceEffectIndex> mReferenceEffects;
        std::unique_ptr<OblivionScriptManager> mScriptRuntime;
        std::unique_ptr<MWMechanics::OblivionAiService> mActorPackages;
        std::unique_ptr<MWMechanics::OblivionCombatService> mOblivionCombat;
        std::unique_ptr<Debug::EventRecorder> mEventRecorder;
        std::shared_ptr<const Oblivion::Ui::EffectLabels> mEffectLabels;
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
