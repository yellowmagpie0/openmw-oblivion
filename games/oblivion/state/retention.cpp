#include <games/oblivion/world/combatservice.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <games/oblivion/mechanics/oblivionai.hpp>
#include <games/oblivion/world/runtimestorage.hpp>
#include "preparedworldservices.hpp"
#include <apps/openmw/mwworld/equipmentnotifications.hpp>

#include <apps/openmw/mwworld/datetimemanager.hpp>
#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/scene.hpp>
#include <games/oblivion/state/runtimestate.hpp>

namespace MWWorld
{
    struct World::RuntimeFields
    {
        LocalScripts::RuntimeState mLocals;
        Globals mGlobals;
        DateTimeManager mClock;
        ESM4::PathgridService mPathgrids;
        decltype(World::mPrng) mPrng{};
        RuntimeSnapshots mSnapshots{};
        decltype(World::mOblivionLooseWeaponStates) mOblivionLooseWeaponStates{};
        decltype(World::mOblivionAnimatedReferenceStates) mOblivionAnimatedReferenceStates{};
        decltype(World::mOblivionFurnitureResources) mOblivionFurnitureResources{};
        decltype(World::mOblivionGetUpResources) mOblivionGetUpResources{};
        decltype(World::mOblivionGetUpLoads) mOblivionGetUpLoads{};
        decltype(World::mOblivionIdleResourceCache) mOblivionIdleResourceCache{};
        decltype(World::mSharedDefinitionsPrepared) mSharedDefinitionsPrepared{};
        decltype(World::mClearGeneration) mClearGeneration{};
        decltype(World::mNextOblivionDynamicSerial) mNextOblivionDynamicSerial{};
        decltype(World::mOblivionDynamicReferenceIdentity) mOblivionDynamicReferenceIdentity{};
        decltype(RuntimeStorage::mOblivionCombat) mOblivionCombat{};
        decltype(World::mOblivionEquipmentNotifications) mOblivionEquipmentNotifications{};
        decltype(World::mLastOblivionScriptSeconds) mLastOblivionScriptSeconds{};
        decltype(World::mOblivionDefaultActivation) mOblivionDefaultActivation{};
        decltype(World::mDispatchingOblivionDeathEvents) mDispatchingOblivionDeathEvents{};
        decltype(World::mCurrentWorldSpace) mCurrentWorldSpace{};
        decltype(World::mPlayer) mPlayer{};
        decltype(World::mSky) mSky{};
        decltype(World::mGodMode) mGodMode{};
        decltype(World::mScriptsEnabled) mScriptsEnabled{};
        decltype(World::mDiscardMovements) mDiscardMovements{};
        decltype(World::mDistanceToFocusObject) mDistanceToFocusObject{};
        decltype(World::mTeleportEnabled) mTeleportEnabled{};
        decltype(World::mLevitationEnabled) mLevitationEnabled{};
        decltype(World::mGoToJail) mGoToJail{};
        decltype(World::mDaysInPrison) mDaysInPrison{};
        decltype(World::mPlayerTraveling) mPlayerTraveling{};
        decltype(World::mPlayerInJail) mPlayerInJail{};
        decltype(World::mSpellPreloadTimer) mSpellPreloadTimer{};
        decltype(World::mDoorStates) mDoorStates{};
        decltype(World::mRandomSeed) mRandomSeed{};
        decltype(World::mIdsRebuilt) mIdsRebuilt{};
        explicit RuntimeFields(World& world)
            : mPathgrids(world.mStore.getOblivionPathgridService())
        {
            mGlobals.fill(world.mStore);
            mClearGeneration = world.mClearGeneration;
            mSky = true;
            mScriptsEnabled = true;
            mDiscardMovements = true;
            mTeleportEnabled = true;
            mLevitationEnabled = true;
            mNextOblivionDynamicSerial = 1;
            mDistanceToFocusObject = -1;
            mPlayer = std::make_unique<Player>(world.mStore.get<ESM::NPC>().find(ESM::RefId::stringRefId("Player")),
                world.mContentSetup.mCreatePlayerSession());
            if (MWMechanics::combatService(world)) mOblivionCombat = std::make_unique<MWMechanics::OblivionCombatService>();
            for (const auto& [cell, _] : mPathgrids.cells())
                mPathgrids.cellUnloaded(cell);
            auto defaults = mPathgrids.prepareOverlayRestore({});
            if (!defaults.commit()) throw std::logic_error("Candidate pathgrid defaults unavailable");
        }
    };

    void World::swapRuntimeFields(RuntimeFields& data) noexcept
    {
        mLocalScripts.swapRuntime(data.mLocals);
        mGlobalVariables.swapRuntime(data.mGlobals);
        mTimeManager->swapRuntime(data.mClock);
        using std::swap;
        static_assert(std::is_nothrow_swappable_v<ESM4::PathgridService>);
        swap(mStore.getOblivionPathgridService(), data.mPathgrids);
        static_assert(std::is_nothrow_swappable_v<decltype(mPrng)>);
        swap(mPrng, data.mPrng);
        static_assert(std::is_nothrow_swappable_v<decltype(mRuntime->mStorage->mSnapshots)>);
        swap(mRuntime->mStorage->mSnapshots, data.mSnapshots);
        mRuntime->mStorage->mReferenceEffects.reset();
        static_assert(std::is_nothrow_swappable_v<decltype(mOblivionLooseWeaponStates)>);
        swap(mOblivionLooseWeaponStates, data.mOblivionLooseWeaponStates);
        swap(mOblivionAnimatedReferenceStates, data.mOblivionAnimatedReferenceStates);
        swap(mOblivionFurnitureResources, data.mOblivionFurnitureResources);
        swap(mOblivionGetUpResources, data.mOblivionGetUpResources);
        swap(mOblivionGetUpLoads, data.mOblivionGetUpLoads);
        swap(mOblivionIdleResourceCache, data.mOblivionIdleResourceCache);
        static_assert(std::is_nothrow_swappable_v<decltype(mSharedDefinitionsPrepared)>);
        swap(mSharedDefinitionsPrepared, data.mSharedDefinitionsPrepared);
        static_assert(std::is_nothrow_swappable_v<decltype(mClearGeneration)>);
        swap(mClearGeneration, data.mClearGeneration);
        static_assert(std::is_nothrow_swappable_v<decltype(mNextOblivionDynamicSerial)>);
        swap(mNextOblivionDynamicSerial, data.mNextOblivionDynamicSerial);
        static_assert(std::is_nothrow_swappable_v<decltype(mOblivionDynamicReferenceIdentity)>);
        swap(mOblivionDynamicReferenceIdentity, data.mOblivionDynamicReferenceIdentity);
        static_assert(std::is_nothrow_swappable_v<decltype(RuntimeStorage::mOblivionCombat)>);
        RuntimeStorage::swapCombat(*this, data.mOblivionCombat);
        static_assert(std::is_nothrow_swappable_v<decltype(mOblivionEquipmentNotifications)>);
        swap(mOblivionEquipmentNotifications, data.mOblivionEquipmentNotifications);
        static_assert(std::is_nothrow_swappable_v<decltype(mLastOblivionScriptSeconds)>);
        swap(mLastOblivionScriptSeconds, data.mLastOblivionScriptSeconds);
        static_assert(std::is_nothrow_swappable_v<decltype(mOblivionDefaultActivation)>);
        swap(mOblivionDefaultActivation, data.mOblivionDefaultActivation);
        static_assert(std::is_nothrow_swappable_v<decltype(mDispatchingOblivionDeathEvents)>);
        swap(mDispatchingOblivionDeathEvents, data.mDispatchingOblivionDeathEvents);
        static_assert(std::is_nothrow_swappable_v<decltype(mCurrentWorldSpace)>);
        swap(mCurrentWorldSpace, data.mCurrentWorldSpace);
        static_assert(std::is_nothrow_swappable_v<decltype(mPlayer)>);
        swap(mPlayer, data.mPlayer);
        static_assert(std::is_nothrow_swappable_v<decltype(mSky)>);
        swap(mSky, data.mSky);
        static_assert(std::is_nothrow_swappable_v<decltype(mGodMode)>);
        swap(mGodMode, data.mGodMode);
        static_assert(std::is_nothrow_swappable_v<decltype(mScriptsEnabled)>);
        swap(mScriptsEnabled, data.mScriptsEnabled);
        static_assert(std::is_nothrow_swappable_v<decltype(mDiscardMovements)>);
        swap(mDiscardMovements, data.mDiscardMovements);
        static_assert(std::is_nothrow_swappable_v<decltype(mDistanceToFocusObject)>);
        swap(mDistanceToFocusObject, data.mDistanceToFocusObject);
        static_assert(std::is_nothrow_swappable_v<decltype(mTeleportEnabled)>);
        swap(mTeleportEnabled, data.mTeleportEnabled);
        static_assert(std::is_nothrow_swappable_v<decltype(mLevitationEnabled)>);
        swap(mLevitationEnabled, data.mLevitationEnabled);
        static_assert(std::is_nothrow_swappable_v<decltype(mGoToJail)>);
        swap(mGoToJail, data.mGoToJail);
        static_assert(std::is_nothrow_swappable_v<decltype(mDaysInPrison)>);
        swap(mDaysInPrison, data.mDaysInPrison);
        static_assert(std::is_nothrow_swappable_v<decltype(mPlayerTraveling)>);
        swap(mPlayerTraveling, data.mPlayerTraveling);
        static_assert(std::is_nothrow_swappable_v<decltype(mPlayerInJail)>);
        swap(mPlayerInJail, data.mPlayerInJail);
        static_assert(std::is_nothrow_swappable_v<decltype(mSpellPreloadTimer)>);
        swap(mSpellPreloadTimer, data.mSpellPreloadTimer);
        static_assert(std::is_nothrow_swappable_v<decltype(mDoorStates)>);
        swap(mDoorStates, data.mDoorStates);
        static_assert(std::is_nothrow_swappable_v<decltype(mRandomSeed)>);
        swap(mRandomSeed, data.mRandomSeed);
        static_assert(std::is_nothrow_swappable_v<decltype(mIdsRebuilt)>);
        swap(mIdsRebuilt, data.mIdsRebuilt);
    }

    struct World::RetainedSimulation::Data final : SimulationLease
    {
        World* mOwner;
        std::unique_ptr<RuntimeFields> mFields;
        OblivionScriptManager::RetainedRuntime mScripts;
        MWMechanics::OblivionAiService::RetainedRuntime mAi;
        ESMStore::RetainedRuntime mStore;
        WorldModel::RetainedRuntime mModel;
        bool mOriginalSelected = false;
        explicit Data(World& owner)
            : SimulationLease(owner.mRendering ? std::optional<PreparedBackend>(owner.prepareBackend()) : std::nullopt)
            , mOwner(&owner)
            , mFields(std::make_unique<RuntimeFields>(owner))
            , mScripts(MWWorld::scriptHost(owner)->retainRuntime())
            , mAi(MWMechanics::packageService(owner)->retainRuntime())
            , mStore(owner.mStore.retainRuntime()), mModel(owner.mWorldModel.retainRuntime()) {}
        void ownerDestroyed() noexcept override
        {
            if (mDetached)
            {
                mOwner->releaseSimulationUsers();
                mFields.reset();
                mScripts.discard(); mAi.discard(); mModel.discard(); mStore.discard();
            }
            else
            {
                mFields.reset();
                mModel.restore(); mStore.restore(); mAi.restore(); mScripts.restore();
            }
            mOwner = nullptr;
        }
    };

    void World::releaseSimulationUsers() noexcept
    {
        mLocalScripts.clear();
        mRuntime->mStorage->mSnapshots.mPrepared.reset();
        runtimeStorage()->mSnapshots.mPending.reset();
        runtimeStorage()->mSnapshots.mActive.reset();
        mRuntime->mStorage->mReferenceEffects.reset();
        mOblivionLooseWeaponStates.reset();
        mOblivionAnimatedReferenceStates.reset();
        mOblivionFurnitureResources.reset();
        mOblivionGetUpResources.reset();
        mOblivionGetUpLoads.reset();
        mOblivionIdleResourceCache.reset();
        mPlayer.reset();
        {
            std::unique_ptr<MWMechanics::OblivionCombatService> previous;
            RuntimeStorage::swapCombat(*this, previous);
        }
    }
    World::RetainedSimulation::RetainedSimulation(std::unique_ptr<Data> data) : mData(std::move(data)) {}
    World::RetainedSimulation::~RetainedSimulation()
    {
        if (mData && mData->mOwner && !restore()) std::terminate();
    }
    World::RetainedSimulation::RetainedSimulation(RetainedSimulation&&) noexcept = default;
    World::RetainedSimulation& World::RetainedSimulation::operator=(RetainedSimulation&& other) noexcept
    {
        if (this != &other)
        {
            if (mData && mData->mOwner && !restore()) std::terminate();
            mData = std::move(other.mData);
        }
        return *this;
    }
    World::RetainedSimulation World::retainSimulation()
    {
        if (mRetainedSimulation || mPreparedBackend || mGameProfile != ESM::GameProfile::Oblivion || !mPlayer
            || !MWWorld::scriptHost(*this) || !MWMechanics::packageService(*this) || mDispatchingOblivionDeathEvents)
            throw std::logic_error("World simulation retention is unavailable or active");
        const bool hasBackend = mRendering || mPhysics || mWorldScene || mNavigator
            || mWeatherManager || mProjectileManager;
        if (hasBackend && (!mRendering || !mPhysics || !mWorldScene || !mNavigator
            || !mWeatherManager || !mProjectileManager))
            throw std::logic_error("World simulation retention requires a complete backend");
        if (mWorldScene) mWorldScene->waitForPendingTasks();
        auto data = std::make_unique<RetainedSimulation::Data>(*this);
        mRetainedSimulation = data.get();
        return RetainedSimulation(std::move(data));
    }
    bool World::RetainedSimulation::detach() noexcept
    {
        if (!mData || !mData->mOwner || mData->mDetached) return false;
        if (mData->mBackend && mData->mOwner->mWorldScene->hasPendingTasks()) return false;
        if (!mData->mModel.detach() || !mData->mStore.detach()
            || !mData->mScripts.detach() || !mData->mAi.detach()
            || (mData->mBackend && !mData->mBackend->exchange()))
        {
            mData->mModel.restore(); mData->mStore.restore(); mData->mScripts.restore(); mData->mAi.restore();
            mData->mOwner->mRetainedSimulation = nullptr; mData->mOwner = nullptr;
            return false;
        }
        mData->mOwner->swapRuntimeFields(*mData->mFields);
        mData->mDetached = true;
        return true;
    }
    void World::RetainedSimulation::prepareExchange()
    {
        if (!mData || !mData->mOwner || !mData->mDetached)
            throw std::logic_error("World exchange requires detachment");
        if (mData->mBackend) mData->mOwner->mWorldScene->waitForPendingTasks();
        mData->mStore.prepareExchange();
    }
    bool World::RetainedSimulation::exchange() noexcept
    {
        if (!mData || !mData->mOwner || !mData->mDetached || !mData->mStore.canExchange()) return false;
        if (mData->mBackend && mData->mOwner->mWorldScene->hasPendingTasks()) return false;
        // Native idle guards precede the remaining callback-free exchanges.
        if (!mData->mScripts.exchange()) return false;
        if (!mData->mAi.exchange()) { mData->mScripts.exchange(); return false; }
        if (mData->mBackend && !mData->mBackend->exchange())
        {
            if (!mData->mAi.exchange() || !mData->mScripts.exchange()) std::terminate();
            return false;
        }
        if (!mData->mStore.exchange() || !mData->mModel.exchange()) std::terminate();
        mData->mOwner->swapRuntimeFields(*mData->mFields);
        mData->mOriginalSelected = !mData->mOriginalSelected;
        return true;
    }
    bool World::RetainedSimulation::clearSelectedScene()
    {
        return mData && mData->mOwner && mData->mDetached && mData->mBackend
            && mData->mBackend->clearSelectedScene();
    }
    bool World::RetainedSimulation::restore() noexcept
    {
        if (!mData || !mData->mOwner) return false;
        auto& owner = *mData->mOwner;
        if (mData->mBackend)
        {
            if (!mData->mBackend->canCancel()) return false;
            mData->mBackend->cancel(); // preload/projectile/render users before cells and player
        }
        if (mData->mDetached)
        {
            if (mData->mOriginalSelected) mData->mFields.reset();
            else owner.releaseSimulationUsers();
            mData->mScripts.restore(); mData->mAi.restore();
            mData->mModel.restore(); mData->mStore.restore();
            if (!mData->mOriginalSelected) owner.swapRuntimeFields(*mData->mFields);
        }
        else
        {
            mData->mFields.reset();
            mData->mModel.restore(); mData->mStore.restore(); mData->mAi.restore(); mData->mScripts.restore();
        }
        owner.mRetainedSimulation = nullptr;
        mData->mOwner = nullptr;
        mData.reset();
        return true;
    }
    void World::RetainedSimulation::discard() noexcept
    {
        if (!mData || !mData->mOwner) return;
        if (!mData->mDetached) { restore(); return; }
        if (mData->mOriginalSelected && !exchange()) std::terminate();
        if (mData->mBackend && !mData->mBackend->discard()) std::terminate();
        mData->mFields.reset(); // outgoing Player/locals/custom state before cells/bases
        mData->mScripts.discard(); mData->mAi.discard();
        mData->mModel.discard(); mData->mStore.discard();
        mData->mOwner->mRetainedSimulation = nullptr;
        mData->mOwner = nullptr;
        mData.reset();
    }
}
