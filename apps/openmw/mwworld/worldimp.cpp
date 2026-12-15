#include <stdexcept>

#include <components/esm4/referenceflags.hpp>
#include <components/esm4/playerfencing.hpp>
#include <components/esm4/playermiscstats.hpp>
#include <components/esm4/playermurderstate.hpp>
#include <components/esm4/combatsettings.hpp>
#include <components/esm4/loadfact.hpp>
#include <components/esm4/factionrules.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadlvsp.hpp>
#include <components/misc/strings/conversion.hpp>
#include <components/misc/strings/format.hpp>
#include "worldimp.hpp"
#include "oblivioninteraction.hpp"
#include <components/esm4/weaponpoison.hpp>
#include "oblivionnativeidle.hpp"
#include <components/esm4/loadidle.hpp>
#include <components/esm4/nativeclampframe.hpp>
#include <components/esm4/nativesequencedeactivation.hpp>
#include <components/resource/niffilemanager.hpp>
#include "../mwclass/esm4interactive.hpp"
#include "../mwclass/esm4npc.hpp"
#include "../mwclass/light4.hpp"
#include "customdata.hpp"
#include "oblivionweapondrop.hpp"
#include "oblivionownership.hpp"
#include "oblivioncharactergen.hpp"
#include "oblivionanimatedreference.hpp"
#include "obliviondooranimation.hpp"
#include "oblivionbounditems.hpp"
#include "oblivionlevelled.hpp"
#include "oblivionspawn.hpp"
#include <components/esm4/loadlvlc.hpp>
#include <components/esm4/loadclas.hpp>
#include "oblivioncombatdata.hpp"
#include "savedreference.hpp"
#include "../mwphysics/movementsolver.hpp"
#include "../mwphysics/oblivionragdoll.hpp"

#include <array>
#include <atomic>
#include <bit>
#include <charconv>
#include <cmath>
#include <fstream>
#include <exception>
#include <limits>
#include <list>
#include <mutex>
#include <type_traits>
#include <vector>

#include <osg/ComputeBoundsVisitor>
#include <osg/Group>
#include <osg/Timer>

#include <MyGUI_TextIterator.h>

#include <LinearMath/btAabbUtil2.h>

#include <components/debug/debuglog.hpp>

#include <components/esm3/cellref.hpp>
#include <components/esm3/esmreader.hpp>
#include <components/esm3/esmwriter.hpp>
#include <components/esm3/loadclas.hpp>
#include <components/esm3/loadcrea.hpp>
#include <components/esm3/loadench.hpp>
#include <components/esm3/loadgmst.hpp>
#include <components/esm3/loadmgef.hpp>
#include <components/esm3/loadlevlist.hpp>
#include <components/esm3/loadmgef.hpp>
#include <components/esm3/loadregn.hpp>
#include <components/esm3/loadstat.hpp>
#include <components/esm4/loadcell.hpp>
#include <components/esm4/loadlvli.hpp>
#include <components/esm4/loadammo.hpp>
#include <components/esm4/loadalch.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadbook.hpp>
#include <components/esm4/loadclot.hpp>
#include <components/esm4/loadcont.hpp>
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loaddoor.hpp>
#include <components/esm4/loadglob.hpp>
#include <components/esm4/loadingr.hpp>
#include <components/esm4/loadkeym.hpp>
#include <components/esm4/loadligh.hpp>
#include <components/esm4/loadmisc.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadrace.hpp>
#include <components/esm4/loadstat.hpp>
#include <components/esm4/loadsoun.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/esm4/loadwrld.hpp>
#include <components/esm4/inventorymechanics.hpp>
#include <components/esm4/runtimestate.hpp>
#include <components/esm4/physicalcombat.hpp>
#include <components/esm4/actorclock.hpp>
#include <components/esm4/npcplacement.hpp>
#include <components/esm4/runtimereferences.hpp>

#include <components/misc/constants.hpp>
#include <components/misc/convert.hpp>
#include <components/misc/mathutil.hpp>
#include <components/misc/pathhelpers.hpp>
#include <components/misc/resourcehelpers.hpp>
#include <components/misc/rng.hpp>

#include <components/files/collections.hpp>
#include <components/files/hash.hpp>
#include <components/files/openfile.hpp>

#include <components/resource/bulletshape.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/resource/scenemanager.hpp>
#include <components/sceneutil/actorragdollpose.hpp>
#include <components/sceneutil/keyframe.hpp>

#include <components/sceneutil/lightmanager.hpp>
#include <components/nifbullet/ragdollcollisionfilter.hpp>
#include <components/sceneutil/positionattitudetransform.hpp>
#include <components/sceneutil/workqueue.hpp>

#include <components/detournavigator/agentbounds.hpp>
#include <components/detournavigator/debug.hpp>
#include <components/detournavigator/navigator.hpp>
#include <components/detournavigator/settings.hpp>
#include <components/detournavigator/stats.hpp>
#include <components/detournavigator/updateguard.hpp>

#include <components/files/conversion.hpp>
#include <components/loadinglistener/loadinglistener.hpp>

#include <components/esm/attr.hpp>
#include <components/esm/util.hpp>
#include <components/esm3/loadclas.hpp>
#include <components/esm3/loadgmst.hpp>
#include <components/esm3/loadnpc.hpp>
#include <components/esm3/loadrace.hpp>
#include <components/esm3/loadskil.hpp>

#include <components/settings/values.hpp>

#include "../mwbase/environment.hpp"
#include "../mwbase/luamanager.hpp"
#include "../mwbase/mechanicsmanager.hpp"
#include "../mwbase/scriptmanager.hpp"
#include "../mwbase/soundmanager.hpp"
#include "../mwbase/statemanager.hpp"
#include "../mwbase/windowmanager.hpp"

#include "../mwmechanics/actorutil.hpp"
#include "../mwmechanics/aiavoiddoor.hpp" //Used to tell actors to avoid doors
#include "../mwmechanics/combat.hpp"
#include "../mwmechanics/creaturestats.hpp"
#include "../mwmechanics/oblivionmelee.hpp"
#include "../mwmechanics/oblivionplayerhostility.hpp"
#include "../mwmechanics/oblivionmagiccaster.hpp"
#include "oblivioncombatmagic.hpp"
#include "oblivionactorstats.hpp"
#include "oblivionhealthability.hpp"
#include "oblivionspelloverrides.hpp"
#include "oblivionskilltraining.hpp"
#include "../mwmechanics/levelledlist.hpp"
#include "../mwmechanics/npcstats.hpp"
#include "../mwmechanics/oblivionai.hpp"
#include "../mwmechanics/oblivioncombat.hpp"
#include "../mwmechanics/obliviondoorstate.hpp"
#include <components/esm4/observation.hpp>
#include "../mwmechanics/spellcasting.hpp"
#include "../mwmechanics/spellutil.hpp"
#include "../mwmechanics/summoning.hpp"

#include "../mwrender/animation.hpp"
#include "../mwrender/camera.hpp"
#include "../mwrender/npcanimation.hpp"
#include "../mwrender/esm4npcanimation.hpp"
#include "../mwrender/obliviondropplacement.hpp"
#include "../mwrender/postprocessor.hpp"
#include "../mwrender/renderingmanager.hpp"
#include "../mwrender/vismask.hpp"

#include "../mwscript/globalscripts.hpp"

#include "../mwclass/door.hpp"

#include "../mwphysics/actor.hpp"
#include "../mwmechanics/mechanicsmanagerimp.hpp"
#include "../mwphysics/collisiontype.hpp"
#include "../mwphysics/object.hpp"
#include "../mwphysics/physicssystem.hpp"
#include "../mwphysics/mtphysics.hpp"
#include <components/esm4/physicalframe.hpp>

#include "../mwsound/constants.hpp"

#include "actionteleport.hpp"
#include "cellstore.hpp"
#include "containerstore.hpp"
#include "datetimemanager.hpp"
#include "inventorystore.hpp"
#include "manualref.hpp"
#include "oblivionprofileservices.hpp"
#include "oblivioninventoryidentity.hpp"
#include "oblivionmaptravel.hpp"
#include "oblivionscriptmanager.hpp"
#include "player.hpp"
#include "projectilemanager.hpp"
#include "weather.hpp"

#include "contentloader.hpp"
#include "esmloader.hpp"

namespace MWWorld
{
    struct World::OblivionGetUpResources
    {
        using Resource = std::shared_ptr<const MWRender::Animation::NativeIdleResource>;
        std::shared_ptr<MWRender::NativeIdleResourceCache> mCache;
        std::map<ESM::FormKey, std::pair<ESM4::RuntimeGetUpIdle, Resource>> mActors;
        // Source provenance can outlive the native loaded info when a cloned
        // NI remains in its manager/cache after the final request is destroyed.
        std::map<ESM::FormKey, std::map<std::uint64_t, Resource>> mGraphs;
        std::map<ESM::FormKey, std::map<std::uint64_t, Resource>> mLoadedInfos;
    };

    struct World::OblivionGetUpLoads
    {
        struct CompletionOrder
        {
            std::mutex mMutex;
            std::uint64_t mNext = 0;
        };
        struct Job final : SceneUtil::WorkItem
        {
            Resource::ResourceSystem& mResources;
            const ESM4::RuntimeGetUpPendingRequest mSource;
            const std::shared_ptr<CompletionOrder> mCompletion;
            std::uint64_t mOrder = std::numeric_limits<std::uint64_t>::max();
            std::atomic_bool mCancelled{false};
            std::shared_ptr<const MWRender::Animation::NativeIdleResource> mResult;
            std::exception_ptr mError;
            Job(Resource::ResourceSystem& resources, ESM4::RuntimeGetUpPendingRequest source,
                std::shared_ptr<CompletionOrder> completion)
                : mResources(resources), mSource(std::move(source)), mCompletion(std::move(completion)) {}
            void abort() override { mCancelled = true; }
            void doWork() override
            {
                if (mCancelled) return;
                // Engine joins its WorkQueue before destroying ResourceSystem.
                // No World, actor, combat service or registry is touched here.
                try { mResult = MWRender::Animation::acquireNativeIdleResource(mResources, mSource.mModel); }
                catch (...) { mError = std::current_exception(); }
                const std::lock_guard lock(mCompletion->mMutex);
                mOrder = mCompletion->mNext++;
            }
        };
        using Key = std::pair<ESM::FormKey, std::uint64_t>;
        std::weak_ptr<const char> mIdentity;
        std::shared_ptr<CompletionOrder> mCompletion = std::make_shared<CompletionOrder>();
        std::map<Key, osg::ref_ptr<Job>> mJobs;
        ~OblivionGetUpLoads()
        {
            for (const auto& [key, job] : mJobs) job->abort();
        }
    };

    namespace
    {
        constexpr std::string_view lightUsageKey = "native.light.remaining_usage_time";
        constexpr char doorMotionKey[] = "native.door.motion";

        std::optional<DoorState> savedDoorMotion(const ESMStore& store, const ESM4::RuntimeReferenceState& reference)
        {
            const auto found = reference.mCustomState.find(doorMotionKey);
            if (found == reference.mCustomState.end())
                return std::nullopt;
            const auto* motion = std::get_if<std::int64_t>(&found->second);
            const auto* placement = store.search<ESM4::Reference>(reference.mKey);
            if (!motion || *motion < 0 || *motion > static_cast<int>(DoorState::Closing)
                || !store.search<ESM4::Door>(reference.mBase) || (placement && placement->mDoor.destDoor != ESM::FormId{}))
                throw std::invalid_argument("Invalid native physical door motion for " + reference.mKey.serialize());
            return static_cast<DoorState>(*motion);
        }

        std::optional<float> savedNativeLightUsageTime(
            const ESMStore& store, const ESM4::RuntimeReferenceState& reference)
        {
            const auto found = reference.mCustomState.find(lightUsageKey);
            if (found == reference.mCustomState.end()) return std::nullopt;
            const auto* value = std::get_if<double>(&found->second);
            const auto* light = store.get<ESM4::Light>().search(reference.mBase);
            constexpr int required = ESM4::Light::Carryable | ESM4::Light::OffDefault;
            if (!value || !light || (light->mData.flags & required) != required || light->mData.time <= 0
                || !std::isfinite(*value) || *value <= 0 || *value > double(light->mData.time)
                || static_cast<float>(*value) <= 0)
                throw std::invalid_argument("Native light lifetime disagrees with its winning base");
            return static_cast<float>(*value);
        }

        std::string getUpResourceHash(std::string_view bytes)
        {
            constexpr char digits[] = "0123456789abcdef";
            std::string result;
            result.reserve(bytes.size() * 2);
            for (unsigned char c : bytes) { result += digits[c >> 4]; result += digits[c & 15]; }
            return result;
        }
        std::string_view getUpCString(std::string_view text) { return text.substr(0, text.find('\0')); }

        struct OblivionGetUpConditionUnavailable : std::invalid_argument
        {
            using std::invalid_argument::invalid_argument;
        };
    }

    struct World::PreparedOblivionServices
    {
        std::optional<MWMechanics::OblivionCombatService> mCombat;
        decltype(World::mOblivionLooseWeaponStates) mLooseWeapons;
        decltype(World::mOblivionAnimatedReferenceStates) mAnimatedReferences;
        decltype(World::mOblivionFurnitureResources) mFurnitureResources;
        decltype(World::mOblivionGetUpResources) mGetUpResources;
        std::optional<OblivionScriptManager::PreparedRestore> mScripts;
        std::optional<MWMechanics::OblivionAiService::PreparedRestore> mAi;
        std::optional<ESMStore::PreparedDynamicRecords> mDefinitions;
        bool mPlayerMetadataPrepared = false;
        ESM::RefId mPlayerBirthSign;
        std::unique_ptr<InventoryStore> mPlayerInventory;
        std::map<ESM::FormKey, std::unique_ptr<InventoryStore>> mActorInventories;
    };

    static void discardDisabledNativeCombatTargets(ESM4::RuntimeState& state);

    class World::PreparedOblivionSaveStateImpl final : public MWBase::World::PreparedOblivionSaveState
    {
        World* mWorld;
        std::weak_ptr<const char> mIdentity;
        std::uint64_t mClearGeneration;
        std::unique_ptr<ESM4::RuntimeState> mState;
        std::unique_ptr<PreparedOblivionServices> mServices;

    public:
        PreparedOblivionSaveStateImpl(World& world, const ESM4::RuntimeState* sourceState,
            std::unique_ptr<ESMStore> definitions)
            : mWorld(&world)
            , mIdentity(world.mOblivionRestoreIdentity)
            , mClearGeneration(world.mOblivionClearGeneration + 1)
            , mState(sourceState ? std::make_unique<ESM4::RuntimeState>(*sourceState) : nullptr)
            , mServices(std::make_unique<PreparedOblivionServices>())
        {
            if (!definitions)
                definitions = std::make_unique<ESMStore>();
            if (mState)
            {
                world.discardReplacedOblivionReferences(*mState);
                restoreLegacyOblivionLevelledEquipment(
                    world.mStore, ESM::FormKeyResolver(world.mContentFiles), *mState);
                world.migrateOblivionGroveCopy(*mState);
                world.normalizeOblivionEnableParents(*mState);
                discardDisabledNativeCombatTargets(*mState);
            }
            if (mState && mState->mVersion >= 3)
            {
                const auto& state = *mState;
                // Canonical metadata belongs to the detached incoming store.
                // Resolve dynamic classes through its Player facade, never
                // through an outgoing record that the next clear will remove.
                const ESM::FormKeyResolver resolver(world.mContentFiles);
                auto player = world.mStore.prepareRestoredPlayerMetadata(
                    state, *definitions, world.mContentFiles);
                if (!state.mPlayer.mBirthSign.isNull())
                {
                    const auto sign = resolver.toFormId(state.mPlayer.mBirthSign);
                    if (!sign || !world.mStore.get<ESM::BirthSign>().searchStatic(ESM::RefId(*sign)))
                        throw std::runtime_error("TES4 runtime-state player birthsign cannot be resolved");
                    mServices->mPlayerBirthSign = ESM::RefId(*sign);
                }
                definitions->getWritable<ESM::NPC>().insert(player);
                mServices->mPlayerMetadataPrepared = true;
            }
            mServices->mDefinitions.emplace(world.mStore.prepareDynamicRecords(std::move(definitions)));
            // Even a caller without shared records must not borrow outgoing overrides.
            const ESMStore emptyDefinitions;
            const auto& incoming = mServices->mDefinitions
                ? mServices->mDefinitions->definitions() : emptyDefinitions;
            if (mState)
                world.validateOblivionSaveStateImpl(*mState, mServices.get(), &incoming);
        }

        bool install() noexcept override
        {
            if (!mServices || mIdentity.expired())
                return false;
            auto& world = *mWorld;
            if (world.mOblivionClearGeneration != mClearGeneration
                || world.mPendingOblivionRuntimeState || world.mOblivionRuntimeState
                || world.mGameProfile != ESM::GameProfile::Oblivion)
                return false;
            if (mServices->mDefinitions)
            {
                const auto* player = mServices->mDefinitions->commit();
                if (!player)
                    return false;
                if (world.mPlayer)
                    world.mPlayer->set(player);
                world.mSharedDefinitionsPrepared = true;
                mServices->mDefinitions.reset();
            }
            if (mState)
            {
                world.mPendingOblivionRuntimeState = std::move(mState);
                world.mPendingOblivionServices = std::move(mServices);
            }
            else
                mServices.reset(); // Shared-only saves publish no native DTO/services.
            return true;
        }
    };

    struct World::OblivionEquipmentNotifications
    {
        std::shared_ptr<const char> mIdentity = std::make_shared<const char>();
        std::list<std::function<void()>> mPending;
        bool mDispatching = false;
        // Payload destructors can inspect retained preparations. Invalidate
        // their queue before destroying the list, including World teardown.
        ~OblivionEquipmentNotifications() { mIdentity.reset(); }
    };

    struct World::PreparedOblivionEquipmentNotification::Data
    {
        World* mWorld;
        OblivionEquipmentNotifications* mQueue;
        std::weak_ptr<const char> mWorldIdentity, mQueueIdentity;
        std::uint64_t mClearGeneration;
        std::list<std::function<void()>> mNode;
    };

    World::PreparedOblivionEquipmentNotification::PreparedOblivionEquipmentNotification(std::unique_ptr<Data> data)
        : mData(std::move(data)) {}
    World::PreparedOblivionEquipmentNotification::~PreparedOblivionEquipmentNotification() = default;

    bool World::PreparedOblivionEquipmentNotification::isValid() const noexcept
    {
        return mData && !mData->mNode.empty() && !mData->mWorldIdentity.expired()
            && !mData->mQueueIdentity.expired()
            && mData->mWorld->mOblivionClearGeneration == mData->mClearGeneration
            && mData->mWorld->mOblivionEquipmentNotifications.get() == mData->mQueue;
    }

    bool World::PreparedOblivionEquipmentNotification::commit() noexcept
    {
        if (!isValid()) return false;
        mData->mQueue->mPending.splice(mData->mQueue->mPending.end(), mData->mNode);
        return true;
    }

    std::unique_ptr<World::PreparedOblivionEquipmentNotification> World::prepareOblivionEquipmentNotification(
        std::function<void()> notification)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !notification)
            throw std::invalid_argument("native equipment notification requires native World and callback");
        if (!mOblivionEquipmentNotifications)
            mOblivionEquipmentNotifications = std::make_unique<OblivionEquipmentNotifications>();
        auto data = std::make_unique<PreparedOblivionEquipmentNotification::Data>();
        data->mWorld = this;
        data->mQueue = mOblivionEquipmentNotifications.get();
        data->mWorldIdentity = mOblivionRestoreIdentity;
        data->mQueueIdentity = mOblivionEquipmentNotifications->mIdentity;
        data->mClearGeneration = mOblivionClearGeneration;
        data->mNode.emplace_back(std::move(notification));
        return std::unique_ptr<PreparedOblivionEquipmentNotification>(
            new PreparedOblivionEquipmentNotification(std::move(data)));
    }

    bool World::dispatchOblivionEquipmentNotifications()
    {
        auto* queue = mOblivionEquipmentNotifications.get();
        if (!queue || queue->mDispatching) return true;
        const std::weak_ptr<const char> worldIdentity = mOblivionRestoreIdentity;
        const std::weak_ptr<const char> queueIdentity = queue->mIdentity;
        const auto generation = mOblivionClearGeneration;
        const auto current = [&] {
            return !worldIdentity.expired() && !queueIdentity.expired()
                && mOblivionClearGeneration == generation && mOblivionEquipmentNotifications.get() == queue;
        };
        struct ResetDispatch
        {
            OblivionEquipmentNotifications* mQueue;
            std::weak_ptr<const char> mIdentity;
            ~ResetDispatch() { if (!mIdentity.expired()) mQueue->mDispatching = false; }
        } reset{queue, queueIdentity};
        queue->mDispatching = true;
        std::list<std::function<void()>> work;
        work.splice(work.end(), queue->mPending);
        try
        {
            while (!work.empty())
            {
                {
                    auto callback = std::move(work.front());
                    work.pop_front(); // A throwing observer cannot replay this event.
                    callback();
                } // Destroy captured payloads before checking World lifetime.
                if (!current())
                {
                    // A detached simulation can still own this queue. Keep
                    // its unfinished events for a later rollback/restore.
                    if (!queueIdentity.expired()) queue->mPending.splice(queue->mPending.begin(), work);
                    return false;
                }
            }
        }
        catch (...)
        {
            // Preserve older work with its original queue, including a live
            // archive. A cleared/destroyed queue instead discards its events.
            if (!queueIdentity.expired()) queue->mPending.splice(queue->mPending.begin(), work);
            throw;
        }
        return true;
    }

    struct World::RuntimeFields::Data
    {
        LocalScripts::RuntimeState mLocals;
        Globals mGlobals;
        DateTimeManager mClock;
        ESM4::PathgridService mPathgrids;
        decltype(World::mPrng) mPrng{};
        decltype(World::mOblivionRuntimeState) mOblivionRuntimeState{};
        decltype(World::mOblivionLooseWeaponStates) mOblivionLooseWeaponStates{};
        decltype(World::mOblivionAnimatedReferenceStates) mOblivionAnimatedReferenceStates{};
        decltype(World::mOblivionFurnitureResources) mOblivionFurnitureResources{};
        decltype(World::mOblivionGetUpResources) mOblivionGetUpResources{};
        decltype(World::mOblivionGetUpLoads) mOblivionGetUpLoads{};
        decltype(World::mOblivionIdleResourceCache) mOblivionIdleResourceCache{};
        decltype(World::mPendingOblivionRuntimeState) mPendingOblivionRuntimeState{};
        decltype(World::mPendingOblivionServices) mPendingOblivionServices{};
        decltype(World::mSharedDefinitionsPrepared) mSharedDefinitionsPrepared{};
        decltype(World::mOblivionClearGeneration) mOblivionClearGeneration{};
        decltype(World::mNextOblivionDynamicSerial) mNextOblivionDynamicSerial{};
        decltype(World::mOblivionDynamicReferenceIdentity) mOblivionDynamicReferenceIdentity{};
        decltype(World::mOblivionCombat) mOblivionCombat{};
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
        explicit Data(World& world)
            : mPathgrids(world.mStore.getOblivionPathgridService())
        {
            mGlobals.fill(world.mStore);
            mOblivionClearGeneration = world.mOblivionClearGeneration;
            mSky = true;
            mScriptsEnabled = true;
            mDiscardMovements = true;
            mTeleportEnabled = true;
            mLevitationEnabled = true;
            mNextOblivionDynamicSerial = 1;
            mDistanceToFocusObject = -1;
            mPlayer = std::make_unique<Player>(world.mStore.get<ESM::NPC>().find(ESM::RefId::stringRefId("Player")));
            if (world.mOblivionCombat) mOblivionCombat = std::make_unique<MWMechanics::OblivionCombatService>();
            for (const auto& [cell, _] : mPathgrids.cells())
                mPathgrids.cellUnloaded(cell);
            auto defaults = mPathgrids.prepareOverlayRestore({});
            if (!defaults.commit()) throw std::logic_error("Candidate pathgrid defaults unavailable");
        }
    };

    World::RuntimeFields::RuntimeFields(std::unique_ptr<Data> data) : mData(std::move(data)) {}
    World::RuntimeFields::~RuntimeFields() = default;
    std::unique_ptr<World::RuntimeFields> World::prepareRuntimeFields()
    {
        return std::unique_ptr<RuntimeFields>(new RuntimeFields(std::make_unique<RuntimeFields::Data>(*this)));
    }
    void World::swapRuntimeFields(RuntimeFields& fields) noexcept
    {
        auto& data = *fields.mData;
        mLocalScripts.swapRuntime(data.mLocals);
        mGlobalVariables.swapRuntime(data.mGlobals);
        mTimeManager->swapRuntime(data.mClock);
        using std::swap;
        static_assert(std::is_nothrow_swappable_v<ESM4::PathgridService>);
        swap(mStore.getOblivionPathgridService(), data.mPathgrids);
        static_assert(std::is_nothrow_swappable_v<decltype(mPrng)>);
        swap(mPrng, data.mPrng);
        static_assert(std::is_nothrow_swappable_v<decltype(mOblivionRuntimeState)>);
        swap(mOblivionRuntimeState, data.mOblivionRuntimeState);
        mOblivionReferenceEffects.reset();
        static_assert(std::is_nothrow_swappable_v<decltype(mOblivionLooseWeaponStates)>);
        swap(mOblivionLooseWeaponStates, data.mOblivionLooseWeaponStates);
        swap(mOblivionAnimatedReferenceStates, data.mOblivionAnimatedReferenceStates);
        swap(mOblivionFurnitureResources, data.mOblivionFurnitureResources);
        swap(mOblivionGetUpResources, data.mOblivionGetUpResources);
        swap(mOblivionGetUpLoads, data.mOblivionGetUpLoads);
        swap(mOblivionIdleResourceCache, data.mOblivionIdleResourceCache);
        static_assert(std::is_nothrow_swappable_v<decltype(mPendingOblivionRuntimeState)>);
        swap(mPendingOblivionRuntimeState, data.mPendingOblivionRuntimeState);
        static_assert(std::is_nothrow_swappable_v<decltype(mPendingOblivionServices)>);
        swap(mPendingOblivionServices, data.mPendingOblivionServices);
        static_assert(std::is_nothrow_swappable_v<decltype(mSharedDefinitionsPrepared)>);
        swap(mSharedDefinitionsPrepared, data.mSharedDefinitionsPrepared);
        static_assert(std::is_nothrow_swappable_v<decltype(mOblivionClearGeneration)>);
        swap(mOblivionClearGeneration, data.mOblivionClearGeneration);
        static_assert(std::is_nothrow_swappable_v<decltype(mNextOblivionDynamicSerial)>);
        swap(mNextOblivionDynamicSerial, data.mNextOblivionDynamicSerial);
        static_assert(std::is_nothrow_swappable_v<decltype(mOblivionDynamicReferenceIdentity)>);
        swap(mOblivionDynamicReferenceIdentity, data.mOblivionDynamicReferenceIdentity);
        static_assert(std::is_nothrow_swappable_v<decltype(mOblivionCombat)>);
        swap(mOblivionCombat, data.mOblivionCombat);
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

    struct World::RetainedSimulation::Data
    {
        World* mOwner;
        std::optional<PreparedBackend> mBackend;
        std::unique_ptr<RuntimeFields> mFields;
        OblivionScriptManager::RetainedRuntime mScripts;
        MWMechanics::OblivionAiService::RetainedRuntime mAi;
        ESMStore::RetainedRuntime mStore;
        WorldModel::RetainedRuntime mModel;
        bool mDetached = false;
        bool mOriginalSelected = false;
        explicit Data(World& owner)
            : mOwner(&owner)
            , mBackend(owner.mRendering ? std::optional<PreparedBackend>(owner.prepareBackend()) : std::nullopt)
            , mFields(owner.prepareRuntimeFields())
            , mScripts(owner.mOblivionScriptManager->retainRuntime())
            , mAi(owner.mOblivionAi->retainRuntime())
            , mStore(owner.mStore.retainRuntime()), mModel(owner.mWorldModel.retainRuntime()) {}
        void ownerDestroyed() noexcept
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
        mPendingOblivionServices.reset();
        mPendingOblivionRuntimeState.reset();
        mOblivionRuntimeState.reset();
        mOblivionReferenceEffects.reset();
        mOblivionLooseWeaponStates.reset();
        mOblivionAnimatedReferenceStates.reset();
        mOblivionFurnitureResources.reset();
        mOblivionGetUpResources.reset();
        mOblivionGetUpLoads.reset();
        mOblivionIdleResourceCache.reset();
        mPlayer.reset();
        mOblivionCombat.reset();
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
            || !mOblivionScriptManager || !mOblivionAi || mDispatchingOblivionDeathEvents)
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

    namespace
    {
        using LegacyDeathMarker = decltype(ESM4::RuntimeReferenceState::mCustomState)::iterator;

        std::optional<LegacyDeathMarker> findLegacyDeathMarker(ESM4::RuntimeReferenceState* reference)
        {
            if (reference)
            {
                const auto found = reference->mCustomState.find("obscript.dead");
                if (found != reference->mCustomState.end())
                    return found;
            }
            return std::nullopt;
        }

        GlobalVariableName canonicalOblivionGlobal(GlobalVariableName name)
        {
            if (Misc::StringUtils::ciEqual(name.getValue(), "GameDaysPassed"))
                return Globals::sDaysPassed;
            if (Misc::StringUtils::ciEqual(name.getValue(), "GameHour"))
                return Globals::sGameHour;
            if (Misc::StringUtils::ciEqual(name.getValue(), "GameDay"))
                return Globals::sDay;
            if (Misc::StringUtils::ciEqual(name.getValue(), "GameMonth"))
                return Globals::sMonth;
            if (Misc::StringUtils::ciEqual(name.getValue(), "GameYear"))
                return Globals::sYear;
            if (Misc::StringUtils::ciEqual(name.getValue(), "TimeScale"))
                return Globals::sTimeScale;
            return name;
        }

        void synchronizeOblivionCalendarGlobals(Globals& globals)
        {
            static const std::array<std::pair<GlobalVariableName, GlobalVariableName>, 5> aliases{{
                { Globals::sDaysPassed, GlobalVariableName(std::string_view("gamedayspassed")) },
                { Globals::sGameHour, GlobalVariableName(std::string_view("gamehour")) },
                { Globals::sDay, GlobalVariableName(std::string_view("gameday")) },
                { Globals::sMonth, GlobalVariableName(std::string_view("gamemonth")) },
                { Globals::sYear, GlobalVariableName(std::string_view("gameyear")) },
            }};
            for (const auto& [canonical, native] : aliases)
            {
                if (globals.getType(native) != ' ')
                    globals[native] = globals[canonical];
            }
        }

        std::vector<std::pair<GlobalVariableName, ESM::Variant>> generateDefaultGlobals()
        {
            return {
                // vanilla Morrowind does not define dayspassed.
                { Globals::sDaysPassed, ESM::Variant(1) }, // but the addons start counting at 1 :(
                { Globals::sWerewolfClawMult, ESM::Variant(25.f) },
                { Globals::sPCKnownWerewolf, ESM::Variant(0) },
                // following should exist in all versions of MW, but not necessarily in TCs
                { Globals::sGameHour, ESM::Variant(0) },
                { Globals::sTimeScale, ESM::Variant(30.f) },
                { Globals::sDay, ESM::Variant(1) },
                { Globals::sYear, ESM::Variant(1) },
                { Globals::sPCRace, ESM::Variant(0) },
                { Globals::sPCHasCrimeGold, ESM::Variant(0) },
                { Globals::sCrimeGoldDiscount, ESM::Variant(0) },
                { Globals::sCrimeGoldTurnIn, ESM::Variant(0) },
                { Globals::sPCHasTurnIn, ESM::Variant(0) },
            };
        }

        void migrateLegacyActorEquipment(std::vector<ESM4::RuntimeInventoryItem>& inventory,
            const ESMStore& store, const ESM::FormKeyResolver& resolver)
        {
            // Versions 1-3 stored quantities only. Apply the same deliberate
            // default-equipment migration in lazy loading and prepared restore.
            const auto original = inventory;
            for (const auto& item : original)
                if (const auto id = resolver.toFormId(item.mBase))
                    if (auto definition = OblivionProfileServices::itemDefinition(store, ESM::RefId(*id)))
                    {
                        definition->mBase = item.mBase;
                        ESM4::equipInventoryItem(inventory, *definition);
                    }
        }

        std::uint32_t getNativeEquippedSlots(const InventoryStore& inventory, const ConstPtr& item,
            const ESM4::InventoryItemDefinition& definition)
        {
            if (!definition.mChooseOneSlot)
                return definition.mSlots;
            const auto isItemInSlot = [&](int slot) {
                const ConstContainerStoreIterator equipped = inventory.getSlot(slot);
                return equipped != inventory.cend() && *equipped == item;
            };
            return isItemInSlot(InventoryStore::Slot_LeftRing)
                ? static_cast<std::uint32_t>(ESM4::Armor::TES4_LeftRing)
                : static_cast<std::uint32_t>(ESM4::Armor::TES4_RightRing);
        }
    }

    struct GameContentLoader : public ContentLoader
    {
        void addLoader(std::string&& extension, ContentLoader& loader)
        {
            mLoaders.emplace(std::move(extension), &loader);
        }

        void load(const std::filesystem::path& filepath, int& index, Loading::Listener* listener) override
        {
            const auto it
                = mLoaders.find(Misc::StringUtils::lowerCase(Files::pathToUnicodeString(filepath.extension())));
            if (it != mLoaders.end())
            {
                const auto filename = filepath.filename();
                Log(Debug::Info) << "Loading content file " << filename;
                if (listener != nullptr)
                    listener->setLabel(MyGUI::TextIterator::toTagsString(Files::pathToUnicodeString(filename)));
                it->second->load(filepath, index, listener);
            }
            else
            {
                std::string msg("Cannot load file: ");
                msg += Files::pathToUnicodeString(filepath);
                throw std::runtime_error(msg.c_str());
            }
        }

    private:
        std::map<std::string, ContentLoader*> mLoaders;
    };

    struct OMWScriptsLoader : public ContentLoader
    {
        ESMStore& mStore;
        OMWScriptsLoader(ESMStore& store)
            : mStore(store)
        {
        }
        void load(const std::filesystem::path& filepath, int& /*index*/, Loading::Listener* /*listener*/) override
        {
            mStore.addOMWScripts(filepath);
        }
    };

    void World::adjustSky()
    {
        if (mSky && (isCellExterior() || isCellQuasiExterior()))
        {
            // Select the cell's native climate before the sky lazily creates its sun, moons, and
            // night model. Waiting for the next weather tick would briefly instantiate fallback assets.
            if (mGameProfile == ESM::GameProfile::Oblivion && mWeatherManager && getPlayerPtr().isInCell())
                mWeatherManager->playerTeleported(getPlayerPtr().getCell()->getCell()->getRegion(), true);
            mRendering->setSkyEnabled(true);
        }
        else
            mRendering->setSkyEnabled(false);
    }

    World::World(Resource::ResourceSystem* resourceSystem, int activationDistanceOverride, const std::string& startCell,
        const std::filesystem::path& userDataPath, ESM::GameProfile requestedGameProfile)
        : mResourceSystem(resourceSystem)
        , mLocalScripts(mStore)
        , mWorldModel(mStore, mReaders)
        , mRequestedGameProfile(requestedGameProfile)
        , mTimeManager(std::make_unique<DateTimeManager>())
        , mSky(true)
        , mGodMode(false)
        , mScriptsEnabled(true)
        , mDiscardMovements(true)
        , mUserDataPath(userDataPath)
        , mActivationDistanceOverride(activationDistanceOverride)
        , mStartCell(startCell)
        , mSwimHeightScale(0.f)
        , mDistanceToFocusObject(-1.f)
        , mTeleportEnabled(true)
        , mLevitationEnabled(true)
        , mGoToJail(false)
        , mDaysInPrison(0)
        , mPlayerTraveling(false)
        , mPlayerInJail(false)
        , mSpellPreloadTimer(0.f)
    {
    }

    void World::loadData(const Files::Collections& fileCollections, const std::vector<std::string>& contentFiles,
        const std::vector<std::string>& groundcoverFiles, ToUTF8::Utf8Encoder* encoder, Loading::Listener* listener)
    {
        mContentFiles = contentFiles;
        mOblivionEnableChildren.reset();
        mESMVersions.resize(mContentFiles.size(), -1);

        loadContentFiles(fileCollections, contentFiles, encoder, listener);
        mOblivionContentIdentities.clear();
        if (mGameProfile == ESM::GameProfile::Oblivion)
        {
            for (const std::string& contentFile : contentFiles)
            {
                if (Misc::StringUtils::ciEqual(contentFile, "builtin.omwscripts"))
                    continue;
                const std::filesystem::path path = fileCollections.getPath(contentFile);
                const std::string pathName = Files::pathToUnicodeString(path);
                const auto stream = Files::openBinaryInputFileStream(path);
                mOblivionContentIdentities.emplace_back(
                    ESM::normalizePluginName(contentFile), "sha256:" + Files::getSha256(pathName, *stream));
            }
            std::sort(mOblivionContentIdentities.begin(), mOblivionContentIdentities.end());
        }
        loadGroundcoverFiles(fileCollections, groundcoverFiles, encoder, listener);
        MWBase::Environment::get().getLuaManager()->contentFilesLoaded();

        if (mGameProfile == ESM::GameProfile::Oblivion)
            installOblivionProfileServices();

        fillGlobalVariables();

        mStore.setUp();
        mStore.validateRecords(mReaders);
        mStore.movePlayerRecord();

        if (mGameProfile == ESM::GameProfile::Oblivion)
        {
            // The native configuration producers run even when VERSION blocks
            // file reads. Start from owned compiled settings; the OS/path
            // adapter supplies any separately resolved overrides later.
            mOblivionPhysicalBlendConfiguration
                = std::make_unique<ESM4::PhysicalBlendProfilesConfiguration>(
                    ESM4::loadPhysicalBlendProfiles({}, 0, {}));
            mOblivionAi = std::make_unique<MWMechanics::OblivionAiService>(*this);
            mOblivionCombat = std::make_unique<MWMechanics::OblivionCombatService>();
            mOblivionObservation = ESM4::ObservationStream::fromEnvironment();
            mOblivionScriptManager = std::make_unique<OblivionScriptManager>(*this, mStore, mContentFiles);
        }

        mSwimHeightScale = mStore.get<ESM::GameSetting>().find("fSwimHeightScale")->mValue.getFloat();
    }

    const ESM4::PhysicalBlendProfilesConfiguration& World::getOblivionPhysicalBlendConfiguration() const
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !mOblivionPhysicalBlendConfiguration)
            throw std::logic_error("native physical configuration requires a loaded Oblivion world");
        return *mOblivionPhysicalBlendConfiguration;
    }

    void World::loadOblivionPhysicalBlendConfiguration(
        std::uint32_t version, const ESM4::PhysicalBlendProfilesValues& processedValues)
    {
        auto candidate = std::make_unique<ESM4::PhysicalBlendProfilesConfiguration>(
            ESM4::loadPhysicalBlendProfiles(getOblivionPhysicalBlendConfiguration(), version, processedValues));
        mOblivionPhysicalBlendConfiguration.swap(candidate);
    }

    void World::beginOblivionActorPhysicalPose(MWRender::Animation& animation, const Ptr& actor,
        const NifBullet::ActorRagdollDefinition& authored, const Nif::NiTransform& placement,
        std::span<const std::uint32_t> resolvedPackedFilters, int collisionGroup, int collisionMask,
        const NifBullet::RagdollInternalCollisionFilter* internalFilter)
    {
        const auto& configuration = getOblivionPhysicalBlendConfiguration();
        if (!mPhysics)
            throw std::logic_error("native physical admission requires initialized World physics");
        beginNativeActorPhysicalPose(*mPhysics, animation, actor, authored, placement, resolvedPackedFilters,
            configuration.mPostLink, collisionGroup, collisionMask, internalFilter);
    }

    std::vector<NifBullet::RagdollNativeKnockdownBlendDisposition> World::prepareOblivionActorKnockdownControllers(
        const Ptr& actor, std::span<const OblivionPhysicalDownRequest> requests)
    {
        const auto& configuration = getOblivionPhysicalBlendConfiguration();
        if (!mPhysics)
            throw std::logic_error("native Down setup requires initialized World physics");
        std::vector<NifBullet::RagdollNativeKnockdownControllerSetupRequest> prepared;
        prepared.reserve(requests.size());
        for (const auto& request : requests)
            prepared.push_back({request.mNodeRecord, request.mWorldVector,
                ESM4::physicalBlendDurationForFilter(configuration.mDurations, request.mResolvedPackedFilter, false)});
        const auto& settings = configuration.mProfiles.mDefault;
        return mPhysics->prepareActorRagdollKnockdownControllerSetup(
            actor, prepared, {settings.mPassOutForce, settings.mPassOutTime});
    }

    std::vector<NifBullet::RagdollNativeHitBlendDisposition> World::prepareOblivionActorHitBlendControllers(
        const Ptr& actor, std::span<const OblivionPhysicalHitBlendRequest> requests, bool useQuadHit)
    {
        const auto& configuration = getOblivionPhysicalBlendConfiguration();
        if (!mPhysics)
            throw std::logic_error("native HIT blend setup requires initialized World physics");
        const auto& gains = useQuadHit ? configuration.mQuadHit : configuration.mHit.mGains;
        std::vector<NifBullet::RagdollNativeHitBlendSetupRequest> prepared;
        prepared.reserve(requests.size());
        for (const auto& request : requests)
            prepared.push_back({request.mNodeRecord, gains[(request.mResolvedPackedFilter >> 8) & 31u]});
        return mPhysics->prepareActorRagdollHitBlends(actor, prepared);
    }

    std::vector<NifBullet::RagdollNativeHitBlendDisposition> World::prepareOblivionActorHitControllers(
        const Ptr& actor, std::span<const OblivionPhysicalHitBlendRequest> blends, bool useQuadHit,
        std::span<const OblivionPhysicalHitVelocityRequest> velocities)
    {
        const auto& configuration = getOblivionPhysicalBlendConfiguration();
        if (!mPhysics)
            throw std::logic_error("native HIT setup requires initialized World physics");
        const auto& gains = useQuadHit ? configuration.mQuadHit : configuration.mHit.mGains;
        std::vector<NifBullet::RagdollNativeHitBlendSetupRequest> preparedBlends;
        preparedBlends.reserve(blends.size());
        for (const auto& request : blends)
            preparedBlends.push_back({request.mNodeRecord, gains[(request.mResolvedPackedFilter >> 8) & 31u]});
        std::vector<NifBullet::RagdollNativeHitVelocitySetupRequest> preparedVelocities;
        preparedVelocities.reserve(velocities.size());
        for (const auto& request : velocities)
            preparedVelocities.push_back({request.mNodeRecord, request.mNativeSourceVector, request.mResolvedMassMultiplier});
        return mPhysics->prepareActorRagdollHitControllerSetup(actor, preparedBlends, preparedVelocities);
    }

    MWPhysics::PhysicsSystem& World::initializePhysics(osg::ref_ptr<osg::Group> rootNode)
    {
        if (mPhysics)
            throw std::logic_error("World physics is already initialized");
        auto physics = std::make_unique<MWPhysics::PhysicsSystem>(mResourceSystem, rootNode, mGameProfile);
        if (mGameProfile == ESM::GameProfile::Oblivion && mOblivionRuntimeState
            && mOblivionRuntimeState->mNativePhysicalBlendTimeCache)
            physics->restoreNativeBlendTimeCache(*mOblivionRuntimeState->mNativePhysicalBlendTimeCache);
        mPhysics = std::move(physics);
        return *mPhysics;
    }

    void World::init(Debug::Level maxRecastLogLevel, osgViewer::Viewer* viewer, osg::ref_ptr<osg::Group> rootNode,
        SceneUtil::WorkQueue* workQueue, SceneUtil::UnrefQueue& unrefQueue)
    {
        for (const auto& tree : mStore.get<ESM4::Tree>())
        {
            if (!tree.mGeneratedModel.empty())
                mResourceSystem->getSceneManager()->registerTreeModel(
                    Misc::ResourceHelpers::correctMeshPath(tree.mGeneratedModel),
                    { tree.mModel.getNormalized(), VFS::Path::Normalized(tree.mLeafTexture),
                        tree.mBillboardWidth, tree.mBillboardHeight });
        }
        initializePhysics(rootNode);

        if (Settings::navigator().mEnable)
        {
            auto navigatorSettings = DetourNavigator::makeSettingsFromSettingsManager(maxRecastLogLevel);
            navigatorSettings.mRecast.mSwimHeightScale = mSwimHeightScale;
            mNavigator = DetourNavigator::makeNavigator(navigatorSettings, mUserDataPath);
        }
        else
        {
            mNavigator = DetourNavigator::makeNavigatorStub();
        }

        mRendering = std::make_unique<MWRender::RenderingManager>(
            viewer, rootNode, mResourceSystem, workQueue, *mNavigator, mGroundcoverStore, unrefQueue);
        mProjectileManager = std::make_unique<ProjectileManager>(
            mRendering->getLightRoot()->asGroup(), mResourceSystem, mRendering.get(), mPhysics.get());
        mRendering->preloadCommonAssets();

        mWeatherManager = std::make_unique<MWWorld::WeatherManager>(*mRendering, mStore);

        mWorldScene = std::make_unique<Scene>(*this, *mRendering.get(), mPhysics.get(), *mNavigator);
        rememberBackendConfiguration(maxRecastLogLevel, viewer, rootNode, workQueue, unrefQueue);
    }

    void World::fillGlobalVariables()
    {
        mGlobalVariables.fill(mStore);
        mTimeManager->setup(mGlobalVariables);
        if (mGameProfile == ESM::GameProfile::Oblivion)
            synchronizeOblivionCalendarGlobals(mGlobalVariables);
    }

    void World::startNewGame(bool bypass)
    {
        if (mOblivionCombat)
            mOblivionCombat->clear();
        if (mOblivionScriptManager)
        {
            if (bypass)
                mOblivionScriptManager->clear();
            else
                mOblivionScriptManager->startNewGame();
        }
        if (mOblivionAi)
            mOblivionAi->clear();
        mGoToJail = false;
        mLevitationEnabled = true;
        mTeleportEnabled = true;

        mGodMode = false;
        mScriptsEnabled = true;
        mSky = true;

        // Rebuild player
        setupPlayer();
        // First-person construction queries the native process action before
        // rendering adds the Player to the mechanics actor registry.
        if (mOblivionCombat)
            activateOblivionActor(getPlayerPtr());

        renderPlayer();
        mRendering->getCamera()->reset();

        // we don't want old weather to persist on a new game
        // Note that if reset later, the initial ChangeWeather that the chargen script calls will be lost.
        mWeatherManager.reset();
        mWeatherManager = std::make_unique<MWWorld::WeatherManager>(*mRendering.get(), mStore);

        if (!bypass)
        {
            // set new game mark
            mGlobalVariables[Globals::sCharGenState].setInteger(1);
        }
        else
            mGlobalVariables[Globals::sCharGenState].setInteger(-1);

        MWBase::Environment::get().getLuaManager()->newGameStarted();

        if (bypass && !mStartCell.empty())
        {
            std::string_view startCell = mStartCell;
            std::optional<std::uint32_t> startReference;
            osg::Vec2f startReferenceOffset(-40.f, 0.f);
            float startReferenceYaw = osg::PIf * 0.5f;
            if (mGameProfile == ESM::GameProfile::Oblivion)
            {
                constexpr std::string_view separator = "::ref=";
                if (const std::size_t offset = startCell.find(separator); offset != std::string_view::npos)
                {
                    std::string_view referenceText = startCell.substr(offset + separator.size());
                    startCell = startCell.substr(0, offset);
                    const auto selectSide = [&](std::string_view suffix, const osg::Vec2f& sideOffset, float yaw) {
                        if (!referenceText.ends_with(suffix))
                            return false;
                        referenceText.remove_suffix(suffix.size());
                        startReferenceOffset = sideOffset;
                        startReferenceYaw = yaw;
                        return true;
                    };
                    if (!selectSide("::side=east", osg::Vec2f(40.f, 0.f), -osg::PIf * 0.5f)
                        && !selectSide("::side=north", osg::Vec2f(0.f, 40.f), osg::PIf))
                    {
                        selectSide("::side=south", osg::Vec2f(0.f, -40.f), 0.f);
                    }
                    std::uint32_t value = 0;
                    const char* begin = referenceText.data();
                    if (referenceText.starts_with("0x"))
                        begin += 2;
                    const std::from_chars_result parsed
                        = std::from_chars(begin, referenceText.data() + referenceText.size(), value, 16);
                    if (parsed.ec != std::errc{} || parsed.ptr != referenceText.data() + referenceText.size())
                        throw std::runtime_error("Invalid TES4 start reference: " + std::string(referenceText));
                    startReference = value;
                }
            }
            ESM::Position pos;
            ESM::RefId cellId = findExteriorPosition(startCell, pos);
            if (!cellId.empty())
            {
                if (startReference)
                {
                    const CellStore* cell = mWorldModel.findCell(cellId);
                    std::optional<ESM::Position> target;
                    if (cell)
                        cell->forEachConst(
                            [&](const ConstPtr& ptr) {
                                // TES4 references in a loaded content file carry the runtime content-file
                                // index in RefNum::mIndex (for example 0x200000 + the on-disk FormID),
                                // while the deterministic start syntax intentionally uses the raw FormID.
                                // Compare the load-order-independent key as well so exterior ACHR/ACRE
                                // references remain addressable without changing the public start syntax.
                                if (ptr.getCellRef().getRefNum().mIndex == *startReference
                                    || (ptr.getCellRef().getFormKey().isContent()
                                        && ptr.getCellRef().getFormKey().localId() == *startReference))
                                {
                                    target = ptr.getCellRef().getPosition();
                                    return false;
                                }
                                return true;
                            },
                            true);
                    if (!target)
                    {
                        // Persistent TES4 ACHR/ACRE references are stored under the world's
                        // persistent-cell group rather than the exterior grid cell selected above.
                        // The normal cell-local scan therefore cannot see a stable horse or rider
                        // even though the reference is valid and its position belongs to that grid.
                        // Resolve the native record first, then ask its post-processed owning cell
                        // to materialize the live reference. WorldModel::getPtrByRefId is not a
                        // suitable fallback here: its preloaded-cell fast path indexes base IDs,
                        // while a start reference is a placed-reference ID.
                        const auto findPersistentReference = [&](const auto& store, const ESM::FormKey& referenceKey) {
                            const auto* nativeReference = store.search(referenceKey);
                            if (nativeReference == nullptr)
                                return;
                            const CellStore* owningCell = mWorldModel.findCell(nativeReference->mParent);
                            if (owningCell == nullptr)
                                return;
                            owningCell->forEachConst(
                                [&](const ConstPtr& ptr) {
                                    if (ptr.getCellRef().getFormKey() == referenceKey)
                                    {
                                        target = ptr.getCellRef().getPosition();
                                        return false;
                                    }
                                    return true;
                                },
                                true);
                        };
                        // FormID 0 belongs to the master file in TES4. The runtime
                        // content list also contains builtin.omwscripts, so using
                        // FormKeyResolver::toFormKey on a raw master FormID would
                        // incorrectly choose that synthetic file. Try every loaded
                        // content identity and retain only an actually indexed ref.
                        for (const std::string& contentFile : mContentFiles)
                        {
                            const ESM::FormKey referenceKey = ESM::FormKey::content(contentFile, *startReference);
                            findPersistentReference(mStore.get<ESM4::ActorCharacter>(), referenceKey);
                            if (!target)
                                findPersistentReference(mStore.get<ESM4::ActorCreature>(), referenceKey);
                            if (!target)
                                findPersistentReference(mStore.get<ESM4::Reference>(), referenceKey);
                            if (target)
                                break;
                        }
                    }
                    if (!target)
                        throw std::runtime_error("TES4 start reference is not present in exterior cell: 0x"
                            + std::to_string(*startReference));
                    const osg::Vec3f startLookTarget = target->asVec3();
                    pos = *target;
                    pos.pos[0] += startReferenceOffset.x();
                    pos.pos[1] += startReferenceOffset.y();
                    pos.pos[2] += 16.f;
                    pos.rot[0] = pos.rot[1] = 0.f;
                    pos.rot[2] = startReferenceYaw;
                    Log(Debug::Info) << "M12 exterior start target: cell=" << startCell << " ref=0x" << std::hex
                                     << *startReference << std::dec << " position=" << pos.pos[0] << ','
                                     << pos.pos[1] << ',' << pos.pos[2];
                    // Exact reference-relative starts are used by deterministic movement courses, including starts
                    // below a water surface. Change the cell without grounding first, then apply the exact global
                    // position through the normal movement path so rendering, physics, and the player cell grid all
                    // see the same coordinates.
                    changeToCell(cellId, pos, true);
                    moveObject(getPlayerPtr(), pos.asVec3(), true, false);
                    // The camera is attached during changeToCell, before the exact position restore. Reapply the
                    // reference-facing view explicitly so a persistent exterior start points at its target even
                    // when no input frame has yet supplied a look delta.
                    mRendering->getCamera()->setPitch(-pos.rot[0]);
                    mRendering->getCamera()->setYaw(-pos.rot[2]);
                    mRendering->getCamera()->update(0.001f, true);
                    const osg::Vec3d cameraPosition = mRendering->getCamera()->getPosition();
                    const osg::Vec3f lookDelta = startLookTarget - osg::Vec3f(
                        static_cast<float>(cameraPosition.x()), static_cast<float>(cameraPosition.y()),
                        static_cast<float>(cameraPosition.z()));
                    const float horizontalDistance = std::hypot(lookDelta.x(), lookDelta.y());
                    if (horizontalDistance > 0.001f)
                    {
                        mRendering->getCamera()->setYaw(std::atan2(-lookDelta.x(), lookDelta.y()));
                        mRendering->getCamera()->setPitch(
                            std::atan2(lookDelta.z(), horizontalDistance));
                    }
                }
                else
                {
                    changeToCell(cellId, pos, true);
                    adjustPosition(getPlayerPtr(), false);
                }
            }
            else
            {
                findInteriorPosition(startCell, pos);
                if (startReference)
                {
                    const CellStore* cell = mWorldModel.findInterior(startCell);
                    std::optional<ESM::Position> target;
                    if (cell)
                        cell->forEachConst(
                            [&](const ConstPtr& ptr) {
                                if (ptr.getCellRef().getRefNum().mIndex == *startReference
                                    || (ptr.getCellRef().getFormKey().isContent()
                                        && ptr.getCellRef().getFormKey().localId() == *startReference))
                                {
                                    target = ptr.getCellRef().getPosition();
                                    return false;
                                }
                                return true;
                            },
                            true);
                    if (!target)
                        throw std::runtime_error("TES4 start reference is not present in cell: 0x"
                            + std::to_string(*startReference));
                    pos = *target;
                    // Keep deterministic interaction probes close enough that an unrelated
                    // piece of cell architecture cannot occlude the selected reference.
                    // Forty units is outside the player capsule for the small prison props
                    // used by M5 while still exercising the normal activation ray.
                    pos.pos[0] += startReferenceOffset.x();
                    pos.pos[1] += startReferenceOffset.y();
                    pos.pos[2] += 16.f;
                    pos.rot[0] = pos.rot[1] = 0.f;
                    pos.rot[2] = startReferenceYaw;
                    Log(Debug::Info) << "M5 start target: cell=" << startCell << " ref=0x" << std::hex
                                     << *startReference << std::dec << " position=" << pos.pos[0] << ','
                                     << pos.pos[1] << ',' << pos.pos[2];
                }
                changeToInteriorCell(startCell, pos, true);
                if (startReference)
                {
                    const Ptr player = getPlayerPtr();
                    const ESM::Position& actual = player.getRefData().getPosition();
                    Log(Debug::Info) << "M5 start target applied: player=" << actual.pos[0] << ',' << actual.pos[1]
                                     << ',' << actual.pos[2];
                }
            }
        }
        else
        {
            for (int i = 0; i < 5; ++i)
                MWBase::Environment::get().getScriptManager()->getGlobalScripts().run();
            if (!getPlayerPtr().isInCell())
            {
                ESM::Position pos;
                if (mGameProfile == ESM::GameProfile::Oblivion)
                {
                    constexpr std::string_view nativeStartCell = "ImperialDungeon01";
                    findInteriorPosition(nativeStartCell, pos);
                    changeToInteriorCell(nativeStartCell, pos, true);
                    Log(Debug::Info) << "M10 native new-game start: " << nativeStartCell;
                }
                else
                {
                    const int cellSize = Constants::CellSizeInUnits;
                    pos.pos[0] = cellSize / 2;
                    pos.pos[1] = cellSize / 2;
                    pos.pos[2] = 0;
                    pos.rot[0] = 0;
                    pos.rot[1] = 0;
                    pos.rot[2] = 0;

                    ESM::ExteriorCellLocation exteriorCellPos
                        = ESM::positionToExteriorCellLocation(pos.pos[0], pos.pos[1]);
                    ESM::RefId cellId = ESM::RefId::esm3ExteriorCell(exteriorCellPos.mX, exteriorCellPos.mY);
                    mWorldScene->changeToExteriorCell(cellId, pos, true);
                }
            }
        }

        // Actor insertion during the first cell load cannot publish bound
        // inventory snapshots until changePlayerCell has placed the Player.
        if (mGameProfile == ESM::GameProfile::Oblivion)
            for (CellStore* cell : mWorldScene->getActiveCells())
                cell->forEach([&](const Ptr& actor) {
                    if (!actor.mRef->isDeleted() && actor.getRefData().isEnabled())
                        updateOblivionBoundEquipment(actor);
                    return true;
                });

        if (!bypass)
        {
            const std::string_view video = mGameProfile == ESM::GameProfile::Oblivion
                ? std::string_view("OblivionIntro.bik")
                : Fallback::Map::getString("Movies_New_Game");
            if (!video.empty())
            {
                // Make sure that we do not continue to play a Title music after a new game video.
                MWBase::Environment::get().getSoundManager()->stopMusic();
                MWBase::Environment::get().getWindowManager()->playVideo(video, true);
            }
        }

        // enable collision
        if (!mPhysics->toggleCollisionMode())
            mPhysics->toggleCollisionMode();

        MWBase::Environment::get().getWindowManager()->updatePlayer();
        mTimeManager->setup(mGlobalVariables);

        // Initial seed.
        mPrng.seed(mRandomSeed);
    }

    void World::clear()
    {
        if (mRetainedSimulation && !mRetainedSimulation->mDetached)
            throw std::logic_error("Outgoing World simulation is frozen before detachment");
        // Static graph registrations outlive a game. Prepare their content
        // defaults before teardown so a new game or a save without T4ST cannot
        // inherit disabled nodes from the outgoing native world.
        std::optional<ESM4::PathgridService::PreparedOverlayRestore> preparedPathgrids;
        if (mGameProfile == ESM::GameProfile::Oblivion)
            preparedPathgrids.emplace(mStore.getOblivionPathgridService().prepareOverlayRestore({}));

        mOblivionEquipmentNotifications.reset();
        mOblivionDynamicReferenceIdentity.reset();
        if (mWeatherManager)
            mWeatherManager->clear();
        if (mRendering)
            mRendering->clear();
        if (mProjectileManager)
            mProjectileManager->clear();
        mLocalScripts.clear();

        if (mWorldScene)
            mWorldScene->clear();
        mWorldModel.clear();

        mStore.clearDynamic();

        if (mPlayer)
        {
            mPlayer->clear();
            mPlayer->set(mStore.get<ESM::NPC>().find(ESM::RefId::stringRefId("Player")));
        }

        mDoorStates.clear();

        mGoToJail = false;
        mTeleportEnabled = true;
        mLevitationEnabled = true;
        mPlayerTraveling = false;
        mPlayerInJail = false;
        mIdsRebuilt = false;
        mOblivionRuntimeState.reset();
        mOblivionReferenceEffects.reset();
        mOblivionLooseWeaponStates.reset();
        mOblivionAnimatedReferenceStates.reset();
        mOblivionFurnitureResources.reset();
        mOblivionGetUpResources.reset();
        mOblivionGetUpLoads.reset();
        mOblivionIdleResourceCache.reset();
        mPendingOblivionRuntimeState.reset();
        mPendingOblivionServices.reset();
        mSharedDefinitionsPrepared = false;
        if (preparedPathgrids)
            preparedPathgrids->commit();
        if (mOblivionCombat)
            mOblivionCombat->clear();
        if (mOblivionAi)
            mOblivionAi->clear();
        mNextOblivionDynamicSerial = 1;
        mLastOblivionScriptSeconds = 0;
        if (mOblivionScriptManager)
            mOblivionScriptManager->clear();

        fillGlobalVariables();
        ++mOblivionClearGeneration;
    }

    size_t World::countSavedGameRecords() const
    {
        return mWorldModel.countSavedGameRecords() + mStore.countSavedGameRecords()
            + mGlobalVariables.countSavedGameRecords() + mProjectileManager->countSavedGameRecords()
            + 1 // player record
            + 1 // weather record
            + 1 // levitation/teleport enabled state
            + 1 // camera
            + 1 // random state.
            + (mGameProfile == ESM::GameProfile::Oblivion ? 1 : 0); // native TES4 runtime state
    }

    size_t World::countSavedGameCells() const
    {
        return mWorldModel.countSavedGameRecords();
    }

    void World::observeOblivionState(std::string_view event, const std::filesystem::path& save) const
    {
        if (mOblivionObservation)
        {
            try
            {
                mOblivionObservation->stateBoundary(event, save, captureOblivionRuntimeState());
            }
            catch (const std::exception& error)
            {
                // Evidence failure fails the course through both the missing
                // acknowledgment and this diagnostic. It must not roll back or
                // interrupt the normal save/load operation being observed.
                Log(Debug::Error) << "M15 state observation failed: " << error.what();
            }
        }
    }

    namespace
    {
        ESM::FormKey nativeActorBase(const Ptr& actor)
        {
            if (!actor.isEmpty() && actor.getType() == ESM::REC_NPC_4)
            {
                const auto* base = actor.get<ESM4::Npc>()->mBase;
                if (base && base->mIsTES4)
                    return base->mFormKey;
            }
            else if (!actor.isEmpty() && actor.getType() == ESM::REC_CREA4)
            {
                const auto* base = actor.get<ESM4::Creature>()->mBase;
                if (base && base->mAttackReach)
                    return base->mFormKey;
            }
            return {};
        }
    }

    std::optional<ESM4::ActorDrawState> World::captureOblivionActorDrawState(const Ptr& actor) const
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !mOblivionCombat)
            return std::nullopt;
        const auto base = nativeActorBase(actor);
        if (base.isNull())
            return std::nullopt;
        const auto key = actor.getCellRef().getFormKey();
        const auto* values = mOblivionCombat->findActorValues(key);
        const auto* life = mOblivionCombat->findActorLife(key);
        if (!values || !life)
            return std::nullopt; // Do not create resource authority during a pose read.
        if (values->mOwner != ESM4::ActorValueOwner::NonPlayer || values->mBase != base || life->mBase != base)
            throw std::invalid_argument("native actor draw capture has conflicting ownership");
        const auto* npc = mStore.search<ESM4::Npc>(base);
        const auto* creature = mStore.search<ESM4::Creature>(base);
        if ((npc != nullptr) == (creature != nullptr)
            || (npc && (!npc->mIsTES4 || actor.getType() != ESM::REC_NPC_4))
            || (creature && (!creature->mAttackReach || actor.getType() != ESM::REC_CREA4)))
            throw std::invalid_argument("native actor draw capture has an invalid winning class/base");
        switch (actor.getClass().getCreatureStats(actor).getDrawState())
        {
            case MWMechanics::DrawState::Nothing: return ESM4::ActorDrawState::Nothing;
            case MWMechanics::DrawState::Weapon: return ESM4::ActorDrawState::Weapon;
            case MWMechanics::DrawState::Spell: return ESM4::ActorDrawState::Spell;
        }
        throw std::invalid_argument("native actor draw capture has an invalid view state");
    }

    namespace
    {
        std::optional<ESM4::ActorDrawState> savedActorDrawState(
            const ESMStore& store, const Ptr& actor, const ESM4::RuntimeState& state)
        {
            if (actor.isEmpty())
                return std::nullopt;
            const auto key = actor.getCellRef().getFormKey();
            const auto saved = std::find_if(state.mReferences.begin(),
                state.mReferences.end(), [&](const auto& reference) { return reference.mKey == key; });
            if (saved == state.mReferences.end() || !saved->mActorDrawState)
                return std::nullopt;
            const auto base = nativeActorBase(actor);
            const auto* npc = store.search<ESM4::Npc>(saved->mBase);
            const auto* creature = store.search<ESM4::Creature>(saved->mBase);
            if (base.isNull() || base != saved->mBase || (npc != nullptr) == (creature != nullptr)
                || (npc && (!npc->mIsTES4 || actor.getType() != ESM::REC_NPC_4))
                || (creature && (!creature->mAttackReach || actor.getType() != ESM::REC_CREA4)))
                throw std::invalid_argument("native actor draw restore has an invalid class/base binding");
            return saved->mActorDrawState;
        }
    }

    std::optional<ESM4::ActorDrawState> World::oblivionSavedActorDrawState(const Ptr& actor) const
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !mOblivionRuntimeState)
            return std::nullopt;
        return savedActorDrawState(mStore, actor, *mOblivionRuntimeState);
    }

    bool World::restoreOblivionActorDrawState(const Ptr& actor) const
    {
        const auto saved = oblivionSavedActorDrawState(actor);
        if (!saved)
            return false;
        MWMechanics::DrawState draw;
        switch (*saved)
        {
            case ESM4::ActorDrawState::Nothing: draw = MWMechanics::DrawState::Nothing; break;
            case ESM4::ActorDrawState::Weapon: draw = MWMechanics::DrawState::Weapon; break;
            case ESM4::ActorDrawState::Spell: draw = MWMechanics::DrawState::Spell; break;
            default: throw std::invalid_argument("native actor draw restore has an invalid state");
        }
        // Native class constructors call this only after publishing their
        // custom-data cache, so this access cannot recurse into construction.
        actor.getClass().getCreatureStats(actor).setDrawState(draw);
        return true;
    }

    std::unique_ptr<InventoryStore> World::prepareOblivionSavedActorInventory(const Ptr& actor) const
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || actor.isEmpty())
            return nullptr;
        const auto base = nativeActorBase(actor);
        if (base.isNull())
            return nullptr;
        const auto key = actor.getCellRef().getFormKey();
        const ESM4::RuntimeState* snapshot = mOblivionRuntimeState.get();
        if (mPendingOblivionRuntimeState)
            for (const auto& reference : mPendingOblivionRuntimeState->mReferences)
                if (reference.mKey == key && reference.mCustomState.contains("native.levelled_actor.level"))
                {
                    snapshot = mPendingOblivionRuntimeState.get();
                    break;
                }
        if (!snapshot) return nullptr;
        const auto saved = std::find_if(snapshot->mReferences.begin(),
            snapshot->mReferences.end(), [&](const auto& reference) { return reference.mKey == key; });
        if (saved == snapshot->mReferences.end()
            || saved->mCustomState.contains("native.levelled_actor.inventory_pending")
            || saved->mCustomState.contains("native.spawn.inventory_pending"))
            return nullptr;
        const auto* npc = mStore.search<ESM4::Npc>(saved->mBase);
        const auto* creature = mStore.search<ESM4::Creature>(saved->mBase);
        if (base != saved->mBase || (npc != nullptr) == (creature != nullptr)
            || (npc && (!npc->mIsTES4 || actor.getType() != ESM::REC_NPC_4))
            || (creature && (!creature->mAttackReach || actor.getType() != ESM::REC_CREA4)))
            throw std::invalid_argument("native actor inventory restore has an invalid class/base binding");
        // A non-null empty store is an authoritative saved empty inventory.
        // Validate and stage before the caller publishes its new class cache.
        // This reads existing save data without creating resource/life authority
        // or invoking live add/equip observers during lazy reconstruction.
        const ESM::FormKeyResolver resolver(mContentFiles);
        auto inventory = saved->mInventory;
        if (snapshot->mVersion < 4)
            migrateLegacyActorEquipment(inventory, mStore, resolver);
        return OblivionProfileServices::stageActorInventory(
            OblivionProfileServices::prepareActorInventory(mStore, resolver, inventory));
    }

    std::optional<ESM4::RuntimeInventoryItem> OblivionInventory::captureStack(const ESMStore& store,
        const ESM::FormKeyResolver& resolver, const Ptr& itemPtr, InventoryStore* equipment)
    {
        if (itemPtr.isEmpty())
            return std::nullopt;
        const ESM::RefId nativeId
            = OblivionProfileServices::nativeItemId(store, itemPtr.getCellRef().getRefId());
        const ESM::FormId* formId = nativeId.getIf<ESM::FormId>();
        const auto generatedKey = OblivionInventory::sharedKey(nativeId);
        if ((!formId && !generatedKey) || itemPtr.getCellRef().getCount() <= 0)
            return std::nullopt;
        ESM4::RuntimeInventoryItem item;
        item.mBase = generatedKey ? *generatedKey : resolver.toFormKey(*formId);
        item.mCount = itemPtr.getCellRef().getCount();
        item.mNegativeCount = itemPtr.getCellRef().getCount(false) < 0;
        if (const auto definition = OblivionProfileServices::itemDefinition(store, nativeId))
        {
            item.mCondition = definition->mMaxCondition < 0 ? -1
                : itemPtr.getCellRef().getItemCondition(static_cast<float>(definition->mMaxCondition));
            item.mCharge = definition->mMaxCharge < 0.f ? -1.f
                : itemPtr.getCellRef().getEnchantmentCharge() < 0.f ? definition->mMaxCharge
                                                                   : itemPtr.getCellRef().getEnchantmentCharge();
            try
            {
                item.mRemainingUsageTime = definition->mMaxUsageTime < 0.f ? -1.f
                    : itemPtr.getClass().getRemainingUsageTime(itemPtr);
            }
            catch (const std::exception& error)
            {
                throw std::runtime_error("remaining usage time for item " + item.mBase.serialize()
                    + ": " + std::string(error.what()));
            }
            if (equipment && equipment->isEquipped(itemPtr))
                item.mEquippedSlots = getNativeEquippedSlots(*equipment, itemPtr, *definition);
        }
        if (generatedKey)
        {
            const auto& itemClass = itemPtr.getClass();
            ContainerStore::getType(itemPtr);
            item.mCondition = itemClass.hasItemHealth(itemPtr)
                ? itemPtr.getCellRef().getItemCondition(static_cast<float>(itemClass.getItemMaxHealth(itemPtr)))
                : -1.f;
            item.mCharge = itemPtr.getCellRef().getEnchantmentCharge();
            item.mRemainingUsageTime = itemClass.getRemainingUsageTime(itemPtr);
            if (equipment && equipment->isEquipped(itemPtr))
                for (int slot = 0; slot != InventoryStore::Slots; ++slot)
                {
                    const auto equipped = equipment->getSlot(slot);
                    if (equipped != equipment->end() && *equipped == itemPtr)
                    {
                        item.mEquippedSlots = OblivionInventory::slotMask(
                            slot, itemPtr.getType() == ESM::REC_LIGH);
                        break;
                    }
                }
        }
        const ESM::RefId itemOwner = itemPtr.getCellRef().getOwner();
        if (const ESM::FormId* ownerId = itemOwner.getIf<ESM::FormId>())
            item.mOwner = resolver.toFormKey(*ownerId);
        item.mExtraScale = itemPtr.getCellRef().getNativeItemScale();
        item.mBoundSource = itemPtr.getCellRef().getNativeBoundSource();
        item.mScriptOwner = itemPtr.getCellRef().getNativeScriptOwner();
        item.mWeaponPoison = itemPtr.getCellRef().getNativeWeaponPoison();
        item.mOwnershipRank = itemPtr.getCellRef().getNativeOwnershipRank();
        item.mOwnershipGlobal = OblivionProfileServices::captureOwnershipGlobal(
            store, resolver, itemPtr.getCellRef());
        return item;
    }

    std::vector<ESM4::RuntimeInventoryItem> World::captureOblivionInventory(const Ptr& owner) const
    {
        std::vector<ESM4::RuntimeInventoryItem> result;
        const ESM::FormKey ownerKey = owner.isEmpty() ? ESM::FormKey{} : owner.getCellRef().getFormKey();
        try
        {
            if (owner.isEmpty())
                return result;
            if (mGameProfile != ESM::GameProfile::Oblivion)
                return result;
            const bool player = mPlayer && owner == mPlayer->getPlayer();
            const unsigned ownerType = owner.getClass().getType();
            const bool container = ownerType == ESM::REC_CONT4;
            if (container ? !owner.getRefData().getCustomData()
                          : (!player && ownerType != ESM::REC_NPC_4 && ownerType != ESM::REC_CREA4))
                return result;
            // Hotkeys have no shared-store field. Join the existing Player
            // assignment once per base, just as full world capture does.
            std::map<ESM::FormKey, std::int8_t> previousHotkeys;
            if (player && mOblivionRuntimeState)
                for (const auto& item : mOblivionRuntimeState->mPlayer.mInventory)
                    if (item.mHotkey >= 0)
                        previousHotkeys.emplace(item.mBase, item.mHotkey);
            const ESM::FormKeyResolver inventoryResolver(mContentFiles);
            ContainerStore& inventory = owner.getClass().getContainerStore(owner);
            auto* equipment = container ? nullptr : &owner.getClass().getInventoryStore(owner);
            for (ContainerStoreIterator iterator = inventory.begin(); iterator != inventory.end(); ++iterator)
            {
                const Ptr itemPtr = *iterator;
                auto stack = OblivionInventory::captureStack(mStore, inventoryResolver, itemPtr, equipment);
                if (!stack)
                    continue;
                auto& item = *stack;
                if (const auto previous = previousHotkeys.find(item.mBase); previous != previousHotkeys.end())
                {
                    item.mHotkey = previous->second;
                    previousHotkeys.erase(previous);
                }
                if (!ESM4::addInventoryItem(result, std::move(item)))
                    throw std::runtime_error("Invalid native inventory metadata during capture");
            }
            return result;
        }
        catch (const std::exception& error)
        {
            throw std::runtime_error("TES4 runtime-state inventory " + ownerKey.serialize()
                + " capture failed: " + std::string(error.what()));
        }
    }

    namespace
    {
        struct NativePhysicalBindings
        {
            std::vector<std::string> mModels;
            std::vector<MWPhysics::NativeRagdollSnapshotBinding> mBindings;
            NativePhysicalBindings() = default;
            NativePhysicalBindings(const NativePhysicalBindings&) = delete;
            NativePhysicalBindings& operator=(const NativePhysicalBindings&) = delete;
            NativePhysicalBindings(NativePhysicalBindings&&) noexcept = default;
            NativePhysicalBindings& operator=(NativePhysicalBindings&&) noexcept = default;
        };

        NativePhysicalBindings resolveNativePhysicalBindings(MWPhysics::PhysicsSystem& physics,
            const MWMechanics::OblivionCombatService& service, const ESM4::RuntimeState& state,
            const Ptr& player, const VFS::Manager* vfs)
        {
            const auto owners = physics.actorRagdollOwners();
            NativePhysicalBindings result;
            auto& models = result.mModels;
            auto& bindings = result.mBindings;
            models.reserve(owners.size());
            bindings.reserve(owners.size());
            for (const auto& actor : owners)
            {
                const auto key = actor == player ? ESM::FormKey::dynamic("player", 1)
                                                 : actor.getCellRef().getFormKey();
                const auto cached = state.mNativeActorRagdolls.find(key);
                const auto* values = service.findActorValues(key);
                const auto* life = service.findActorLife(key);
                const auto base = actor == player && values ? values->mBase : nativeActorBase(actor);
                if (cached == state.mNativeActorRagdolls.end() || !values || !life || base.isNull()
                    || values->mBase != base || life->mBase != base || cached->second.mBase != base)
                    throw std::runtime_error("native physical state has an unbound actor/base/lifecycle owner");
                // Resolve the current class model, rather than laundering a stale
                // cached model label through a physical adapter.
                auto model = actor.getClass().getCorrectedModel(actor);
                if (actor == player && actor.getType() == ESM::REC_NPC_
                    && !actor.get<ESM::NPC>()->mBase->mModel.empty())
                    model = Misc::ResourceHelpers::correctActorModelPath(
                        Misc::ResourceHelpers::correctMeshPath(actor.get<ESM::NPC>()->mBase->mModel.getNormalized()),
                        vfs);
                if (model.empty() || model.value() != cached->second.mModel)
                    throw std::runtime_error("native physical state model does not match the current actor");
                models.emplace_back(model.value());
                bindings.push_back({actor, key, base, models.back()});
            }
            return result;
        }
    }

    void World::beginOblivionActorPhysicalPose(MWRender::Animation& animation, const Ptr& actor,
        const Nif::NiTransform& placement, std::span<const std::uint32_t> resolvedPackedFilters,
        int collisionGroup, int collisionMask, const NifBullet::RagdollInternalCollisionFilter* internalFilter)
    {
        const auto& configuration = getOblivionPhysicalBlendConfiguration();
        if (!mPhysics || !mOblivionCombat || actor.isEmpty() || animation.getPtr() != actor)
            throw std::invalid_argument("native physical admission requires its live actor and renderer");
        const bool player = actor == getPlayerPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto* values = mOblivionCombat->findActorValues(key);
        const auto* life = mOblivionCombat->findActorLife(key);
        const auto base = player && values ? values->mBase : nativeActorBase(actor);
        if (!values || !life || base.isNull() || values->mBase != base || life->mBase != base)
            throw std::invalid_argument("native physical admission requires matching actor/base/lifecycle authority");
        auto model = actor.getClass().getCorrectedModel(actor);
        if (player && actor.getType() == ESM::REC_NPC_ && !actor.get<ESM::NPC>()->mBase->mModel.empty())
            model = Misc::ResourceHelpers::correctActorModelPath(
                Misc::ResourceHelpers::correctMeshPath(actor.get<ESM::NPC>()->mBase->mModel.getNormalized()),
                mResourceSystem->getVFS());
        const auto source = animation.captureNativePhysicalSource(model);
        if (!source || !animation.isCurrentNativePhysicalSource(*source))
            throw std::invalid_argument("native physical admission requires the actual rendered actor NIF");
        const auto previous = mOblivionCombat->actorRagdoll(key);
        auto resources = PreparedNativeActorPhysicalPose::prepare(*mPhysics, animation, actor,
            *source->definition(), placement, resolvedPackedFilters, configuration.mPostLink,
            collisionGroup, collisionMask, internalFilter);
        if (previous)
            resources->restoreSnapshot(*previous, base, model.value());
        const auto current = resources->captureSnapshot(base, model.value());
        auto cache = mOblivionCombat->prepareActorRagdollUpdate(key, previous, current);
        if (!animation.isCurrentNativePhysicalSource(*source) || !cache || !cache->isValid()
            || !resources->isValid())
            throw std::runtime_error("native physical admission lost its renderer or authority binding");
        if (!resources->commit())
            throw std::invalid_argument("native physical actor changed before admission");
        // All restoration, DTO allocation and ownership checks finished before
        // publication. Neither resource commit invokes an external callback;
        // this validated cache commit only swaps storage or inserts its map node.
        if (!cache->commit())
        {
            endNativeActorPhysicalPose(*mPhysics, animation, actor);
            throw std::logic_error("native physical cache changed during resource publication");
        }
    }

    std::vector<NifBullet::RagdollNativeGetUpNodeResult> World::setupOblivionActorGetUp(
        MWRender::Animation& animation, const Ptr& actor, float startKey)
    {
        const auto& configuration = getOblivionPhysicalBlendConfiguration();
        if (!mPhysics || !mOblivionCombat || actor.isEmpty() || animation.getPtr() != actor
            || animation.getPtr().mCell != actor.mCell || !animation.hasPhysicalPose())
            throw std::invalid_argument("native GetUp requires its live physical actor and renderer");
        const bool player = actor == getPlayerPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        auto* combat = mOblivionCombat.get();
        const auto* values = combat->findActorValues(key);
        const auto* life = combat->findActorLife(key);
        const auto base = player && values ? values->mBase : nativeActorBase(actor);
        const auto previous = combat->actorRagdoll(key);
        if (!values || !life || base.isNull() || values->mBase != base || life->mBase != base || !previous
            || previous->mBase != base)
            throw std::invalid_argument("native GetUp requires matching physical and actor/base authority");
        auto model = actor.getClass().getCorrectedModel(actor);
        if (player && actor.getType() == ESM::REC_NPC_ && !actor.get<ESM::NPC>()->mBase->mModel.empty())
            model = Misc::ResourceHelpers::correctActorModelPath(
                Misc::ResourceHelpers::correctMeshPath(actor.get<ESM::NPC>()->mBase->mModel.getNormalized()),
                mResourceSystem->getVFS());
        if (previous->mModel != model.value())
            throw std::invalid_argument("native GetUp cached model differs from the current actor");
        const auto source = animation.captureNativePhysicalSource(model);
        if (!source) throw std::invalid_argument("native GetUp cannot bind the rendered actor NIF");
        const auto plan = animation.captureNativeGetUpPlan(*source);
        return mPhysics->setupActorRagdollGetUpSnapshot(actor, base, model.value(), plan,
            configuration.mDurations, configuration.mPostLink, startKey,
            [&](const ESM4::RuntimeActorRagdoll& next) {
                if (mOblivionCombat.get() != combat || !animation.isCurrentNativePhysicalSource(*source)
                    || next.mAssetHash != previous->mAssetHash)
                    throw std::invalid_argument("native GetUp lost its renderer or cached asset binding");
                auto cache = combat->prepareActorRagdollUpdate(key, previous, next);
                if (!cache || !cache->isValid() || !cache->commit())
                    throw std::invalid_argument("native GetUp cache changed before physical publication");
                // This nonthrowing cache swap is the last caller operation.
                // Physical setup has staged all validation and allocation.
            });
    }

    void World::endOblivionActorPhysicalPose(MWRender::Animation& animation, const Ptr& actor)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !mPhysics || !mOblivionCombat
            || actor.isEmpty() || animation.getPtr() != actor)
            throw std::invalid_argument("native physical release requires its live actor and renderer");
        const auto key = actor == getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
                                               : actor.getCellRef().getFormKey();
        const auto previous = mOblivionCombat->actorRagdoll(key);
        if (!previous && !animation.hasPhysicalPose() && !mPhysics->hasActorRagdoll(actor))
            return;
        if (!previous || !animation.hasPhysicalPose() || !mPhysics->hasActorRagdoll(actor))
            throw std::invalid_argument("native physical release has incomplete ownership");
        endNativeActorPhysicalPose(*mPhysics, animation, actor);
        if (!mOblivionCombat->syncActorRagdoll(key, previous, std::nullopt))
            throw std::runtime_error("native physical authority changed during release");
    }

    void World::captureOblivionPhysicalState(ESM4::RuntimeState& state, const Ptr& player) const
    {
        captureOblivionLooseWeaponState(state);
        captureOblivionAnimatedReferenceState(state);
        if (!mPhysics)
        {
            // A retained save may be inspected without starting a scene/physics
            // subsystem. Its global clock still belongs to the saved authority.
            if (mOblivionRuntimeState)
            {
                state.mNativePhysicalBlendTimeCache = mOblivionRuntimeState->mNativePhysicalBlendTimeCache;
                state.mNativeMovement = mOblivionRuntimeState->mNativeMovement;
            }
            return;
        }
        if (!mOblivionCombat)
            throw std::logic_error("native physical save requires combat authority");
        auto& movement = state.mNativeMovement.emplace();
        movement.mDiscardMovements = mDiscardMovements;
        const auto* mechanics = dynamic_cast<const MWMechanics::MechanicsManager*>(
            MWBase::Environment::get().getMechanicsManagerOrNull());
        for (auto snapshot : mPhysics->captureActorMovements())
        {
            const auto key = snapshot.mActor == player ? ESM::FormKey::dynamic("player", 1)
                                                       : snapshot.mActor.getCellRef().getFormKey();
            const auto* values = mOblivionCombat->findActorValues(key);
            const auto base = snapshot.mActor == player && values ? values->mBase : nativeActorBase(snapshot.mActor);
            if (!values || base.isNull() || values->mBase != base)
                throw std::runtime_error("native movement capture has an unbound actor/base owner");
            snapshot.mState.mBase = base;
            if (mechanics)
                snapshot.mState.mPositionAdjusted = mechanics->getActors().positionAdjusted(snapshot.mActor);
            if (!snapshot.mStandingOn.isEmpty())
            {
                snapshot.mState.mStandingOn = snapshot.mStandingOn == player ? ESM::FormKey::dynamic("player", 1)
                    : snapshot.mStandingOn.getCellRef().getFormKey();
                if (snapshot.mState.mStandingOn.isNull())
                    throw std::runtime_error("native movement capture has an unidentified standing reference: base="
                        + snapshot.mStandingOn.getCellRef().getRefId().toDebugString()
                        + " type=" + std::to_string(snapshot.mStandingOn.getType()));
            }
            if (!movement.mActors.emplace(key, std::move(snapshot.mState)).second)
                throw std::runtime_error("native movement capture has duplicate actor ownership");
        }
        const auto bound = resolveNativePhysicalBindings(
            *mPhysics, *mOblivionCombat, state, player, mResourceSystem->getVFS());
        const auto physical = mPhysics->captureActorRagdollSnapshots(bound.mBindings);
        // Validate every captured asset/body binding before replacing any local
        // cached projection. Unloaded/nonphysical actors remain in the map.
        for (const auto& [key, pose] : physical.mActors)
        {
            const auto& cached = state.mNativeActorRagdolls.at(key);
            if (pose.mAssetHash != cached.mAssetHash || pose.mBodies.size() != cached.mBodies.size())
                throw std::runtime_error("native physical save asset does not match the bound authority");
            for (std::size_t i = 0; i < pose.mBodies.size(); ++i)
                if (pose.mBodies[i].mRecord != cached.mBodies[i].mRecord
                    || pose.mBodies[i].mNodeRecord != cached.mBodies[i].mNodeRecord)
                    throw std::runtime_error("native physical save body does not match the bound authority");
        }
        for (const auto& [key, pose] : physical.mActors)
            state.mNativeActorRagdolls.at(key) = pose;
        state.mNativePhysicalBlendTimeCache = physical.mTimeCache;
    }

    void World::retainOblivionPhysicalState()
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !mPhysics)
            return;
        const auto owners = mPhysics->actorRagdollOwners();
        if (owners.empty() && mPhysics->looseObjectOwners().empty() && mPhysics->animatedReferenceOwners().empty())
            return;
        if (!mOblivionCombat)
            throw std::logic_error("native physical retention requires combat authority");
        ESM4::RuntimeState state;
        mOblivionCombat->capture(state);
        const auto previous = state.mNativeActorRagdolls;
        const auto player = getPlayerPtr();
        // Capture validates every current asset/body binding before replacing
        // local projections. No authority or scene ownership changes on failure.
        normalizeOblivionEnableParents(state);
        captureOblivionPhysicalState(state, player);
        auto looseWeapons = std::make_shared<const NativeLooseWeaponStates>(std::move(state.mNativeLooseWeapons));
        auto animatedReferences = std::make_shared<const NativeAnimatedReferenceStates>(std::move(state.mNativeAnimatedReferences));
        MWMechanics::OblivionCombatService::PhysicalPoseUpdates updates;
        for (const auto& owner : owners)
        {
            const auto key = owner == player ? ESM::FormKey::dynamic("player", 1)
                                             : owner.getCellRef().getFormKey();
            updates.emplace(key, std::make_pair(
                std::optional(previous.at(key)), std::optional(state.mNativeActorRagdolls.at(key))));
        }
        // Publish every loaded projection, including numerically equal signed
        // zero lanes, before releasing any bodies. Other retained actors survive.
        if (!mOblivionCombat->syncActorRagdolls(updates))
            throw std::runtime_error("native physical authority changed during scene retention");
        mOblivionLooseWeaponStates = std::move(looseWeapons);
        mOblivionAnimatedReferenceStates = std::move(animatedReferences);
    }

    ESM4::RuntimeReferenceState World::captureOblivionLiveReference(const ConstPtr& ptr,
        const ESM::FormKeyResolver& resolver, const ESM4::RuntimeReferenceState* previous) const
    {
        if (ptr.isEmpty() || !ptr.isInCell())
            throw std::invalid_argument("Native TES4 reference capture requires a placed object");
        const ESM::FormKey key = ptr.getCellRef().getFormKey();
        const Ptr mutablePtr(const_cast<LiveCellRefBase*>(ptr.mRef),
            const_cast<CellStore*>(ptr.mCell));
        const ESM::RefId baseRefId = ptr.getCellRef().getRefId();
        const ESM::FormId* baseId = baseRefId.getIf<ESM::FormId>();
        const ESM::FormId* cellId = ptr.getCell()->getCell()->getId().getIf<ESM::FormId>();
        if (baseId == nullptr || cellId == nullptr)
            throw std::runtime_error("Native TES4 reference has no FormId base or cell identity");

        ESM4::RuntimeReferenceState reference;
        reference.mKey = key;
        reference.mBase = resolver.toFormKey(*baseId);
        reference.mCell = resolver.toFormKey(*cellId);
        reference.mEnabled = ptr.getRefData().isEnabled();
        reference.mDeleted = ptr.mRef->isDeleted();
        reference.mPosition = ptr.getRefData().getPosition();
        const ESM::RefId ownerId = ptr.getCellRef().getOwner();
        if (const ESM::FormId* owner = ownerId.getIf<ESM::FormId>())
            reference.mOwner = resolver.toFormKey(*owner);
        reference.mDropRelations = ptr.getCellRef().getNativeDropRelations();
        reference.mOwnershipRank = ptr.getCellRef().getNativeOwnershipRank();
        reference.mOwnershipGlobal = OblivionProfileServices::captureOwnershipGlobal(
            mStore, resolver, ptr.getCellRef());
        const unsigned type = ptr.getClass().getType();
        const bool actorReference = type == ESM::REC_NPC_4 || type == ESM::REC_CREA4;
        if (!actorReference)
        {
            reference.mWeaponPoison = ptr.getCellRef().getNativeWeaponPoison();
            reference.mItemCondition = ptr.getCellRef().getNativeItemCondition();
            const float charge = ptr.getCellRef().getEnchantmentCharge();
            if (charge >= 0.f) reference.mItemCharge = charge;
            try
            {
                reference.mLockLevel = ptr.getCellRef().getLockLevel();
            }
            catch (const std::logic_error&)
            {
                reference.mLockLevel = 0;
            }
        }

        // ONAM supplies an initial final pose, not an activation or unlock.
        // Persist it through the same owner as subsequent script animations.
        const auto seedDoorPose = [&] {
            if (type != ESM::REC_DOOR4
                || reference.mCustomState.contains("obscript.animation_group")) return;
            const auto& poses = ptr.getRefData().getAnimationState().mScriptedAnims;
            if (poses.empty()) return;
            const auto& pose = poses.front();
            reference.mCustomState["obscript.animation_group"] = pose.mGroup;
            reference.mCustomState["obscript.animation_mode"] = std::int64_t(1);
            reference.mCustomState["obscript.animation_playing"] = false;
            reference.mCustomState["obscript.animation_scripted"] = true;
            reference.mCustomState["obscript.animation_progress"] = double(pose.mTime);
            reference.mCustomState["obscript.animation_loop_count"] = std::int64_t(pose.mLoopCount);
            reference.mCustomState["obscript.animation_absolute"] = pose.mAbsolute;
        };
        seedDoorPose();
        if (previous)
        {
            reference.mInventory = previous->mInventory;
            reference.mCustomState = previous->mCustomState;
            seedDoorPose();
            reference.mActorDrawState = previous->mActorDrawState;
            if (mOblivionRuntimeState->mVersion < 4
                && (ptr.getClass().getType() == ESM::REC_NPC_4
                    || ptr.getClass().getType() == ESM::REC_CREA4))
                migrateLegacyActorEquipment(reference.mInventory, mStore, resolver);

            // Scripted non-looping animations retain their final
            // visual pose after playback, but the renderer's live
            // controller is rebuilt when a TES4 save is loaded.
            // Mirror its persisted queue position into the native
            // FormKey-keyed state so that embedded-NIF animations
            // restore through the ordinary object path as well.
            const auto group = reference.mCustomState.find("obscript.animation_group");
            const auto scripted = reference.mCustomState.find("obscript.animation_scripted");
            bool isScripted = true;
            if (scripted != reference.mCustomState.end())
            {
                const auto* value = std::get_if<bool>(&scripted->second);
                if (value == nullptr)
                    throw std::runtime_error("TES4 runtime-state animation scripted flag has the wrong type: "
                        + reference.mKey.serialize());
                isScripted = *value;
            }
            if (group != reference.mCustomState.end() && isScripted)
            {
                if (const auto* name = std::get_if<std::string>(&group->second))
                {
                    const ESM::AnimationState& animationState
                        = ptr.getRefData().getAnimationState();
                    const auto animation = std::find_if(animationState.mScriptedAnims.begin(),
                        animationState.mScriptedAnims.end(), [&](const auto& value) {
                            return Misc::StringUtils::ciEqual(value.mGroup, *name);
                        });
                    if (animation != animationState.mScriptedAnims.end())
                    {
                        reference.mCustomState["obscript.animation_progress"]
                            = static_cast<double>(animation->mTime);
                        reference.mCustomState["obscript.animation_loop_count"]
                            = static_cast<std::int64_t>(std::min<std::uint64_t>(animation->mLoopCount,
                                std::numeric_limits<std::int64_t>::max()));
                        reference.mCustomState["obscript.animation_absolute"] = animation->mAbsolute;
                    }
                    else if (const auto playing
                        = reference.mCustomState.find("obscript.animation_playing");
                        playing != reference.mCustomState.end()
                        && std::get_if<bool>(&playing->second) != nullptr
                        && *std::get_if<bool>(&playing->second))
                    {
                        // A completed scripted non-looping group
                        // stays posed at its stop key even though
                        // there is no longer a live playback clock.
                        reference.mCustomState["obscript.animation_progress"] = 1.0;
                        reference.mCustomState["obscript.animation_playing"] = false;
                    }
                }
            }
        }
        else
        {
            switch (type)
            {
                case ESM::REC_CONT4:
                    reference.mInventory = OblivionProfileServices::authoredInventory(
                        mStore, resolver, ptr.get<ESM4::Container>()->mBase->mInventory, false);
                    break;
                case ESM::REC_CREA4:
                    reference.mInventory = OblivionProfileServices::authoredInventory(
                        mStore, resolver, ptr.get<ESM4::Creature>()->mBase->mInventory, true);
                    break;
                case ESM::REC_NPC_4:
                    reference.mInventory = OblivionProfileServices::authoredInventory(
                        mStore, resolver, ptr.get<ESM4::Npc>()->mBase->mInventory, true);
                    break;
                default:
                    break;
            }
        }
        if (actorReference)
        {
            reference.mInventory = captureOblivionInventory(mutablePtr);
            reference.mActorDrawState = captureOblivionActorDrawState(mutablePtr);
        }
        else if (ptr.getType() == ESM::REC_CONT4 && ptr.getRefData().getCustomData())
            reference.mInventory = captureOblivionInventory(mutablePtr);
        reference.mCustomState["count"]
            = static_cast<std::int64_t>(ptr.getCellRef().getCount(false));
        reference.mCustomState["scale"] = static_cast<double>(ptr.getCellRef().getScale());
        reference.mCustomState["record_type"]
            = static_cast<std::int64_t>(ptr.getClass().getType());
        if (type == ESM::REC_DOOR4 && !ptr.getCellRef().getTeleport())
        {
            const auto motion = ptr.getClass().getDoorState(ptr);
            // An explicit idle distinguishes a changed default from a pending transition.
            if (motion != DoorState::Idle || reference.mCustomState.contains("obscript.door_default_open"))
                reference.mCustomState[doorMotionKey] = static_cast<std::int64_t>(motion);
            else
                reference.mCustomState.erase(doorMotionKey);
        }
        if (type == ESM::REC_LIGH4)
        {
            reference.mCustomState.erase(std::string(lightUsageKey));
            const auto& light = ptr.get<ESM4::Light>()->mBase->mData;
            const float remaining = ptr.getClass().getRemainingUsageTime(ptr);
            if (remaining >= 0 && remaining != float(light.time))
            {
                reference.mCustomState[std::string(lightUsageKey)] = double(remaining);
                savedNativeLightUsageTime(mStore, reference);
            }
        }
        const auto pendingDoorLock = reference.mCustomState.find("native.package.lock_projection_pending");
        if (type == ESM::REC_DOOR4 && previous && pendingDoorLock != reference.mCustomState.end()
            && std::get<bool>(pendingDoorLock->second))
        {
            // Save capture can visit a CellStore before its door is registered and receives the pending lock.
            reference.mLockLevel = previous->mLockLevel;
        }
        else if (!actorReference)
        {
            try
            {
                reference.mCustomState["locked"] = ptr.getCellRef().isLocked();
            }
            catch (const std::logic_error&)
            {
                // Some projected references do not have lock state.
            }
        }
        return reference;
    }

    ESM4::RuntimeState World::captureOblivionRuntimeState() const
    {
        ESM4::RuntimeState state;
        if (mOblivionRuntimeState)
        {
            state.mPlayerScriptedAbilities = mOblivionRuntimeState->mPlayerScriptedAbilities;
            state.mPlayerSpellOverrides = mOblivionRuntimeState->mPlayerSpellOverrides;
            state.mQuestBookFlags = mOblivionRuntimeState->mQuestBookFlags;
            state.mCellPublicFlags = mOblivionRuntimeState->mCellPublicFlags;
            state.mCellOwners = mOblivionRuntimeState->mCellOwners;
            state.mPendingInteriorResets = mOblivionRuntimeState->mPendingInteriorResets;
            state.mIgnoreFriendlyHits = mOblivionRuntimeState->mIgnoreFriendlyHits;
            state.mPlayer.mAwardedSkillBooks = mOblivionRuntimeState->mPlayer.mAwardedSkillBooks;
            state.mDispositionModifiers = mOblivionRuntimeState->mDispositionModifiers;
            state.mFactionReactions = mOblivionRuntimeState->mFactionReactions;
            state.mPlayerFactionFlags = mOblivionRuntimeState->mPlayerFactionFlags;
            state.mNativePlayerFurniture = mOblivionRuntimeState->mNativePlayerFurniture;
            state.mNativeBoundAbilities = mOblivionRuntimeState->mNativeBoundAbilities;
            state.mNativeTrapContacts = mOblivionRuntimeState->mNativeTrapContacts;
            state.mNativeMagicProjectiles = mOblivionRuntimeState->mNativeMagicProjectiles;
            state.mNextMagicProjectile = mOblivionRuntimeState->mNextMagicProjectile;
            state.mNativeArrowProjectiles = mOblivionRuntimeState->mNativeArrowProjectiles;
            state.mNextArrowProjectile = mOblivionRuntimeState->mNextArrowProjectile;
            state.mFriendHitCounters = mOblivionRuntimeState->mFriendHitCounters;
            state.mCombatControllers = mOblivionRuntimeState->mCombatControllers;
        }
        state.mNextDynamicSerial = mNextOblivionDynamicSerial;
        for (const auto& [plugin, fingerprint] : mOblivionContentIdentities)
            state.mContent.push_back({ plugin, fingerprint });

        const ESM::EpochTimeStamp epoch = mTimeManager->getEpochTimeStamp();
        state.mClock = { epoch.mYear, epoch.mMonth, epoch.mDay, epoch.mGameHour,
            mTimeManager->getGameTimeScale() };

        const ESM::FormKeyResolver resolver(mContentFiles);
        state.mPlayer.mReference = ESM::FormKey::dynamic("player", 1);
        // Class stat access still uses the historical mutable Ptr API even for read-only save serialization.
        const MWWorld::Ptr player = const_cast<World*>(this)->getPlayerPtr();
        if (player.isEmpty())
            throw std::runtime_error("TES4 runtime-state capture has no player reference");
        state.mPlayer.mPosition = player.getRefData().getPosition();
        if (player.isInCell())
        {
            const MWWorld::Cell* cell = player.getCell()->getCell();
            if (cell->isExterior() && cell->isEsm4())
            {
                const ESM::ExteriorCellLocation location = ESM::positionToExteriorCellLocation(
                    player.getRefData().getPosition().pos[0], player.getRefData().getPosition().pos[1],
                    cell->getWorldSpace());
                if (const ESM4::Cell* nativeCell = mStore.get<ESM4::Cell>().searchExterior(location))
                    state.mPlayer.mCell = nativeCell->mFormKey;
            }
            if (state.mPlayer.mCell.isNull())
            {
                const ESM::RefId cellId = cell->getId();
                if (const ESM::FormId* formId = cellId.getIf<ESM::FormId>())
                    state.mPlayer.mCell = resolver.toFormKey(*formId);
                else if (cell->isEsm4())
                    // ESM4 exterior cells can be represented by a synthesized
                    // world-model RefId while their native identity remains on
                    // the variant. Runtime state must retain that stable key.
                    state.mPlayer.mCell = cell->getEsm4().mFormKey;
            }
        }
        const MWMechanics::CreatureStats& stats = player.getClass().getCreatureStats(player);
        const auto addDynamicStat = [&state](std::string_view name, const MWMechanics::DynamicStat<float>& value) {
            const std::string prefix(name);
            state.mPlayer.mActorValues.emplace(prefix + ".base", value.getBase());
            state.mPlayer.mActorValues.emplace(prefix + ".modifier", value.getModifier());
            state.mPlayer.mActorValues.emplace(prefix + ".current", value.getCurrent());
        };
        addDynamicStat("health", stats.getHealth());
        addDynamicStat("magicka", stats.getMagicka());
        addDynamicStat("fatigue", stats.getFatigue());
        state.mPlayer.mActorValues.emplace("level", stats.getLevel());
        state.mPlayer.mActorValues.emplace("encumbrance", player.getClass().getEncumbrance(player));
        state.mPlayer.mActorValues.emplace("carryweight", player.getClass().getCapacity(player));
        static constexpr std::array attributeNames{ "strength", "intelligence", "willpower", "agility", "speed",
            "endurance", "personality", "luck" };
        for (std::size_t i = 0; i < attributeNames.size(); ++i)
        {
            const MWMechanics::AttributeValue& value = stats.getAttribute(ESM::Attribute::indexToRefId(i));
            state.mPlayer.mActorValues.emplace(std::string(attributeNames[i]) + ".base", value.getBase());
            state.mPlayer.mActorValues.emplace(std::string(attributeNames[i]) + ".modifier", value.getModifier());
        }
        static const std::array skillIds{ ESM::Skill::Armorer, ESM::Skill::Athletics, ESM::Skill::LongBlade,
            ESM::Skill::Block, ESM::Skill::BluntWeapon, ESM::Skill::HandToHand, ESM::Skill::HeavyArmor,
            ESM::Skill::Alchemy, ESM::Skill::Alteration, ESM::Skill::Conjuration, ESM::Skill::Destruction,
            ESM::Skill::Illusion, ESM::Skill::Mysticism, ESM::Skill::Restoration, ESM::Skill::Acrobatics,
            ESM::Skill::LightArmor, ESM::Skill::Marksman, ESM::Skill::Mercantile, ESM::Skill::Security,
            ESM::Skill::Sneak, ESM::Skill::Speechcraft };
        static constexpr std::array skillNames{ "armorer", "athletics", "blade", "block", "blunt", "handtohand",
            "heavyarmor", "alchemy", "alteration", "conjuration", "destruction", "illusion", "mysticism",
            "restoration", "acrobatics", "lightarmor", "marksman", "mercantile", "security", "sneak",
            "speechcraft" };
        const MWMechanics::NpcStats& npcStats = player.getClass().getNpcStats(player);
        state.mPlayer.mActorValues.emplace("breath_time.current", npcStats.getTimeToStartDrowning());
        for (std::size_t i = 0; i < skillIds.size(); ++i)
        {
            const MWMechanics::SkillValue& value = npcStats.getSkill(ESM::RefId(skillIds[i]));
            state.mPlayer.mActorValues.emplace(std::string(skillNames[i]) + ".base", value.getBase());
            state.mPlayer.mActorValues.emplace(std::string(skillNames[i]) + ".modifier", value.getModifier());
        }
        const ESM::NPC* playerBase = player.get<ESM::NPC>()->mBase;
        state.mPlayer.mName = playerBase->mName;
        if (const ESM::FormId* race = playerBase->mRace.getIf<ESM::FormId>())
            state.mPlayer.mRace = resolver.toFormKey(*race);
        if (const ESM::FormId* characterClass = playerBase->mClass.getIf<ESM::FormId>())
            state.mPlayer.mClass = resolver.toFormKey(*characterClass);
        else
            state.mPlayer.mClass = ESM::FormKey::dynamic("player-class", 1);
        const ESM::RefId& birthSign = mPlayer->getBirthSign();
        if (const ESM::FormId* sign = birthSign.getIf<ESM::FormId>())
            state.mPlayer.mBirthSign = resolver.toFormKey(*sign);
        state.mPlayer.mFemale = !playerBase->isMale();
        state.mPlayer.mCharacterGenerationFlags = mPlayer->getOblivionCharacterGenerationFlags();
        state.mPlayer.mCharacterGeneration = mPlayer->getOblivionCharacterGenerationState();

        // Player and native actor transactions serialize the same live
        // metadata; preserve Player-only hotkey assignments in that adapter.
        state.mPlayer.mInventory = captureOblivionInventory(player);

        const auto runtimeGlobalName = [](std::string_view nativeName) -> std::string_view {
            if (Misc::StringUtils::ciEqual(nativeName, "GameDaysPassed"))
                return Globals::sDaysPassed.getValue();
            if (Misc::StringUtils::ciEqual(nativeName, "GameDay"))
                return Globals::sDay.getValue();
            if (Misc::StringUtils::ciEqual(nativeName, "GameMonth"))
                return Globals::sMonth.getValue();
            if (Misc::StringUtils::ciEqual(nativeName, "GameYear"))
                return Globals::sYear.getValue();
            return nativeName;
        };
        for (const ESM4::GlobalVariable& global : mStore.get<ESM4::GlobalVariable>())
        {
            if (global.mEditorId.empty())
                continue;
            const ESM::Variant& value = mGlobalVariables[GlobalVariableName(runtimeGlobalName(global.mEditorId))];
            ESM4::RuntimeValue runtimeValue;
            if (value.getType() == ESM::VT_Float)
                runtimeValue = static_cast<double>(value.getFloat());
            else if (value.getType() == ESM::VT_String)
                runtimeValue = value.getString();
            else
                runtimeValue = static_cast<std::int64_t>(value.getInteger());
            state.mGlobals.emplace(resolver.toFormKey(global.mId), std::move(runtimeValue));
        }

        std::map<ESM::FormKey, const ESM4::RuntimeReferenceState*> previousReferences;
        if (mOblivionRuntimeState)
            for (const ESM4::RuntimeReferenceState& reference : mOblivionRuntimeState->mReferences)
                previousReferences.emplace(reference.mKey, &reference);



        auto& worldModel = const_cast<WorldModel&>(mWorldModel);
        try
        {
        worldModel.forEachLoadedCellStore([&](CellStore& cell) {
            cell.forEachConst(
                [&](const ConstPtr& ptr) {
                    // CellStore visitors may expose a placeholder while a
                    // reference is being removed. It has no stable identity
                    // or MWClass and cannot contribute to a TES4 save.
                    if (ptr.isEmpty())
                        return true;
                    const ESM::FormKey key = ptr.getCellRef().getFormKey();
                    if (key.isNull())
                        return true;
                    try
                    {
                        const auto previous = previousReferences.find(key);
                        state.mReferences.push_back(captureOblivionLiveReference(ptr, resolver,
                            previous != previousReferences.end() ? previous->second : nullptr));
                        return true;
                    }
                    catch (const std::exception& error)
                    {
                        throw std::runtime_error("TES4 runtime-state reference " + key.serialize()
                            + " capture failed: " + std::string(error.what()));
                    }
                },
                true);
        });
        }
        catch (const std::exception& error)
        {
            throw std::runtime_error("TES4 runtime-state reference capture failed: " + std::string(error.what()));
        }
        // Runtime-created forms may not have a projected MWClass yet. Keep their native state alive so later profile
        // slices can instantiate them without losing identity or allocation order in intervening saves.
        if (mOblivionRuntimeState)
        {
            std::set<ESM::FormKey> captured;
            for (const ESM4::RuntimeReferenceState& reference : state.mReferences)
                captured.insert(reference.mKey);
            for (const ESM4::RuntimeReferenceState& reference : mOblivionRuntimeState->mReferences)
                if ((reference.mKey.isDynamic() || reference.mCustomState.contains(mapMarkerRevealKey)
                        || reference.mCustomState.contains("native.fire.spell")
                        || reference.mCustomState.contains("native.charm.spell")
                        || reference.mCustomState.contains("native.package.lock_projection_pending")
                        || reference.mCustomState.contains(OblivionScriptManager::NoRumorsKey)
                        || reference.mCustomState.contains(OblivionScriptManager::ActorAiDisabledKey)
                        || reference.mCustomState.contains("obscript.unconscious")
                        || reference.mCustomState.contains("obscript.force_run")
                        || reference.mCustomState.contains("obscript.force_sneak")
                        || reference.mCustomState.contains("native.levelled_actor.level")
                        || isUnresolvedOblivionLevelledPlacement(mStore, reference))
                    && !captured.contains(reference.mKey))
                    state.mReferences.push_back(reference);
        }
        std::sort(state.mReferences.begin(), state.mReferences.end(), [](const auto& left, const auto& right) {
            return left.mKey < right.mKey;
        });
        if (mOblivionScriptManager)
            mOblivionScriptManager->capture(state);
        if (mOblivionAi)
            mOblivionAi->capture(state);
        if (mOblivionRuntimeState)
            for (const auto& [name, value] : mOblivionRuntimeState->mPlayer.mActorValues)
                state.mPlayer.mActorValues.try_emplace(name, value);
        state.mPlayer.mActorValues.try_emplace(std::string(ESM4::PlayerMurdererKey), 0.0);
        if (mOblivionCombat)
        {
            if (mOblivionCombat->playerReputation())
                state.mPlayer.mActorValues.erase("infamy");
            mOblivionCombat->capture(state);
            discardDisabledNativeCombatTargets(state);
        }
        const auto& playerDrops = player.getCellRef().getNativeDropRelations();
        auto playerReference = std::find_if(state.mReferences.begin(), state.mReferences.end(),
            [&](const auto& reference) { return reference.mKey == state.mPlayer.mReference; });
        if (!playerDrops.empty() || playerReference != state.mReferences.end())
        {
            if (playerReference == state.mReferences.end())
            {
                ESM4::RuntimeReferenceState reference;
                reference.mKey = state.mPlayer.mReference;
                const auto values = std::find_if(state.mNativeActorValues.begin(), state.mNativeActorValues.end(),
                    [&](const auto& entry) { return entry.mActor == state.mPlayer.mReference; });
                if (values == state.mNativeActorValues.end())
                    throw std::invalid_argument("Player dropped list has no native actor authority");
                reference.mBase = values->mBase;
                reference.mEnabled = player.getRefData().isEnabled();
                reference.mCell = state.mPlayer.mCell;
                reference.mPosition = state.mPlayer.mPosition;
                state.mReferences.push_back(std::move(reference));
                playerReference = std::prev(state.mReferences.end());
            }
            playerReference->mDropRelations = playerDrops;
            std::sort(state.mReferences.begin(), state.mReferences.end(), [](const auto& a, const auto& b) {
                return a.mKey < b.mKey;
            });
        }
        captureOblivionPhysicalState(state, player);
        std::map<ESM::FormKey, const ESM4::RuntimeReferenceState*> physicalReferences;
        for (const auto& reference : state.mReferences) physicalReferences.emplace(reference.mKey, &reference);
        std::erase_if(state.mNativeLooseWeapons, [&](const auto& entry) {
            const auto found = physicalReferences.find(entry.first);
            return found == physicalReferences.end() || found->second->mDeleted;
        });
        const auto normalizeNativeInventory = [](std::vector<ESM4::RuntimeInventoryItem>& inventory) {
            for (ESM4::RuntimeInventoryItem& item : inventory)
                if (item.mCount < 0)
                    item.mCount = item.mCount == std::numeric_limits<std::int32_t>::min()
                        ? std::numeric_limits<std::int32_t>::max()
                        : -item.mCount;
            ESM4::normalizeInventory(inventory);
        };
        normalizeNativeInventory(state.mPlayer.mInventory);
        for (ESM4::RuntimeReferenceState& reference : state.mReferences)
            normalizeNativeInventory(reference.mInventory);
        state.validate();
        return state;
    }

    namespace
    {
        void notifyReputationChange(std::string_view name, std::int32_t before, std::int32_t after)
        {
            if (before == after)
                return;
            if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
            {
                const auto delta = static_cast<std::int64_t>(after) - before;
                windows->showHudEvent(delta > 0 ? MWGui::HudEventKind::Gain : MWGui::HudEventKind::Loss,
                    std::string(name) + (delta > 0 ? " +" : " ") + std::to_string(delta) + "  (" + std::to_string(after) + ")");
            }
        }

        ESM4::PlayerReputationState legacyPlayerReputation(const Ptr& player, const ESM4::RuntimeState* state)
        {
            ESM4::PlayerReputationState result;
            result.mFame = player.getClass().getNpcStats(player).getReputation();
            result.mBountyAccumulator.reset(); // Legacy saves did not own this field.
            if (state)
                if (const auto found = state->mPlayer.mActorValues.find("infamy");
                    found != state->mPlayer.mActorValues.end())
                {
                    const double integer = std::trunc(found->second);
                    if (!std::isfinite(integer) || integer < std::numeric_limits<std::int32_t>::min()
                        || integer > std::numeric_limits<std::int32_t>::max())
                        throw std::invalid_argument("legacy Infamy cannot fit native int32 storage");
                    result.mInfamy = static_cast<std::int32_t>(integer);
                }
            return result;
        }
    }

    std::optional<std::int32_t> World::getOblivionPlayerInfamy() const
    {
        if (mOblivionCombat)
            if (const auto reputation = mOblivionCombat->playerReputation())
                return reputation->mInfamy;
        return std::nullopt;
    }

    bool World::modifyOblivionPlayerInfamy(std::int32_t delta)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !mOblivionCombat || !mPlayer || getPlayerPtr().isEmpty()
            || !mOblivionCombat->findActorValues(ESM::FormKey::dynamic("player", 1)))
            return false;
        const auto owned = mOblivionCombat->playerReputation();
        const auto reputation = owned ? *owned : legacyPlayerReputation(getPlayerPtr(), mOblivionRuntimeState.get());
        auto legacy = mOblivionRuntimeState ? mOblivionRuntimeState->mPlayer.mActorValues : decltype(ESM4::RuntimePlayerState::mActorValues){};
        if (const auto found = legacy.find("infamy"); found != legacy.end())
        {
            legacy.try_emplace("legacy.infamy", found->second);
            legacy.erase(found);
        }
        const auto updated = ESM4::modifyPlayerInfamy(reputation, delta);
        mOblivionCombat->publishPlayerReputation(*mPlayer, updated,
            resolveOblivionPlayerDynamicBaseSettings(mStore));
        if (mOblivionRuntimeState)
            mOblivionRuntimeState->mPlayer.mActorValues.swap(legacy);
        notifyReputationChange("Infamy", reputation.mInfamy, updated.mInfamy);
        return true;
    }

    bool World::modifyOblivionPlayerFame(std::int32_t delta)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !mOblivionCombat || !mPlayer || getPlayerPtr().isEmpty()
            || !mOblivionCombat->findActorValues(ESM::FormKey::dynamic("player", 1)))
            return false;
        const auto owned = mOblivionCombat->playerReputation();
        const auto reputation = owned ? *owned : legacyPlayerReputation(getPlayerPtr(), mOblivionRuntimeState.get());
        auto legacy = mOblivionRuntimeState ? mOblivionRuntimeState->mPlayer.mActorValues : decltype(ESM4::RuntimePlayerState::mActorValues){};
        if (const auto found = legacy.find("infamy"); found != legacy.end())
        {
            legacy.try_emplace("legacy.infamy", found->second);
            legacy.erase(found);
        }
        const auto updated = ESM4::modifyPlayerFame(reputation, delta);
        mOblivionCombat->publishPlayerReputation(*mPlayer, updated,
            resolveOblivionPlayerDynamicBaseSettings(mStore));
        if (mOblivionRuntimeState)
            mOblivionRuntimeState->mPlayer.mActorValues.swap(legacy);
        notifyReputationChange("Fame", reputation.mFame, updated.mFame);
        return true;
    }

    bool World::requestOblivionReputation(const Ptr& actor, int amount)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !mOblivionCombat || !mPlayer
            || actor.isEmpty() || !mOblivionCombat->findActorValues(ESM::FormKey::dynamic("player", 1)))
            return false;
        if (actor != getPlayerPtr())
            throw std::invalid_argument("native nonplayer Fame has no writable reference counter");
        const auto owned = mOblivionCombat->playerReputation();
        auto reputation = owned ? *owned : legacyPlayerReputation(actor, mOblivionRuntimeState.get());
        const auto oldFame = reputation.mFame;
        reputation.mFame = amount;
        auto legacy = mOblivionRuntimeState ? mOblivionRuntimeState->mPlayer.mActorValues : decltype(ESM4::RuntimePlayerState::mActorValues){};
        if (const auto found = legacy.find("infamy"); found != legacy.end())
        {
            legacy.try_emplace("legacy.infamy", found->second);
            legacy.erase(found);
        }
        mOblivionCombat->publishPlayerReputation(*mPlayer, reputation,
            resolveOblivionPlayerDynamicBaseSettings(mStore));
        if (mOblivionRuntimeState)
            mOblivionRuntimeState->mPlayer.mActorValues.swap(legacy);
        notifyReputationChange("Fame", oldFame, reputation.mFame);
        return true;
    }

    bool World::setOblivionPlayerCrimeLevel(int amount)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !mOblivionCombat || getPlayerPtr().isEmpty()
            || !mOblivionCombat->findActorValues(ESM::FormKey::dynamic("player", 1)))
            return false;
        mOblivionCombat->setPlayerCrimeLevel(getPlayer(), amount,
            resolveOblivionPlayerDynamicBaseSettings(mStore));
        return true;
    }

    std::optional<bool> World::getOblivionVampire(const ESM::FormKey& actor) const
    {
        const auto key = ESM4::runtimeReferenceKey(actor);
        if (!mOblivionCombat)
            return std::nullopt;
        const auto* values = mOblivionCombat->findActorValues(key);
        if (!values)
            return std::nullopt;
        // Native 4F4830 -> 5E04C0 uses the signed integer AV69 getter even
        // for disabled actors. Its strictly-positive test differs from PARA.
        return values->mOwner == ESM4::ActorValueOwner::Player
            ? mOblivionCombat->getPlayerIntegerValue(69) > 0
            : mOblivionCombat->getNonPlayerIntegerValue(key, 69, mStore) > 0;
    }

    std::optional<double> World::getOblivionScriptActorValue(const ESM::FormKey& actor,
        std::uint8_t value, bool base)
    {
        const auto key = ESM4::runtimeReferenceKey(actor);
        if (!mOblivionCombat || !mOblivionCombat->findActorValues(key))
            return std::nullopt;
        Ptr resident;
        if (key == ESM::FormKey::dynamic("player", 1))
            resident = getPlayerPtr();
        else if (key.isDynamic())
            resident = mWorldModel.getDynamicNativePtr(key);
        else if (const auto id = ESM::FormKeyResolver(mContentFiles).toFormId(key))
            resident = mWorldModel.getPtr(*id);
        bool disabled = false;
        if (!resident.isEmpty())
            disabled = !resident.getRefData().isEnabled();
        else
        {
            const ESM4::RuntimeReferenceState* saved = nullptr;
            if (mOblivionRuntimeState)
            {
                const auto reference = std::find_if(mOblivionRuntimeState->mReferences.begin(),
                    mOblivionRuntimeState->mReferences.end(), [&](const auto& ref) { return ref.mKey == key; });
                if (reference != mOblivionRuntimeState->mReferences.end())
                    saved = &*reference;
            }
            if (saved)
                disabled = !saved->mEnabled;
            else if (const auto* reference = mStore.search<ESM4::ActorCharacter>(key))
                disabled = (reference->mFlags & ESM4::Rec_Disabled) != 0;
            else if (const auto* creatureRef = mStore.search<ESM4::ActorCreature>(key))
                disabled = (creatureRef->mFlags & ESM4::Rec_Disabled) != 0;
        }
        // Current Encumbrance is an inventory query, not a scalar AV ledger
        // entry. Preserve the separate base and disabled-reference dispatch.
        // The native weight query also applies worn-armor mastery reductions.
        if (value == 11 && !base && !disabled && !resident.isEmpty())
            return resident == getPlayerPtr() ? getOblivionPlayerEncumbrance()
                : resident.getType() == ESM::REC_NPC_4
                ? MWMechanics::oblivionNpcEncumbrance(*this, resident)
                : MWMechanics::oblivionInventoryWeight(*this, resident);
        if (value == 47 && !base && !disabled && !resident.isEmpty()
            && resident.getClass().getCreatureStats(resident).getMagicEffects()
                .getOrDefault(ESM::MagicEffect::Invisibility).getMagnitude() > 0.f)
            return 1.0;
        const double native = mOblivionCombat->getScriptActorValue(key, value, base, disabled, mStore);
        if (value == 55 && !base && !disabled && key == ESM::FormKey::dynamic("player", 1))
            return native + oblivionPotionWaterBreathing(resident);
        return native;
    }

    const ESM4::RuntimeReferenceState* World::findOblivionSavedReference(const ESM::FormKey& key) const
    {
        if (!mOblivionRuntimeState) return nullptr;
        if (!mOblivionReferenceLookup)
            mOblivionReferenceLookup = std::make_unique<MWMechanics::OblivionSavedReferenceLookup>();
        return mOblivionReferenceLookup->find(mOblivionRuntimeState->mReferences, key);
    }

    ESM4::RuntimeReferenceState* World::findOblivionSavedReference(const ESM::FormKey& key)
    {
        return const_cast<ESM4::RuntimeReferenceState*>(std::as_const(*this).findOblivionSavedReference(key));
    }

    std::optional<ESM::FormKey> World::getOblivionReferenceBaseKey(const ESM::FormKey& reference) const
    {
        if (mGameProfile != ESM::GameProfile::Oblivion)
            return std::nullopt;
        const auto key = ESM4::runtimeReferenceKey(reference);
        if (key.isNull())
            return std::nullopt;
        if (key == ESM::FormKey::dynamic("player", 1))
        {
            if (!mPlayer || getPlayerConstPtr().isEmpty())
                return std::nullopt;
            // Use the authored NPC that supplies profile construction (000007
            // in Oblivion.esm), not the mutable mechanics proxy's save key.
            const auto authored = mStore.findEsm4FormKey("Player");
            return authored && mStore.search<ESM4::Npc>(*authored) ? authored : std::nullopt;
        }
        const auto base = [this](const auto& placed) {
            return placed.mBaseKey.isNull()
                ? ESM::FormKeyResolver(mContentFiles).toFormKey(placed.mBaseObj) : placed.mBaseKey;
        };
        Ptr resident;
        if (key.isDynamic())
            resident = mWorldModel.getDynamicNativePtr(key);
        else if (const auto id = ESM::FormKeyResolver(mContentFiles).toFormId(key))
            resident = mWorldModel.getPtr(*id);
        if (!resident.isEmpty())
        {
            if (const auto* actor = resident.getCellRef().getNativeActor())
                return base(*actor);
            if (const auto* object = resident.getCellRef().getNativeReference())
                return base(*object);
        }
        if (const auto* saved = findOblivionSavedReference(key)) return saved->mBase;
        if (const auto* actor = mStore.search<ESM4::ActorCharacter>(key))
            return base(*actor);
        if (const auto* creature = mStore.search<ESM4::ActorCreature>(key))
            return base(*creature);
        if (const auto* object = mStore.search<ESM4::Reference>(key))
            return base(*object);
        return std::nullopt;
    }

    std::optional<std::int32_t> World::getOblivionDisposition(
        const ESM::FormKey& actor, const ESM::FormKey& target) const
    {
        return getOblivionDispositionWithModifier(actor, target, std::nullopt);
    }

    std::optional<std::int32_t> World::getOblivionDispositionWithModifier(
        const ESM::FormKey& actor, const ESM::FormKey& target, std::optional<std::int32_t> modifierOverride) const
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !mOblivionCombat)
            return std::nullopt;
        const auto source = ESM4::runtimeReferenceKey(actor);
        const auto destination = ESM4::runtimeReferenceKey(target);
        const auto sourceBase = getOblivionReferenceBaseKey(source);
        const auto targetBase = getOblivionReferenceBaseKey(destination);
        if (!sourceBase || !targetBase)
            return std::nullopt;
        const auto* sourceNpc = mStore.search<ESM4::Npc>(*sourceBase);
        const auto* sourceCreature = mStore.search<ESM4::Creature>(*sourceBase);
        const auto* targetNpc = mStore.search<ESM4::Npc>(*targetBase);
        const auto* targetCreature = mStore.search<ESM4::Creature>(*targetBase);
        if ((!sourceNpc && !sourceCreature) || (!targetNpc && !targetCreature))
            return std::nullopt;
        const ESM::FormKeyResolver resolver(mContentFiles);
        const auto resident = [&](const ESM::FormKey& key) {
            if (key == ESM::FormKey::dynamic("player", 1))
                return const_cast<World*>(this)->getPlayerPtr();
            if (key.isDynamic()) return mWorldModel.getDynamicNativePtr(key);
            const auto id = resolver.toFormId(key);
            return id ? mWorldModel.getPtr(*id) : Ptr{};
        };
        const auto saved = [&](const ESM::FormKey& key) -> const ESM4::RuntimeReferenceState* {
            return findOblivionSavedReference(key);
        };
        ESM::FormKey owner;
        const auto sourcePtr = resident(source);
        if (!sourcePtr.isEmpty())
        {
            const auto ownerId = sourcePtr.getCellRef().getOwner();
            if (const auto* id = ownerId.getIf<ESM::FormId>())
                owner = resolver.toFormKey(*id);
        }
        else if (const auto* reference = saved(source); reference && reference->mOwner)
            owner = *reference->mOwner;
        else if (const auto* placed = mStore.search<ESM4::ActorCharacter>(source))
            owner = resolver.toFormKey(placed->mOwner);
        else if (const auto* creaturePlaced = mStore.search<ESM4::ActorCreature>(source))
            owner = resolver.toFormKey(creaturePlaced->mOwner);
        if (!owner.isNull() && owner == *targetBase && mStore.search<ESM4::Npc>(owner))
            return 100;
        // Creature ownership/current-process targets select a different base
        // context in 5EA800. Do not substitute the creature's ordinary inputs.
        // Those live contexts need their own verified projection before use.
        if (sourceCreature && (!owner.isNull()
                || (mOblivionCombat->findMeleeState(source)
                    && mOblivionCombat->findMeleeState(source)->mAiIntent)))
            return std::nullopt;
        const auto* sourceValues = mOblivionCombat->findActorValues(source);
        const auto* targetValues = mOblivionCombat->findActorValues(destination);
        if (!sourceValues || !targetValues) return std::nullopt;
        const bool playerTarget = destination == ESM::FormKey::dynamic("player", 1);
        const auto integerValue = [&](const ESM::FormKey& key, std::uint8_t value) {
            return key == ESM::FormKey::dynamic("player", 1)
                ? mOblivionCombat->getPlayerIntegerValue(value)
                : mOblivionCombat->getNonPlayerIntegerValue(key, value, mStore);
        };
        std::optional<ESM4::PlayerReputationState> reputation;
        if (playerTarget)
        {
            reputation = mOblivionCombat->playerReputation();
            if (!reputation) return std::nullopt;
        }
        std::int32_t bounty = 0;
        if (!targetCreature)
        {
            const auto current = mOblivionCombat->crimeBounty(destination);
            if (!current) return std::nullopt;
            bounty = ESM4::convertActorBaseFloat(*current, ESM4::ActorValueConversionMode::Sse);
        }
        const auto targetPtr = resident(destination);
        std::optional<ESM4::ActorDrawState> drawn;
        if (!playerTarget && targetValues->mProcess == ESM4::ActorValueProcess::Low)
            drawn = ESM4::ActorDrawState::Nothing; // LowProcess +304 is 69D990, always false.
        else if (!targetPtr.isEmpty())
        {
            const auto state = targetPtr.getClass().getCreatureStats(targetPtr).getDrawState();
            drawn = state == MWMechanics::DrawState::Weapon ? ESM4::ActorDrawState::Weapon
                : state == MWMechanics::DrawState::Spell ? ESM4::ActorDrawState::Spell : ESM4::ActorDrawState::Nothing;
        }
        else if (const auto* reference = saved(destination))
            drawn = reference->mActorDrawState;
        if (!drawn) return std::nullopt;
        const auto playerBase = getOblivionReferenceBaseKey(ESM::FormKey::dynamic("player", 1));
        const auto race = [&](const ESM::FormKey& key, const ESM4::Npc* npc) -> const ESM4::Race* {
            if (!npc) return nullptr;
            if (getOblivionReferenceBaseKey(key) == playerBase)
            {
                const auto* id = getPlayerConstPtr().get<ESM::NPC>()->mBase->mRace.getIf<ESM::FormId>();
                return id ? mStore.get<ESM4::Race>().search(ESM::RefId(*id)) : nullptr;
            }
            return mStore.get<ESM4::Race>().search(ESM::RefId(npc->mRace));
        };
        std::int32_t raceReaction = 0;
        if (const auto* from = race(source, sourceNpc))
            if (const auto* to = race(destination, targetNpc))
                if (const auto value = from->mDisposition.find(to->mId); value != from->mDisposition.end())
                    raceReaction = value->second;
        const auto sourceFactions = getOblivionReferenceFactions(source);
        const auto targetFactions = getOblivionReferenceFactions(destination);
        std::int32_t sameReaction = 0, otherReaction = 10000, sameRank = -1, otherRank = -1;
        for (const auto& from : sourceFactions)
        {
            const auto fromKey = resolver.toFormKey(ESM::FormId::fromUint32(from.faction));
            const auto* faction = mStore.search<ESM4::Faction>(fromKey);
            if (!faction) return std::nullopt;
            for (const auto& to : targetFactions)
            {
                if (to.rank < 0) continue;
                const auto toKey = resolver.toFormKey(ESM::FormId::fromUint32(to.faction));
                const auto* targetFaction = mStore.search<ESM4::Faction>(toKey);
                if (!targetFaction) return std::nullopt;
                if ((targetFaction->mFactionFlags.value_or(0) & 8) && playerBase == targetBase) continue;
                // FACT loading appends XNAM entries through 67B1E0; the
                // lookup returns the first match, including an explicit zero.
                const auto value = getOblivionFactionReaction(fromKey, toKey).value_or(0);
                if (fromKey == toKey && value > sameReaction)
                {
                    sameReaction = value; sameRank = to.rank;
                }
                else if (value && value < otherReaction)
                {
                    otherReaction = value; otherRank = to.rank;
                }
            }
        }
        const auto factionReaction = sameReaction ? sameReaction : otherReaction == 10000 ? 0 : otherReaction;
        const auto rank = sameReaction ? sameRank : otherReaction == 10000 ? -1 : otherRank;
        std::int32_t modifier = 0;
        if (mOblivionRuntimeState)
            if (const auto found = mOblivionRuntimeState->mDispositionModifiers.find({source, destination});
                found != mOblivionRuntimeState->mDispositionModifiers.end()) modifier = found->second;
        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seen;
        for (const auto& record : mStore.get<ESM4::GameSetting>())
            if (seen.insert(record.mId).second)
                settings.push_back(mStore.get<ESM4::GameSetting>().search(record.mId));
        const auto* charmOwner = findOblivionSavedReference(source);
        const auto charmEffect = charmOwner ? readOblivionCharm(*charmOwner) : std::nullopt;
        const auto charm = charmEffect && charmEffect->mCaster == destination
            ? static_cast<std::int32_t>(charmEffect->mMagnitude) : 0;
        const auto totalModifier = std::clamp<std::int64_t>(std::int64_t(modifierOverride.value_or(modifier)) + charm,
            std::numeric_limits<std::int32_t>::min(), std::numeric_limits<std::int32_t>::max());
        const ESM4::DispositionInput input{integerValue(source, 6), integerValue(destination, 6), integerValue(source, 36),
            reputation ? reputation->mFame : 0, reputation ? reputation->mInfamy : 0, bounty,
            raceReaction, factionReaction, rank, *drawn == ESM4::ActorDrawState::Weapon, false, static_cast<std::int32_t>(totalModifier),
            sourceCreature != nullptr};
        return std::clamp(ESM4::dispositionScore(input, ESM4::buildDispositionSettings(settings),
            ESM4::ActorValueConversionMode::Sse), 0, 100);
    }

    std::optional<bool> World::hasOblivionBaseCombatPackage(const ESM::FormKey& actor) const
    {
        if (mGameProfile != ESM::GameProfile::Oblivion) return std::nullopt;
        const auto key = ESM4::runtimeReferenceKey(actor);
        if (key != ESM::FormKey::dynamic("player", 1))
        {
            const auto base = getOblivionReferenceBaseKey(key);
            if (!base || (!mStore.search<ESM4::Npc>(*base) && !mStore.search<ESM4::Creature>(*base))) return false;
        }
        return mOblivionRuntimeState && mOblivionRuntimeState->mCombatControllers.contains(key);
    }

    std::optional<bool> World::hasOblivionCombatController(const ESM::FormKey& actor) const
    {
        if (mGameProfile != ESM::GameProfile::Oblivion) return std::nullopt;
        if (ESM4::runtimeReferenceKey(actor) == ESM::FormKey::dynamic("player", 1))
            return false; // Native Player +330 always returns null, including with a hidden base package.
        return hasOblivionBaseCombatPackage(actor);
    }

    std::optional<bool> World::isOblivionCombatTarget(const ESM::FormKey& actor, const ESM::FormKey& target) const
    {
        if (mGameProfile != ESM::GameProfile::Oblivion) return std::nullopt;
        const auto owner = ESM4::runtimeReferenceKey(actor);
        const auto other = ESM4::runtimeReferenceKey(target);
        if (!hasOblivionCombatController(owner).value_or(false)) return false;
        const auto base = getOblivionReferenceBaseKey(other);
        if (!base || (!mStore.search<ESM4::Npc>(*base) && !mStore.search<ESM4::Creature>(*base))) return false;
        const auto& entries = mOblivionRuntimeState->mCombatControllers.at(owner);
        return std::ranges::any_of(entries, [&](const auto& entry) { return entry.mTarget == other; });
    }

    std::optional<ESM::FormKey> World::getOblivionCombatTarget(const ESM::FormKey& actor) const
    {
        if (!hasOblivionCombatController(actor).value_or(false)) return std::nullopt;
        const auto& entries = mOblivionRuntimeState->mCombatControllers.at(ESM4::runtimeReferenceKey(actor));
        return entries.empty() ? ESM::FormKey{} : entries.front().mTarget;
    }

    bool World::executeOblivionStartCombat(const Ptr& actor, const Ptr& opponent)
    {
        if (!mOblivionCombat) return false;
        if (mRetainedSimulation && !mRetainedSimulation->mDetached)
            throw std::logic_error("Outgoing World simulation is frozen before detachment");
        const auto keyOf = [&](const Ptr& ptr) {
            if (ptr.isEmpty() || (ptr != getPlayerPtr()
                    && ptr.getType() != ESM::REC_NPC_4 && ptr.getType() != ESM::REC_CREA4))
                throw std::invalid_argument("native StartCombat requires resident actor references");
            const auto key = ptr == getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
                : ESM4::runtimeReferenceKey(ptr.getCellRef().getFormKey());
            const auto* values = mOblivionCombat->findActorValues(key);
            const auto* life = mOblivionCombat->findActorLife(key);
            if (!values || !life || values->mBase != life->mBase)
                throw std::invalid_argument("native StartCombat requires initialized actor processes");
            return key;
        };
        const auto owner = keyOf(actor), target = keyOf(opponent);
        // The native command checks +198(false) on both actors before invoking
        // the process. Self rejection is later: an existing visible controller
        // still admits the script's spell-selection tail after that rejection.
        if (mOblivionCombat->findActorLife(owner)->mPhase != ESM4::ActorLifePhase::Alive
            || mOblivionCombat->findActorLife(target)->mPhase != ESM4::ActorLifePhase::Alive)
            return true;
        const bool player = actor == getPlayerPtr();
        const bool current = hasOblivionCombatController(owner).value_or(false);
        ESM4::CombatControllerTargets targets(current
                ? mOblivionRuntimeState->mCombatControllers.at(owner) : std::vector<ESM4::CombatControllerTarget>{});
        const auto priority = targets.nextScriptPriority();
        const bool existing = targets.contains(target);
        bool admitted = owner != target;
        if (!existing)
        {
            if (actor.getType() == ESM::REC_CREA4 && mOblivionAi)
                if (const auto* ai = mOblivionAi->state(actor); ai && !ai->mRider.isNull())
                    admitted = false; // Creature+388 reads its actual rider pointer.
            const auto speed = player ? mOblivionCombat->getPlayerIntegerValue(4)
                                      : mOblivionCombat->getNonPlayerIntegerValue(actor, 4);
            if (admitted && speed == 0)
            {
                const auto settings = [&] {
                    std::vector<const ESM4::GameSetting*> records;
                    std::set<ESM::FormId> seen;
                    for (const auto& setting : mStore.get<ESM4::GameSetting>())
                        if (seen.insert(setting.mId).second)
                            records.push_back(mStore.get<ESM4::GameSetting>().search(setting.mId));
                    return ESM4::buildMeleeReachSettings(records);
                }();
                // +26C is the unscaled natural reach. Weapon reach, body bounds
                // and placed/racial scale do not participate in this gate.
                float reach = ESM4::unarmedMeleeReach(1.f, settings);
                if (actor.getType() == ESM::REC_CREA4)
                {
                    const auto& creature = *actor.get<ESM4::Creature>()->mBase;
                    if (!creature.mAttackReach)
                        throw std::invalid_argument("native rooted Creature lacks RNAM reach");
                    reach = ESM4::creatureMeleeReach(*creature.mAttackReach, creature.mData.creatureType, 1.f, settings);
                }
                float distance = std::numeric_limits<float>::max();
                if (actor.isInCell() && opponent.isInCell() && opponent.getRefData().isEnabled()
                    && !opponent.getRefData().isDeletedByContentFile() && opponent.getCellRef().getCount() != 0)
                {
                    const auto* from = actor.getCell()->getCell();
                    const auto* to = opponent.getCell()->getCell();
                    const bool sameSpace = from == to || (from->isExterior() && to->isExterior()
                        && !from->getWorldSpace().empty() && from->getWorldSpace() == to->getWorldSpace());
                    if (sameSpace)
                    {
                        const auto& sourcePosition = actor.getRefData().getPosition();
                        const auto& targetPosition = opponent.getRefData().getPosition();
                        distance = ESM4::combatControllerDistance(
                            {sourcePosition.pos[0], sourcePosition.pos[1], sourcePosition.pos[2]},
                            {targetPosition.pos[0], targetPosition.pos[1], targetPosition.pos[2]});
                    }
                }
                // Computed +infinity is a native distance overflow, rather
                // than a malformed externally supplied geometry value.
                admitted = std::isfinite(distance)
                    && ESM4::admitsCombatControllerTarget(owner, target, {}, 0, reach, distance);
            }
        }
        // Player +330/+334 never expose or reuse the hidden process package.
        // Generic package queries still observe it, so persist each replacement.
        if (!admitted && !current) return true;
        if (admitted && !existing)
        {
            if (targets.entries().size() >= 1'000'000)
                throw std::length_error("native combat-controller target limit exceeded");
            targets.add({target, 200, 1, 0, 0});
        }
        // A new forced entry is marked 1, so the native default-priority branch
        // skips its single-target rewrite. Existing fronts supply the override.
        if (priority) targets.applyScriptPriority(target, *priority);
        auto initial = mOblivionRuntimeState ? nullptr
            : std::make_unique<ESM4::RuntimeState>(captureOblivionRuntimeState());
        auto controllers = mOblivionRuntimeState ? mOblivionRuntimeState->mCombatControllers : initial->mCombatControllers;
        if (!controllers.contains(owner) && controllers.size() >= 1'000'000)
            throw std::length_error("native combat-controller owner limit exceeded");
        controllers.insert_or_assign(owner,
            std::vector<ESM4::CombatControllerTarget>(targets.entries().begin(), targets.entries().end()));
        // Finish all allocations before publishing. Keep the combat service's
        // address and any active contact-continuation leases intact.
        if (!player && admitted && !existing) mOblivionCombat->engage(owner, target);
        if (player || (!current && actor.getType() == ESM::REC_NPC_4)) mOblivionCombat->drawNativeRandom();
        // Script tail 5148E2 queries the visible +330 controller, so hidden
        // Player packages skip it. In the current no-active-magic-item domain,
        // both CHML and INVI selections execute 5E91E0. Each consumes a random
        // word even when there are no matching spells. Existing targets and
        // allocated-empty controllers still execute this tail. Nonempty spell
        // selection and casting initialization require their own lifecycle owner;
        // these draws do not stand in for those unimplemented consequences.
        if (!player)
        {
            mOblivionCombat->drawNativeRandom();
            mOblivionCombat->drawNativeRandom();
        }
        if (initial) mOblivionRuntimeState.swap(initial);
        mOblivionRuntimeState->mCombatControllers.swap(controllers);
        if (!current && admitted && !player)
        {
            updateOblivionBoundEquipment(actor, true);
            // Publish the controller before running scripts. The handler may
            // query combat state or call StartCombat again on the same actor.
            if (mOblivionScriptManager)
                mOblivionScriptManager->dispatchObjectEvent(owner, "onstartcombat", target);
        }
        return true;
    }

    bool World::executeOblivionStopCombat(const Ptr& actor)
    {
        if (!mOblivionCombat) return false;
        if (mRetainedSimulation && !mRetainedSimulation->mDetached)
            throw std::logic_error("Outgoing World simulation is frozen before detachment");
        const auto key = actor == getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
            : actor.isEmpty() ? ESM::FormKey{} : ESM4::runtimeReferenceKey(actor.getCellRef().getFormKey());
        if (!hasOblivionCombatController(key).value_or(false)) return true;
        const auto* life = mOblivionCombat->findActorLife(key);
        if (!life) throw std::invalid_argument("native StopCombat requires initialized life authority");
        auto controllers = mOblivionRuntimeState->mCombatControllers;
        if (life->mPhase == ESM4::ActorLifePhase::Alive) controllers.erase(key);
        else controllers.at(key).clear(); // Direct native stop retains a nonliving actor's empty baseC.
        mOblivionCombat->stopCombat(key);
        mOblivionCombat->cancelActorActions(key);
        mOblivionRuntimeState->mCombatControllers.swap(controllers);
        return true;
    }

    bool World::executeOblivionStopCombatAlarmOnActor(const Ptr& actor)
    {
        if (!mOblivionCombat || actor.isEmpty()) return false;
        if (mRetainedSimulation && !mRetainedSimulation->mDetached)
            throw std::logic_error("Outgoing World simulation is frozen before detachment");
        const auto player = ESM::FormKey::dynamic("player", 1);
        const auto subject = actor == getPlayerPtr() ? player
            : ESM4::runtimeReferenceKey(actor.getCellRef().getFormKey());
        if (!mOblivionCombat->findActorValues(subject) || !mOblivionCombat->findActorLife(subject))
            throw std::invalid_argument("native combat alarm stop requires initialized actor");
        if (!mOblivionRuntimeState) return true;
        auto controllers = mOblivionRuntimeState->mCombatControllers;
        std::vector<ESM::FormKey> cancelled, stopped;
        // Original501D80 ->675D50 visits all process lists. Active actors
        // receive a target-specific stop; Low actors reset their base package.
        // Player +340 is a no-op, including its hidden base combat package.
        // Alarm packages (native type15) have no producer in this profile yet;
        // process Alert and committed crime history are separate state owners.
        for (auto it = controllers.begin(); it != controllers.end();)
        {
            const auto owner = it->first;
            if (owner == player) { ++it; continue; }
            const auto* values = mOblivionCombat->findActorValues(owner);
            const auto* life = mOblivionCombat->findActorLife(owner);
            if (!values || !life) throw std::logic_error("combat controller has no actor authority");
            const bool full = owner == subject || values->mProcess == ESM4::ActorValueProcess::Low;
            const auto count = it->second.size();
            if (full) it->second.clear();
            else std::erase_if(it->second, [&](const auto& target) { return target.mTarget == subject; });
            if (full || it->second.size() != count) cancelled.push_back(owner);
            if (full || (count && it->second.empty()))
            {
                stopped.push_back(owner);
                if (values->mProcess == ESM4::ActorValueProcess::Low
                    || life->mPhase == ESM4::ActorLifePhase::Alive)
                { it = controllers.erase(it); continue; }
            }
            ++it;
        }
        // All preparation precedes publication. Released projectiles retain
        // their independent flight ownership when the caster stops combat.
        mOblivionRuntimeState->mCombatControllers.swap(controllers);
        for (const auto& owner : cancelled)
        {
            mOblivionCombat->cancelActorActions(owner);
            mOblivionCombat->clearMeleeAiIntent(owner);
        }
        for (const auto& owner : stopped) mOblivionCombat->stopCombat(owner);
        mOblivionCombat->stopCombat(subject);
        return true;
    }

    std::optional<std::uint16_t> World::getOblivionFriendHit(
        const ESM::FormKey& actor, const ESM::FormKey& target) const
    {
        if (mGameProfile != ESM::GameProfile::Oblivion) return std::nullopt;
        const auto owner = ESM4::runtimeReferenceKey(actor);
        const auto other = ESM4::runtimeReferenceKey(target);
        for (const auto& key : {owner, other})
        {
            const auto base = getOblivionReferenceBaseKey(key);
            if (!base || (!mStore.search<ESM4::Npc>(*base) && !mStore.search<ESM4::Creature>(*base))) return 0;
        }
        // The native getter does not allocate an absent extra or materialize
        // a process. It returns the first matching uint16 entry, even zero.
        if (mOblivionRuntimeState)
            if (const auto found = mOblivionRuntimeState->mFriendHitCounters.find(owner);
                found != mOblivionRuntimeState->mFriendHitCounters.end())
                for (const auto& entry : found->second)
                    if (entry.mTarget == other) return entry.mCount;
        return 0;
    }

    std::vector<ESM4::ActorFaction> World::getOblivionActorFactions(const ESM::FormKey& base) const
    {
        std::vector<ESM4::ActorFaction> result;
        if (mGameProfile != ESM::GameProfile::Oblivion) return result;
        const std::vector<ESM4::RuntimeActorFaction>* factions = nullptr;
        if (mPendingOblivionRuntimeState)
        {
            const auto& bases = mPendingOblivionRuntimeState->mNativeActorBases;
            const auto found = std::ranges::find(bases, base, &ESM4::RuntimeActorBaseOverride::mBase);
            if (found != bases.end() && found->mFactions) factions = &*found->mFactions;
        }
        else if (mOblivionCombat) factions = mOblivionCombat->getBaseFactions(base);
        if (factions)
        {
            ESM::FormKeyResolver resolver(mContentFiles);
            for (const auto& membership : *factions)
            {
                const auto id = resolver.toFormId(membership.mFaction);
                if (!id) throw std::runtime_error("Saved native faction has no content identity");
                result.push_back({id->toUint32(), membership.mRank, 0, 0, 0});
            }
            return result;
        }
        const auto* npc = mStore.search<ESM4::Npc>(base);
        const auto* creature = mStore.search<ESM4::Creature>(base);
        const auto authored = npc ? std::span<const ESM4::ActorFaction>(npc->mFactions)
            : creature ? std::span<const ESM4::ActorFaction>(creature->mFactions)
                       : std::span<const ESM4::ActorFaction>{};
        // Native SNAM construction uses the same list setter as the command:
        // insert at head, update in place, remove existing entries at rank -1.
        for (const auto& entry : authored)
        {
            if (ESM::FormId::fromUint32(entry.faction).isZeroOrUnset()) continue;
            const auto found = std::ranges::find(result, entry.faction, &ESM4::ActorFaction::faction);
            if (found == result.end()) result.insert(result.begin(), entry);
            else if (entry.rank == -1) result.erase(found);
            else found->rank = entry.rank;
        }
        return result;
    }

    std::int8_t World::getOblivionFactionRank(const ESM::FormKey& actor, const ESM::FormKey& faction) const
    {
        const auto base = getOblivionReferenceBaseKey(actor);
        const auto id = ESM::FormKeyResolver(mContentFiles).toFormId(faction);
        if (!base || !id || !mStore.search<ESM4::Faction>(faction)) return -1;
        if (ESM4::runtimeReferenceKey(actor) == ESM::FormKey::dynamic("player", 1)
            && (getOblivionPlayerFactionFlags(faction).value_or(0)
                & static_cast<std::uint8_t>(ESM4::FactionFlag::PlayerExpelled)))
            return -1;
        const auto entries = getOblivionReferenceFactions(actor);
        const auto found = std::ranges::find(entries, id->toUint32(), &ESM4::ActorFaction::faction);
        return found == entries.end() ? -1 : found->rank;
    }

    bool World::isInOblivionFaction(const ESM::FormKey& actor, const ESM::FormKey& faction) const
    {
        const auto* definition = mStore.search<ESM4::Faction>(faction);
        const auto member = ESM4::runtimeReferenceKey(actor);
        const auto id = ESM::FormKeyResolver(mContentFiles).toFormId(faction);
        if (!definition || !id || !getOblivionReferenceBaseKey(member))
            return false;
        const auto entries = getOblivionReferenceFactions(member);
        const bool player = member == ESM::FormKey::dynamic("player", 1);
        const auto flags = player ? getOblivionPlayerFactionFlags(faction) : definition->mFactionFlags;
        return ESM4::factionMembership(entries, {}, id->toUint32(), player, flags.value_or(0));
    }

    bool World::setOblivionFactionRank(const ESM::FormKey& actor, const ESM::FormKey& faction, std::int32_t rank)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !mOblivionCombat) return false;
        if (mRetainedSimulation && !mRetainedSimulation->mDetached)
            throw std::logic_error("Outgoing World simulation is frozen before detachment");
        const auto base = getOblivionReferenceBaseKey(actor);
        const auto* definition = mStore.search<ESM4::Faction>(faction);
        if (!base || !definition || (definition->mFlags & ESM4::Rec_Deleted)) return false;
        const auto* npc = mStore.search<ESM4::Npc>(*base);
        const auto* creature = mStore.search<ESM4::Creature>(*base);
        if ((!npc && !creature) || (npc && (npc->mFlags & ESM4::Rec_Deleted))
            || (creature && (creature->mFlags & ESM4::Rec_Deleted))) return false;
        ESM::FormKeyResolver resolver(mContentFiles);
        const auto id = resolver.toFormId(faction);
        if (!id) return false;
        auto entries = getOblivionReferenceFactions(actor);
        const auto found = std::ranges::find(entries, id->toUint32(), &ESM4::ActorFaction::faction);
        const auto stored = std::bit_cast<std::int8_t>(static_cast<std::uint8_t>(rank));
        if (found == entries.end()) entries.insert(entries.begin(), {id->toUint32(), stored, 0, 0, 0});
        else if (stored == -1) entries.erase(found);
        else found->rank = stored;
        std::vector<ESM4::RuntimeActorFaction> replacement;
        for (const auto& entry : entries)
            replacement.push_back({resolver.toFormKey(ESM::FormId::fromUint32(entry.faction)), entry.rank});
        if (mOblivionRuntimeState)
            for (auto& reference : mOblivionRuntimeState->mReferences)
                if (reference.mKey == ESM4::runtimeReferenceKey(actor)
                    && reference.mCustomState.contains("native.spawn.factions"))
                {
                    setOblivionSpawnFactions(reference, replacement);
                    return true;
                }
        mOblivionCombat->setBaseFactions(*base,
            creature ? ESM4::ActorBaseKind::Creature : ESM4::ActorBaseKind::Npc, std::move(replacement));
        return true;
    }

    std::optional<bool> World::getOblivionEssentialOverride(const ESM::FormKey& base) const
    {
        if (mGameProfile != ESM::GameProfile::Oblivion) return std::nullopt;
        // During load, absent incoming flags must fall back to content rather
        // than leaking a flag from the outgoing simulation.
        if (mPendingOblivionRuntimeState)
        {
            const auto& bases = mPendingOblivionRuntimeState->mNativeActorBases;
            const auto found = std::ranges::find(bases, base, &ESM4::RuntimeActorBaseOverride::mBase);
            return found == bases.end() ? std::nullopt : found->mEssential;
        }
        return mOblivionCombat ? mOblivionCombat->getBaseEssential(base) : std::nullopt;
    }

    bool World::setOblivionEssential(const ESM::FormKey& base, bool essential)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !mOblivionCombat || !base.isContent()) return false;
        if (mRetainedSimulation && !mRetainedSimulation->mDetached)
            throw std::logic_error("Outgoing World simulation is frozen before detachment");
        const auto* npc = mStore.get<ESM4::Npc>().searchStatic(base);
        const auto* creature = mStore.get<ESM4::Creature>().searchStatic(base);
        if ((!npc && !creature) || (npc && (npc->mFlags & ESM4::Rec_Deleted))
            || (creature && (creature->mFlags & ESM4::Rec_Deleted))) return false;
        mOblivionCombat->setBaseEssential(base,
            creature ? ESM4::ActorBaseKind::Creature : ESM4::ActorBaseKind::Npc, essential);
        return true;
    }

    bool World::setOblivionAlerted(const ESM::FormKey& actor, std::int32_t value)
    {
        return mGameProfile == ESM::GameProfile::Oblivion && mOblivionCombat
            && mOblivionCombat->setProcessAlerted(ESM4::runtimeReferenceKey(actor), value > 0);
    }

    bool World::getOblivionAlerted(const ESM::FormKey& actor) const
    {
        return mGameProfile == ESM::GameProfile::Oblivion && mOblivionCombat
            && mOblivionCombat->getProcessAlerted(ESM4::runtimeReferenceKey(actor));
    }

    std::optional<std::int32_t> World::getOblivionFactionReaction(
        const ESM::FormKey& from, const ESM::FormKey& to) const
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !from.isContent() || !to.isContent())
            return std::nullopt;
        const auto* source = mStore.get<ESM4::Faction>().searchStatic(from);
        const auto* target = mStore.get<ESM4::Faction>().searchStatic(to);
        if (!source || !target || ((source->mFlags | target->mFlags) & ESM4::Rec_Deleted))
            return std::nullopt;
        if (mOblivionRuntimeState)
            if (const auto found = mOblivionRuntimeState->mFactionReactions.find({from, to});
                found != mOblivionRuntimeState->mFactionReactions.end()) return found->second;
        const auto relationship = std::ranges::find(source->mRelationships, to, &ESM4::FactionRelationship::mFaction);
        return relationship == source->mRelationships.end() ? 0 : relationship->mModifier;
    }

    bool World::setOblivionFactionReaction(
        const ESM::FormKey& from, const ESM::FormKey& to, std::int32_t value)
    {
        if (!getOblivionFactionReaction(from, to)) return false;
        if (mOblivionRuntimeState && !mOblivionRuntimeState->mFactionReactions.contains({from, to})
            && mOblivionRuntimeState->mFactionReactions.size() >= 1'000'000)
            throw std::length_error("Native faction reaction map exceeds the collection limit");
        auto prepared = std::make_unique<ESM4::RuntimeState>(
            mOblivionRuntimeState ? *mOblivionRuntimeState : captureOblivionRuntimeState());
        prepared->mFactionReactions.insert_or_assign({from, to}, value);
        mOblivionRuntimeState.swap(prepared);
        return true;
    }

    std::optional<std::int32_t> World::modifyOblivionDisposition(
        const ESM::FormKey& actor, const ESM::FormKey& target, std::int32_t delta)
    {
        return modifyOblivionDispositionImpl(actor, target, static_cast<float>(delta), true);
    }

    std::optional<std::int32_t> World::modifyOblivionDispositionModifier(
        const ESM::FormKey& actor, const ESM::FormKey& target, float delta)
    {
        return modifyOblivionDispositionImpl(actor, target, delta, false);
    }

    std::optional<std::int32_t> World::modifyOblivionDispositionImpl(
        const ESM::FormKey& actor, const ESM::FormKey& target, float delta, bool scriptResult)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !mOblivionCombat) return std::nullopt;
        if (!std::isfinite(delta)) throw std::invalid_argument("nonfinite native disposition delta");
        const auto source = ESM4::runtimeReferenceKey(actor);
        const auto destination = ESM4::runtimeReferenceKey(target);
        for (const auto& key : {source, destination})
        {
            const auto base = getOblivionReferenceBaseKey(key);
            if (!base || (!mStore.search<ESM4::Npc>(*base) && !mStore.search<ESM4::Creature>(*base))) return 0;
            if (!mOblivionCombat->findActorValues(key)) return std::nullopt;
        }
        std::optional<std::int32_t> prior;
        if (mOblivionRuntimeState)
            if (const auto found = mOblivionRuntimeState->mDispositionModifiers.find({source, destination});
                found != mOblivionRuntimeState->mDispositionModifiers.end()) prior = found->second;
        // Missing entry creation does not clamp against the derived score.
        // Existing entries use the direct query, never the script frame cache.
        const auto current = prior ? getOblivionDisposition(source, destination) : std::optional<std::int32_t>(0);
        if (!current) return std::nullopt;
        const auto modifier = ESM4::modifyDispositionModifierFloat(prior, *current, delta,
            ESM4::ActorValueConversionMode::Sse);
        const auto cached = scriptResult ? mOblivionCombat->cachedScriptDisposition(source, destination) : std::nullopt;
        const auto next = cached ? cached : getOblivionDispositionWithModifier(source, destination, modifier);
        if (!next) return std::nullopt;
        const auto result = *next;
        if (prior)
        {
            // Prepare the cache before publishing the nonthrowing scalar update.
            auto& entry = mOblivionRuntimeState->mDispositionModifiers.at({source, destination});
            if (scriptResult && !cached) mOblivionCombat->cacheScriptDisposition(source, destination, result);
            entry = modifier;
            return result;
        }
        // RuntimeState's wire format bounds every collection at one million.
        if (mOblivionRuntimeState && mOblivionRuntimeState->mDispositionModifiers.size() >= 1'000'000)
            throw std::length_error("native disposition modifier map exceeds the runtime collection limit");
        auto prepared = std::make_unique<ESM4::RuntimeState>(
            mOblivionRuntimeState ? *mOblivionRuntimeState : captureOblivionRuntimeState());
        prepared->mDispositionModifiers.insert_or_assign({source, destination}, modifier);
        // Allocate the new cache pair before the no-throw authority swap.
        // A failed preparation cannot publish only part of the command.
        if (scriptResult && !cached) mOblivionCombat->cacheScriptDisposition(source, destination, result);
        mOblivionRuntimeState.swap(prepared);
        return result;
    }

    std::optional<std::int32_t> World::getOblivionScriptDisposition(
        const ESM::FormKey& actor, const ESM::FormKey& target)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !mOblivionCombat) return std::nullopt;
        const auto source = ESM4::runtimeReferenceKey(actor);
        const auto destination = ESM4::runtimeReferenceKey(target);
        // 4F4E20 tests both reference/actor identities before consulting its
        // cache. A null/nonactor argument returns zero without replacing it.
        for (const auto& key : {source, destination})
        {
            const auto base = getOblivionReferenceBaseKey(key);
            if (!base || (!mStore.search<ESM4::Npc>(*base) && !mStore.search<ESM4::Creature>(*base))) return 0;
        }
        if (mOblivionCombat)
            if (const auto value = mOblivionCombat->cachedScriptDisposition(source, destination)) return value;
        const auto value = getOblivionDisposition(source, destination);
        if (value) mOblivionCombat->cacheScriptDisposition(source, destination, *value);
        return value;
    }

    std::optional<bool> World::getOblivionIgnoreFriendlyHits(const ESM::FormKey& reference) const
    {
        if (mGameProfile != ESM::GameProfile::Oblivion)
            return std::nullopt;
        const auto key = ESM4::runtimeReferenceKey(reference);
        if (key.isNull())
            return std::nullopt;
        if (mOblivionRuntimeState)
            if (const auto found = mOblivionRuntimeState->mIgnoreFriendlyHits.find(key);
                found != mOblivionRuntimeState->mIgnoreFriendlyHits.end())
                return found->second;
        if (key == ESM::FormKey::dynamic("player", 1))
        {
            if (!mPlayer || const_cast<World*>(this)->getPlayerPtr().isEmpty())
                return std::nullopt;
            const auto* authored = mStore.search<ESM4::ActorCharacter>(
                ESM::FormKey::content("oblivion.esm", 0x14));
            return authored && ESM4::ignoresFriendlyHits(authored->mFlags);
        }
        Ptr resident;
        if (key.isDynamic())
            resident = mWorldModel.getDynamicNativePtr(key);
        else if (const auto id = ESM::FormKeyResolver(mContentFiles).toFormId(key))
            resident = mWorldModel.getPtr(*id);
        if (!resident.isEmpty())
        {
            if (const auto* actor = resident.getCellRef().getNativeActor())
                return ESM4::ignoresFriendlyHits(actor->mFlags);
            if (const auto* object = resident.getCellRef().getNativeReference())
                return ESM4::ignoresFriendlyHits(object->mFlags);
        }
        if (const auto* actor = mStore.search<ESM4::ActorCharacter>(key))
            return ESM4::ignoresFriendlyHits(actor->mFlags);
        if (const auto* creature = mStore.search<ESM4::ActorCreature>(key))
            return ESM4::ignoresFriendlyHits(creature->mFlags);
        if (const auto* object = mStore.search<ESM4::Reference>(key))
            return ESM4::ignoresFriendlyHits(object->mFlags);
        if (key.isDynamic() && mOblivionRuntimeState)
            for (const auto& saved : mOblivionRuntimeState->mReferences)
                if (saved.mKey == key)
                    return false; // New dynamic instances have no authored flag.
        return std::nullopt;
    }

    bool World::setOblivionIgnoreFriendlyHits(const ESM::FormKey& reference, std::int32_t value)
    {
        if (mRetainedSimulation && !mRetainedSimulation->mDetached)
            throw std::logic_error("Outgoing World simulation is frozen before detachment");
        const auto current = getOblivionIgnoreFriendlyHits(reference);
        if (!current)
            return false;
        const auto flags = ESM4::ignoreFriendlyHitsFlags(*current ? ESM4::IgnoreFriendlyHitsMask : 0, value);
        if (!flags)
            return true; // Native -1 neither writes nor creates an override.
        const auto key = ESM4::runtimeReferenceKey(reference);
        if (!mOblivionRuntimeState)
        {
            auto state = std::make_unique<ESM4::RuntimeState>(captureOblivionRuntimeState());
            state->mIgnoreFriendlyHits.emplace(key, ESM4::ignoresFriendlyHits(*flags));
            mOblivionRuntimeState = std::move(state);
        }
        else
            mOblivionRuntimeState->mIgnoreFriendlyHits.insert_or_assign(key, ESM4::ignoresFriendlyHits(*flags));
        return true;
    }

    std::optional<double> World::getOblivionScriptKnockedState(const ESM::FormKey& actor) const
    {
        const auto key = ESM4::runtimeReferenceKey(actor);
        if (!mOblivionCombat || !mOblivionCombat->findActorValues(key))
            return std::nullopt;
        return ESM4::nativeScriptKnockedState(mOblivionCombat->getProcessKnockedState(key)) ? 1.0 : 0.0;
    }

    double World::oblivionActorSpineUp(const Ptr& actor, const MWRender::Animation& animation,
        const Nif::NiTransform& placement, bool facing) const
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || actor.isEmpty() || animation.getPtr() != actor
            || (actor != getPlayerConstPtr() && nativeActorBase(actor).isNull()))
            throw std::invalid_argument("native Spine query requires its actor renderer");
        const bool horse = actor.getType() == ESM::REC_CREA4
            && actor.get<ESM4::Creature>()->mBase->mData.creatureType == 4;
        auto spine = horse ? std::optional<Nif::NiTransform>{}
                           : animation.captureNativeNodeWorldPose("Bip01 Spine", placement);
        if (!spine) spine = animation.captureNativeNodeWorldPose("Bip02 Spine", placement);
        // Original8975C0 directly compares NiWorld rotation+84, without a
        // process/state gate. Missing Spine is true; both signed zeros are false.
        if (facing)
            return ESM4::nativeIsFacingUp(spine ? std::optional(spine->mRotation.mValues[2][1]) : std::nullopt)
                ? 1.0 : 0.0;
        return !spine || spine->mRotation.mValues[2][2] > 0 ? 1.0 : 0.0;
    }

    std::optional<Ptr> World::oblivionActorQuerySubject(const ESM::FormKey& actor) const
    {
        if (mGameProfile != ESM::GameProfile::Oblivion) return std::nullopt;
        const auto key = ESM4::runtimeReferenceKey(actor);
        const auto* values = mOblivionCombat ? mOblivionCombat->findActorValues(key) : nullptr;
        Ptr resident;
        const bool player = key == ESM::FormKey::dynamic("player", 1);
        if (player) resident = mPlayer ? mPlayer->getPlayer() : Ptr{};
        else if (key.isDynamic()) resident = mWorldModel.getDynamicNativePtr(key);
        else if (const auto id = ESM::FormKeyResolver(mContentFiles).toFormId(key))
            resident = mWorldModel.getPtr(*id);
        bool actorClass = !resident.isEmpty() && (player || !nativeActorBase(resident).isNull());
        if (resident.isEmpty())
        {
            actorClass = values != nullptr;
            if (const auto* npcReference = mStore.search<ESM4::ActorCharacter>(key))
            {
                const auto* base = mStore.search<ESM4::Npc>(npcReference->mBaseKey);
                actorClass = base && base->mIsTES4;
            }
            else if (const auto* creatureReference = mStore.search<ESM4::ActorCreature>(key))
            {
                const auto* base = mStore.search<ESM4::Creature>(creatureReference->mBaseKey);
                actorClass = base && base->mAttackReach.has_value();
            }
        }
        if (!actorClass) return std::nullopt;
        return resident;
    }

    std::optional<double> World::oblivionScriptSpineUp(const ESM::FormKey& actor, bool facing) const
    {
        const auto subject = oblivionActorQuerySubject(actor);
        if (!subject) return std::nullopt;
        const auto& resident = *subject;
        const auto key = ESM4::runtimeReferenceKey(actor);
        const bool player = key == ESM::FormKey::dynamic("player", 1);
        // An actor with no resident scene has no matching Spine, as in native.
        const auto* animation = resident.isEmpty() ? nullptr : getAnimation(ConstPtr(resident));
        if (!animation) return 1.0;
        std::optional<Nif::NiTransform> placement;
        if (resident.getType() == ESM::REC_CREA4)
            placement = ESM4::creaturePlacementRoot(resident.getRefData().getPosition(),
                resident.getCellRef().getScale(), resident.get<ESM4::Creature>()->mBase->mBaseScale);
        else if (resident.getType() == ESM::REC_NPC_4)
            placement = MWRender::resolveOblivionActorDropPlacement(resident, mStore);
        else if (player)
        {
            const auto authored = getOblivionReferenceBaseKey(key);
            const auto* base = authored ? mStore.search<ESM4::Npc>(*authored) : nullptr;
            if (!base || !base->mIsTES4)
                throw std::invalid_argument("native Player Spine query requires its NPC base");
            const auto* race = mStore.get<ESM4::Race>().search(base->mRace);
            const bool female = base->mBaseConfig.tes4.flags & ESM4::Npc::TES4_Female;
            std::optional<ESM4::NpcPlacementMorphology> morphology;
            if (race) morphology = ESM4::NpcPlacementMorphology{
                female ? race->mWeightFemale : race->mWeightMale,
                female ? race->mHeightFemale : race->mHeightMale};
            placement = ESM4::npcPlacementRoot(
                resident.getRefData().getPosition(), resident.getCellRef().getScale(), morphology);
            // The active first-person skeleton cannot stand in for the full
            // actor root used by native4D96F0. Admit the canonical model only.
            auto model = resident.getClass().getCorrectedModel(resident);
            if (resident.getType() == ESM::REC_NPC_ && !resident.get<ESM::NPC>()->mBase->mModel.empty())
                model = Misc::ResourceHelpers::correctActorModelPath(
                    Misc::ResourceHelpers::correctMeshPath(resident.get<ESM::NPC>()->mBase->mModel.getNormalized()),
                    mResourceSystem->getVFS());
            const auto source = animation->captureNativePhysicalSource(model);
            if (!source || !animation->isCurrentNativePhysicalSource(*source))
                throw std::invalid_argument("native Player Spine query requires the canonical full actor root");
        }
        if (!placement) throw std::invalid_argument("native Spine query has no admitted actor placement");
        return oblivionActorSpineUp(resident, *animation, *placement, facing);
    }

    double World::getOblivionActorIsLeftUp(const Ptr& actor, const MWRender::Animation& animation,
        const Nif::NiTransform& placement) const
    {
        return oblivionActorSpineUp(actor, animation, placement, false);
    }

    double World::getOblivionActorIsFacingUp(const Ptr& actor, const MWRender::Animation& animation,
        const Nif::NiTransform& placement) const
    {
        return oblivionActorSpineUp(actor, animation, placement, true);
    }

    std::optional<double> World::getOblivionScriptIsLeftUp(const ESM::FormKey& actor) const
    {
        return oblivionScriptSpineUp(actor, false);
    }

    std::optional<double> World::getOblivionScriptIsFacingUp(const ESM::FormKey& actor) const
    {
        return oblivionScriptSpineUp(actor, true);
    }

    std::optional<double> World::getOblivionScriptIsWeaponOut(const ESM::FormKey& actor) const
    {
        const auto subject = oblivionActorQuerySubject(actor);
        if (!subject) return std::nullopt;
        const auto key = ESM4::runtimeReferenceKey(actor);
        const auto* values = mOblivionCombat ? mOblivionCombat->findActorValues(key) : nullptr;
        if (!values || values->mProcess == ESM4::ActorValueProcess::Low) return 0.0;
        // An active process's draw view is the same one used by controller
        // input, contact reactions and persistence. Never construct it here.
        if (subject->isEmpty() || !subject->getRefData().getCustomData())
            throw std::invalid_argument("native weapon query requires its active actor draw view");
        const auto draw = subject->getClass().getCreatureStats(*subject).getDrawState();
        return ESM4::nativeIsWeaponOut(true, draw == MWMechanics::DrawState::Weapon) ? 1.0 : 0.0;
    }

    std::optional<double> World::getOblivionScriptWeaponAnimationType(const ESM::FormKey& actor) const
    {
        const auto subject = oblivionActorQuerySubject(actor);
        if (!subject) return std::nullopt;
        const auto key = ESM4::runtimeReferenceKey(actor);
        const auto* values = mOblivionCombat ? mOblivionCombat->findActorValues(key) : nullptr;
        if (!values || values->mProcess == ESM4::ActorValueProcess::Low) return 0.0;
        if (subject->isEmpty() || !subject->getRefData().getCustomData())
            throw std::invalid_argument("native weapon query requires its active actor inventory view");
        const auto& inventory = subject->getClass().getInventoryStore(*subject);
        const auto right = inventory.getSlot(InventoryStore::Slot_CarriedRight);
        if (right == inventory.end() || right->getType() != ESM::REC_WEAP
            || right->getCellRef().getCount() <= 0) return 0.0;
        const auto id = OblivionProfileServices::nativeItemId(mStore, right->getCellRef().getRefId());
        const auto generated = OblivionInventory::sharedKey(id);
        const auto* form = id.getIf<ESM::FormId>();
        const auto* weapon = generated ? mStore.search<ESM4::Weapon>(*generated)
            : form ? mStore.get<ESM4::Weapon>().search(*form) : nullptr;
        if (!weapon || weapon->mData.type > 255)
            throw std::invalid_argument("native weapon query requires its winning byte-sized weapon type");
        // The equipped entry qualifies even while sheathed. Projected TES3
        // skill/type fields cannot substitute for the native WEAP category.
        return ESM4::nativeWeaponAnimationType(true, true,
            std::bit_cast<std::int8_t>(static_cast<std::uint8_t>(weapon->mData.type)));
    }

    OblivionNativeIdleSelection World::prepareOblivionGetUpIdle(const Ptr& actor) const
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !mOblivionCombat || !mOblivionAi || actor.isEmpty())
            throw std::invalid_argument("native GetUp selection requires its actor services");
        const bool player = actor == getPlayerConstPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto subject = oblivionActorQuerySubject(key);
        const auto* values = mOblivionCombat->findActorValues(key);
        if (!subject || *subject != actor || !values || values->mProcess != ESM4::ActorValueProcess::Active
            || values->mOwner != (player ? ESM4::ActorValueOwner::Player : ESM4::ActorValueOwner::NonPlayer)
            || (!player && values->mBase != nativeActorBase(actor)) || !actor.getRefData().getCustomData())
            throw std::invalid_argument("native GetUp selection requires a resident active actor view");
        std::string_view model;
        if (player)
        {
            // Actor values use the mutable player-base mechanics proxy. The
            // model belongs to the authored NPC resolved by the World.
            const auto authored = getOblivionReferenceBaseKey(key);
            const auto* base = authored ? mStore.search<ESM4::Npc>(*authored) : nullptr;
            if (!base || !base->mIsTES4) throw std::invalid_argument("native GetUp Player base is unavailable");
            model = base->mModel.getOriginal();
        }
        else if (actor.getType() == ESM::REC_NPC_4)
        {
            const auto* base = MWClass::ESM4Npc::getTraitsRecord(actor);
            if (!base || !base->mIsTES4) throw std::invalid_argument("native GetUp NPC traits are unavailable");
            model = base->mModel.getOriginal();
        }
        else if (actor.getType() == ESM::REC_CREA4)
            model = actor.get<ESM4::Creature>()->mBase->mModel.getOriginal();
        else throw std::invalid_argument("native GetUp selection requires a native actor class");
        const auto index = buildOblivionNativeIdleIndex(mStore);
        const ESM4::NativeIdleSelector selector(index.mNodes, index.mBanks);
        OblivionNativeIdleSelection result;
        result.mActor = key;
        result.mActorModel = model;
        result.mExpectedRandomState = result.mNextRandomState = mOblivionCombat->combatRandomState();
        MWMechanics::OblivionAiService::DialogueConditionInputs inputs;
        inputs.mRandomDraw = [&]() -> unsigned {
            if (result.mRandomDraws == std::numeric_limits<std::uint32_t>::max())
                throw std::invalid_argument("native idle random draw count overflow");
            const auto draw = ESM4::combatRandomDraw(result.mNextRandomState);
            result.mNextRandomState = draw.mNextState;
            ++result.mRandomDraws;
            return draw.mValue;
        };
        const auto* selected = selector.select(model, [&](const ESM4::IdleAnimation& idle) {
            const auto condition = mOblivionAi->evaluateNativeIdleConditions(actor, idle.mConditions, inputs);
            if (condition == ESM4::ConditionResult::MissingContext || condition == ESM4::ConditionResult::Unsupported)
                throw OblivionGetUpConditionUnavailable(
                    "native GetUp reached an unavailable IDLE condition: " + idle.mEditorId);
            return condition == ESM4::ConditionResult::True;
        });
        if (selected)
        {
            const auto idleKey = mStore.get<ESM4::IdleAnimation>().findFormKey(ESM::RefId(selected->mId));
            if (!idleKey) throw std::logic_error("native GetUp selected an unindexed record");
            result.mIdle = *idleKey;
            result.mModel = selected->mModel.getOriginal();
        }
        return result;
    }

    MWRender::NativeIdleResourceCache& World::oblivionIdleResourceCache() const
    {
        if (!mResourceSystem) throw std::invalid_argument("Native idle cache requires its resource service");
        if (!mOblivionIdleResourceCache)
            mOblivionIdleResourceCache = std::make_shared<MWRender::NativeIdleResourceCache>(*mResourceSystem);
        return *mOblivionIdleResourceCache;
    }

    std::size_t World::updateOblivionPendingGetUpLoads(SceneUtil::WorkQueue& queue)
    {
        if (!mOblivionCombat || !mResourceSystem
            || (mRetainedSimulation && !mRetainedSimulation->mDetached)) return 0;
        const auto identity = mOblivionCombat->getUpLoadIdentity().lock();
        if (!mOblivionGetUpLoads || mOblivionGetUpLoads->mIdentity.lock() != identity)
        {
            auto loads = std::make_shared<OblivionGetUpLoads>();
            loads->mIdentity = identity;
            mOblivionGetUpLoads = std::move(loads);
        }
        auto& jobs = mOblivionGetUpLoads->mJobs;
        for (auto it = jobs.begin(); it != jobs.end();)
        {
            const auto graph = mOblivionCombat->getUpPlaybacks().find(it->first.first);
            bool retained = false;
            if (graph != mOblivionCombat->getUpPlaybacks().end())
                if (const auto pending = graph->second.mPendingRequests.find(it->first.second);
                    pending != graph->second.mPendingRequests.end())
                    retained = pending->second == it->second->mSource && pending->second.mLoadPending;
            if (retained) ++it;
            else { it->second->abort(); it = jobs.erase(it); }
        }
        for (const auto& [actor, graph] : mOblivionCombat->getUpPlaybacks())
        {
            const auto* values = mOblivionCombat->findActorValues(actor);
            if (!values || values->mProcess == ESM4::ActorValueProcess::Low) continue;
            for (const auto& [request, pending] : graph.mPendingRequests)
            {
                const OblivionGetUpLoads::Key key{actor, request};
                if (!pending.mLoadPending || jobs.contains(key)) continue;
                osg::ref_ptr<OblivionGetUpLoads::Job> job = new OblivionGetUpLoads::Job(
                    *mResourceSystem, pending, mOblivionGetUpLoads->mCompletion);
                jobs.emplace(key, job);
                try { queue.addWorkItem(job); }
                catch (...) { jobs.erase(key); throw; }
            }
        }
        std::size_t admitted = 0;
        // Snapshot completion order under the same lock used by workers. A
        // lower-order result not yet signalled by WorkQueue must precede later
        // results; actor/request IDs never define cache reconciliation order.
        std::vector<decltype(jobs.begin())> completed;
        {
            const std::lock_guard lock(mOblivionGetUpLoads->mCompletion->mMutex);
            for (auto it = jobs.begin(); it != jobs.end(); ++it)
                if (it->second->mOrder != std::numeric_limits<std::uint64_t>::max()) completed.push_back(it);
            std::sort(completed.begin(), completed.end(), [](const auto& a, const auto& b) {
                return a->second->mOrder < b->second->mOrder;
            });
        }
        for (auto it : completed)
        {
            const auto& job = *it->second;
            if (!job.isDone()) break;
            const auto& [actor, request] = it->first;
            const auto* values = mOblivionCombat->findActorValues(actor);
            if (!values || values->mProcess == ESM4::ActorValueProcess::Low) continue;
            MWMechanics::OblivionCombatService::GetUpPlaybackUpdate next;
            next.mPlayback = *mOblivionCombat->getUpPlayback(actor);
            next.mIdle = mOblivionCombat->getUpIdle(actor);
            next.mClock = mOblivionCombat->findAnimationClock(actor);
            next.mKnockedState = values->mProcessKnockedState;
            next.mAction = values->mProcessAction;
            const auto random = mOblivionCombat->combatRandomState();
            next.mRandom = {random, random, 0};
            auto& graph = next.mPlayback;
            std::shared_ptr<const OblivionGetUpResources> resources = mOblivionGetUpResources;
            if (job.mResult)
            {
                auto loaded = oblivionIdleResourceCache().publishLoaded(job.mSource.mModel, *job.mResult);
                auto staged = resources ? std::make_shared<OblivionGetUpResources>(*resources)
                                        : std::make_shared<OblivionGetUpResources>();
                staged->mCache = mOblivionIdleResourceCache;
                auto& infos = staged->mLoadedInfos[actor];
                std::uint64_t resource = 0;
                for (const auto& [id, info] : infos)
                    if (info == loaded)
                    {
                        if (resource)
                            throw std::invalid_argument("GetUp delivery has ambiguous restored Info identities");
                        resource = id;
                    }
                ESM4::RuntimeGetUpIdle selected{job.mSource.mBase, job.mSource.mIdle,
                    job.mSource.mActorModel, job.mSource.mModel, getUpResourceHash(loaded->fileHash())};
                if (!resource)
                {
                    if (graph.mNextIdentity == std::numeric_limits<std::uint64_t>::max())
                        throw std::overflow_error("GetUp resource identity exhausted");
                    resource = graph.mNextIdentity++;
                    graph.mResources.emplace(resource, selected);
                    staged->mGraphs[actor].emplace(resource, loaded->retainSourceArtifact());
                    infos.emplace(resource, loaded);
                }
                for (auto* slot : {&graph.mRequests.mPrimary, &graph.mRequests.mSecondary,
                         &graph.mRequests.mRetired[0], &graph.mRequests.mRetired[1]})
                    if (*slot && (*slot)->mIdentity == request)
                    {
                        (*slot)->mResource = resource;
                        (*slot)->mStatus = 1;
                    }
                if (selected != graph.mResources.at(resource)) graph.mRequestSelections.emplace(request, selected);
                graph.mPendingRequests.erase(request);
                resources = std::move(staged);
            }
            else
            {
                // Actual native completion removes outstanding ownership even
                // when no Info arrives. The status0 request itself survives.
                if (job.mError)
                {
                    try { std::rethrow_exception(job.mError); }
                    catch (const std::exception& error)
                    { Log(Debug::Warning) << "Native GetUp load failed: " << job.mSource.mModel << ": " << error.what(); }
                    catch (...) { Log(Debug::Warning) << "Native GetUp load failed: " << job.mSource.mModel; }
                }
                graph.mPendingRequests.at(request).mLoadPending = false;
            }
            auto state = mOblivionCombat->prepareGetUpPlayback(actor, std::move(next));
            // A failed preparation/publication retains the completed job; it
            // must not resubmit IO or clear outstanding ownership for a retry.
            if (!state || !state->commit()) break;
            mOblivionGetUpResources.swap(resources);
            jobs.erase(it);
            ++admitted;
        }
        return admitted;
    }

    Nif::NiTransform World::oblivionRecoveryPlacement(const Ptr& actor) const
    {
        if (actor.getType() == ESM::REC_CREA4)
        {
            const auto placement = ESM4::creaturePlacementRoot(actor.getRefData().getPosition(),
                actor.getCellRef().getScale(), actor.get<ESM4::Creature>()->mBase->mBaseScale);
            if (placement) return *placement;
        }
        if (actor.getType() == ESM::REC_NPC_4)
        {
            const auto placement = MWRender::resolveOblivionActorDropPlacement(actor, mStore);
            if (placement) return *placement;
        }
        if (mPlayer && actor == mPlayer->getPlayer())
        {
            const auto base = getOblivionReferenceBaseKey(ESM::FormKey::dynamic("player", 1));
            const auto* npc = base ? mStore.search<ESM4::Npc>(*base) : nullptr;
            const auto* race = npc ? mStore.get<ESM4::Race>().search(npc->mRace) : nullptr;
            if (npc && race)
            {
                const bool female = npc->mBaseConfig.tes4.flags & ESM4::Npc::TES4_Female;
                const auto placement = ESM4::npcPlacementRoot(actor.getRefData().getPosition(), actor.getCellRef().getScale(),
                    ESM4::NpcPlacementMorphology{female ? race->mWeightFemale : race->mWeightMale,
                        female ? race->mHeightFemale : race->mHeightMale});
                if (placement) return *placement;
            }
        }
        throw std::invalid_argument("recovery requires native actor placement");
    }

    bool World::updateOblivionActorRecovery(MWRender::Animation& animation, const Ptr& actor, float duration)
    {
        if (!mOblivionCombat || actor.isEmpty() || animation.getPtr() != actor
            || !std::isfinite(duration) || duration < 0)
            throw std::invalid_argument("recovery requires its actor renderer and finite duration");
        if (mRetainedSimulation && !mRetainedSimulation->mDetached) return false;
        auto& service = *mOblivionCombat;
        const auto key = actor == getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
                                               : actor.getCellRef().getFormKey();
        const auto* values = service.findActorValues(key); const auto* life = service.findActorLife(key);
        if (!values || !life || values->mProcess == ESM4::ActorValueProcess::Low) return false;
        const bool dead = life->mPhase == ESM4::ActorLifePhase::Dead;
        const auto previousGraph = dead ? service.getUpPlayback(key) : std::nullopt;
        if (previousGraph && (!previousGraph->mResources.empty() || !previousGraph->mPendingRequests.empty()
                || previousGraph->mPhysicalHit))
        {
            MWMechanics::OblivionCombatService::GetUpPlaybackUpdate stopped;
            stopped.mPlayback.mNextIdentity = previousGraph->mNextIdentity;
            stopped.mKnockedState = 0; stopped.mAction = -1;
            stopped.mClock = service.findAnimationClock(key); stopped.mResetCombat = true;
            const auto random = service.combatRandomState(); stopped.mRandom = {random, random, 0};
            auto state = service.prepareGetUpPlayback(key, std::move(stopped));
            auto scene = animation.prepareNativeSequenceLayers({});
            auto resources = mOblivionGetUpResources ? std::make_shared<OblivionGetUpResources>(*mOblivionGetUpResources)
                                                   : std::make_shared<OblivionGetUpResources>();
            resources->mActors.erase(key); resources->mGraphs.erase(key); resources->mLoadedInfos.erase(key);
            if (!state || !scene || !state->isValid() || !scene->isValid())
                throw std::invalid_argument("recovery death cleanup changed during preparation");
            if (animation.hasPhysicalPose() && mPhysics && mPhysics->hasActorRagdoll(actor))
            {
                std::vector<NifBullet::RagdollNativeKnockdownControllerSetupRequest> down;
                for (const auto& body : mPhysics->actorRagdollDefinition(actor).mBodies)
                    down.push_back({body.mNodeRecord, {}, .1f});
                mPhysics->prepareActorRagdollKnockdownControllerSetup(actor, down, {0, .1f});
            }
            if (!state->commit() || !scene->commit()) throw std::logic_error("recovery death cleanup publication changed");
            mOblivionGetUpResources = std::move(resources);
            values = service.findActorValues(key); life = service.findActorLife(key);
            if (!values || !life) throw std::logic_error("death cleanup lost actor authority");
        }
        const auto fatigue = actor == getPlayerPtr() ? service.getPlayerValue(10) : service.getNonPlayerValue(actor, 10);
        const auto paralysis = service.getProcessParalysis(key);
        auto raw = service.getProcessKnockedState(key);
        const auto hitGraph = service.getUpPlayback(key);
        const bool physicalHit = hitGraph && hitGraph->mPhysicalHit;
        const bool pendingHit = physicalHit && !hitGraph->mPhysicalHit->mApplied;
        if (!dead && (raw == 1 || raw == 2) && !physicalHit) return false;
        // Initial restore is observational. A pending contact must retain its
        // exact saved owner until the first advancing frame applies the force.
        if (pendingHit && duration == 0) return true;
        // A sleeper already has an authored full-body furniture pose.
        const bool scriptDown = mOblivionScriptManager && mOblivionScriptManager->isUnconscious(key)
            && getOblivionSitting(key, actor) != 1;
        const bool incapacitated = dead || scriptDown || ESM4::requiresIncapacitation(fatigue, paralysis != 0,
            life->mPhase == ESM4::ActorLifePhase::EssentialUnconscious);
        if (!raw && !incapacitated) return false;
        const auto previous = service.actorRagdoll(key);
        if (duration == 0 && !previous && (dead || !raw)) return false;
        if (!animation.hasPhysicalPose() && (previous || pendingHit || dead || (raw == 0 && incapacitated)))
        {
            if (!mPhysics) throw std::invalid_argument("recovery requires World physics");
            auto model = previous ? VFS::Path::Normalized(previous->mModel) : actor.getClass().getCorrectedModel(actor);
            if (!previous && actor == getPlayerPtr() && actor.getType() == ESM::REC_NPC_
                && !actor.get<ESM::NPC>()->mBase->mModel.empty())
                model = Misc::ResourceHelpers::correctActorModelPath(
                    Misc::ResourceHelpers::correctMeshPath(actor.get<ESM::NPC>()->mBase->mModel.getNormalized()),
                    mResourceSystem->getVFS());
            // A save can outlive the archive that supplied a corpse's skeleton. Keep its
            // last physical pose for that asset and use the ordinary death presentation
            // while a different NIF wins. Compare before constructing a bound ragdoll.
            if (dead && previous && previous->mBase == values->mBase
                && previous->mAssetHash != Misc::StringUtils::toHex(mResourceSystem->getNifFileManager()->get(model)->mHash))
                return false;
            const auto source = animation.captureNativePhysicalSource(model);
            if (dead && !source) return false; // Retain legacy death handling for models without physical bodies.
            if (!source || source->definition()->mBodies.empty())
                throw std::invalid_argument("recovery requires the rendered actor's physical NIF");
            const auto placement = oblivionRecoveryPlacement(actor);
            const auto& configuration = getOblivionPhysicalBlendConfiguration();
            std::vector<std::uint32_t> filters;
            for (const auto& body : source->definition()->mBodies)
                filters.push_back(body.mInfoFilter.mLayer | (std::uint32_t(body.mInfoFilter.mFlags) << 8)
                    | (std::uint32_t(body.mInfoFilter.mGroup) << 16));
            auto definition = std::make_shared<const NifBullet::ActorRagdollDefinition>(
                NifBullet::ragdollDefinitionWithNativeScaledProperties(
                    NifBullet::ragdollDefinitionWithNativeLinkedBlendState(*source->definition(), filters,
                        configuration.mPostLink), placement.mScale));
            const std::weak_ptr<const char> worldIdentity = mOblivionRestoreIdentity;
            const auto actorIdentity = actor.getRefData().prepareRuntimeIdentity();
            auto renderer = animation.prepareNativeScene(*definition, placement,
                [this, worldIdentity, actorIdentity, definition, placement](const Ptr& owner, const auto&, unsigned) {
                    MWRender::Animation::NativeSceneFrame frame; frame.mPlacement = placement;
                    if (worldIdentity.expired() || actorIdentity.expired() || !mPhysics
                        || !mPhysics->hasActorRagdoll(owner)) return frame;
                    frame.mPlacement = oblivionRecoveryPlacement(owner);
                    if (frame.mPlacement.mScale != placement.mScale)
                        throw std::invalid_argument("physical recovery actor scale changed");
                    const auto time = mOblivionCombat->actorManagerTime();
                    const auto dt = mOblivionPhysicalFrameSeconds;
                    const auto bodies = mPhysics->captureActorRagdoll(owner);
                    const auto blends = mPhysics->captureActorRagdollBlendStates(owner);
                    frame.mCollision = [this, owner, definition, bodies, blends, time, dt](std::uint32_t node,
                        const Nif::NiTransform& animated) {
                        using Result = SceneUtil::NifSceneTraversal::CollisionResult;
                        const auto body = std::find_if(definition->mBodies.begin(), definition->mBodies.end(),
                            [&](const auto& value) { return value.mNodeRecord == node; });
                        if (body == definition->mBodies.end()) return Result{};
                        auto matrix = animated.mRotation.toOsgMatrix(); matrix.setTrans(animated.mTranslation);
                        matrix = SceneUtil::rigidActorWorldPose(matrix);
                        if (dt > 0 && body->mBlend)
                        {
                            mPhysics->advanceActorRagdollPhysicalNodeControllers(owner, node, time);
                            const auto published = mPhysics->updateActorRagdollBlendSceneNode(owner, node, matrix, dt, 0);
                            if (published)
                            {
                                Result result{published->mCollisionFlags, {}};
                                if (published->mSceneTarget)
                                {
                                    auto target = animated; target.mTranslation = published->mSceneTarget->getTrans();
                                    for (unsigned i = 0; i < 3; ++i) for (unsigned j = 0; j < 3; ++j)
                                        target.mRotation.mValues[i][j] = (*published->mSceneTarget)(j, i);
                                    result.mPhysicalTarget = target;
                                }
                                return result;
                            }
                            return Result{};
                        }
                        // Paused frames project the saved pose/gains without
                        // advancing controllers or writing physical velocities.
                        const auto current = std::find_if(bodies.begin(), bodies.end(),
                            [&](const auto& value) { return value.mRecord == body->mRecord; });
                        if (current == bodies.end()) throw std::invalid_argument("recovery lost a physical body");
                        const auto q = current->mPose.getRotation(); const auto p = current->mPose.getOrigin();
                        NifBullet::RagdollNativeTargetPose physical{{float(p.x() / NifBullet::RagdollNativeLengthScale),
                            float(p.y() / NifBullet::RagdollNativeLengthScale), float(p.z() / NifBullet::RagdollNativeLengthScale)},
                            {float(q.x()), float(q.y()), float(q.z()), float(q.w())}};
                        physical = NifBullet::ragdollNativeSceneTargetFromBodyPose(physical, *body);
                        auto projected = NifBullet::ragdollBoneWorldFromNativePose(physical);
                        auto flags = body->mCollisionFlags;
                        const auto blend = std::find_if(blends.begin(), blends.end(),
                            [&](const auto& value) { return value.mBodyRecord == body->mRecord; });
                        if (blend != blends.end())
                        {
                            flags = blend->mCollisionFlags;
                            if (blend->mGains.mHierarchy >= 1) return Result{flags, {}};
                            if (blend->mGains.mHierarchy > 0)
                                projected = NifBullet::ragdollNativeBlendPoseTargets(physical, matrix,
                                    blend->mGains.mHierarchy, flags).mSceneTarget;
                        }
                        auto target = animated; target.mTranslation = projected.getTrans();
                        for (unsigned i = 0; i < 3; ++i) for (unsigned j = 0; j < 3; ++j)
                            target.mRotation.mValues[i][j] = projected(j, i);
                        return Result{flags, target};
                    };
                    return frame;
                }, mRendering ? mRendering->getLightRoot() : nullptr, animation.captureNativeAnimationDefaults(*source));
            const auto poses = NifBullet::ragdollBodyWorldPoses(*definition, renderer->initialBones(),
                Nif::NativeTransformPrecision::Single);
            // GetUp updates the same owned native filter words as Down.
            // Give fresh graphs a free nonzero group; snapshot restoration
            // below retains the saved words rather than allocating new IDs.
            NifBullet::RagdollInternalCollisionFilter internal;
            std::set<std::uint16_t> usedGroups;
            for (const auto& owner : mPhysics->actorRagdollOwners())
            {
                const auto ownerKey = owner == getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
                                                              : owner.getCellRef().getFormKey();
                if (const auto cached = service.actorRagdoll(ownerKey); cached && cached->mInternalFilters)
                    for (const auto& filter : *cached->mInternalFilters)
                        usedGroups.insert(static_cast<std::uint16_t>(filter.mPackedFilter >> 16));
            }
            internal.mSystemGroup = 10;
            while (usedGroups.contains(internal.mSystemGroup))
            {
                internal.mSystemGroup = NifBullet::nextRagdollSystemGroup(internal.mSystemGroup);
                if (internal.mSystemGroup == 10) throw std::overflow_error("recovery collision groups exhausted");
            }
            auto bodies = mPhysics->prepareActorRagdoll(actor, *definition, NifBullet::RagdollNativeLengthScale,
                poses, MWPhysics::CollisionType_Actor,
                MWPhysics::CollisionType_World | MWPhysics::CollisionType_HeightMap | MWPhysics::CollisionType_Actor,
                &internal, MWPhysics::ActorRagdollCapsulePolicy::Retain);
            if (previous)
                MWPhysics::restoreNativeActorRagdollSnapshot(bodies->physics(), *previous, values->mBase,
                    model.value(), *definition);
            else if (!pendingHit)
            {
                std::vector<NifBullet::RagdollNativeKnockdownControllerSetupRequest> down;
                for (std::size_t i = 0; i < definition->mBodies.size(); ++i)
                    down.push_back({definition->mBodies[i].mNodeRecord, {},
                        ESM4::physicalBlendDurationForFilter(configuration.mDurations, filters[i], false)});
                const auto& profile = configuration.mProfiles.mDefault;
                bodies->physics().prepareNativeKnockdownControllerSetup(down,
                    {profile.mPassOutForce, profile.mPassOutTime});
            }
            if (pendingHit)
            {
                const auto hit = MWPhysics::prepareNativeActorPhysicalHitSnapshot(
                    MWPhysics::captureNativeActorRagdollSnapshot(bodies->physics(), values->mBase, model.value(), *definition),
                    *definition, *hitGraph->mPhysicalHit);
                MWPhysics::restoreNativeActorRagdollSnapshot(bodies->physics(), hit, values->mBase, model.value(), *definition);
            }
            auto cache = service.prepareActorRagdollUpdate(key, previous,
                MWPhysics::captureNativeActorRagdollSnapshot(bodies->physics(), values->mBase, model.value(), *definition));
            MWMechanics::OblivionCombatService::GetUpPlaybackUpdate entering;
            entering.mPlayback = service.getUpPlayback(key).value_or(ESM4::RuntimeGetUpPlayback{});
            if (pendingHit) entering.mPlayback.mPhysicalHit->mApplied = true;
            entering.mClock = service.findAnimationClock(key);
            entering.mKnockedState = raw ? raw : (paralysis ? 3 : 4);
            entering.mAction = previous && !pendingHit ? values->mProcessAction : std::optional<std::int16_t>(-1);
            entering.mResetCombat = true;
            const auto random = service.combatRandomState(); entering.mRandom = {random, random, 0};
            auto state = dead ? nullptr : service.prepareGetUpPlayback(key, std::move(entering));
            auto* peer = animation.getPlaybackPeer();
            auto first = peer ? peer->prepareNativeSequenceLayers({}) : nullptr;
            if ((!dead && (!state || !state->isValid())) || !cache || !cache->isValid()
                || !renderer->isValid() || !bodies->isValid() || (peer && (!first || !first->isValid())))
                throw std::invalid_argument("recovery body changed during preparation");
            if (!bodies->commit() || !animation.commitNativeScene(*renderer) || !cache->commit()
                || (!dead && !state->commit()))
                throw std::logic_error("recovery body publication changed");
            if (first && !first->commit()) throw std::logic_error("recovery first-person reset changed");
            raw = service.getProcessKnockedState(key);
            Log(Debug::Verbose) << (dead ? "M15 death body admitted: actor=" : "M15 recovery body admitted: actor=")
                                << key.serialize()
                                << " state=" << unsigned(raw) << " restored=" << bool(previous);
        }
        // A corpse keeps its physical owner and saved blend state, without a
        // recovery graph or any route back into GetUp selection.
        if (dead) return false;
        if (pendingHit && !service.getUpPlayback(key)->mPhysicalHit->mApplied)
        {
            // A recovered actor can retain its physical renderer/body. Reuse
            // that owner for the next contact instead of admitting another rig.
            if (!mPhysics || !previous || !mPhysics->hasActorRagdoll(actor))
                throw std::invalid_argument("physical hit lost its existing body");
            const auto definition = mPhysics->actorRagdollDefinition(actor);
            auto hit = MWPhysics::prepareNativeActorPhysicalHitSnapshot(
                mPhysics->captureActorRagdollSnapshot(actor, values->mBase, previous->mModel),
                definition, *hitGraph->mPhysicalHit);
            auto cache = service.prepareActorRagdollUpdate(key, previous, hit);
            MWMechanics::OblivionCombatService::GetUpPlaybackUpdate applied;
            applied.mPlayback = *hitGraph; applied.mPlayback.mPhysicalHit->mApplied = true;
            applied.mClock = service.findAnimationClock(key); applied.mKnockedState = raw;
            applied.mAction = -1; applied.mResetCombat = true;
            const auto random = service.combatRandomState(); applied.mRandom = {random, random, 0};
            auto state = service.prepareGetUpPlayback(key, std::move(applied));
            auto scene = animation.prepareNativeSequenceLayers({});
            auto* peer = animation.getPlaybackPeer();
            auto first = peer ? peer->prepareNativeSequenceLayers({}) : nullptr;
            if (!state || !state->isValid() || !cache || !cache->isValid() || !scene || !scene->isValid()
                || (peer && (!first || !first->isValid())))
                throw std::invalid_argument("physical hit body changed during preparation");
            mPhysics->restoreActorRagdollSnapshot(actor, hit, values->mBase, previous->mModel);
            if (!cache->commit() || !state->commit() || !scene->commit() || (first && !first->commit()))
                throw std::logic_error("physical hit publication changed");
        }
        if (raw == 4 || (raw == 2 && duration > 0))
        {
            const auto snapshot = service.actorRagdoll(key);
            if (!snapshot || !mPhysics) throw std::invalid_argument("knockdown has no physical owner");
            const auto source = animation.captureNativePhysicalSource(VFS::Path::toNormalized(snapshot->mModel));
            if (!source) throw std::invalid_argument("knockdown lost its rendered source");
            const auto root = NifBullet::loadActorRagdollRootBlend(*mResourceSystem->getNifFileManager()->get(source->model()),
                source->reactionRootRecord());
            std::optional<float> gain;
            if (root)
                for (const auto& blend : mPhysics->captureActorRagdollBlendStates(actor))
                    if (blend.mBodyRecord == root->mBodyRecord) gain = blend.mGains.mHierarchy;
            if (ESM4::knockdownBlendEntryReady(source->reactionRootRecord().has_value(), gain))
            {
                const auto next = raw == 2 ? 1 : 3;
                service.setProcessKnockedState(key, next);
                Log(Debug::Verbose) << "M15 recovery transition: actor=" << key.serialize()
                                    << " from=" << unsigned(raw) << " to=" << next;
                raw = next;
            }
        }
        if (raw == 1 && physicalHit && duration > 0)
        {
            const auto action = ESM4::resolvePhysicalHitRecovery({hitGraph->mPhysicalHit->mStartedHour,
                getTimeStamp().getHour(), mTimeManager->getGameTimeScale(), fatigue, paralysis != 0});
            std::optional<float> height;
            if (action == ESM4::PhysicalHitRecoveryAction::CheckRootHeight)
                if (const auto bone = animation.captureNativeNodeWorldPose("Bip01 NonAccum",
                        oblivionRecoveryPlacement(actor)))
                    height = bone->mTranslation.z() - actor.getRefData().getPosition().pos[2];
            if (action == ESM4::PhysicalHitRecoveryAction::GetUp
                || (action == ESM4::PhysicalHitRecoveryAction::CheckRootHeight
                    && ESM4::physicalHitRootHeightReady(height)))
                service.setProcessKnockedState(key, 3); // Existing selector observes native GetUp state3.
        }
        if (duration > 0 && (raw == 1 || raw == 3)
            && life->mPhase == ESM4::ActorLifePhase::EssentialUnconscious)
        {
            const bool essential = actor.getClass().isEssential(actor);
            const auto settings = resolveOblivionEssentialRecoverySettings(mStore);
            const bool recovered = actor == getPlayerPtr()
                ? service.advancePlayerEssentialRecovery(*mPlayer, duration, raw, essential, settings, getGodModeState())
                : service.advanceNonPlayerEssentialRecovery(actor, duration, raw, essential, settings);
            if (recovered)
                Log(Debug::Verbose) << "M15 essential recovery completed: actor=" << key.serialize()
                                    << " phase=" << unsigned(service.findActorLife(key)->mPhase);
        }
        if (advanceOblivionGetUpPlayback(animation, actor, duration)) return true;
        service.advanceAnimationClock(key, duration);
        return true;
    }

    bool World::advanceOblivionGetUpPlayback(MWRender::Animation& animation, const Ptr& actor, float duration)
    {
        if (!mOblivionCombat || actor.isEmpty() || animation.getPtr() != actor
            || !std::isfinite(duration) || duration < 0)
            throw std::invalid_argument("GetUp frame requires its actor renderer and finite duration");
        if (mRetainedSimulation && !mRetainedSimulation->mDetached) return false;
        auto& service = *mOblivionCombat;
        const auto key = actor == getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
                                               : actor.getCellRef().getFormKey();
        const auto* values = service.findActorValues(key);
        const auto* life = service.findActorLife(key);
        if (!values || !life || values->mProcess == ESM4::ActorValueProcess::Low) return false;
        const auto raw = service.getProcessKnockedState(key);
        if (raw != 3 && raw != 5 && raw != 6) return false;
        const auto savedGraph = service.getUpPlayback(key);
        if (duration == 0 && !savedGraph) return false;
        const float fatigue = actor == getPlayerPtr() ? service.getPlayerValue(10) : service.getNonPlayerValue(actor, 10);
        const bool incapacitated = (mOblivionScriptManager && mOblivionScriptManager->isUnconscious(key))
            || ESM4::requiresIncapacitation(fatigue, service.getProcessParalysis(key) != 0,
            life->mPhase == ESM4::ActorLifePhase::EssentialUnconscious);
        MWMechanics::OblivionCombatService::GetUpPlaybackUpdate next;
        next.mPlayback = savedGraph.value_or(ESM4::RuntimeGetUpPlayback{});
        next.mKnockedState = raw; next.mAction = values->mProcessAction;
        next.mResetCombat = service.findMeleeState(key) != nullptr;
        const float previousClock = service.animationClock(key);
        next.mClock = duration > 0 ? std::optional(ESM4::advanceMeleeAnimationClock(previousClock, duration))
                                  : service.findAnimationClock(key);
        const auto seed = service.combatRandomState(); next.mRandom = {seed, seed, 0};
        auto& graph = next.mPlayback;
        auto resources = mOblivionGetUpResources ? std::make_shared<OblivionGetUpResources>(*mOblivionGetUpResources)
                                               : std::make_shared<OblivionGetUpResources>();
        resources->mCache = mOblivionIdleResourceCache;
        const auto allocate = [&]() {
            if (graph.mNextIdentity == std::numeric_limits<std::uint64_t>::max())
                throw std::overflow_error("GetUp identity exhausted");
            return graph.mNextIdentity++;
        };
        const auto metadata = [&](std::uint64_t resource) -> const SceneUtil::ControllerSequenceMetadata& {
            return resources->mGraphs.at(key).at(resource)->metadata();
        };
        const auto textKeys = [](const auto& source) {
            std::vector<ESM4::MeleeTextKey> result;
            for (const auto& [time, text] : source.mTextKeys) result.push_back({time, text});
            return result;
        };
        const auto retire = [&](std::uint64_t id) {
            if (!id) return;
            auto& sequence = graph.mSequences.at(id);
            if (sequence.mState.mInactive || sequence.mState.mRetirement) return;
            const auto& source = metadata(sequence.mResource);
            sequence.mState = ESM4::retireNativeClampSequence(sequence.mState, source.mFrequency,
                ESM4::meleeBlendDuration({}, ESM4::meleeBlendFrames(textKeys(source)), .1f),
                sequence.mTransitionFrame);
            if (graph.mResidentSequence == id) graph.mResidentSequence = 0;
        };
        bool startPhysical = false;
        float startKey = 0;
        const auto legacy = raw == 5 && !service.getUpPlayback(key) ? service.getUpIdle(key) : std::nullopt;
        if (duration > 0 && ((!incapacitated && raw == 3) || (raw == 5 && !graph.mRequests.mPrimary && legacy)))
        {
            OblivionNativeIdleSelection selected{key, {}, {}, {}, seed, seed, 0};
            if (legacy)
                selected = {key, legacy->mActorModel, legacy->mIdle, legacy->mModel, seed, seed, 0};
            else
            {
                try
                {
                    selected = prepareOblivionGetUpIdle(actor);
                }
                catch (const OblivionGetUpConditionUnavailable& error)
                {
                    // Use the existing recovery without a selected idle. Keep
                    // the actor's condition failure from aborting world updates.
                    Log(Debug::Warning) << "M15 GetUp actor=" << key.serialize() << ": " << error.what();
                }
            }
            next.mResetCombat = true; next.mAction = -1;
            next.mRandom = {selected.mExpectedRandomState, selected.mNextRandomState, selected.mRandomDraws};
            if (selected.mIdle.isNull()) next.mKnockedState = 0;
            else
            {
                const auto request = allocate();
                auto change = ESM4::replaceNativeIdleRequest(graph.mRequests, graph.mResidentSequence,
                    ESM4::makeNativeIdleRequest(request, 0));
                for (const auto& effect : change.mEffects)
                {
                    retire(effect.mRequest.mSequence);
                    if (effect.mKind != ESM4::NativeIdleRequestEffectKind::DestroyRequest) continue;
                    if (effect.mRequest.mSequence)
                    {
                        graph.mSequences.at(effect.mRequest.mSequence).mManaged = false;
                        if (graph.mCachedSequence == effect.mRequest.mSequence) graph.mCachedSequence = 0;
                    }
                    graph.mRequestSelections.erase(effect.mRequest.mIdentity);
                    graph.mPendingRequests.erase(effect.mRequest.mIdentity);
                }
                graph.mRequests = std::move(change.mSlots);
                const auto info = mOblivionIdleResourceCache ? mOblivionIdleResourceCache->find(selected.mModel) : nullptr;
                if (info)
                {
                    std::uint64_t resource = 0;
                    for (const auto& [id, held] : resources->mLoadedInfos[key])
                        if (held == info)
                        {
                            if (resource) throw std::invalid_argument("ambiguous GetUp loaded identity");
                            resource = id;
                        }
                    ESM4::RuntimeGetUpIdle binding{values->mBase, selected.mIdle, selected.mActorModel,
                        selected.mModel, getUpResourceHash(info->fileHash())};
                    if (!resource)
                    {
                        resource = allocate(); graph.mResources.emplace(resource, binding);
                        resources->mGraphs[key].emplace(resource, info->retainSourceArtifact());
                        resources->mLoadedInfos[key].emplace(resource, info);
                    }
                    graph.mRequests.mPrimary = ESM4::makeNativeIdleRequest(request, resource);
                    if (binding != graph.mResources.at(resource)) graph.mRequestSelections.emplace(request, binding);
                }
                else graph.mPendingRequests.emplace(request, ESM4::RuntimeGetUpPendingRequest{
                    values->mBase, selected.mIdle, selected.mActorModel, selected.mModel, true});
                next.mKnockedState = 5;
            }
        }
        else if (duration > 0 && raw == 5 && ESM4::nativeIdleRequestReady(graph.mRequests)
            && (!graph.mResidentSequence || (!graph.mSequences.at(graph.mResidentSequence).mState.mTiming.mEasing
                && !graph.mSequences.at(graph.mResidentSequence).mState.mRetirement)))
        {
            auto& request = *graph.mRequests.mPrimary;
            const auto& source = metadata(request.mResource);
            const auto keys = ESM4::reactionKeyTimes(textKeys(source));
            if (source.mCycleType != 2 || ESM4::nativeGetUpSequenceGroup(source.mSequenceName) != 2
                || keys.mMatchedCount != 2 || source.mFrequency <= 0)
                throw std::invalid_argument("GetUp requires a clamp SpecialIdle with Start/End keys");
            std::uint64_t sequence = graph.mCachedSequence;
            if (!sequence || graph.mSequences.at(sequence).mResource != request.mResource)
            {
                sequence = allocate();
                ESM4::RuntimeGetUpSequence created; created.mResource = request.mResource;
                graph.mSequences.emplace(sequence, std::move(created));
                graph.mCachedSequence = sequence;
            }
            auto& ni = graph.mSequences.at(sequence); ni.mState = {}; ni.mManaged = true;
            ni.mTransitionFrame.reset(); ni.mPoseSnapshot.reset();
            ni.mState.mTiming.mEasing = true;
            ni.mState.mTiming.mEaseEnd = ESM4::meleeBlendDuration({}, ESM4::meleeBlendFrames(textKeys(source)), .1f);
            if (ni.mState.mTiming.mEaseEnd <= 0) ni.mState.mTiming.mEasing = false;
            // Actor clocks use seconds; an authored nonzero KF start must not
            // add a dead interval before playback begins.
            ni.mState.mTiming.mOffset = source.mStartTime / source.mFrequency - previousClock;
            ni.mState.mTiming.mEaseStart = previousClock;
            ni.mState.mTiming.mEaseEnd += previousClock;
            ni.mState.mTiming.mLastInput = source.mStartTime / source.mFrequency;
            ni.mState.mTiming.mWeightedTime = ni.mState.mTiming.mOutputTime = source.mStartTime;
            const auto started = ESM4::startNativeIdleRequest(request, true, sequence, -1, 0);
            request = started.mRequest; next.mAction = started.mAction;
            graph.mResidentSequence = graph.mActionSequence = started.mActionSequence;
            next.mKnockedState = 6; next.mResetCombat = true;
            startPhysical = animation.hasPhysicalPose(); startKey = keys.mTimes[0];
        }
        else if (duration > 0 && raw == 5 && !graph.mRequests.mPrimary && !graph.mRequests.mSecondary)
            next.mKnockedState = 3;

        for (auto& [id, sequence] : graph.mSequences)
        {
            if (duration == 0 || sequence.mState.mInactive) continue;
            const auto& source = metadata(sequence.mResource);
            const auto keys = ESM4::reactionKeyTimes(textKeys(source));
            const std::array<float, 2> seconds{keys.mTimes[0] / source.mFrequency, keys.mTimes[1] / source.mFrequency};
            const auto retirement = ESM4::meleeBlendDuration({}, ESM4::meleeBlendFrames(textKeys(source)), .1f);
            sequence.mState = id == graph.mResidentSequence
                ? ESM4::advanceNativeResidentClampSequence(sequence.mState, previousClock, *next.mClock,
                    source.mFrequency, source.mStartTime, source.mStopTime, seconds, retirement,
                    false, sequence.mTransitionFrame)
                : ESM4::advanceNativeClampSequence(sequence.mState, *next.mClock, source.mFrequency,
                    source.mStartTime, source.mStopTime, seconds, retirement, false, sequence.mTransitionFrame);
            if (!sequence.mState.mTiming.mEasing)
            { sequence.mTransitionFrame.reset(); sequence.mPoseSnapshot.reset(); }
            if (sequence.mState.mRetirement || sequence.mState.mInactive)
                if (graph.mResidentSequence == id) graph.mResidentSequence = 0;
        }
        if (duration > 0 && graph.mRequests.mPrimary && graph.mRequests.mPrimary->mStatus == 2)
        {
            auto& request = *graph.mRequests.mPrimary;
            const auto done = ESM4::completeNativeIdleRequest(request,
                graph.mSequences.at(request.mSequence).mState.mInactive ? 0u : 1u, next.mAction.value_or(-1));
            request = done.mRequest; next.mAction = done.mAction;
            if (done.mCompleted) graph.mActionSequence = 0;
        }
        if (duration > 0 && raw == 6 && ESM4::nativeIdleRequestDone(graph.mRequests)) next.mKnockedState = 0;

        std::set<std::uint64_t> liveRequests, infos, usedResources;
        for (const auto* slot : {&graph.mRequests.mPrimary, &graph.mRequests.mSecondary,
                 &graph.mRequests.mRetired[0], &graph.mRequests.mRetired[1]})
            if (*slot)
            {
                liveRequests.insert((*slot)->mIdentity);
                if ((*slot)->mResource) infos.insert((*slot)->mResource);
            }
        std::erase_if(graph.mPendingRequests, [&](const auto& entry) { return !liveRequests.contains(entry.first); });
        std::erase_if(graph.mRequestSelections, [&](const auto& entry) { return !liveRequests.contains(entry.first); });
        std::erase_if(graph.mSequences, [&](const auto& entry) {
            if (entry.second.mManaged) return false;
            for (const auto* slot : {&graph.mRequests.mPrimary, &graph.mRequests.mSecondary,
                     &graph.mRequests.mRetired[0], &graph.mRequests.mRetired[1]})
                if (*slot && (*slot)->mSequence == entry.first) return false;
            return true;
        });
        usedResources = infos;
        for (const auto& [id, sequence] : graph.mSequences) usedResources.insert(sequence.mResource);
        std::erase_if(graph.mResources, [&](const auto& entry) { return !usedResources.contains(entry.first); });
        std::erase_if(resources->mGraphs[key], [&](const auto& entry) { return !usedResources.contains(entry.first); });
        std::erase_if(resources->mLoadedInfos[key], [&](const auto& entry) { return !infos.contains(entry.first); });
        resources->mActors.erase(key);
        std::vector<const MWRender::Animation::NativeIdleResource*> sources;
        std::vector<std::uint64_t> projecting;
        for (const auto& [id, sequence] : graph.mSequences)
            if (!sequence.mState.mInactive)
            {
                projecting.push_back(id); sources.push_back(resources->mGraphs.at(key).at(sequence.mResource).get());
            }
        auto bindings = animation.prepareNativeIdleSources(sources);
        if (!bindings) throw std::invalid_argument("GetUp cannot bind its actor scene");
        std::vector<MWRender::Animation::NativeSequenceLayer> layers;
        for (std::size_t i = 0; i < projecting.size(); ++i)
        {
            const auto& sequence = graph.mSequences.at(projecting[i]); const auto& timing = sequence.mState.mTiming;
            const auto& source = metadata(sequence.mResource);
            const auto ease = sequence.mState.mRetirement
                ? ESM4::sequenceBlendEase(*next.mClock, *sequence.mState.mRetirement->mStartClock,
                    timing.mEaseEnd, true)
                : timing.mEasing ? ESM4::sequenceBlendEase(*next.mClock, *timing.mEaseStart, timing.mEaseEnd, false) : 1.f;
            if (sequence.mPoseSnapshot)
                layers.push_back({bindings->group(i), MWRender::BlendMask_All, 0, 1, 1 - ease, false,
                    std::make_shared<const ESM4::RuntimeMeleePoseSnapshot>(*sequence.mPoseSnapshot)});
            const auto& bound = bindings->metadata(i);
            const MWMechanics::OblivionMeleeSequenceMetadata coordinates{bindings->group(i), source.mFrequency,
                source.mStartTime, source.mStopTime, bound.mTimelineStart, bound.mTimelineStop};
            layers.push_back({bindings->group(i), MWRender::BlendMask_All,
                coordinates.rendererTime(timing.mOutputTime), source.mWeight, ease});
        }
        for (auto& layer : layers) layer.mDefaultPose = animation.nativeSceneAnimationDefaults();
        auto scene = animation.prepareNativeSequenceLayers(layers, std::move(bindings));
        auto* peer = animation.getPlaybackPeer();
        auto first = peer ? peer->prepareNativeSequenceLayers({}) : nullptr;
        auto state = service.prepareGetUpPlayback(key, std::move(next));
        if (!scene || !state || !scene->isValid() || !state->isValid() || (peer && (!first || !first->isValid())))
            throw std::invalid_argument("GetUp frame changed during preparation");
        const auto publish = [&] {
            if (!state->commit() || !scene->commit()) throw std::logic_error("GetUp publication lost its prepared owner");
            if (first && !first->commit()) throw std::logic_error("GetUp first-person reset changed");
            std::shared_ptr<const OblivionGetUpResources> published = resources;
            mOblivionGetUpResources.swap(published);
        };
        if (startPhysical)
        {
            const auto previous = service.actorRagdoll(key);
            if (!previous || !mPhysics) throw std::invalid_argument("GetUp physical owner is missing");
            const auto source = animation.captureNativePhysicalSource(VFS::Path::toNormalized(previous->mModel));
            if (!source) throw std::invalid_argument("GetUp physical source changed");
            const auto plan = animation.captureNativeGetUpPlan(*source);
            const auto& configuration = getOblivionPhysicalBlendConfiguration();
            mPhysics->setupActorRagdollGetUpSnapshot(actor, values->mBase, previous->mModel, plan,
                configuration.mDurations, configuration.mPostLink, startKey, [&](const auto& snapshot) {
                    auto cache = service.prepareActorRagdollUpdate(key, previous, snapshot);
                    if (!cache || !cache->isValid() || !state->isValid() || !scene->isValid())
                        throw std::invalid_argument("GetUp body changed during preparation");
                    if (!cache->commit()) throw std::logic_error("GetUp body publication changed");
                    publish();
                });
        }
        else publish();
        if (service.getProcessKnockedState(key) != raw)
            Log(Debug::Verbose) << "M15 recovery transition: actor=" << key.serialize()
                                << " from=" << unsigned(raw)
                                << " to=" << unsigned(service.getProcessKnockedState(key))
                                << " action=" << service.getProcessAction(key);
        if (service.getProcessKnockedState(key) == 0 && animation.hasPhysicalPose())
            endOblivionActorPhysicalPose(animation, actor);
        return true;
    }

    struct World::PreparedOblivionGetUpIdle::Data
    {
        World* mWorld;
        std::weak_ptr<const char> mIdentity;
        std::uint64_t mClearGeneration;
        Ptr mActor;
        OblivionNativeIdleSelection mSelection;
        std::unique_ptr<MWRender::Animation::PreparedNativeIdleSource> mBinding;
        std::unique_ptr<MWMechanics::OblivionCombatService::PreparedGetUpIdle> mState;
        std::shared_ptr<const OblivionGetUpResources> mExpected;
        std::shared_ptr<const OblivionGetUpResources> mNext;
        bool mConsumed = false;
    };
    World::PreparedOblivionGetUpIdle::PreparedOblivionGetUpIdle(std::unique_ptr<Data> data)
        : mData(std::move(data)) {}
    World::PreparedOblivionGetUpIdle::~PreparedOblivionGetUpIdle() = default;
    const OblivionNativeIdleSelection& World::PreparedOblivionGetUpIdle::selection() const
    { return mData->mSelection; }
    bool World::PreparedOblivionGetUpIdle::isValid() const noexcept
    {
        const auto* data = mData.get();
        if (!data || data->mConsumed || data->mIdentity.expired() || !data->mState || !data->mBinding)
            return false;
        const auto& world = *data->mWorld;
        if (data->mIdentity.lock() != world.mOblivionRestoreIdentity
            || data->mClearGeneration != world.mOblivionClearGeneration
            || data->mExpected != world.mOblivionGetUpResources
            || (world.mRetainedSimulation && !world.mRetainedSimulation->mDetached)
            || !data->mState->isValid() || !data->mBinding->isValid()) return false;
        try
        {
            const auto subject = world.oblivionActorQuerySubject(data->mSelection.mActor);
            if (!subject || *subject != data->mActor || subject->isInCell() != data->mActor.isInCell()
                || (subject->isInCell() && subject->getCell() != data->mActor.getCell())) return false;
            // IDLE conditions also read draw/equipment/package/World inputs
            // outside actor values. Revalidate the result with the same local
            // CRT seed; this never consumes live RNG or acquires another KF.
            // Saved resource readmission deliberately does not run this path.
            const auto current = world.prepareOblivionGetUpIdle(data->mActor);
            const auto& selected = data->mSelection;
            return current.mActor == selected.mActor
                && getUpCString(current.mActorModel) == getUpCString(selected.mActorModel)
                && current.mIdle == selected.mIdle && getUpCString(current.mModel) == getUpCString(selected.mModel)
                && current.mExpectedRandomState == selected.mExpectedRandomState
                && current.mNextRandomState == selected.mNextRandomState
                && current.mRandomDraws == selected.mRandomDraws;
        }
        catch (...) { return false; }
    }
    bool World::PreparedOblivionGetUpIdle::commit() noexcept
    {
        if (!isValid() || !mData->mState->commit()) return false;
        mData->mWorld->mOblivionGetUpResources.swap(mData->mNext);
        mData->mConsumed = true;
        return true;
    }
    std::unique_ptr<World::PreparedOblivionGetUpIdle> World::prepareOblivionGetUpIdleRequest(
        MWRender::Animation& animation, const Ptr& actor)
    {
        const auto owner = animation.getPtr();
        if (owner != actor || owner.isInCell() != actor.isInCell()
            || (owner.isInCell() && owner.getCell() != actor.getCell()))
            throw std::invalid_argument("GetUp request requires its actor renderer");
        auto data = std::make_unique<PreparedOblivionGetUpIdle::Data>();
        data->mWorld = this; data->mIdentity = mOblivionRestoreIdentity;
        data->mClearGeneration = mOblivionClearGeneration; data->mActor = actor;
        data->mSelection = prepareOblivionGetUpIdle(actor);
        const auto& selected = data->mSelection;
        if (!selected.mIdle.isNull())
        {
            const auto resource = oblivionIdleResourceCache().acquire(selected.mModel);
            if (!resource) throw std::invalid_argument("Selected GetUp KF is unavailable or unsupported");
            data->mBinding = animation.prepareNativeIdleSource(*resource);
            if (!data->mBinding) throw std::invalid_argument("Selected GetUp KF cannot bind its actor scene");
            const auto* values = mOblivionCombat->findActorValues(selected.mActor);
            ESM4::RuntimeGetUpIdle idle{values->mBase, selected.mIdle,
                std::string(getUpCString(selected.mActorModel)), std::string(getUpCString(selected.mModel)),
                getUpResourceHash(resource->fileHash())};
            data->mState = mOblivionCombat->prepareGetUpIdle(selected.mActor, idle,
                {selected.mExpectedRandomState, selected.mNextRandomState, selected.mRandomDraws});
            if (!data->mState) throw std::logic_error("GetUp selection became stale during preparation");
            data->mExpected = mOblivionGetUpResources;
            auto next = data->mExpected ? std::make_shared<OblivionGetUpResources>(*data->mExpected)
                                      : std::make_shared<OblivionGetUpResources>();
            next->mCache = mOblivionIdleResourceCache;
            next->mActors.insert_or_assign(selected.mActor, std::pair{std::move(idle), resource});
            data->mNext = std::move(next);
        }
        // Null IDLE selections retain their staged random transition for the
        // caller's distinct reset path, but this ready-resource commit rejects them.
        return std::unique_ptr<PreparedOblivionGetUpIdle>(new PreparedOblivionGetUpIdle(std::move(data)));
    }

    std::shared_ptr<const World::OblivionGetUpResources> World::prepareOblivionGetUpResources(
        const ESM4::RuntimeState& state, const ESMStore* incoming) const
    {
        if (state.mNativeGetUpIdles.empty() && state.mNativeGetUpPlayback.empty()) return {};
        if (!mResourceSystem) throw std::invalid_argument("Saved GetUp has no resource service");
        auto result = std::make_shared<OblivionGetUpResources>();
        // Incoming resources belong to a staged simulation, not the current
        // live cache. Neither admission failure nor validation-only reads may
        // replace a resident info or constrain an otherwise valid incoming KF.
        result->mCache = std::make_shared<MWRender::NativeIdleResourceCache>(*mResourceSystem);
        const auto index = buildOblivionNativeIdleIndex(mStore);
        const auto lookup = [&]<class T>(const ESM::FormKey& key) -> const T* {
            if (incoming) if (const auto* record = incoming->search<T>(key)) return record;
            return mStore.search<T>(key);
        };
        const auto validateBinding = [&](const ESM::FormKey& actor, const auto& idle) {
            idle.validate();
            const auto* record = lookup.template operator()<ESM4::IdleAnimation>(idle.mIdle);
            if (!record || getUpCString(record->mModel.getOriginal()) != idle.mModel)
                throw std::invalid_argument("Saved GetUp IDLE differs from winning content");
            auto base = idle.mBase;
            if (actor == state.mPlayer.mReference)
            {
                const auto authored = mStore.findEsm4FormKey("Player");
                if (!authored) throw std::invalid_argument("Saved GetUp Player model has no authored NPC");
                base = *authored;
            }
            std::string_view model;
            if (const auto* npc = lookup.template operator()<ESM4::Npc>(base); npc && npc->mIsTES4)
                model = npc->mModel.getOriginal();
            else if (const auto* creature = lookup.template operator()<ESM4::Creature>(base))
                model = creature->mModel.getOriginal();
            else throw std::invalid_argument("Saved GetUp has no native actor model");
            if (getUpCString(model) != idle.mActorModel)
                throw std::invalid_argument("Saved GetUp actor model differs from winning content");
            const auto key = ESM4::nativeIdleModelKey(model);
            std::vector<std::size_t> pending;
            for (const auto& bank : index.mBanks)
                if (Misc::StringUtils::ciEqual(key, bank.mKey)) pending = bank.mRoots;
            bool member = false;
            while (!pending.empty())
            {
                const auto node = pending.back(); pending.pop_back();
                const auto& entry = index.mNodes.at(node);
                member |= entry.mRecord->mId == record->mId;
                pending.insert(pending.end(), entry.mChildren.begin(), entry.mChildren.end());
            }
            if (!member) throw std::invalid_argument("Saved GetUp IDLE is outside its actor model bank");
        };
        const auto acquire = [&](const ESM::FormKey& actor, const ESM4::RuntimeGetUpIdle& idle) {
            validateBinding(actor, idle);
            const auto resource = MWRender::Animation::acquireNativeIdleResource(*mResourceSystem, idle.mModel);
            if (!resource || getUpResourceHash(resource->fileHash()) != idle.mAssetHash)
                throw std::invalid_argument("Saved GetUp KF differs from acquired bytes");
            return resource;
        };
        for (const auto& [actor, idle] : state.mNativeGetUpIdles)
        {
            auto resource = acquire(actor, idle);
            // The legacy ready-resource profile owns its selected info. With
            // an explicit graph, request slots determine info ownership instead.
            if (!state.mNativeGetUpPlayback.contains(actor))
                resource = result->mCache->admit(idle.mModel, *resource);
            result->mActors.emplace(actor, std::pair{idle, std::move(resource)});
        }
        for (const auto& [actor, graph] : state.mNativeGetUpPlayback)
        {
            for (const auto& [id, idle] : graph.mResources)
                result->mGraphs[actor].emplace(id, acquire(actor, idle));
            for (const auto* slot : {&graph.mRequests.mPrimary, &graph.mRequests.mSecondary,
                     &graph.mRequests.mRetired[0], &graph.mRequests.mRetired[1]})
                if (*slot && (*slot)->mStatus != 0)
                {
                    const auto resource = (*slot)->mResource;
                    result->mLoadedInfos[actor].try_emplace(resource,
                        result->mCache->admit(graph.mResources.at(resource).mModel,
                            *result->mGraphs.at(actor).at(resource)));
                }
            for (const auto& [request, selection] : graph.mRequestSelections)
                acquire(actor, selection);
            // Pending provenance has no loaded bytes to audit. Admission must
            // not run selection, consume RNG or turn a queued/failed job into IO.
            for (const auto& [request, pending] : graph.mPendingRequests)
                validateBinding(actor, pending);
            for (const auto& [id, sequence] : graph.mSequences)
            {
                const auto& metadata = result->mGraphs.at(actor).at(sequence.mResource)->metadata();
                std::vector<ESM4::MeleeTextKey> keys;
                for (const auto& [time, text] : metadata.mTextKeys) keys.push_back({time, text});
                if (ESM4::nativeGetUpSequenceGroup(metadata.mSequenceName) != 2
                    || !ESM4::reactionKeyTimes(keys).mMatchedCount || metadata.mCycleType != 2
                    || !std::isfinite(metadata.mFrequency) || metadata.mFrequency <= 0
                    || !std::isfinite(metadata.mStartTime) || !std::isfinite(metadata.mStopTime)
                    || metadata.mStopTime < metadata.mStartTime
                    || !std::isfinite(metadata.mStopTime - metadata.mStartTime))
                    throw std::invalid_argument("Saved GetUp sequence has unsupported KF metadata");
            }
        }
        return result;
    }

    bool World::initializeOblivionNonPlayerActor(const Ptr& actor, ESM4::ActorValueProcess process, bool activate)
    {
        if (!mOblivionCombat || actor.isEmpty())
            return false;
        bool scaled;
        ESM::FormKey actorBase;
        if (actor.getType() == ESM::REC_NPC_4)
        {
            const auto* base = actor.get<ESM4::Npc>()->mBase;
            if (!base || !base->mIsTES4)
                return false;
            actorBase = base->mFormKey;
            scaled = (base->mBaseConfig.tes4.flags & ESM4::Npc::TES4_PCLevelOffset) != 0;
        }
        else if (actor.getType() == ESM::REC_CREA4)
        {
            const auto* base = actor.get<ESM4::Creature>()->mBase;
            if (!base || !base->mAttackReach)
                return false;
            actorBase = base->mFormKey;
            scaled = (base->mBaseConfig.tes4.flags & ESM4::Creature::TES4_PCLevelOffset) != 0;
        }
        else
            return false;
        const auto key = actor.getCellRef().getFormKey();
        std::optional<std::uint16_t> playerLevel;
        const auto* baseOverride = mOblivionCombat->findActorBase(actorBase);
        const bool levelOverride = baseOverride && baseOverride->mLevel;
        if (levelOverride)
            scaled = baseOverride->mLevel->mScaled;
        if (scaled && (levelOverride || !mOblivionCombat->findActorValues(key)))
        {
            const auto player = getPlayerPtr();
            if (player.isEmpty())
                throw std::invalid_argument("native scaled actor construction requires the player");
            const int level = player.getClass().getCreatureStats(player).getLevel();
            if (level < 1 || level > std::numeric_limits<std::uint16_t>::max())
                throw std::invalid_argument("invalid native construction player level");
            playerLevel = static_cast<std::uint16_t>(level);
        }
        ESM4::RuntimeReferenceState* reference = nullptr;
        if (mOblivionRuntimeState)
            for (auto& saved : mOblivionRuntimeState->mReferences)
                if (saved.mKey == key)
                {
                    reference = &saved;
                    break;
                }
        const auto marker = findLegacyDeathMarker(reference);
        std::optional<bool> legacyDead;
        if (marker)
        {
            const auto* dead = std::get_if<bool>(&(*marker)->second);
            if (!dead)
                throw std::invalid_argument("invalid legacy native death marker");
            legacyDead = *dead;
        }
        mOblivionCombat->initializeNonPlayerActor(actor, mStore, playerLevel, process, legacyDead, activate, reference);
        const auto savedFlag = [reference](const char* name) {
            if (!reference)
                return false;
            const auto saved = reference->mCustomState.find(name);
            return saved != reference->mCustomState.end() && saved->second == ESM4::RuntimeValue(true);
        };
        auto& stats = actor.getClass().getCreatureStats(actor);
        stats.setMovementFlag(MWMechanics::CreatureStats::Flag_ForceRun, savedFlag("obscript.force_run"));
        stats.setMovementFlag(MWMechanics::CreatureStats::Flag_ForceSneak, savedFlag("obscript.force_sneak"));
        if (marker)
            reference->mCustomState.erase(*marker);
        updateOblivionBoundEquipment(actor);
        return true;
    }

    std::vector<ESM::FormKey> World::getOblivionPlayerKnownSpells() const
    {
        const auto player = getPlayerConstPtr();
        if (player.isEmpty())
            return {};
        auto spells = resolveOblivionPlayerSpellInputs(mStore, player.get<ESM::NPC>()->mBase->mRace,
            mPlayer->getBirthSign()).mDeclaredSpells;
        if (mOblivionRuntimeState)
            for (const auto& [spell, known] : mOblivionRuntimeState->mPlayerSpellOverrides)
            {
                if (!known)
                    std::erase(spells, spell);
                else if (std::ranges::find(spells, spell) == spells.end())
                    spells.push_back(spell);
            }
        return spells;
    }

    bool World::activateOblivionActor(const Ptr& actor)
    {
        if (!mOblivionCombat || actor.isEmpty())
            return false;
        if (actor == getPlayerPtr())
        {
            const auto key = ESM::FormKey::dynamic("player", 1);
            if (mOblivionCombat->findActorValues(key) || mOblivionRuntimeState)
                return initializeOblivionPlayerActor();
            const auto* record = actor.get<ESM::NPC>()->mBase;
            if (!record)
                throw std::invalid_argument("native Player admission has no character record");
            return replaceOblivionPlayerCharacter(*record, mPlayer->getBirthSign());
        }
        return initializeOblivionNonPlayerActor(actor, ESM4::ActorValueProcess::Active, true);
    }

    bool World::replaceOblivionPlayerCharacter(const ESM::NPC& candidate, const ESM::RefId& birthSign,
        const ESM::Class* customClass, std::uint8_t characterGenerationFlags)
    {
        if (!mOblivionCombat || !mPlayer)
            return false;
        if (characterGenerationFlags & ~0x0f)
            throw std::invalid_argument("invalid native Player character-generation flags");
        static_assert(std::is_nothrow_copy_assignable_v<ESM::RefId>);
        auto metadata = mStore.preparePlayerRecord(candidate, customClass);
        const auto& proposed = metadata.player();
        const auto stats = resolveOblivionPlayerCharacterBaseStats(mStore, proposed.mRace, proposed.mClass,
            !proposed.isMale(), proposed.mNpdt.mLevel, metadata.customClass());
        const auto spells = resolveOblivionPlayerSpellInputs(mStore, proposed.mRace, birthSign);
        std::vector<MWMechanics::OblivionPassiveEffectIdentity> removalOrder;
        const auto actor = ESM::FormKey::dynamic("player", 1);
        if (const auto* previous = mOblivionCombat->findActorValues(actor))
        {
            if (!previous->mPassiveAbilities)
                throw std::invalid_argument("unknown native Player passive ownership during character choice");
            removalOrder = resolveOblivionPlayerPassiveRemovalOrder(mStore, *previous->mPassiveAbilities);
        }
        const auto settings = resolveOblivionPlayerDynamicBaseSettings(mStore);
        const bool essential = (proposed.mFlags & ESM::NPC::Essential) != 0;
        const auto recovery = essential
            ? resolveOblivionEssentialRecoverySettings(mStore) : ESM4::EssentialRecoverySettings{};
        ESM4::RuntimeReferenceState* reference = nullptr;
        if (mOblivionRuntimeState)
            for (auto& saved : mOblivionRuntimeState->mReferences)
                if (saved.mKey == actor)
                {
                    reference = &saved;
                    break;
                }
        const auto marker = findLegacyDeathMarker(reference);
        std::optional<bool> legacyDead;
        if (marker)
        {
            const auto* dead = std::get_if<bool>(&(*marker)->second);
            if (!dead)
                throw std::invalid_argument("invalid legacy native Player death marker");
            legacyDead = *dead;
        }
        mOblivionCombat->initializePlayerCharacter(*mPlayer, mStore, stats, spells.mPassiveAbilities,
            removalOrder, settings, essential, recovery, getGodModeState(), legacyDead);
        // All allocating/validating work is finished. Publish metadata before
        // returning to any rendering, scripts, UI or actor-update callbacks.
        mPlayer->set(metadata.commit());
        mPlayer->setBirthSign(birthSign);
        mPlayer->markOblivionCharacterGeneration(characterGenerationFlags);
        if (marker)
            reference->mCustomState.erase(*marker);
        return true;
    }

    bool World::initializeOblivionPlayerActor()
    {
        if (!mOblivionCombat || !mPlayer)
            return false;
        ESM4::RuntimeReferenceState* reference = nullptr;
        if (mOblivionRuntimeState)
            for (auto& saved : mOblivionRuntimeState->mReferences)
                if (saved.mKey == ESM::FormKey::dynamic("player", 1))
                {
                    reference = &saved;
                    break;
                }
        const auto marker = findLegacyDeathMarker(reference);
        std::optional<bool> legacyDead;
        if (marker)
        {
            const auto* dead = std::get_if<bool>(&(*marker)->second);
            if (!dead)
                throw std::invalid_argument("invalid legacy native Player death marker");
            legacyDead = *dead;
        }
        const auto key = ESM::FormKey::dynamic("player", 1);
        if (mOblivionRuntimeState && mOblivionRuntimeState->mVersion < 9
            && !mOblivionCombat->findActorValues(key))
        {
            const auto values = resolveOblivionLegacyPlayerValues(*mPlayer, mStore);
            const float breath = getPlayerPtr().getClass().getNpcStats(getPlayerPtr()).getTimeToStartDrowning();
            mOblivionCombat->initializePlayerActorFromLegacyView(*mPlayer, mStore, values, breath, legacyDead);
        }
        else
            mOblivionCombat->initializePlayerActor(*mPlayer, mStore, legacyDead);
        if (marker)
            reference->mCustomState.erase(*marker);
        return true;
    }

    ESM4::RuntimeReferenceState* World::adoptOblivionActorLife(const Ptr& actor)
    {
        const bool player = actor == getPlayerPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto* values = mOblivionCombat->findActorValues(key);
        if (!values)
            throw std::invalid_argument("native lifecycle requires registered actor values");
        // Adopt a legacy marker only when this actor first enters a native
        // writer. Older saves without lifecycle state remain loadable.
        ESM4::RuntimeReferenceState* reference = nullptr;
        if (mOblivionRuntimeState)
            for (auto& saved : mOblivionRuntimeState->mReferences)
                if (saved.mKey == key)
                {
                    reference = &saved;
                    break;
                }
        if (!mOblivionCombat->findActorLife(key))
        {
            ESM4::RuntimeActorLife life;
            life.mActor = key;
            life.mBase = values->mBase;
            life.mPhase = actor.getClass().getCreatureStats(actor).isDead()
                ? ESM4::ActorLifePhase::Dead : ESM4::ActorLifePhase::Alive;
            if (reference)
                if (const auto marker = reference->mCustomState.find("obscript.dead");
                    marker != reference->mCustomState.end())
                {
                    const auto* dead = std::get_if<bool>(&marker->second);
                    if (!dead)
                        throw std::invalid_argument("invalid legacy native death marker");
                    life.mPhase = *dead ? ESM4::ActorLifePhase::Dead : ESM4::ActorLifePhase::Alive;
                }
            if (player)
                mOblivionCombat->publishPlayerLife(*mPlayer, std::move(life));
            else
                mOblivionCombat->publishNonPlayerLife(actor, std::move(life));
        }
        return reference;
    }

    std::uint64_t World::beginOblivionPhysicalAction(const Ptr& actor)
    {
        if (!mOblivionCombat || actor.isEmpty())
            return 0;
        const bool player = actor == getPlayerPtr();
        if (!player && actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4)
            return 0;
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto* life = mOblivionCombat->findActorLife(key);
        if (!mOblivionCombat->findActorValues(key) || !life || life->mPhase != ESM4::ActorLifePhase::Alive)
            return 0;
        // Validate the actual resident binding before issuing an identity.
        if (!player)
            static_cast<void>(mOblivionCombat->getNonPlayerValue(actor, 8));
        return mOblivionCombat->allocateAction(key);
    }

    bool World::cancelOblivionPhysicalAction(std::uint64_t id, const Ptr& actor)
    {
        if (!mOblivionCombat || actor.isEmpty())
            return false;
        const bool player = actor == getPlayerPtr();
        if (!player && actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4)
            return false;
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        if (!mOblivionCombat->isActionPending(id, key))
            return false;
        if (!player)
            static_cast<void>(mOblivionCombat->getNonPlayerValue(actor, 8));
        return mOblivionCombat->consumeAction(id, key);
    }

    bool World::rollOblivionPlayerPowerAttackSpeech()
    {
        if (!mOblivionCombat) return false;
        if (mRetainedSimulation && !mRetainedSimulation->mDetached)
            throw std::logic_error("Outgoing World simulation is frozen before detachment");
        (void)mOblivionCombat->getPlayerIntegerValue(8);
        const auto settings = resolveOblivionMeleeInputSettings(mStore);
        const auto before = mOblivionCombat->combatRandomState();
        const auto draw = mOblivionCombat->drawNativeRandom();
        const bool selected = ESM4::powerAttackSpeechRoll(draw, settings.mPowerAttackSpeechChance);
        Log(Debug::Verbose) << "M15 power input speech roll: raw=" << draw << " selected=" << selected
                            << " rng_before=" << before << " rng_after=" << mOblivionCombat->combatRandomState();
        return selected;
    }

    void World::dispatchOblivionPlayerPowerAttackSpeech(const Ptr& speaker)
    {
        if (!mOblivionCombat || speaker.isEmpty() || speaker != getPlayerPtr()) return;
        if (mRetainedSimulation && !mRetainedSimulation->mDetached)
            throw std::logic_error("Outgoing World simulation is frozen before detachment");
        (void)mOblivionCombat->getPlayerIntegerValue(8);
        // Player6608A0 repeats the native sneaking predicate. Cached process
        // F5 is the equipped-bow flag (658597..6585B1); recheck equipment after
        // animation callbacks before entering automatic response selection.
        if (speaker.getClass().getCreatureStats(speaker).getStance(MWMechanics::CreatureStats::Stance_Sneak)
            && !isSwimming(speaker)) return;
        auto& inventory = speaker.getClass().getInventoryStore(speaker);
        if (const auto right = inventory.getSlot(InventoryStore::Slot_CarriedRight); right != inventory.end())
        {
            const auto id = OblivionProfileServices::nativeItemId(mStore, right->getCellRef().getRefId());
            const auto* form = id.getIf<ESM::FormId>();
            const auto* weapon = form ? mStore.get<ESM4::Weapon>().search(*form) : nullptr;
            if (weapon && weapon->mData.type == 4) return;
        }
        // Default-topic type2/subtype10 is PowerAttack, formE6. The native
        // Player path uses itself as listener and has no NPC scene-complexity
        // roll. INFO selection, M10 playback and results share the existing owner.
        if (auto* scripts = getOblivionScriptManager())
            scripts->dispatchAutomaticDialogueResponse(ESM::FormKey::content("oblivion.esm", 0xe6), speaker, speaker);
    }

    bool World::prepareOblivionBlockHitReaction(std::uint64_t id, const Ptr& victim,
        MWMechanics::OblivionPhysicalContactDeltas& deltas)
    {
        return prepareOblivionContactReaction(id, victim, ESM4::MeleeReactionKind::BlockHit, false, deltas);
    }

    bool World::prepareOblivionStaggerReaction(std::uint64_t id, const Ptr& victim,
        MWMechanics::OblivionPhysicalContactDeltas& deltas)
    {
        return prepareOblivionContactReaction(id, victim, ESM4::MeleeReactionKind::Stagger, false, deltas);
    }

    bool World::prepareOblivionCounterStrike(const Ptr& actor, MWMechanics::OblivionPhysicalContactDeltas& deltas)
    {
        if (!mOblivionCombat || actor.isEmpty() || !deltas.mVictimCounterRequested || deltas.mVictimCounter)
            return false;
        const bool player = actor == getPlayerPtr();
        if (!player && actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4) return false;
        auto* animation = const_cast<MWRender::Animation*>(static_cast<const World&>(*this).getAnimation(actor));
        if (!animation) return true; // No live AnimData: the numerical block still commits.
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto* previous = mOblivionCombat->findMeleeState(key);
        try
        {
            const bool drawn = actor.getClass().getCreatureStats(actor).getDrawState() == MWMechanics::DrawState::Weapon;
            if (!drawn) return false;
            ESM4::NativeNpcBlockHitGroupInput groupInput;
            groupInput.mWeaponDrawn115 = drawn;
            ESM::FormKey weaponBase;
            auto& inventory = actor.getClass().getInventoryStore(actor);
            if (const auto right = inventory.getSlot(InventoryStore::Slot_CarriedRight);
                right != inventory.end() && right->getType() == ESM::REC_WEAP
                    && std::none_of(deltas.mConditionChanges.begin(), deltas.mConditionChanges.end(), [&](const auto& change) {
                        return change.mOwner == actor && change.mItem == *right
                            && change.mBreakDisposition != MWMechanics::OblivionWeaponBreakDisposition::None
                            && !(player && getGodModeState());
                    }))
            {
                const auto item = OblivionProfileServices::nativeItemId(mStore, right->getCellRef().getRefId());
                const auto* form = item.getIf<ESM::FormId>();
                const auto* weapon = form ? mStore.get<ESM4::Weapon>().search(*form) : nullptr;
                if (!weapon || weapon->mData.type > 5) return false;
                groupInput.mWeaponType = static_cast<std::uint8_t>(weapon->mData.type);
                weaponBase = ESM::FormKeyResolver(getContentFiles()).toFormKey(*form);
            }
            // A shield overrides only groups27/28, never Counter29.
            groupInput.mMovementFlags = static_cast<std::uint16_t>((isSwimming(actor) ? 0x800 : 0)
                | (isFlying(actor) ? 0x2000 : 0)
                | (actor.getClass().getCreatureStats(actor).getStance(MWMechanics::CreatureStats::Stance_Sneak) ? 0x400 : 0));
            const auto requested = static_cast<std::uint16_t>((ESM4::nativeNpcBlockHitGroup(groupInput) & 0xff00) | 29);
            const auto& bodyCatalog = animation->getNativeCounterCatalog();
            auto* first = player ? animation->getPlaybackPeer() : nullptr;
            if (player && !first) return false;
            const auto& activeCatalog = player && isFirstPerson() ? first->getNativeCounterCatalog() : bodyCatalog;
            std::vector<std::uint16_t> available;
            for (const auto& entry : activeCatalog) available.push_back(entry.mNativeGroup);
            const auto selected = ESM4::resolveNativeCounterSequenceGroup(requested, available);
            if (!selected)
            {
                // The proc still consumed its roll; no new action is issued.
                Log(Debug::Verbose) << "M15 Counter resource unavailable: actor=" << key.serialize()
                    << " requested=" << requested;
                return true;
            }
            const auto find = [&](const auto& catalog) {
                return std::find_if(catalog.begin(), catalog.end(), [&](const auto& entry) {
                    return entry.mNativeGroup == *selected;
                });
            };
            const auto bodyEntry = find(bodyCatalog);
            // Original may play one view while retaining the other's old slot.
            // That partial ownership needs a separate representation.
            if (bodyEntry == bodyCatalog.end()) return false;
            const auto resources = [](const auto& entry) {
                std::vector<std::string_view> result;
                for (const auto& group : entry.mGroups) result.push_back(group);
                return result;
            };
            const auto bodyNames = resources(*bodyEntry);
            auto random = deltas.mRandomTransition;
            const auto randomState = random ? random->mNextState : mOblivionCombat->combatRandomState();
            std::size_t bodyIndex = 0, firstIndex = 0;
            std::uint32_t draws = 0, nextRandomState = randomState;
            std::string firstGroup;
            if (player)
            {
                const auto& firstCatalog = first->getNativeCounterCatalog();
                const auto firstEntry = find(firstCatalog);
                if (firstEntry == firstCatalog.end()) return false;
                const auto firstNames = resources(*firstEntry);
                const auto collection = [](std::size_t count) {
                    return count == 1 ? ESM4::NativeSequenceCollection::Single : ESM4::NativeSequenceCollection::Multiple;
                };
                const auto selection = ESM4::selectNativePlayerReactionResources(isFirstPerson(),
                    {collection(bodyNames.size()), bodyNames}, {collection(firstNames.size()), firstNames}, randomState);
                bodyIndex = selection.mBodyIndex; firstIndex = selection.mFirstPersonIndex; draws = selection.mDraws;
                firstGroup = firstEntry->mGroups[firstIndex];
                nextRandomState = selection.mNextState;
            }
            else
            {
                const auto collection = bodyNames.size() == 1 ? ESM4::NativeSequenceCollection::Single
                    : ESM4::NativeSequenceCollection::Multiple;
                const auto count = static_cast<std::uint32_t>(bodyNames.size());
                const auto preflight = ESM4::selectNativeSequenceVariant(collection, count, 255, randomState);
                const auto playback = ESM4::selectNativeSequenceVariant(collection, count, 255, preflight.mNextState);
                bodyIndex = playback.mIndex; draws = preflight.mDraws + playback.mDraws;
                nextRandomState = playback.mNextState;
            }
            if (draws) random = mOblivionCombat->prepareCombatRandom((random ? random->mDraws : 0) + draws);
            if ((random ? random->mNextState : randomState) != nextRandomState) return false;
            const auto prepareView = [&](MWRender::Animation& view, const std::string& group,
                                         const MWMechanics::OblivionMeleeSlot3Source& old,
                                         std::optional<ESM4::RuntimeRetiringMeleeSequence>& outgoing) {
                const auto metadata = MWMechanics::captureOblivionMeleeSequenceMetadata(view, group, false);
                const auto* source = view.getControllerSequenceMetadata(group);
                if (!source || source->mCycleType != 2 || source->mWeight != 1)
                    throw std::invalid_argument("unsupported Counter controller metadata");
                std::vector<ESM4::MeleeTextKey> raw;
                for (const auto& [time, text] : source->mTextKeys) raw.push_back({time, text});
                const auto keys = ESM4::counterMeleeKeyTimes(raw);
                if (keys.mMatchedCount != 3) throw std::invalid_argument("Counter requires Start/Attack/End keys");
                (void)ESM4::advancePowerMeleePhase(ESM4::PowerMeleePhase::Start, 0, 0, keys.mTimes);
                ESM4::RuntimeMeleeStrike incoming{1, ESM4::MeleeStrikeKind::Counter, weaponBase, group};
                incoming.mSequenceTiming.emplace();
                incoming.mPowerPhase = ESM4::PowerMeleePhase::Start;
                if (old && !old.mInactive)
                {
                    if (!old.mTiming || !old.mTiming->mOffset || old.mTiming->mEasing || old.mPose || old.mGroup == group)
                        throw std::invalid_argument("Counter source requires reviewed steady crossfade ownership");
                    const auto prior = MWMechanics::captureOblivionMeleeSequenceMetadata(view, old.mGroup, false);
                    const float duration = std::max(0.f, ESM4::meleeBlendDuration(prior.mBlendFrames, metadata.mBlendFrames, .1f));
                    incoming.mSequenceTiming->mEasing = duration > 0;
                    incoming.mSequenceTiming->mEaseEnd = duration;
                    if (duration > 0) outgoing = ESM4::RuntimeRetiringMeleeSequence{old.mCause,
                        std::string(old.mGroup), old.mAnimationTime, *old.mTiming, {duration, {}}};
                }
                // Original5F4E10/474530 enters state1 immediately if slot3 is empty.
                incoming.validate();
                return incoming;
            };
            MWMechanics::OblivionMeleeStrikeViews views;
            views.mBody = prepareView(*animation, bodyEntry->mGroups[bodyIndex],
                MWMechanics::oblivionMeleeSlot3Source(previous), views.mBodyOutgoing);
            if (player)
            {
                const float clock = previous && previous->mFirstPerson ? previous->mFirstPerson->mClock
                    : mOblivionCombat->animationClock(key);
                auto mirror = prepareView(*first, firstGroup,
                    MWMechanics::oblivionMeleeSlot3Source(previous && previous->mFirstPerson ? &*previous->mFirstPerson : nullptr),
                    views.mFirstPersonOutgoing);
                views.mFirstPerson = ESM4::RuntimeFirstPersonMeleeState{clock, {}, std::move(mirror)};
            }
            deltas.mVictimCounter = std::move(views);
            deltas.mRandomTransition = random;
            return true;
        }
        catch (const std::invalid_argument& error)
        {
            Log(Debug::Verbose) << "M15 Counter resources rejected: actor=" << key.serialize() << " reason=" << error.what();
            return false;
        }
    }

    bool World::beginOblivionHeldBlock(const Ptr& actor, std::string_view group)
    {
        if (!mOblivionCombat || actor.isEmpty() || group.empty()) return false;
        const bool player = actor == getPlayerPtr();
        if (!player && actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4) return false;
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        auto* animation = const_cast<MWRender::Animation*>(static_cast<const World&>(*this).getAnimation(actor));
        if (!animation) return false;
        auto* first = player ? animation->getPlaybackPeer() : nullptr;
        if (player && !first) return false;
        const auto* root = animation->getObjectRoot();
        const auto* firstRoot = first ? first->getObjectRoot() : nullptr;
        if (!root || (first && !firstRoot)) return false;
        const auto* state = mOblivionCombat->findMeleeState(key);
        const float clock = mOblivionCombat->animationClock(key);
        const float firstClock = state && state->mFirstPerson ? state->mFirstPerson->mClock : clock;
        try
        {
            const auto prepare = [&](MWRender::Animation& view, float time, bool pose) {
                const auto metadata = MWMechanics::captureOblivionMeleeSequenceMetadata(view, group, false);
                const auto* source = view.getControllerSequenceMetadata(group);
                if (!source || source->mWeight != 1 || metadata.mCycle != ESM4::MeleeSequenceCycle::Loop)
                    throw std::invalid_argument("held activation requires a unit-weight cyclic BlockIdle");
                MWMechanics::OblivionHeldBlockActivation result;
                result.mSource = {std::string(group), source->mSequenceName, time, metadata.mTimelineBegin,
                    metadata.mFrequency, metadata.mBegin, metadata.mEnd, metadata.mTimelineBegin,
                    metadata.mTimelineEnd, metadata.mCycle, metadata.mBlendFrames};
                if (pose)
                {
                    result.mDuration = ESM4::meleeBlendDuration({}, metadata.mBlendFrames, .1f);
                    result.mPose = view.captureNativeSequencePose(group, 0);
                }
                result.validate();
                return result;
            };
            const bool firstActive = player && isFirstPerson();
            std::optional<MWMechanics::OblivionHeldBlockActivation> body, mirror;
            if (!firstActive) body = prepare(*animation, clock,
                player || mRendering->nativeReactionIntersectsFrustum(*animation));
            if (player) mirror = prepare(*first, firstClock, true);
            if (static_cast<const World&>(*this).getAnimation(actor) != animation
                || animation->getObjectRoot() != root || animation->getPlaybackPeer() != first
                || (first && first->getObjectRoot() != firstRoot)) return false;
            return mOblivionCombat->activateHeldBlock(key, firstActive, body, mirror);
        }
        catch (const std::invalid_argument& error)
        {
            Log(Debug::Verbose) << "M15 held activation rejected: actor=" << key.serialize() << " reason=" << error.what();
            return false;
        }
    }

    bool World::releaseOblivionHeldBlock(const Ptr& actor)
    {
        if (!mOblivionCombat || actor.isEmpty()) return false;
        const bool player = actor == getPlayerPtr();
        if (!player && actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4) return false;
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto* state = mOblivionCombat->findMeleeState(key);
        if (!state || mOblivionCombat->getProcessAction(key) != 6) return false;
        auto* animation = const_cast<MWRender::Animation*>(static_cast<const World&>(*this).getAnimation(actor));
        auto* first = animation && player ? animation->getPlaybackPeer() : nullptr;
        if (!animation || (player && (!first || !state->mFirstPerson))) return false;
        const auto* root = animation->getObjectRoot();
        const auto* firstRoot = first ? first->getObjectRoot() : nullptr;
        const bool firstActive = player && isFirstPerson();
        const auto& active = firstActive ? state->mFirstPerson->mHeldBlocks : state->mHeldBlocks;
        const auto held = std::find_if(active.begin(), active.end(), [](const auto& entry) { return entry.resident(); });
        if (held == active.end() || held->mSequenceTiming.mEasing) return false;
        try
        {
            std::vector<MWMechanics::OblivionMeleeSequenceMetadata> sources;
            const auto append = [&](MWRender::Animation& view, const auto& cache, bool mirror) {
                for (const auto& entry : cache)
                    if (entry.resident())
                    {
                        auto source = MWMechanics::captureOblivionMeleeSequenceMetadata(view, entry.mAnimationGroup, false);
                        source.mFirstPerson = mirror;
                        sources.push_back(source);
                    }
            };
            append(*animation, state->mHeldBlocks, false);
            if (state->mFirstPerson) append(*first, state->mFirstPerson->mHeldBlocks, true);
            const auto source = std::find_if(sources.begin(), sources.end(), [&](const auto& entry) {
                return entry.mFirstPerson == firstActive && Misc::StringUtils::ciEqual(entry.mGroup, held->mAnimationGroup);
            });
            if (source == sources.end()) return false;
            const float duration = ESM4::meleeBlendDuration({}, source->mBlendFrames, .1f);
            if (static_cast<const World&>(*this).getAnimation(actor) != animation
                || animation->getObjectRoot() != root || animation->getPlaybackPeer() != first
                || (first && first->getObjectRoot() != firstRoot)) return false;
            return mOblivionCombat->releaseHeldBlock(key, firstActive, duration, sources);
        }
        catch (const std::invalid_argument& error)
        {
            Log(Debug::Verbose) << "M15 held release rejected: actor=" << key.serialize() << " reason=" << error.what();
            return false;
        }
    }

    bool World::cancelOblivionHeldBlock(const Ptr& actor)
    {
        if (!mOblivionCombat || actor.isEmpty()) return false;
        const auto key = actor == getPlayerPtr() ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto* state = mOblivionCombat->findMeleeState(key);
        if (!state) return true;
        const auto resident = [](const auto& cache) {
            return std::any_of(cache.begin(), cache.end(), [](const auto& entry) { return entry.resident(); });
        };
        if (!resident(state->mHeldBlocks) && (!state->mFirstPerson || !resident(state->mFirstPerson->mHeldBlocks))) return true;
        auto* animation = const_cast<MWRender::Animation*>(static_cast<const World&>(*this).getAnimation(actor));
        if (!animation) return false;
        auto* first = animation->getPlaybackPeer();
        const auto* root = animation->getObjectRoot();
        const auto* firstRoot = first ? first->getObjectRoot() : nullptr;
        try
        {
            std::vector<MWMechanics::OblivionMeleeSequenceMetadata> sources;
            const auto append = [&](MWRender::Animation& view, const auto& cache, bool mirror) {
                for (const auto& entry : cache)
                    if (entry.resident())
                    {
                        auto source = MWMechanics::captureOblivionMeleeSequenceMetadata(view, entry.mAnimationGroup, false);
                        source.mFirstPerson = mirror;
                        sources.push_back(source);
                    }
            };
            append(*animation, state->mHeldBlocks, false);
            if (state->mFirstPerson && resident(state->mFirstPerson->mHeldBlocks))
            {
                if (!first) return false;
                append(*first, state->mFirstPerson->mHeldBlocks, true);
            }
            if (static_cast<const World&>(*this).getAnimation(actor) != animation
                || animation->getObjectRoot() != root || animation->getPlaybackPeer() != first
                || (first && first->getObjectRoot() != firstRoot)) return false;
            return mOblivionCombat->cancelResidentHeldBlocks(key, sources);
        }
        catch (const std::invalid_argument& error)
        {
            Log(Debug::Verbose) << "M15 held cancellation rejected: actor=" << key.serialize() << " reason=" << error.what();
            return false;
        }
    }

    bool World::releaseOblivionCounterBlock(const Ptr& actor, std::string_view heldGroup)
    {
        if (!mOblivionCombat || actor.isEmpty() || heldGroup.empty()) return false;
        const bool player = actor == getPlayerPtr();
        if (!player && actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4) return false;
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto* state = mOblivionCombat->findMeleeState(key);
        if (!state || !state->mStrike || state->mStrike->mKind != ESM4::MeleeStrikeKind::Counter
            || !state->mStrike->mContactCommitted || mOblivionCombat->getProcessAction(key) != 6)
            return false;
        auto* animation = const_cast<MWRender::Animation*>(static_cast<const World&>(*this).getAnimation(actor));
        if (!animation) return false;
        auto* first = player ? animation->getPlaybackPeer() : nullptr;
        if (player && (!first || !state->mFirstPerson || !state->mFirstPerson->mStrike)) return false;
        const auto* root = animation->getObjectRoot();
        const auto* firstRoot = first ? first->getObjectRoot() : nullptr;
        const auto cause = state->mStrike->mActionId;
        try
        {
            const auto sample = [&](MWRender::Animation& view, float clock) {
                if (!view.getInfo(heldGroup) || !view.isPlaying(heldGroup))
                    throw std::invalid_argument("Counter release requires a resident steady BlockIdle");
                const auto* authored = view.getControllerSequenceMetadata(heldGroup);
                if (!authored || authored->mWeight != 1)
                    throw std::invalid_argument("unsupported Counter held-source weight");
                const auto metadata = MWMechanics::captureOblivionMeleeSequenceMetadata(view, heldGroup, false);
                MWMechanics::OblivionMeleeSlot1Source result{std::string(heldGroup), authored->mSequenceName,
                    clock, view.getCurrentTime(heldGroup), metadata.mFrequency, metadata.mBegin, metadata.mEnd,
                    metadata.mTimelineBegin, metadata.mTimelineEnd, metadata.mCycle, metadata.mBlendFrames};
                result.validate();
                return result;
            };
            const auto body = sample(*animation, mOblivionCombat->animationClock(key));
            std::optional<MWMechanics::OblivionMeleeSlot1Source> mirror;
            if (player) mirror = sample(*first, state->mFirstPerson->mClock);
            const bool firstActive = player && isFirstPerson();
            // Original5F4AE0 uses the active view's unsigned blend-frame byte,
            // or the reviewed fAnimationDefaultBlend:General INI default .1.
            const auto frames = firstActive ? mirror->mBlendFrames : body.mBlendFrames;
            const float duration = ESM4::meleeBlendDuration({}, frames, .1f);
            std::optional<ESM4::RuntimeRetiringMeleeSequence> bodyHeld, firstHeld;
            if (!firstActive) bodyHeld = body.retire(cause, duration);
            if (player) firstHeld = mirror->retire(cause, duration);
            if (static_cast<const World&>(*this).getAnimation(actor) != animation
                || animation->getObjectRoot() != root || animation->getPlaybackPeer() != first
                || (first && first->getObjectRoot() != firstRoot))
                return false;
            return mOblivionCombat->releaseCounterBlock(key, firstActive, bodyHeld, firstHeld);
        }
        catch (const std::invalid_argument& error)
        {
            Log(Debug::Verbose) << "M15 Counter block release rejected: actor=" << key.serialize()
                                << " reason=" << error.what();
            return false;
        }
    }

    bool World::prepareOblivionContactReaction(std::uint64_t id, const Ptr& actor,
        ESM4::MeleeReactionKind kind, bool attacking, MWMechanics::OblivionPhysicalContactDeltas& deltas)
    {
        auto& requested = attacking ? deltas.mAttackerReaction : deltas.mVictimReaction;
        auto& retiring = attacking ? deltas.mAttackerRetiringSequence : deltas.mVictimRetiringSequence;
        auto& firstPerson = attacking ? deltas.mAttackerFirstPerson : deltas.mVictimFirstPerson;
        auto& slot0 = attacking ? deltas.mAttackerSlot0Source : deltas.mVictimSlot0Source;
        auto& firstSlot0 = attacking ? deltas.mAttackerFirstPersonSlot0Source : deltas.mVictimFirstPersonSlot0Source;
        if (kind != ESM4::MeleeReactionKind::BlockHit && kind != ESM4::MeleeReactionKind::Recoil
            && kind != ESM4::MeleeReactionKind::Stagger) return false;
        if (!mOblivionCombat || actor.isEmpty()) return false;
        const bool player = actor == getPlayerPtr();
        if ((!player && actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4)
            || requested || retiring || firstPerson || slot0 || firstSlot0)
            return false;
        auto* animation = const_cast<MWRender::Animation*>(static_cast<const World&>(*this).getAnimation(actor));
        // Native group resolution can fail without suppressing the numerical
        // block consequence. A rendererless world has no live AnimData.
        if (!animation) return true;
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto* values = mOblivionCombat->findActorValues(key);
        const auto* life = mOblivionCombat->findActorLife(key);
        if (!values || !life) return false;
        if (values->mProcess != ESM4::ActorValueProcess::Active || !values->mProcessAction
            || values->mProcessAction == 8 || life->mPhase != ESM4::ActorLifePhase::Alive)
            return true;
        try
        {
            // The reference persistence helper intentionally admits only
            // non-player native actors. Player uses the same live draw state
            // as its input/controller path after contact authority validation.
            const bool weaponDrawn = player
                ? actor.getClass().getCreatureStats(actor).getDrawState() == MWMechanics::DrawState::Weapon
                : captureOblivionActorDrawState(actor) == ESM4::ActorDrawState::Weapon;
            if (!weaponDrawn && kind != ESM4::MeleeReactionKind::Stagger) return false;
            auto& inventory = actor.getClass().getInventoryStore(actor);
            ESM4::NativeNpcBlockHitGroupInput groupInput;
            groupInput.mWeaponDrawn115 = weaponDrawn;
            const auto right = inventory.getSlot(InventoryStore::Slot_CarriedRight);
            // Disarm can equip a spare before the incoming reaction. Breakage
            // still projects an empty slot; both queries remain read-only.
            const bool removed = right != inventory.end()
                && (std::any_of(deltas.mDisarms.begin(), deltas.mDisarms.end(),
                        [&](const auto& request) { return request.mOwner == actor && request.mItem == *right; })
                    || std::any_of(deltas.mConditionChanges.begin(), deltas.mConditionChanges.end(),
                        [&](const auto& change) {
                            return change.mOwner == actor && change.mItem == *right
                                && change.mBreakDisposition != MWMechanics::OblivionWeaponBreakDisposition::None;
                        }));
            Ptr projectedRight = !removed && right != inventory.end() ? *right : Ptr{};
            if (removed && std::any_of(deltas.mDisarms.begin(), deltas.mDisarms.end(),
                    [&](const auto& request) { return request.mOwner == actor; }))
                projectedRight = MWMechanics::selectOblivionDisarmReplacement(*this, actor, *right);
            if (!projectedRight.isEmpty() && projectedRight.getType() == ESM::REC_WEAP)
            {
                const auto item = OblivionProfileServices::nativeItemId(mStore, projectedRight.getCellRef().getRefId());
                const auto* form = item.getIf<ESM::FormId>();
                const auto* weapon = form ? mStore.get<ESM4::Weapon>().search(*form) : nullptr;
                if (!weapon || weapon->mData.type > 5) return false;
                groupInput.mWeaponType = static_cast<std::uint8_t>(weapon->mData.type);
            }
            // Original5E57CA overrides only BlockIdle/BlockHit for a shield.
            if (const auto left = inventory.getSlot(InventoryStore::Slot_CarriedLeft);
                kind == ESM4::MeleeReactionKind::BlockHit && left != inventory.end() && left->getType() == ESM::REC_ARMO)
                groupInput.mShield = true;
            groupInput.mMovementFlags = static_cast<std::uint16_t>((isSwimming(actor) ? 0x800 : 0)
                | (isFlying(actor) ? 0x2000 : 0)
                | (actor.getClass().getCreatureStats(actor).getStance(MWMechanics::CreatureStats::Stance_Sneak) ? 0x400 : 0));
            const auto& catalog = animation->getNativeReactionCatalog();
            std::vector<std::uint16_t> available;
            for (const auto& entry : catalog) available.push_back(entry.mNativeGroup);
            const auto prepareStaggerView = [&](MWRender::Animation& view, const std::string& group, float clock,
                                                 std::optional<MWMechanics::OblivionMeleeSlot0Source>& adopted,
                                                 std::optional<ESM4::RuntimeRetiringMeleeSequence>& outgoing) {
                const auto incoming = MWMechanics::captureOblivionMeleeSequenceMetadata(view, group, true);
                const auto* destination = view.getControllerSequenceMetadata(group);
                if (!destination || destination->mWeight != 1)
                    throw std::invalid_argument("unsupported Stagger destination weight");
                if (const auto old = view.nativeLocomotionSource())
                {
                    const auto source = MWMechanics::captureOblivionMeleeSequenceMetadata(view, old->mGroup, false);
                    const auto* authored = view.getControllerSequenceMetadata(old->mGroup);
                    if (!authored) throw std::invalid_argument("Stagger source lost its metadata");
                    adopted = MWMechanics::OblivionMeleeSlot0Source{old->mGroup, authored->mSequenceName,
                        clock, old->mTime, source.mFrequency, source.mBegin, source.mEnd,
                        source.mTimelineBegin, source.mTimelineEnd, source.mCycle, source.mBlendFrames};
                    adopted->validate();
                }
                // Original474530 activates immediately when slot0 is empty;
                // a steady source takes the ordinary NI crossfade instead.
                const float duration = adopted
                    ? ESM4::meleeBlendDuration(adopted->mBlendFrames, incoming.mBlendFrames, .1f) : 0.f;
                ESM4::RuntimeMeleeReaction result{id, ESM4::MeleeReactionKind::Stagger, group};
                result.mSequenceTiming.mEasing = duration > 0;
                result.mSequenceTiming.mEaseEnd = duration;
                if (adopted) outgoing = adopted->retire(id, duration);
                result.validate();
                return result;
            };
            if (player)
            {
                auto* first = animation->getPlaybackPeer();
                if (!first) return false;
                const auto& firstCatalog = first->getNativeReactionCatalog();
                const auto& activeCatalog = isFirstPerson() ? firstCatalog : catalog;
                std::vector<std::uint16_t> activeAvailable;
                for (const auto& item : activeCatalog) activeAvailable.push_back(item.mNativeGroup);
                const auto selected = ESM4::resolveNativeReactionSequenceGroup(
                    static_cast<std::uint16_t>((ESM4::nativeNpcBlockHitGroup(groupInput) & 0xff00)
                        | (kind == ESM4::MeleeReactionKind::BlockHit ? 28
                            : kind == ESM4::MeleeReactionKind::Recoil ? 30 : 31)), activeAvailable);
                if (!selected) return true;
                const auto find = [&](const auto& resources) {
                    return std::find_if(resources.begin(), resources.end(), [&](const auto& item) {
                        return item.mNativeGroup == *selected;
                    });
                };
                const auto bodyEntry = find(catalog), firstEntry = find(firstCatalog);
                // A different body fallback or absent mirror needs the native
                // failed-playback contract, not an invented paired owner.
                if (bodyEntry == catalog.end()) return false;
                if (firstEntry == firstCatalog.end())
                    return kind == ESM4::MeleeReactionKind::BlockHit;
                const auto resources = [](const auto& entry) {
                    std::vector<std::string_view> names;
                    for (const auto& name : entry.mGroups) names.push_back(name);
                    return names;
                };
                const auto bodyNames = resources(*bodyEntry), firstNames = resources(*firstEntry);
                const auto collection = [](std::size_t count) {
                    return count == 1 ? ESM4::NativeSequenceCollection::Single : ESM4::NativeSequenceCollection::Multiple;
                };
                auto random = deltas.mRandomTransition;
                const auto selection = ESM4::selectNativePlayerReactionResources(isFirstPerson(),
                    {collection(bodyNames.size()), bodyNames}, {collection(firstNames.size()), firstNames},
                    random ? random->mNextState : mOblivionCombat->combatRandomState());
                if (selection.mDraws)
                {
                    random = mOblivionCombat->prepareCombatRandom((random ? random->mDraws : 0) + selection.mDraws);
                    if (random->mNextState != selection.mNextState) return false;
                }
                const auto* previous = mOblivionCombat->findMeleeState(key);
                if (previous && previous->mStrike && (!previous->mFirstPerson || !previous->mFirstPerson->mStrike))
                    return false; // The old save did not retain first-person strike history.
                if (previous && ((previous->mReaction
                        && previous->mReaction->mKind == ESM4::MeleeReactionKind::Stagger)
                    || (previous->mFirstPerson && previous->mFirstPerson->mReaction
                        && previous->mFirstPerson->mReaction->mKind == ESM4::MeleeReactionKind::Stagger)))
                    return false;
                const auto prepareView = [&](MWRender::Animation& view, const std::string& group,
                                             const MWMechanics::OblivionMeleeSlot3Source& old,
                                             std::optional<ESM4::RuntimeRetiringMeleeSequence>& outgoing) {
                    const auto metadata = MWMechanics::captureOblivionMeleeSequenceMetadata(view, group, true);
                    const auto* source = view.getControllerSequenceMetadata(group);
                    if (!source || source->mWeight != 1 || (old && !old.mTiming))
                        throw std::invalid_argument("unsupported paired Player reaction source");
                    std::optional<std::uint8_t> priorFrames;
                    if (old && !old.mInactive)
                        priorFrames = MWMechanics::captureOblivionMeleeSequenceMetadata(
                            view, old.mGroup, false).mBlendFrames;
                    const float duration = ESM4::meleeBlendDuration(priorFrames, metadata.mBlendFrames, .1f);
                    if (duration <= 0)
                        throw std::invalid_argument("paired Player reaction zero blend is not admitted");
                    ESM4::RuntimeMeleeReaction incoming{id, kind, group};
                    incoming.mSequenceTiming.mEasing = true;
                    incoming.mSequenceTiming.mEaseEnd = duration;
                    if (old.mTiming && !old.mInactive && !old.mTiming->mEasing && !old.mPose && old.mGroup != group)
                    {
                        if (!old.mTiming->mOffset)
                            throw std::invalid_argument("paired Player outgoing source has no manager history");
                        outgoing = ESM4::RuntimeRetiringMeleeSequence{old.mCause, std::string(old.mGroup),
                            old.mAnimationTime, *old.mTiming, {duration, {}}};
                    }
                    else
                    {
                        incoming.mPoseSnapshot = view.captureNativeSequencePose(group, 0);
                        if (!incoming.mPoseSnapshot) throw std::invalid_argument("paired Player reaction has no pose");
                        incoming.mSequenceTiming.mOffset = 0.f;
                    }
                    incoming.validate();
                    return incoming;
                };
                std::optional<ESM4::RuntimeRetiringMeleeSequence> bodyOutgoing, firstOutgoing;
                std::optional<MWMechanics::OblivionMeleeSlot0Source> bodyAdopted, firstAdopted;
                const float clock = previous && previous->mFirstPerson ? previous->mFirstPerson->mClock
                    : mOblivionCombat->animationClock(key);
                auto body = kind == ESM4::MeleeReactionKind::Stagger
                    ? prepareStaggerView(*animation, bodyEntry->mGroups[selection.mBodyIndex],
                        mOblivionCombat->animationClock(key), bodyAdopted, bodyOutgoing)
                    : prepareView(*animation, bodyEntry->mGroups[selection.mBodyIndex],
                        MWMechanics::oblivionMeleeSlot3Source(previous), bodyOutgoing);
                auto mirror = kind == ESM4::MeleeReactionKind::Stagger
                    ? prepareStaggerView(*first, firstEntry->mGroups[selection.mFirstPersonIndex],
                        clock, firstAdopted, firstOutgoing)
                    : prepareView(*first, firstEntry->mGroups[selection.mFirstPersonIndex],
                        MWMechanics::oblivionMeleeSlot3Source(previous && previous->mFirstPerson ? &*previous->mFirstPerson : nullptr),
                        firstOutgoing);
                ESM4::RuntimeFirstPersonMeleeState firstState{clock, std::move(mirror)};
                if (firstOutgoing) firstState.mRetiringSequences.push_back(*firstOutgoing);
                Log(Debug::Verbose) << "M15 Player reaction resources selected: actor=" << key.serialize()
                    << " cause=" << id << " kind=" << static_cast<unsigned>(kind) << " native_group=" << *selected
                    << " body_group=" << body.mAnimationGroup << " first_group=" << firstState.mReaction->mAnimationGroup
                    << " selection_draws=" << selection.mDraws << " first_matched=" << selection.mFirstPersonMatched;
                if (kind == ESM4::MeleeReactionKind::BlockHit)
                {
                    Log(Debug::Verbose) << "M15 Player block resource selected: actor=" << key.serialize()
                        << " cause=" << id << " native_group=" << *selected << " group=" << body.mAnimationGroup
                        << " selection_draws=" << selection.mDraws << " variant=" << selection.mBodyIndex;
                    Log(Debug::Verbose) << "M15 Player first-person block resource selected: actor=" << key.serialize()
                        << " cause=" << id << " native_group=" << *selected
                        << " group=" << firstState.mReaction->mAnimationGroup
                        << " previous_cause=" << (previous && previous->mReaction ? previous->mReaction->mContactId : 0)
                        << " previous_first_cause=" << (previous && previous->mFirstPerson
                            && previous->mFirstPerson->mReaction ? previous->mFirstPerson->mReaction->mContactId : 0);
                }
                requested = std::move(body);
                retiring = std::move(bodyOutgoing);
                firstPerson = std::move(firstState);
                slot0 = std::move(bodyAdopted);
                firstSlot0 = std::move(firstAdopted);
                deltas.mRandomTransition = random;
                return true;
            }
            const auto selected = ESM4::resolveNativeReactionSequenceGroup(
                static_cast<std::uint16_t>((ESM4::nativeNpcBlockHitGroup(groupInput) & 0xff00)
                    | (kind == ESM4::MeleeReactionKind::BlockHit ? 28
                            : kind == ESM4::MeleeReactionKind::Recoil ? 30 : 31)), available);
            if (!selected) return true;
            const auto entry = std::find_if(catalog.begin(), catalog.end(), [&](const auto& candidate) {
                return candidate.mNativeGroup == *selected;
            });
            if (entry == catalog.end() || entry->mGroups.empty()
                || entry->mGroups.size() > std::numeric_limits<std::int32_t>::max()) return false;
            // NPC BlockHit retains its established Single path.
            // Recoil's static catalog has native insertion order: a second
            // resource promotes the freshly constructed cache to Multiple.
            if (kind == ESM4::MeleeReactionKind::BlockHit && entry->mGroups.size() != 1) return false;
            auto random = deltas.mRandomTransition;
            const auto randomState = random ? random->mNextState : mOblivionCombat->combatRandomState();
            const auto collection = entry->mGroups.size() == 1 ? ESM4::NativeSequenceCollection::Single
                : ESM4::NativeSequenceCollection::Multiple;
            const auto count = static_cast<std::uint32_t>(entry->mGroups.size());
            // Actual5E5690/470D20 samples the collection during preflight;
            // 477B60/476260 samples it again for playback. The first index is
            // discarded, but both draws follow this contact's armor-wear RNG.
            const auto preflight = ESM4::selectNativeSequenceVariant(collection, count, 255, randomState);
            const auto playback = ESM4::selectNativeSequenceVariant(collection, count, 255, preflight.mNextState);
            const auto extraDraws = preflight.mDraws + playback.mDraws;
            if (extraDraws)
            {
                const auto draws = (random ? random->mDraws : 0) + extraDraws;
                random = mOblivionCombat->prepareCombatRandom(draws);
                if (random->mNextState != playback.mNextState) return false;
            }
            const std::string group = entry->mGroups[playback.mIndex];
            Log(Debug::Verbose) << (kind == ESM4::MeleeReactionKind::Stagger
                    ? (actor.getType() == ESM::REC_CREA4 ? "M15 Creature Stagger resource selected: actor="
                                                       : "M15 NPC Stagger resource selected: actor=")
                    : kind == ESM4::MeleeReactionKind::Recoil
                        ? (actor.getType() == ESM::REC_CREA4 ? "M15 Creature recoil resource selected: actor="
                                                          : "M15 NPC recoil resource selected: actor=")
                    : player ? "M15 Player block resource selected: actor=" : "M15 NPC block resource selected: actor=")
                                << key.serialize() << " cause=" << id << " native_group=" << *selected
                                << " group=" << group << " selection_draws=" << extraDraws
                                << " variant=" << playback.mIndex;
            if (kind == ESM4::MeleeReactionKind::Stagger)
            {
                std::optional<MWMechanics::OblivionMeleeSlot0Source> adopted;
                std::optional<ESM4::RuntimeRetiringMeleeSequence> outgoing;
                auto result = prepareStaggerView(*animation, group, mOblivionCombat->animationClock(key), adopted, outgoing);
                requested = std::move(result);
                retiring = std::move(outgoing);
                slot0 = std::move(adopted);
                deltas.mRandomTransition = random;
                return true;
            }
            const auto metadata = MWMechanics::captureOblivionMeleeSequenceMetadata(*animation, group, true);
            const auto* source = animation->getControllerSequenceMetadata(group);
            if (!source || source->mWeight != 1) return false;
            ESM4::RuntimeMeleeReaction reaction{id, kind, group};
            const auto* previous = mOblivionCombat->findMeleeState(key);
            if (previous && std::any_of(previous->mRetiringSequences.begin(), previous->mRetiringSequences.end(),
                    [&](const auto& sequence) { return sequence.mAnimationGroup == group; }))
                return false;
            if (previous && previous->mReaction && previous->mReaction->mKind == reaction.mKind
                && previous->mReaction->mAnimationGroup == group)
            {
                // Original same-cached clamp restart owns one object and no
                // outgoing duplicate, even when its previous use is retiring.
                reaction.validate();
                requested = std::move(reaction);
                deltas.mRandomTransition = random;
                return true;
            }
            std::optional<ESM4::RuntimeRetiringMeleeSequence> outgoing;
            std::optional<std::uint8_t> priorFrames;
            if (previous && previous->mReaction)
            {
                const auto& old = *previous->mReaction;
                if (old.mKind == ESM4::MeleeReactionKind::Stagger || !old.mStarted || old.mInactive
                    || old.mRetirement || old.mPoseSnapshot || old.mSequenceTiming.mEasing
                    || !old.mSequenceTiming.mOffset || !old.mSequenceTiming.mLastInput)
                    return false;
                priorFrames = MWMechanics::captureOblivionMeleeSequenceMetadata(
                    *animation, old.mAnimationGroup, false).mBlendFrames;
                outgoing = ESM4::RuntimeRetiringMeleeSequence{
                    old.mContactId, old.mAnimationGroup, old.mAnimationTime, old.mSequenceTiming, {}};
            }
            else if (previous && previous->mStrike)
            {
                const auto& old = *previous->mStrike;
                if (!old.mSequenceTiming && old.mAnimationTime != 0) return false;
                priorFrames = MWMechanics::captureOblivionMeleeSequenceMetadata(
                    *animation, old.mAnimationGroup, false).mBlendFrames;
                outgoing = ESM4::RuntimeRetiringMeleeSequence{old.mActionId, old.mAnimationGroup,
                    old.mAnimationTime, old.mSequenceTiming.value_or(ESM4::MeleeSequenceTiming{}), {}};
                outgoing->mSequenceTiming.mEasing = false;
            }
            const float duration = ESM4::meleeBlendDuration(priorFrames, metadata.mBlendFrames, .1f);
            if (outgoing)
            {
                outgoing->mRetirement.mDuration = duration;
                outgoing->validate();
                reaction.mSequenceTiming.mEasing = true;
                reaction.mSequenceTiming.mEaseEnd = duration;
            }
            else if (mRendering->nativeReactionIntersectsFrustum(*animation))
            {
                reaction.mPoseSnapshot = animation->captureNativeSequencePose(group, 0);
                if (!reaction.mPoseSnapshot) return false;
                reaction.mSequenceTiming.mEasing = true;
                reaction.mSequenceTiming.mOffset = 0.f;
                reaction.mSequenceTiming.mEaseEnd = duration;
            }
            reaction.validate();
            requested = std::move(reaction);
            retiring = std::move(outgoing);
            deltas.mRandomTransition = random;
            return true;
        }
        catch (const std::exception& error)
        {
            Log(Debug::Verbose) << "M15 contact reaction preparation rejected: actor=" << key.serialize()
                                << " reason=" << error.what();
            return false;
        }
    }

    struct World::PreparedOblivionPhysicalContact::Data
    {
        struct ReactionBinding
        {
            Ptr mActor;
            osg::ref_ptr<const MWRender::Animation> mAnimation;
            osg::ref_ptr<const osg::Group> mRoot;
            bool mFirstPerson = false;
            bool isValid(const World& world) const noexcept
            {
                const auto* current = world.getAnimation(mActor);
                if (current && mFirstPerson) current = current->getPlaybackPeer();
                return current == mAnimation.get() && current->getObjectRoot() == mRoot.get();
            }
        };
        World* mWorld;
        std::weak_ptr<const char> mIdentity;
        std::uint64_t mGeneration;
        MWMechanics::OblivionCombatService* mCombat;
        Player* mPlayer;
        MWPhysics::PhysicsSystem* mPhysics;
        Scene* mScene;
        bool mGodMode;
        unsigned mRandomDraws = 0;
        std::uint64_t mId = 0;
        Ptr mAttacker, mVictim;
        bool mCommitted = false, mCanContinue = false, mSuppressBlockHit = false;
        bool mCounterSelected = false, mCounterPrepared = false;
        bool mSidePowerDisarmed = false;
        std::shared_ptr<MWMechanics::OblivionCombatService::PreparedPhysicalContact> mContact;
        std::vector<std::unique_ptr<PreparedOblivionEquipmentNotification>> mNotifications;
        bool mHasCharacterGenerationChange = false;
        std::optional<ESM4::CharacterGenerationState> mCharacterGenerationBefore, mCharacterGenerationAfter;
        std::optional<std::string> mContractedDisease;
        std::unique_ptr<PreparedEquippedWeaponDrops> mDrops;
        std::optional<WorldModel::RegistryGuard> mRegistry;
        std::vector<ReactionBinding> mReactionBindings;
        std::optional<bool> mEquipmentFirstPerson;
        std::vector<MWMechanics::OblivionPhysicalDisarm> mResolvedDisarms;
    };

    World::PreparedOblivionPhysicalContact::PreparedOblivionPhysicalContact(std::unique_ptr<Data> data)
        : mData(std::move(data)) {}
    World::PreparedOblivionPhysicalContact::~PreparedOblivionPhysicalContact() = default;

    unsigned World::PreparedOblivionPhysicalContact::randomDraws() const noexcept
    {
        return mData ? mData->mRandomDraws : 0;
    }

    bool World::PreparedOblivionPhysicalContact::isValid() const noexcept
    {
        if (!mData || mData->mIdentity.expired() || !mData->mRegistry->isValid()
            || !mData->mContact->isValid()
            || std::any_of(mData->mNotifications.begin(), mData->mNotifications.end(),
                [](const auto& notification) { return !notification->isValid(); })
            || std::any_of(mData->mReactionBindings.begin(), mData->mReactionBindings.end(),
                [&](const auto& binding) { return !binding.isValid(*mData->mWorld); })
            || (mData->mDrops && !mData->mDrops->isValid())) return false;
        const auto& world = *mData->mWorld;
        return world.mOblivionClearGeneration == mData->mGeneration
            && world.mOblivionCombat.get() == mData->mCombat && world.mPlayer.get() == mData->mPlayer
            && world.mPhysics.get() == mData->mPhysics && world.mWorldScene.get() == mData->mScene
            && world.getGodModeState() == mData->mGodMode
            && (!mData->mHasCharacterGenerationChange
                || mData->mPlayer->getOblivionCharacterGenerationState() == mData->mCharacterGenerationBefore)
            && (!mData->mEquipmentFirstPerson || world.isFirstPerson() == *mData->mEquipmentFirstPerson)
            && (!world.mRetainedSimulation || world.mRetainedSimulation->mDetached);
    }

    std::unique_ptr<World::PreparedOblivionPhysicalContact>
    World::PreparedOblivionPhysicalContact::prepareContinuation(
        const MWMechanics::OblivionPhysicalContactDeltas& deltas, bool blockHit, bool attackerRecoil)
    {
        if (!mData || !mData->mCommitted || !mData->mCanContinue || mData->mIdentity.expired()) return nullptr;
        auto& world = *mData->mWorld;
        if (world.mOblivionClearGeneration != mData->mGeneration
            || world.mOblivionCombat.get() != mData->mCombat || world.mPlayer.get() != mData->mPlayer
            || world.mPhysics.get() != mData->mPhysics || world.mWorldScene.get() != mData->mScene)
            return nullptr;
        return world.prepareOblivionPhysicalContactImpl(mData->mId, mData->mAttacker, mData->mVictim,
            deltas, blockHit, attackerRecoil, this);
    }

    std::unique_ptr<World::PreparedOblivionPhysicalContact>
    World::PreparedOblivionPhysicalContact::prepareDefaultParalysisContinuation(
        const MWMechanics::OblivionPhysicalContactDeltas& deltas, bool blockHit, bool attackerRecoil)
    {
        return prepareDefaultParalysis(deltas, blockHit, attackerRecoil, false);
    }

    std::unique_ptr<World::PreparedOblivionPhysicalContact>
    World::PreparedOblivionPhysicalContact::prepareDefaultParalysisBeforeSpeech()
    {
        return prepareDefaultParalysis({}, false, false, true);
    }

    std::unique_ptr<World::PreparedOblivionPhysicalContact>
    World::PreparedOblivionPhysicalContact::preparePhysicalKnockdownBeforeSpeech(float force)
    {
        if (!mData || !mData->mCommitted || !mData->mCanContinue || mData->mIdentity.expired()
            || !mData->mContact->preSpeechPhysicalHitAvailable()) return nullptr;
        auto& world = *mData->mWorld;
        const auto& position = mData->mAttacker.getRefData().getPosition();
        MWMechanics::OblivionPhysicalContactDeltas effect;
        effect.mVictimPhysicalHit = ESM4::RuntimePhysicalHit{mData->mId,
            {position.pos[0], position.pos[1], position.pos[2]}, force, world.getTimeStamp().getHour(), false};
        return world.prepareOblivionPhysicalContactImpl(mData->mId, mData->mAttacker, mData->mVictim,
            effect, false, false, this, false, true);
    }

    std::unique_ptr<World::PreparedOblivionPhysicalContact>
    World::PreparedOblivionPhysicalContact::prepareDefaultParalysis(
        const MWMechanics::OblivionPhysicalContactDeltas& deltas, bool blockHit, bool attackerRecoil, bool beforeSpeech)
    {
        if (!mData || !mData->mCommitted || !mData->mCanContinue || mData->mIdentity.expired()
            || !(beforeSpeech ? mData->mContact->preSpeechParalysisAvailable()
                              : mData->mContact->continuationAvailable())) return nullptr;
        auto& world = *mData->mWorld;
        if (world.mOblivionClearGeneration != mData->mGeneration
            || world.mOblivionCombat.get() != mData->mCombat || world.mPlayer.get() != mData->mPlayer
            || world.mPhysics.get() != mData->mPhysics || world.mWorldScene.get() != mData->mScene)
            return nullptr;
        if (deltas.mVictimDefaultParalysisPower)
            throw std::invalid_argument("World default paralysis resolves its own caster power");
        const auto& victim = mData->mVictim;
        const bool player = victim == world.getPlayerPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : victim.getCellRef().getFormKey();
        const auto* values = mData->mCombat->findActorValues(key);
        const auto* life = mData->mCombat->findActorLife(key);
        if (!values || !life) return nullptr;
        if (!player) (void)mData->mCombat->getNonPlayerValue(victim, 8);
        if (!supportsOblivionDefaultCombatParalysis(world.mStore)) return nullptr;
        float power = 1.f;
        if (life->mPhase == ESM4::ActorLifePhase::Alive
            && (player || values->mProcess == ESM4::ActorValueProcess::Active)
            && !(player && world.getGodModeState()))
        {
            power = MWMechanics::oblivionCombatSpellPower(world, victim);
            if (power < 0.f) return nullptr; // Outside the fixed owner's supported duration domain.
        }
        // Known life/process/god-mode rejection still consumes the same tail
        // once on commit, without consulting unreachable caster-power inputs.
        auto resolved = deltas;
        resolved.mVictimDefaultParalysisPower = power;
        return world.prepareOblivionPhysicalContactImpl(mData->mId, mData->mAttacker, victim,
            resolved, blockHit, attackerRecoil, this, beforeSpeech);
    }

    bool World::PreparedOblivionPhysicalContact::commit()
    {
        if (!isValid()) return false;
        const auto publish = [](void* context) noexcept {
            auto& data = *static_cast<PreparedOblivionPhysicalContact*>(context)->mData;
            if (!data.mContact->commit()) std::terminate();
            if (data.mHasCharacterGenerationChange)
                data.mPlayer->swapOblivionCharacterGenerationState(data.mCharacterGenerationAfter);
            for (auto& notification : data.mNotifications)
                if (!notification->commit()) std::terminate();
            data.mCommitted = true;
        };
        if (mData->mDrops)
        {
            if (mData->mDrops->commit({this,
                [](void* context) noexcept {
                    return static_cast<PreparedOblivionPhysicalContact*>(context)->isValid();
                }, publish}).isEmpty()) return false;
        }
        else publish(this);
        if (mData->mContractedDisease)
            MWBase::Environment::get().getWindowManager()->messageBox(*mData->mContractedDisease);
        return true;
    }

    namespace
    {
        std::optional<float> contactEnchantmentChargeAfter(
            const MWMechanics::OblivionPhysicalContactDeltas& deltas, const Ptr& owner, const Ptr& item)
        {
            std::optional<float> result;
            for (const auto& change : deltas.mEnchantmentChargeChanges)
                if (change.mOwner == owner && change.mItem == item)
                {
                    if (result) throw std::invalid_argument("duplicate dropped weapon charge request");
                    result = change.mCharge;
                }
            return result;
        }

        std::optional<float> disarmConditionAfterWear(
            const MWMechanics::OblivionPhysicalContactDeltas& deltas,
            const MWMechanics::OblivionPhysicalDisarm& disarm)
        {
            std::optional<float> result;
            for (const auto& change : deltas.mConditionChanges)
                if (change.mItem == disarm.mItem)
                {
                    if (change.mOwner != disarm.mOwner
                        || change.mBreakDisposition != MWMechanics::OblivionWeaponBreakDisposition::None)
                        throw std::invalid_argument("native disarm cannot duplicate equipment breakage");
                    result = change.mCondition;
                }
            return result;
        }
    }

    void World::validateOblivionContactDisarms(const MWMechanics::OblivionPhysicalContactDeltas& deltas) const
    {
        std::set<Ptr> owners;
        for (const auto& request : deltas.mDisarms)
        {
            if (request.mOwner.isEmpty() || request.mItem.isEmpty()
                || (request.mOwner != getPlayerConstPtr() && request.mOwner.getType() != ESM::REC_NPC_4
                    && request.mOwner.getType() != ESM::REC_CREA4)
                || request.mItem.getType() != ESM::REC_WEAP || !owners.insert(request.mOwner).second)
                throw std::invalid_argument("native disarm requires distinct native actor weapon owners");
            const auto id = OblivionProfileServices::nativeItemId(mStore, request.mItem.getCellRef().getRefId());
            const auto* form = id.getIf<ESM::FormId>();
            const auto* weapon = form ? mStore.get<ESM4::Weapon>().search(*form) : nullptr;
            if (!weapon || (weapon->mFlags & ESM4::Rec_Persistent))
                throw std::invalid_argument("native disarm cannot drop an unresolved or quest weapon");
            (void)disarmConditionAfterWear(deltas, request);
        }
    }

    std::unique_ptr<World::PreparedOblivionPhysicalContact> World::prepareOblivionPhysicalContact(
        std::uint64_t id, const Ptr& attacker, const Ptr& victim,
        const MWMechanics::OblivionPhysicalContactDeltas& deltas, bool blockHit, bool attackerRecoil)
    {
        return prepareOblivionPhysicalContactImpl(id, attacker, victim, deltas, blockHit, attackerRecoil, nullptr);
    }

    std::unique_ptr<World::PreparedOblivionPhysicalContact> World::prepareOblivionPhysicalContactImpl(
        std::uint64_t id, const Ptr& attacker, const Ptr& victim,
        const MWMechanics::OblivionPhysicalContactDeltas& deltas, bool blockHit, bool attackerRecoil,
        PreparedOblivionPhysicalContact* previous, bool preSpeechParalysis, bool preSpeechPhysicalHit)
    {
        validateOblivionContactDisarms(deltas);
        auto contact = prepareOblivionPhysicalContactResources(id, attacker, victim, deltas,
            blockHit, attackerRecoil, previous, preSpeechParalysis, preSpeechPhysicalHit);
        if (!contact) return nullptr;
        // Defensive mastery can select a disarm while resources are prepared.
        // Its resolved request must reach the same drop factory as an explicit
        // Counter request before any contact or RNG state can publish.
        auto resolved = deltas;
        resolved.mDisarms = contact->mData->mResolvedDisarms;
        validateOblivionContactDisarms(resolved);
        std::vector<EquippedWeaponDrop> drops;
        for (const auto& change : deltas.mConditionChanges)
            if (change.mBreakDisposition == MWMechanics::OblivionWeaponBreakDisposition::Drop)
            {
                if (!mRendering || !mPhysics) return nullptr;
                auto* animation = dynamic_cast<MWRender::ESM4EquipmentAnimation*>(mRendering->getAnimation(change.mOwner));
                if (!animation) return nullptr;
                drops.push_back({change.mOwner, change.mItem, *animation, change.mCondition, false,
                    contactEnchantmentChargeAfter(deltas, change.mOwner, change.mItem)});
            }
        for (const auto& disarm : resolved.mDisarms)
        {
            if (!mRendering || !mPhysics) return nullptr;
            auto* animation = mRendering->getAnimation(disarm.mOwner);
            if (!animation) return nullptr;
            drops.push_back({disarm.mOwner, disarm.mItem, *animation, disarmConditionAfterWear(resolved, disarm), true,
                contactEnchantmentChargeAfter(resolved, disarm.mOwner, disarm.mItem)});
        }
        if (!drops.empty())
            contact->mData->mDrops = prepareEquippedWeaponDrops(*this, mRendering->getObjects(), *mPhysics, drops);
        return contact;
    }

    std::unique_ptr<World::PreparedOblivionPhysicalContact> World::prepareOblivionPhysicalContactWithWeaponDrops(
        std::uint64_t id, const Ptr& attacker, const Ptr& victim,
        const MWMechanics::OblivionPhysicalContactDeltas& deltas, MWRender::Objects& objects,
        MWPhysics::PhysicsSystem& physics, std::span<const EquippedWeaponDrop> drops)
    {
        validateOblivionContactDisarms(deltas);
        auto contact = prepareOblivionPhysicalContactResources(id, attacker, victim, deltas);
        if (!contact) return nullptr;
        auto resolved = deltas;
        resolved.mDisarms = contact->mData->mResolvedDisarms;
        validateOblivionContactDisarms(resolved);
        std::size_t expected = 0;
        for (const auto& change : deltas.mConditionChanges)
            if (change.mBreakDisposition == MWMechanics::OblivionWeaponBreakDisposition::Drop)
            {
                ++expected;
                const auto count = std::count_if(drops.begin(), drops.end(), [&](const auto& drop) {
                    return drop.mActor == change.mOwner && drop.mItem == change.mItem
                        && drop.mConditionAfterWear == std::optional<float>(0.f) && !drop.mUseDefaultPlacement
                        && drop.mEnchantmentChargeAfter == contactEnchantmentChargeAfter(deltas, change.mOwner, change.mItem);
                });
                if (change.mCondition != 0 || change.mOwner.isEmpty() || change.mOwner == getPlayerPtr()
                    || (change.mOwner.getType() != ESM::REC_NPC_4 && change.mOwner.getType() != ESM::REC_CREA4) || count != 1)
                    throw std::invalid_argument("native contact drop requires one matching broken actor weapon");
            }
        for (const auto& disarm : resolved.mDisarms)
        {
            ++expected;
            const auto condition = disarmConditionAfterWear(resolved, disarm);
            if (std::count_if(drops.begin(), drops.end(), [&](const auto& drop) {
                    return drop.mActor == disarm.mOwner && drop.mItem == disarm.mItem
                        && drop.mConditionAfterWear == condition && drop.mUseDefaultPlacement
                        && drop.mEnchantmentChargeAfter == contactEnchantmentChargeAfter(resolved, disarm.mOwner, disarm.mItem);
                }) != 1)
                throw std::invalid_argument("native contact disarm requires one matching intact weapon drop");
        }
        if (expected == 0 || expected != drops.size())
            throw std::invalid_argument("native contact drop requests do not match contact dispositions");
        contact->mData->mDrops = prepareEquippedWeaponDrops(*this, objects, physics, drops);
        return contact;
    }

    std::unique_ptr<World::PreparedOblivionPhysicalContact> World::prepareOblivionPhysicalContactResources(
        std::uint64_t id, const Ptr& attacker, const Ptr& victim,
        const MWMechanics::OblivionPhysicalContactDeltas& deltas, bool blockHit, bool attackerRecoil,
        PreparedOblivionPhysicalContact* previous, bool preSpeechParalysis, bool preSpeechPhysicalHit)
    {
        if (!mOblivionCombat || attacker.isEmpty())
            return nullptr;
        const bool player = attacker == getPlayerPtr();
        if (!player && attacker.getType() != ESM::REC_NPC_4 && attacker.getType() != ESM::REC_CREA4)
            return nullptr;
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : attacker.getCellRef().getFormKey();
        if (!previous && !mOblivionCombat->isActionPending(id, key))
            return nullptr;
        if (!victim.isEmpty() && victim != getPlayerPtr()
            && victim.getType() != ESM::REC_NPC_4 && victim.getType() != ESM::REC_CREA4)
            return nullptr;
        if (attackerRecoil && ((!blockHit && !previous)
            || (!player && attacker.getType() != ESM::REC_NPC_4 && attacker.getType() != ESM::REC_CREA4)))
            return nullptr;
        const bool essential = !victim.isEmpty() && victim.getClass().isEssential(victim);
        const auto recovery = essential
            ? resolveOblivionEssentialRecoverySettings(mStore) : ESM4::EssentialRecoverySettings{};
        if (blockHit && (victim.isEmpty() || (victim != getPlayerPtr()
                && victim.getType() != ESM::REC_NPC_4 && victim.getType() != ESM::REC_CREA4)))
            return nullptr;
        auto preparedDeltas = deltas;
        std::optional<std::string> contractedDisease;
        const auto* strike = mOblivionCombat->findMeleeState(key);
        if (!previous && victim == getPlayerPtr() && attacker.getType() == ESM::REC_CREA4
            && hasOblivionBaseCombatPackage(key).value_or(false) && strike && strike->mStrike
            && strike->mStrike->mActionId == id && strike->mStrike->mWeaponBase.isNull())
        {
            const auto* carrier = mOblivionCombat->findActorValues(key);
            if (carrier && carrier->mLeveledContactSpells && !carrier->mLeveledContactSpells->empty())
            {
                const auto sources = resolveOblivionCreatureContactSpellSources(mStore, carrier->mBase);
                if (!sources) return nullptr;
                for (const auto& selected : *carrier->mLeveledContactSpells)
                    if (std::none_of(sources->begin(), sources->end(), [&](const auto& source) {
                            return source.mList->containsSpell(selected);
                        }))
                        throw std::invalid_argument("native contact carrier lost its selected spell source");
                const auto& spell = carrier->mLeveledContactSpells->back();
                const std::array requested{spell};
                const auto disease = resolveOblivionPassiveAbilityInputs(mStore, requested).front();
                std::vector<const ESM4::GameSetting*> settings;
                std::set<ESM::FormId> seen;
                std::string message = "You have contracted %s.";
                for (const auto& setting : mStore.get<ESM4::GameSetting>())
                    if (seen.insert(setting.mId).second)
                    {
                        const auto* winning = mStore.get<ESM4::GameSetting>().search(setting.mId);
                        settings.push_back(winning);
                        if (Misc::StringUtils::ciEqual(winning->mEditorId, "sContractedDisease"))
                        {
                            const auto* text = std::get_if<std::string>(&winning->mData);
                            if (!text) throw std::invalid_argument("incorrect native disease notification setting type");
                            message = *text;
                        }
                    }
                const auto policy = ESM4::buildDiseaseTransferSettings(settings);
                // Draw placement is deliberately after prepared armor wear in
                // this fork. Native6171F0 runs before mitigation. Probability,
                // ownership and once-only RNG publication are preserved; an
                // identical original random sequence is not claimed.
                const auto state = preparedDeltas.mRandomTransition
                    ? preparedDeltas.mRandomTransition->mNextState : mOblivionCombat->combatRandomState();
                const auto draw = ESM4::combatRandomDraw(state);
                const auto draws = preparedDeltas.mRandomTransition ? preparedDeltas.mRandomTransition->mDraws + 1 : 1;
                preparedDeltas.mRandomTransition = MWMechanics::OblivionCombatRandomTransition{
                    mOblivionCombat->combatRandomState(), draw.mNextState, draws};
                const auto* receiving = mOblivionCombat->findActorValues(ESM::FormKey::dynamic("player", 1));
                if (!receiving || !receiving->mPassiveAbilities) return nullptr;
                if (ESM4::diseaseTransferSucceeds(mOblivionCombat->getPlayerIntegerValue(63),
                        policy.mBase, policy.mMultiplier, draw.mValue % 100)
                    && std::none_of(receiving->mPassiveAbilities->begin(), receiving->mPassiveAbilities->end(),
                        [&](const auto& owned) { return owned.mSpell == spell; }))
                {
                    if (!MWBase::Environment::get().getWindowManagerOrNull()) return nullptr;
                    preparedDeltas.mVictimDisease = std::make_shared<const ESM4::PassiveAbilityInput>(disease);
                    const auto* definition = mStore.search<ESM4::Spell>(spell);
                    contractedDisease = Misc::StringUtils::format(message, definition->mFullName);
                }
            }
        }
        const auto prepareHeldCancellation = [&](const Ptr& actor, const auto& request, auto& sources) {
            if (!request || (request->mKind != ESM4::MeleeReactionKind::Recoil
                    && request->mKind != ESM4::MeleeReactionKind::Stagger) || !sources.empty()) return true;
            const auto heldActor = actor == getPlayerPtr() ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
            const auto* state = mOblivionCombat->findMeleeState(heldActor);
            if (!state) return true;
            const auto hasResident = [](const auto& held) {
                return std::any_of(held.begin(), held.end(), [](const auto& entry) { return entry.resident(); });
            };
            if (!hasResident(state->mHeldBlocks)
                && (!state->mFirstPerson || !hasResident(state->mFirstPerson->mHeldBlocks))) return true;
            auto* animation = const_cast<MWRender::Animation*>(static_cast<const World&>(*this).getAnimation(actor));
            if (!animation) return false;
            const auto append = [&](MWRender::Animation& view, const auto& held, bool first) {
                for (const auto& entry : held)
                    if (entry.resident())
                    {
                        auto source = MWMechanics::captureOblivionMeleeSequenceMetadata(view, entry.mAnimationGroup, false);
                        source.mFirstPerson = first;
                        sources.push_back(source);
                    }
            };
            try
            {
                append(*animation, state->mHeldBlocks, false);
                if (state->mFirstPerson && hasResident(state->mFirstPerson->mHeldBlocks))
                {
                    auto* peer = animation->getPlaybackPeer();
                    if (!peer) return false;
                    append(*peer, state->mFirstPerson->mHeldBlocks, true);
                }
                return true;
            }
            catch (const std::invalid_argument&) { return false; }
        };
        const auto prepareHeldEquipment = [&] {
            for (auto [owner, packet] : std::array<std::pair<Ptr,
                     std::optional<MWMechanics::OblivionHeldBlockEquipmentSources>*>, 2>{{
                     {attacker, &preparedDeltas.mAttackerHeldEquipment},
                     {victim, &preparedDeltas.mVictimHeldEquipment}}})
            {
                if (owner.isEmpty() || *packet) continue;
                const auto heldActor = owner == getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
                    : owner.getCellRef().getFormKey();
                const bool requested = std::any_of(preparedDeltas.mConditionChanges.begin(),
                    preparedDeltas.mConditionChanges.end(), [&](const auto& change) {
                        return change.mOwner == owner
                            && change.mBreakDisposition != MWMechanics::OblivionWeaponBreakDisposition::None
                            && (change.mItem.getType() == ESM::REC_ARMO || owner == victim);
                    }) || std::any_of(preparedDeltas.mDisarms.begin(), preparedDeltas.mDisarms.end(),
                        [&](const auto& disarm) { return disarm.mOwner == owner; });
                if (!requested) continue;
                if (owner == getPlayerPtr() && getGodModeState()) continue;
                const auto* state = mOblivionCombat->findMeleeState(heldActor);
                const auto resident = [](const auto& held) {
                    return std::any_of(held.begin(), held.end(), [](const auto& entry) { return entry.resident(); });
                };
                if (!state || (!resident(state->mHeldBlocks)
                        && (!state->mFirstPerson || !resident(state->mFirstPerson->mHeldBlocks)))) continue;
                if (mOblivionCombat->getProcessAction(heldActor) != 6) continue;
                auto* animation = const_cast<MWRender::Animation*>(static_cast<const World&>(*this).getAnimation(owner));
                if (!animation || !animation->getObjectRoot()) return false;
                MWMechanics::OblivionHeldBlockEquipmentSources prepared;
                prepared.mFirstPersonActive = owner == getPlayerPtr() && isFirstPerson();
                const auto append = [&](MWRender::Animation& view, const auto& held, bool first) {
                    for (const auto& entry : held)
                        if (entry.resident())
                        {
                            auto source = MWMechanics::captureOblivionMeleeSequenceMetadata(view, entry.mAnimationGroup, false);
                            source.mFirstPerson = first;
                            prepared.mSequences.push_back(source);
                        }
                };
                try
                {
                    append(*animation, state->mHeldBlocks, false);
                    if (state->mFirstPerson && resident(state->mFirstPerson->mHeldBlocks))
                    {
                        auto* peer = animation->getPlaybackPeer();
                        if (!peer || !peer->getObjectRoot()) return false;
                        append(*peer, state->mFirstPerson->mHeldBlocks, true);
                    }
                }
                catch (const std::invalid_argument&) { return false; }
                *packet = std::move(prepared);
            }
            return true;
        };
        if (!prepareHeldCancellation(attacker, preparedDeltas.mAttackerReaction, preparedDeltas.mAttackerHeldSources)
            || (!victim.isEmpty() && !prepareHeldCancellation(victim,
                preparedDeltas.mVictimReaction, preparedDeltas.mVictimHeldSources))) return nullptr;
        if (!prepareHeldEquipment()) return nullptr;
        const auto prepare = [&] {
            const auto base = resolveOblivionPlayerDynamicBaseSettings(mStore);
            if (preSpeechPhysicalHit)
            {
                if (!previous || !preparedDeltas.mVictimPhysicalHit)
                    throw std::logic_error("pre-speech physical hit requires its committed Backward prefix");
                const auto& hit = *preparedDeltas.mVictimPhysicalHit;
                return previous->mData->mContact->preparePreSpeechPhysicalHit(hit.mSourcePosition,
                    hit.mForce, hit.mStartedHour, mPlayer.get(), base, getGodModeState());
            }
            if (preSpeechParalysis)
            {
                if (!previous || !preparedDeltas.mVictimDefaultParalysisPower)
                    throw std::logic_error("pre-speech paralysis requires its committed forward-power prefix");
                return previous->mData->mContact->preparePreSpeechParalysis(
                    *preparedDeltas.mVictimDefaultParalysisPower, mPlayer.get(), base, getGodModeState());
            }
            return previous ? previous->mData->mContact->prepareContinuation(preparedDeltas, mPlayer.get(), base,
                                  getGodModeState())
                            : mOblivionCombat->preparePhysicalContact(id, attacker, victim, preparedDeltas, mPlayer.get(),
                                  essential, recovery, base, getGodModeState());
        };
        auto contact = prepare();
        if (!contact) return nullptr;
        bool sidePowerQuery = false, sidePowerDisarmed = false;
        const auto* melee = mOblivionCombat->findMeleeState(key);
        if (!previous && contact->victimRemainsAlive() && preparedDeltas.mOrdinaryHitArguments
            && melee && melee->mStrike && melee->mStrike->mActionId == id
            && (melee->mStrike->mKind == ESM4::MeleeStrikeKind::LeftPower
                || melee->mStrike->mKind == ESM4::MeleeStrikeKind::RightPower))
        {
            sidePowerQuery = true;
            // Stage disarm in the damage transaction, before speech callbacks.
            // Its draw follows wear, rather than requiring native RNG parity
            // with the later general-hit knockdown/speech selection.
            const auto selected = MWMechanics::prepareOblivionSidePowerConsequences(
                *this, attacker, victim, melee->mStrike->mKind, preparedDeltas);
            if (!selected) return nullptr;
            sidePowerDisarmed = *selected;
            if (sidePowerDisarmed && !preparedDeltas.mDeferSidePowerStagger
                && !prepareOblivionStaggerReaction(id, victim, preparedDeltas)) return nullptr;
        }
        const bool defensiveQuery = blockHit && !deltas.mVictimCounterRequested && contact->victimRemainsAlive();
        bool counterSelected = deltas.mVictimCounterRequested;
        if (defensiveQuery)
        {
            const auto outcome = MWMechanics::prepareOblivionDefensiveBlockConsequences(
                *this, attacker, victim, preparedDeltas, previous != nullptr);
            if (!outcome) return nullptr;
            counterSelected = outcome->mCounterSelected;
        }
        const bool stagger = preparedDeltas.mVictimReaction
            && preparedDeltas.mVictimReaction->mKind == ESM4::MeleeReactionKind::Stagger;
        const bool suppressBlockHit = (previous && previous->mData->mSuppressBlockHit)
            || std::any_of(deltas.mConditionChanges.begin(), deltas.mConditionChanges.end(), [&](const auto& change) {
                return change.mOwner == victim && change.mBreakDisposition != MWMechanics::OblivionWeaponBreakDisposition::None;
            });
        if (blockHit && !counterSelected && !stagger && contact->victimRemainsAlive() && !suppressBlockHit)
        {
            if (!prepareOblivionBlockHitReaction(id, victim, preparedDeltas)) return nullptr;
        }
        if (attackerRecoil && !counterSelected && (contact->victimRemainsAlive() || (previous && !blockHit))
            && !prepareOblivionContactReaction(id, attacker, ESM4::MeleeReactionKind::Recoil, true, preparedDeltas))
            return nullptr;
        if (preparedDeltas.mVictimCounterRequested && !preparedDeltas.mVictimCounter && contact->victimRemainsAlive()
            && !prepareOblivionCounterStrike(victim, preparedDeltas)) return nullptr;
        if (!prepareHeldCancellation(attacker, preparedDeltas.mAttackerReaction, preparedDeltas.mAttackerHeldSources)
            || (!victim.isEmpty() && !prepareHeldCancellation(victim,
                preparedDeltas.mVictimReaction, preparedDeltas.mVictimHeldSources))) return nullptr;
        if (!prepareHeldEquipment()) return nullptr;
        if (sidePowerQuery || defensiveQuery || preparedDeltas.mVictimReaction || preparedDeltas.mAttackerReaction || preparedDeltas.mVictimCounter)
        {
            contact = prepare();
            if (!contact) return nullptr;
        }
        auto data = std::make_unique<PreparedOblivionPhysicalContact::Data>();
        data->mWorld = this;
        data->mId = id;
        data->mAttacker = attacker;
        data->mVictim = victim;
        data->mCanContinue = !previous && !blockHit && !attackerRecoil;
        data->mSuppressBlockHit = suppressBlockHit;
        data->mIdentity = mOblivionRestoreIdentity;
        data->mGeneration = mOblivionClearGeneration;
        data->mCombat = mOblivionCombat.get();
        data->mPlayer = mPlayer.get();
        data->mPhysics = mPhysics.get();
        data->mScene = mWorldScene.get();
        data->mGodMode = getGodModeState();
        data->mRandomDraws = preparedDeltas.mRandomTransition ? preparedDeltas.mRandomTransition->mDraws : 0;
        data->mSidePowerDisarmed = sidePowerDisarmed;
        data->mCounterSelected = counterSelected;
        data->mCounterPrepared = preparedDeltas.mVictimCounter.has_value();
        data->mContact = std::move(contact);
        data->mResolvedDisarms = preparedDeltas.mDisarms;
        for (const auto& [owner, requested] : std::array<std::pair<Ptr, bool>, 2>{{
                 {attacker, preparedDeltas.mAttackerReaction.has_value()},
                 {victim, preparedDeltas.mVictimReaction.has_value() || preparedDeltas.mVictimCounter.has_value()}}})
            if (requested)
                if (const auto* animation = static_cast<const World&>(*this).getAnimation(owner))
                {
                    data->mReactionBindings.push_back({owner, animation, animation->getObjectRoot()});
                    const bool firstRequested = owner == attacker ? preparedDeltas.mAttackerFirstPerson.has_value()
                        : preparedDeltas.mVictimFirstPerson.has_value()
                            || (preparedDeltas.mVictimCounter && preparedDeltas.mVictimCounter->mFirstPerson);
                    if (firstRequested)
                    {
                        const auto* first = animation->getPlaybackPeer();
                        if (!first) return nullptr;
                        data->mReactionBindings.push_back({owner, first, first->getObjectRoot(), true});
                    }
                }
        for (const auto& [owner, packet] : std::array<std::pair<Ptr,
                 const std::optional<MWMechanics::OblivionHeldBlockEquipmentSources>*>, 2>{{
                 {attacker, &preparedDeltas.mAttackerHeldEquipment},
                 {victim, &preparedDeltas.mVictimHeldEquipment}}})
            if (*packet)
                if (const auto* animation = static_cast<const World&>(*this).getAnimation(owner))
                {
                    if (!animation->getObjectRoot()) return nullptr;
                    data->mReactionBindings.push_back({owner, animation, animation->getObjectRoot()});
                    if (owner == getPlayerPtr())
                    {
                        const bool first = isFirstPerson();
                        if (first != (*packet)->mFirstPersonActive) return nullptr;
                        data->mEquipmentFirstPerson = first;
                    }
                    if (std::any_of((*packet)->mSequences.begin(), (*packet)->mSequences.end(),
                            [](const auto& source) { return source.mFirstPerson; }))
                    {
                        const auto* peer = animation->getPlaybackPeer();
                        if (!peer || !peer->getObjectRoot()) return nullptr;
                        data->mReactionBindings.push_back({owner, peer, peer->getObjectRoot(), true});
                    }
                }
        for (const auto& condition : deltas.mConditionChanges)
            if (condition.mBreakDisposition == MWMechanics::OblivionWeaponBreakDisposition::Unequip)
                data->mNotifications.push_back(prepareOblivionEquipmentNotification(
                    [contact = data->mContact, item = condition.mItem] { contact->notifyEquipmentChange(item); }));
        if (!previous && !victim.isEmpty() && deltas.mOrdinaryHitArguments
            && deltas.mOrdinaryHitArguments->mDamagePath)
        {
            const auto& hit = *deltas.mOrdinaryHitArguments;
            const unsigned skill = player ? hit.mUsedSkill : victim == getPlayerPtr() && hit.mActiveBlock ? 15 : 255;
            if (skill != 255)
                if (auto next = prepareOblivionCharacterGenerationSkillUse(*this, skill, 0, 1.f))
                {
                    data->mHasCharacterGenerationChange = true;
                    data->mCharacterGenerationBefore = mPlayer->getOblivionCharacterGenerationState();
                    data->mCharacterGenerationAfter = std::move(next);
                }
        }
        data->mRegistry.emplace(mWorldModel.prepareRegistryGuard());
        data->mContractedDisease = std::move(contractedDisease);
        return std::unique_ptr<PreparedOblivionPhysicalContact>(new PreparedOblivionPhysicalContact(std::move(data)));
    }

    bool World::supportsOblivionEnemyHitNotification(const Ptr& attacker, const Ptr& victim) const
    {
        if (!mOblivionCombat || !mOblivionRuntimeState || !mPlayer || attacker.isEmpty() || victim.isEmpty()
            || attacker != getPlayerConstPtr() || victim.getType() != ESM::REC_NPC_4) return false;
        const auto owner = victim.getCellRef().getFormKey();
        const auto* values = mOblivionCombat->findActorValues(owner);
        const auto* life = mOblivionCombat->findActorLife(owner);
        if (!values || values->mProcess != ESM4::ActorValueProcess::Active
            || !life || life->mPhase != ESM4::ActorLifePhase::Alive
            || !getOblivionIgnoreFriendlyHits(owner).has_value()) return false;
        const auto controller = mOblivionRuntimeState->mCombatControllers.find(owner);
        if (controller == mOblivionRuntimeState->mCombatControllers.end()
            || controller->second.size() != 1) return false;
        const auto& target = controller->second.front();
        if (target.mTarget != ESM::FormKey::dynamic("player", 1) || target.mMarker != 1) return false;
        const auto policy = mOblivionCombat->resolveCombatPolicy(mStore, values->mBase, owner);
        return !policy.mStyle.isNull() && MWMechanics::isOblivionStationaryMeleeStyle(policy.mStandard);
    }

    std::optional<unsigned> World::commitOblivionPlayerNpcHit(std::uint64_t id,
        const Ptr& attacker, const Ptr& victim, const MWMechanics::OblivionPhysicalContactDeltas& deltas, const std::function<void()>& beforeDamage)
    {
        auto* combat = mOblivionCombat.get();
        const auto player = getPlayerPtr();
        if (!combat || attacker.isEmpty() || victim.isEmpty() || !deltas.mOrdinaryHitArguments
            || (attacker != player && victim != player)
            || (attacker != player && attacker.getType() != ESM::REC_NPC_4)
            || (victim != player && victim.getType() != ESM::REC_NPC_4)) return std::nullopt;
        const auto attackerKey = attacker == player ? ESM::FormKey::dynamic("player", 1) : attacker.getCellRef().getFormKey();
        if (!combat->isActionPending(id, attackerKey)) return std::nullopt;
        const auto* melee = combat->findMeleeState(attackerKey);
        const bool backwardPower = melee && melee->mStrike && melee->mStrike->mActionId == id
            && melee->mStrike->mKind == ESM4::MeleeStrikeKind::BackwardPower;
        const bool forwardPower = melee && melee->mStrike && melee->mStrike->mActionId == id
            && melee->mStrike->mKind == ESM4::MeleeStrikeKind::ForwardPower;
        if (forwardPower && !supportsOblivionDefaultCombatParalysis(mStore)) return std::nullopt;
        const bool enemyNotification = supportsOblivionEnemyHitNotification(attacker, victim);
        const auto raw = *deltas.mOrdinaryHitArguments;
        if (raw.mUsedSkill < 12 || raw.mUsedSkill > 32 || deltas.mKnockback
            || deltas.mAttackerReaction || deltas.mVictimReaction || deltas.mVictimCounterRequested
            || deltas.mVictimCounter || !deltas.mDisarms.empty())
            throw std::invalid_argument("ordinary hit requires an unfinished resource prefix");
        if (!std::isfinite(raw.mHealth) || raw.mHealth < 0
            || !std::isfinite(raw.mFatigue) || raw.mFatigue < 0
            || !std::isfinite(raw.mPreArmorDamage) || raw.mPreArmorDamage < 0
            || !std::isfinite(raw.mBlockAbsorbedFraction)
            || raw.mBlockAbsorbedFraction < 0 || raw.mBlockAbsorbedFraction > 1)
            throw std::invalid_argument("ordinary hit arguments outside the native supported domain");
        const auto preArmorDamage = ESM4::convertActorBaseFloat(
            raw.mPreArmorDamage, ESM4::ActorValueConversionMode::Sse);
        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seen;
        for (const auto& record : mStore.get<ESM4::GameSetting>())
            if (seen.insert(record.mId).second) settings.push_back(mStore.get<ESM4::GameSetting>().search(record.mId));
        const auto physical = ESM4::buildPhysicalCombatSettings(settings);
        const auto knockdown = ESM4::buildKnockdownSettings(settings);
        const auto speech = ESM4::buildOrdinaryHitSpeechSettings(settings);
        const auto mastery = ESM4::buildCombatMasterySettings(settings);
        const auto procs = ESM4::buildMasteryProcSettings(settings);
        const auto cone = ESM4::buildCombatHitConeAngle(settings);
        const auto physicalHitForce = backwardPower
            ? ESM4::masteryPhysicalKnockdownForce(ESM4::buildMasteryKnockdownForceSettings(settings)) : 0.f;
        const auto startRandom = combat->combatRandomState();
        auto prefixDeltas = deltas;
        prefixDeltas.mDeferSidePowerStagger = true;
        auto prefixContact = prepareOblivionPhysicalContact(id, attacker, victim, prefixDeltas);
        if (!prefixContact) return std::nullopt;
        const auto attackerLease = attacker.getRefData().prepareRuntimeIdentity();
        const auto victimLease = victim.getRefData().prepareRuntimeIdentity();
        const auto worldLease = std::weak_ptr<const char>(mOblivionRestoreIdentity);
        const auto generation = mOblivionClearGeneration;
        if (!prefixContact->isValid()) return std::nullopt;
        if (beforeDamage) beforeDamage();
        if (!prefixContact->commit()) return std::nullopt;
        const auto contextExists = [&] {
            return !worldLease.expired() && !attackerLease.expired() && !victimLease.expired()
                && mOblivionClearGeneration == generation && mOblivionCombat.get() == combat;
        };
        if (!contextExists()) return std::nullopt;
        const auto key = [&](const Ptr& actor) {
            return actor == player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        };
        const auto integer = [&](const Ptr& actor, std::uint8_t av) {
            return actor == player ? combat->getPlayerIntegerValue(av) : combat->getNonPlayerIntegerValue(actor, av);
        };
        const auto base = [&](const Ptr& actor, std::uint8_t av) {
            return actor == player ? combat->getPlayerBaseValue(av) : combat->getNonPlayerBaseValue(key(actor), av, mStore);
        };
        const auto* receiving = combat->findActorValues(key(victim));
        const auto* life = combat->findActorLife(key(victim));
        if (!receiving || !life) return std::nullopt;
        const float fatigue = victim == player ? combat->getPlayerValue(10) : combat->getNonPlayerValue(victim, 10);
        ESM4::OrdinaryHitReactionInput input{raw.mHealth, raw.mFatigue,
            preArmorDamage,
            integer(victim, 10), integer(victim, 3), integer(victim, 7), integer(victim, 8),
            ESM4::combatFatigueRatio(fatigue, ESM4::combatBaseValue(receiving->mValues[10].mBase)),
            base(attacker, raw.mUsedSkill), base(victim, 4), 0,
            life->mPhase == ESM4::ActorLifePhase::Alive, false,
            {0, 0, raw.mBlockAbsorbedFraction, raw.mBareHandBlock, raw.mActiveBlock, false, raw.mAttackerHasWeapon},
            raw.mDamagePath};
        std::array<std::uint16_t, 3> draws;
        auto cursor = combat->combatRandomState();
        for (auto& value : draws) { const auto draw = ESM4::combatRandomDraw(cursor); value = draw.mValue; cursor = draw.mNextState; }
        const auto masteryPrefix = ESM4::hitMasteryPrefix(input,
            forwardPower ? ESM4::MasteryAttack::Forward
                : backwardPower ? ESM4::MasteryAttack::Backward : ESM4::MasteryAttack::Normal,
            draws, knockdown, physical, procs, mastery);
        for (unsigned i = 0; i < masteryPrefix.mDraws; ++i) combat->drawNativeRandom();
        if (masteryPrefix.mParalysis)
        {
            auto effect = prefixContact->prepareDefaultParalysisBeforeSpeech();
            if (!effect || !effect->commit())
                throw std::runtime_error("forward-power paralysis rejected after accepted damage");
            Log(Debug::Verbose) << "M15 forward-power paralysis published: actor=" << key(victim).serialize()
                                << " cause=" << id;
        }
        if (masteryPrefix.mPhysicalKnockdown)
        {
            auto effect = prefixContact->preparePhysicalKnockdownBeforeSpeech(physicalHitForce);
            if (!effect || !effect->commit())
                throw std::runtime_error("Backward-power knockdown rejected after accepted damage");
            Log(Debug::Verbose) << "M15 Backward-power physical hit published: actor=" << key(victim).serialize()
                                << " cause=" << id;
        }
        const auto speechDraw = ESM4::combatRandomDraw(combat->combatRandomState());
        const std::array<std::uint16_t, 1> speechDraws{speechDraw.mValue};
        const auto prefix = ESM4::hitSpeechDecision(input, masteryPrefix.mDamageFlag, speechDraws, speech);
        for (unsigned i = 0; i < prefix.mDraws; ++i) combat->drawNativeRandom();
        const auto dispatchHitSpeech = [&] {
            const auto* current = combat->findActorValues(key(victim));
            if (!current) return;
            // Existing typed constructors expose Low/Active processes; the
            // independent SetUnconscious actor-state producer remains separate.
            const bool sneaking = current->mProcess == ESM4::ActorValueProcess::Active
                && victim.getClass().getCreatureStats(victim).getStance(MWMechanics::CreatureStats::Stance_Sneak)
                && !isSwimming(victim);
            if (!sneaking && (victim == player || !combat->sceneIsComplex() || combat->drawNativeRandom() % 8 == 0))
            {
                // These pairs need no approximation of the native performance
                // counter: a Player listener bypasses distance, and a Player
                // speaker is at distance0 from that same Player.
                if (auto* scripts = getOblivionScriptManager())
                    scripts->dispatchAutomaticDialogueResponse(ESM::FormKey::content("oblivion.esm", 0xdd), victim, attacker);
            }
        };
        if (prefix.mHitSpeech) dispatchHitSpeech();
        if (!contextExists()) return std::nullopt;
        MWMechanics::OblivionPhysicalContactDeltas tail;
        bool staggerSelected = false;
        const bool sidePowerDisarmed = prefixContact->mData->mSidePowerDisarmed;
        if ((sidePowerDisarmed || prefix.mDamageFlag) && combat->getProcessKnockedState(key(victim)) == 0)
        {
            const auto& from = attacker.getRefData().getPosition();
            const auto& to = victim.getRefData().getPosition();
            const float dx = static_cast<float>(double(from.pos[0]) - to.pos[0]);
            const float dy = static_cast<float>(double(from.pos[1]) - to.pos[1]);
            staggerSelected = sidePowerDisarmed || ESM4::combatHitCone(to.rot[2], std::atan2(dx, dy), cone).mInside;
            if (staggerSelected && !prepareOblivionStaggerReaction(id, victim, tail))
                throw std::runtime_error("ordinary hit Stagger cannot bind its current native resources");
        }
        // Query after speech/result callbacks and Stagger resource selection.
        input.mBlock.mBaseBlock = base(victim, 15);
        input.mBlock.mBaseHandToHand = base(victim, 17);
        const auto lowerDraw = ESM4::combatRandomDraw(tail.mRandomTransition
            ? tail.mRandomTransition->mNextState : combat->combatRandomState());
        const std::array<std::uint16_t, 1> lowerDraws{lowerDraw.mValue};
        const auto block = ESM4::ordinaryHitBlockTail(input.mBlock, lowerDraws, procs, mastery);
        if (block.mDraws)
            tail.mRandomTransition = combat->prepareCombatRandom(
                (tail.mRandomTransition ? tail.mRandomTransition->mDraws : 0) + block.mDraws);
        // The caller's local4F suppresses general force even if Stagger had no
        // asset. Counter/BlockHit suppression instead uses actual action8.
        if (!block.mBlockedDispatch && !staggerSelected && victim != player
            && combat->getProcessKnockedState(key(victim)) == 0 && integer(victim, 4) > 0)
        {
            const auto* actorPhysics = mPhysics ? mPhysics->getActor(victim) : nullptr;
            if (actorPhysics && actorPhysics->getCollisionMode())
            {
                const auto& from = attacker.getRefData().getPosition();
                const auto& to = victim.getRefData().getPosition();
                std::array<float, 3> delta;
                for (std::size_t i = 0; i < delta.size(); ++i) delta[i] = static_cast<float>(double(to.pos[i]) - from.pos[i]);
                tail.mKnockback = MWMechanics::OblivionKnockbackContact{delta, input.mPreArmorDamage,
                    base(victim, 10), ESM4::buildKnockbackSettings(settings), physical};
            }
        }
        auto continuation = prefixContact->prepareContinuation(tail, block.mBlockedDispatch,
            block.mBlockedDispatch || block.mAttackerRecoil);
        if (!continuation || !continuation->commit())
            throw std::runtime_error("ordinary hit continuation rejected after accepted damage");
        if (!contextExists()) return std::nullopt;
        if (enemyNotification)
        {
            // Original virtual3A8 runs after resource, speech and reaction
            // consequences. Dead receivers return before counter mutation.
            const auto* currentLife = combat->findActorLife(key(victim));
            if (currentLife && currentLife->mPhase == ESM4::ActorLifePhase::Alive)
            {
                if (!supportsOblivionEnemyHitNotification(attacker, victim))
                    throw std::runtime_error("NPC hit notification left the stationary enemy domain after callbacks");
                const auto owner = key(victim);
                const bool ignored = *getOblivionIgnoreFriendlyHits(owner);
                const auto before = getOblivionFriendHit(owner, key(attacker)).value();
                if (ignored)
                {
                    // 5FE6F7 skips increment for IgnoreFriendlyHits with a
                    // current C, then5FE76F requests a second Hit response.
                    dispatchHitSpeech();
                    if (!contextExists()) return std::nullopt;
                }
                else if (const auto found = mOblivionRuntimeState->mFriendHitCounters.find(owner);
                    found != mOblivionRuntimeState->mFriendHitCounters.end())
                {
                    ESM4::FriendHitCounters counters(true, found->second);
                    counters.remove(key(attacker)); // Only the first match; keep the allocated owner.
                    std::vector<ESM4::FriendHitEntry> entries(counters.entries().begin(), counters.entries().end());
                    found->second.swap(entries);
                }
                // The S4 stationary policy re-evaluates its single live enemy
                // and reaction state each actor frame. Full624C90 replanning,
                // multi-target scoring and aggression remain S7 policy work.
                if (mOblivionObservation)
                    mOblivionObservation->record("enemy-hit-notification", {{"actor", owner.serialize()},
                        {"attacker", key(attacker).serialize()}, {"action", id}, {"ignored", ignored},
                        {"counter_before", before}, {"counter_after", getOblivionFriendHit(owner, key(attacker)).value()},
                        {"secondary_speech_requested", ignored}});
            }
        }
        const unsigned consumed = ESM4::combatRandomDistance(startRandom, combat->combatRandomState());
        if (mOblivionObservation)
            mOblivionObservation->record("ordinary-hit-phases", {{"actor", key(attacker).serialize()},
                {"victim", key(victim).serialize()}, {"action", id}, {"prefix_draws", masteryPrefix.mDraws + prefix.mDraws},
                {"damage_flag", prefix.mDamageFlag}, {"side_power_disarmed", sidePowerDisarmed}, {"speech_requested", prefix.mHitSpeech},
                {"stagger_selected", staggerSelected}, {"stagger_prepared", tail.mVictimReaction.has_value()},
                {"blocked_dispatch", block.mBlockedDispatch}, {"lower_recoil_draws", block.mDraws},
                {"lower_recoil_selected", block.mAttackerRecoil},
                {"counter_selected", continuation->mData->mCounterSelected},
                {"counter_prepared", continuation->mData->mCounterPrepared},
                {"rng_before", startRandom}, {"rng_after", combat->combatRandomState()}, {"draws", consumed}});
        return consumed;
    }

    bool World::commitOblivionPhysicalContact(std::uint64_t id, const Ptr& attacker, const Ptr& victim,
        const MWMechanics::OblivionPhysicalContactDeltas& deltas)
    {
        auto prepared = prepareOblivionPhysicalContact(id, attacker, victim, deltas);
        return prepared && prepared->commit();
    }

    bool World::getOblivionKnockback(const Ptr& actor, ESM4::TimedKnockbackState& state) const
    {
        if (!mOblivionCombat || actor.isEmpty())
            return false;
        const auto key = actor == getPlayerConstPtr() ? ESM::FormKey::dynamic("player", 1)
            : actor.getCellRef().getFormKey();
        const auto pulse = mOblivionCombat->actorKnockback(key);
        if (!pulse)
            return false;
        state = *pulse;
        return true;
    }

    void World::syncOblivionKnockback(const Ptr& actor, const ESM4::TimedKnockbackState& expected,
        const ESM4::TimedKnockbackState& updated)
    {
        if (!mOblivionCombat || actor.isEmpty())
            return;
        const auto key = actor == getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
            : actor.getCellRef().getFormKey();
        mOblivionCombat->syncActorKnockback(key, expected, updated);
    }

    bool World::pushOblivionActorAway(const Ptr& source, const Ptr& actor, std::int32_t magnitude)
    {
        if (!mOblivionCombat || source.isEmpty() || actor.isEmpty() || !source.getClass().isActor()
            || !actor.getClass().isActor())
            return false;
        const bool player = actor == getPlayerPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        auto& combat = *mOblivionCombat;
        const auto* values = combat.findActorValues(key);
        const auto* life = combat.findActorLife(key);
        auto* animation = getAnimation(actor);
        if (!values || values->mProcess != ESM4::ActorValueProcess::Active || values->mProcessKnockedState != 0
            || !life || life->mPhase != ESM4::ActorLifePhase::Alive || !animation)
            return false;

        const auto& native = mStore.get<ESM4::GameSetting>();
        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seen;
        for (const auto& record : native)
            if (seen.insert(record.mId).second)
                if (const auto* winner = native.search(record.mId); winner && !(winner->mFlags & ESM4::Rec_Deleted))
                    settings.push_back(winner);
        const auto integer = [&](std::uint8_t av) {
            return player ? combat.getPlayerIntegerValue(av) : combat.getNonPlayerIntegerValue(actor, av);
        };
        const float fatigue = player ? combat.getPlayerValue(10) : combat.getNonPlayerValue(actor, 10);
        const auto baseFatigue = ESM4::combatBaseValue(values->mValues[10].mBase);
        const float ratio = baseFatigue > 0 ? ESM4::combatFatigueRatio(fatigue, baseFatigue) : 1.f;
        auto knockback = ESM4::buildKnockbackSettings(settings);
        // PushActorAway passes the result of 547690 to the process without the melee cap.
        knockback.mMaximumForce = std::numeric_limits<float>::max();
        const float force = ESM4::damageKnockback(
            integer(3), integer(7), ratio, magnitude, knockback, ESM4::buildPhysicalCombatSettings(settings));
        const auto origin = source.getRefData().getPosition().asVec3();
        if (animation->captureNativePhysicalSource(actor.getClass().getCorrectedModel(actor)))
        {
            MWMechanics::OblivionCombatService::GetUpPlaybackUpdate update;
            update.mPlayback = combat.getUpPlayback(key).value_or(ESM4::RuntimeGetUpPlayback{});
            update.mClock = combat.findAnimationClock(key);
            update.mKnockedState = 2;
            update.mAction = -1;
            update.mResetCombat = true;
            update.mScriptedPush = MWMechanics::OblivionCombatService::ScriptedPush{
                { origin.x(), origin.y(), origin.z() }, force, static_cast<float>(getTimeStamp().getHour()) };
            const auto random = combat.combatRandomState();
            update.mRandom = { random, random, 0 };
            auto push = combat.prepareGetUpPlayback(key, std::move(update));
            return push && push->commit();
        }

        const auto setting = [&](std::string_view name, float fallback) {
            const auto found = std::ranges::find(settings, name, &ESM4::GameSetting::mEditorId);
            if (found == settings.end())
                return fallback;
            const auto* value = std::get_if<float>(&(*found)->mData);
            if (!value || !std::isfinite(*value))
                throw std::invalid_argument("invalid native scripted shove setting");
            return *value;
        };
        const float powerMax = setting("fMagicExplosionPowerMax", 100.f);
        if (powerMax <= 0.f || force <= 0.f)
            return false;
        const float power = force / powerMax;
        const float duration = power * setting("fMagicExplosionIncorporealTime", 1.25f);
        if (duration <= 0.f)
            return false;
        const auto delta = actor.getRefData().getPosition().asVec3() - origin;
        const auto velocity = ESM4::nativeKnockbackVector(
            { delta.x(), delta.y(), 0.f }, power * setting("fMagicExplosionIncorporealMult", 600.f));
        return combat.applyTimedKnockback(key, velocity, duration);
    }

    bool World::killOblivionActor(const Ptr& actor, const ESM::FormKey& killer)
    {
        if (!mOblivionCombat || actor.isEmpty())
            return false;
        const bool player = actor == getPlayerPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        if (!mOblivionCombat->findActorValues(key))
            return false;
        const bool essential = actor.getClass().isEssential(actor);
        const auto settings = essential
            ? resolveOblivionEssentialRecoverySettings(mStore) : ESM4::EssentialRecoverySettings{};
        auto adoption = mOblivionCombat->guardLifeAdoption(actor, player ? mPlayer.get() : nullptr);
        auto* reference = adoptOblivionActorLife(actor);
        const auto deadMarker = findLegacyDeathMarker(reference);
        if (player)
            mOblivionCombat->killPlayer(*mPlayer, killer, essential, settings, getGodModeState());
        else
            mOblivionCombat->killNonPlayer(actor, killer, essential, settings);
        if (deadMarker)
            reference->mCustomState.erase(*deadMarker);
        adoption.commit();
        return true;
    }

    bool World::resurrectOblivionActor(const Ptr& actor, bool preserveState)
    {
        if (!mOblivionCombat || actor.isEmpty())
            return false;
        const auto key = actor.getCellRef().getFormKey();
        const auto* values = mOblivionCombat->findActorValues(key);
        const auto* life = mOblivionCombat->findActorLife(key);
        if (!values || !life)
            return false;
        if (actor == getPlayerPtr())
            throw std::invalid_argument("native Player resurrection world reset is not implemented");
        const bool attached = actor.getRefData().getBaseNode() != nullptr && actor.isInCell()
            && mWorldScene && mWorldScene->isCellActive(*actor.getCell());
        // Original5F6020 only preserves the process when all three predicates
        // (body, cell, attached cell) hold. Inactive Resurrect1 is a full reset.
        if (preserveState && attached)
        {
            const bool wasDead = life->mPhase == ESM4::ActorLifePhase::Dead;
            const bool essential = actor.getClass().isEssential(actor);
            const auto settings = essential
                ? resolveOblivionEssentialRecoverySettings(mStore) : ESM4::EssentialRecoverySettings{};
            auto* reference = adoptOblivionActorLife(actor);
            mOblivionCombat->reviveNonPlayerPreservingState(actor, essential, settings);
            // The dead actor's directed controller can outlive its melee engagement in a saved game.
            if (wasDead)
            {
                executeOblivionStopCombat(actor);
                if (mOblivionAi)
                    mOblivionAi->clearCombatRoute(actor);
            }
            mOblivionCombat->setProcessKnockedState(key, 3); // Continue through the existing GetUp controller.
            if (reference)
                reference->mCustomState.erase("obscript.dead");
            return true;
        }
        if (!values->mMeleeParalysis.empty())
            throw std::invalid_argument("native resurrection with owned paralysis requires effect reset support");

        const auto* npc = mStore.search<ESM4::Npc>(values->mBase);
        const auto* creature = mStore.search<ESM4::Creature>(values->mBase);
        if ((npc != nullptr) == (creature != nullptr))
            throw std::invalid_argument("native resurrection requires an unambiguous actor base");
        const auto& baseInventory = npc ? npc->mInventory : creature->mInventory;
        const ESM::FormKeyResolver resolver(mContentFiles);
        auto random = getPrng();
        const int level = getPlayerPtr().getClass().getCreatureStats(getPlayerPtr()).getLevel();
        const auto items = expandOblivionLevelledItems(mStore, baseInventory, level, random);
        const auto inventory = OblivionProfileServices::authoredInventory(mStore, resolver, items, false);
        // Preflight all definitions before changing inventory or lifecycle.
        auto contents = OblivionProfileServices::stageActorInventory(
            OblivionProfileServices::prepareActorInventory(mStore, resolver, inventory));
        OblivionProfileServices::equipNativeApparel(*contents, mStore);
        auto& target = actor.getClass().getInventoryStore(actor);
        std::vector<Ptr> removed, inserted;
        for (const auto& item : target)
            if (item.mRef->mWorldModel) removed.push_back(item);
        for (Ptr item : *contents)
        {
            item.setContainerStore(&target);
            inserted.push_back(item);
        }
        auto registry = mWorldModel.preparePtrReplacement(removed, inserted);
        if (!registry.isValid())
            throw std::logic_error("native resurrection inventory preparation is stale");
        // Remove/capture the old scene before discarding its authoritative pose.
        // Ordinary cell loading will create fresh animation/physics if inactive.
        if (attached) mWorldScene->removeObjectFromScene(actor);
        auto adoption = mOblivionCombat->guardLifeAdoption(actor, nullptr);
        auto* reference = adoptOblivionActorLife(actor);
        mOblivionCombat->resetNonPlayerForResurrection(actor);
        registry.commit();
        target.swapPreparedContents(*contents);
        getPrng() = random;
        target.setPtr(actor);
        if (reference) reference->mCustomState.erase("obscript.dead");
        adoption.commit();
        if (mOblivionAi) mOblivionAi->clearCombatRoute(actor);
        actor.getClass().getCreatureStats(actor).setAttackingOrSpell(false);
        if (attached) mWorldScene->addObjectToScene(actor);
        target.notifyPreparedEquipmentChange();
        return true;
    }

    bool World::executeOblivionActorValueCommand(const ESM::FormKey& actor, std::uint8_t value,
        ESM4::ActorValueCommand command, ESM4::ActorValueCommandSource source, std::int32_t requested)
    {
        if (!mOblivionCombat)
            return false;
        const auto key = ESM4::runtimeReferenceKey(actor);
        if (key == ESM::FormKey::dynamic("player", 1))
            return executeOblivionActorValueCommand(getPlayerPtr(), value, command, source, requested);
        const auto* values = mOblivionCombat->findActorValues(key);
        if (!values)
            return false;
        std::vector<Ptr> residents;
        for (const auto& ptr : mWorldModel.getResidentPtrs())
        {
            if (ptr.isEmpty() || ptr == getPlayerPtr())
                continue;
            if (ptr.getCellRef().getFormKey() == key)
                return executeOblivionActorValueCommand(ptr, value, command, source, requested);
            if (command == ESM4::ActorValueCommand::Set)
                if (const auto* native = mOblivionCombat->findActorValues(ptr.getCellRef().getFormKey());
                    native && native->mBase == values->mBase)
                    residents.push_back(ptr);
        }
        if (!mOblivionCombat->findActorLife(key))
            throw std::invalid_argument("unloaded native command requires initialized lifecycle");
        const auto* npc = mStore.search<ESM4::Npc>(values->mBase);
        const auto* creature = mStore.search<ESM4::Creature>(values->mBase);
        if ((!npc && !creature) || (npc && creature))
            throw std::invalid_argument("unloaded native command requires an unambiguous actor base");
        const bool essential = npc ? (npc->mBaseConfig.tes4.flags & ESM4::Npc::TES4_Essential) != 0
                                  : (creature->mBaseConfig.tes4.flags & ESM4::Creature::TES4_Essential) != 0;
        const auto recovery = value == 8 && essential
            ? resolveOblivionEssentialRecoverySettings(mStore) : ESM4::EssentialRecoverySettings{};
        mOblivionCombat->executeUnloadedValueCommand(key, mStore, value, command, source, requested,
            {false, npc != nullptr}, residents, essential, recovery);
        if (mOblivionRuntimeState)
            for (auto& reference : mOblivionRuntimeState->mReferences)
                if (reference.mKey == key)
                {
                    reference.mCustomState.erase("obscript.dead");
                    break;
                }
        return true;
    }

    bool World::executeOblivionActorValueCommand(const Ptr& actor, std::uint8_t value,
        ESM4::ActorValueCommand command, ESM4::ActorValueCommandSource source, std::int32_t requested)
    {
        if (!mOblivionCombat || actor.isEmpty())
            return false;
        const bool player = actor == getPlayerPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto* values = mOblivionCombat->findActorValues(key);
        if (!values)
            return false;
        const auto playerSettings = resolveOblivionPlayerDynamicBaseSettings(mStore);
        const bool essential = actor.getClass().isEssential(actor);
        const auto recoverySettings = value == 8 && essential
            ? resolveOblivionEssentialRecoverySettings(mStore) : ESM4::EssentialRecoverySettings{};
        std::vector<Ptr> residents;
        if (!player && command == ESM4::ActorValueCommand::Set)
        {
            for (const auto& resident : mWorldModel.getResidentPtrs())
            {
                if (resident.isEmpty() || resident == getPlayerPtr())
                    continue;
                const auto* native = mOblivionCombat->findActorValues(resident.getCellRef().getFormKey());
                if (native && native->mBase == values->mBase)
                    residents.push_back(resident);
            }
            if (std::find(residents.begin(), residents.end(), actor) == residents.end())
                residents.push_back(actor);
        }
        auto adoption = mOblivionCombat->guardLifeAdoption(actor, player ? mPlayer.get() : nullptr);
        auto* reference = adoptOblivionActorLife(actor);
        const auto deadMarker = findLegacyDeathMarker(reference);
        const ESM4::ActorValueCommandPolicy policy{
            player && getGodModeState(), MWMechanics::OblivionCombatService::canSpendFatigue(actor)};
        if (player)
            mOblivionCombat->executePlayerValueCommand(*mPlayer, value, command, source, requested, policy,
                playerSettings, essential, recoverySettings);
        else
            mOblivionCombat->executeNonPlayerValueCommand(actor, value, command, source, requested, policy,
                residents, essential, recoverySettings);
        if (deadMarker)
            reference->mCustomState.erase(*deadMarker);
        adoption.commit();
        return true;
    }

    bool World::updateOblivionBreath(const Ptr& actor, float duration)
    {
        if (!mOblivionCombat)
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
        auto adoption = mOblivionCombat->guardLifeAdoption(actor, player ? mPlayer.get() : nullptr);
        adoptOblivionActorLife(actor);
        const auto update = player
            ? mOblivionCombat->updatePlayerBreath(*mPlayer, duration, needsAir, essential, settings,
                recovery, resolveOblivionPlayerDynamicBaseSettings(mStore), getGodModeState())
            : mOblivionCombat->updateNonPlayerBreath(actor, duration, needsAir, essential, settings, recovery);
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
        if (!mOblivionCombat)
            return std::nullopt;
        const bool player = actor == mPlayer->getPlayer();
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto remaining = mOblivionCombat->findActorBreath(key);
        if (!remaining)
            return std::nullopt;
        const auto endurance = player ? mOblivionCombat->getPlayerIntegerValue(5)
            : mOblivionCombat->getNonPlayerIntegerValue(actor, 5);
        return std::pair{*remaining,
            ESM4::swimBreathMaximum(endurance, resolveOblivionSwimBreathSettings(mStore))};
    }

    bool World::consumeOblivionPotion(const Ptr& item, const Ptr& actor)
    {
        if (!mOblivionCombat || actor.isEmpty() || item.isEmpty() || item.getCellRef().getCount() < 1
            || item.getCellRef().getNativeBoundSource()
            || item.getContainerStore() != &actor.getClass().getContainerStore(actor))
            return false;
        const auto* potion = mStore.get<ESM4::Potion>().search(item.getCellRef().getRefId());
        const auto generated = OblivionInventory::sharedKey(item.getCellRef().getRefId());
        const bool crafted = generated && OblivionProfileServices::isCraftedWeaponPoison(mStore, *generated);
        if (!potion && !crafted) return false;
        if (const auto identity = mStore.get<ESM4::Potion>().findFormKey(item.getCellRef().getRefId()))
            if (const auto* winner = mStore.getFormKeyIndex().winner(*identity);
                winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_ALCH))
                return false;
        const bool scriptedPoison = potion && mOblivionScriptManager
            && mOblivionScriptManager->supportsScriptedWeaponPoison(*potion);
        if (crafted || ESM4::instantWeaponPoisonDamage(*potion) || scriptedPoison)
        {
            if (actor != getPlayerPtr() || (potion && !potion->mScriptId.isZeroOrUnset())
                || !item.getCellRef().getNativeScriptOwner().isNull()) return false;
            const auto poison = crafted ? generated : mStore.get<ESM4::Potion>().findFormKey(item.getCellRef().getRefId());
            if (!poison || !ESM4::weaponPoisonIdentity(*poison)) return false;
            auto& inventory = actor.getClass().getInventoryStore(actor);
            const auto equipped = inventory.getSlot(InventoryStore::Slot_CarriedRight);
            if (equipped == inventory.end()) return false;
            const Ptr weapon = *equipped;
            const auto nativeId = OblivionProfileServices::nativeItemId(mStore, weapon.getCellRef().getRefId());
            const auto* form = nativeId.getIf<ESM::FormId>();
            const auto* definition = form ? mStore.get<ESM4::Weapon>().search(*form) : nullptr;
            if (!definition || (definition->mData.type > 3 && !(scriptedPoison && definition->mData.type == 5))
                || weapon.getCellRef().getCount() != 1
                || weapon.getCellRef().getNativeBoundSource()
                || !weapon.getCellRef().getNativeWeaponPoison().isNull()) return false;
            auto debit = inventory.prepareItemRemoval(item, 1);
            auto weaponLease = inventory.prepareItemRemoval(weapon, 1);
            if (debit->getCount() != 1 || !debit->isValid() || !weaponLease->isValid()) return false;
            auto coating = *poison;
            // Validate and allocate before the modal callback boundary and final publication.
            auto staged = weapon.getCellRef();
            staged.setNativeWeaponPoison(coating);
            if (!mOblivionDynamicReferenceIdentity)
                mOblivionDynamicReferenceIdentity = std::make_shared<const char>(0);
            const std::weak_ptr<const char> identity = mOblivionDynamicReferenceIdentity;
            const auto* stateOwner = mOblivionRuntimeState.get();
            auto windows = MWBase::Environment::get().getWindowManager();
            const auto prompt = definition->mData.type == 5 ? "Poison your next shot with " : "Apply poison to ";
            windows->interactiveMessageBox(prompt + std::string(weapon.getClass().getName(weapon)) + "?",
                {"Yes", "No"}, true, 1);
            const int choice = windows->readPressedButton();
            if (identity.expired() || getPlayerPtr() != actor || mOblivionRuntimeState.get() != stateOwner)
                return true;
            if (choice != 0) return true;
            const auto current = inventory.getSlot(InventoryStore::Slot_CarriedRight);
            if (current == inventory.end() || *current != weapon
                || !weaponLease->isValid() || !debit->isValid()) return true;
            mWorldModel.registerPtr(item);
            // Both changes precede observers, without allocation or callbacks.
            weapon.getCellRef().swapNativeWeaponPoison(coating);
            if (!debit->commit()) std::terminate();
            Log(Debug::Info) << "TES4 weapon poison applied: poison=" << poison->serialize()
                << " weapon=" << weapon.getCellRef().getRefId().toDebugString() << " count=1";
            MWBase::Environment::get().getLuaManager()->itemConsumed(item, actor);
            debit->notify();
            return true;
        }
        if (consumeOblivionPotionAttributes(*this, item, actor)) return true;
        if (consumeOblivionPotionLight(*this, item, actor, *potion)) return true;
        if (consumeOblivionSharedPotionEffect(*this, item, actor, *potion)) return true;
        if (mOblivionScriptManager && mOblivionScriptManager->consumeInstantScriptedPotion(item, actor, *potion))
            return true;
        const auto amounts = resolveOblivionPotionRestoration(mStore, *potion);
        if (!amounts) return false;
        const bool player = actor == getPlayerPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        if (!mOblivionCombat->findActorValues(key)) return false;
        auto adoption = mOblivionCombat->guardLifeAdoption(actor, player ? mPlayer.get() : nullptr);
        adoptOblivionActorLife(actor);
        if (!mOblivionCombat->restorePotionResources(actor, player ? mPlayer.get() : nullptr, *amounts,
                resolveOblivionPlayerDynamicBaseSettings(mStore)))
            return false;
        adoption.commit();
        mWorldModel.registerPtr(item);
        MWBase::Environment::get().getLuaManager()->itemConsumed(item, actor);
        actor.getClass().getContainerStore(actor).remove(item, 1);
        return true;
    }

    bool World::requestOblivionResourceCurrent(const Ptr& actor, std::uint8_t value, float requested)
    {
        if (!mOblivionCombat || actor.isEmpty())
            return false;
        const bool player = actor == getPlayerPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        if (!mOblivionCombat->findActorValues(key))
            return false;
        if (value < 8 || value > 10 || !std::isfinite(requested))
            throw std::invalid_argument("native resource request requires a finite Health/Magicka/Fatigue value");
        const auto settings = resolveOblivionPlayerDynamicBaseSettings(mStore);
        const bool essential = actor.getClass().isEssential(actor);
        const auto recovery = value == 8 && essential
            ? resolveOblivionEssentialRecoverySettings(mStore) : ESM4::EssentialRecoverySettings{};
        auto adoption = mOblivionCombat->guardLifeAdoption(actor, player ? mPlayer.get() : nullptr);
        auto* reference = adoptOblivionActorLife(actor);
        const auto deadMarker = findLegacyDeathMarker(reference);
        if (player)
            mOblivionCombat->requestPlayerResourceCurrent(*mPlayer, value, requested, getGodModeState(),
                essential, recovery, settings);
        else
            mOblivionCombat->requestNonPlayerResourceCurrent(actor, value, requested,
                {false, MWMechanics::OblivionCombatService::canSpendFatigue(actor)}, essential, recovery);
        if (deadMarker)
            reference->mCustomState.erase(*deadMarker);
        adoption.commit();
        return true;
    }

    bool World::requestOblivionStatModifier(const Ptr& actor, std::uint8_t value, bool damage, float requested)
    {
        if (!mOblivionCombat || actor.isEmpty())
            return false;
        const bool player = actor == getPlayerPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        if (!mOblivionCombat->findActorValues(key))
            return false;
        const auto modifier = damage ? ESM4::ActorValueModifier::Damage : ESM4::ActorValueModifier::Maximum;
        // Lua damage is a positive debit; the native Damage channel is signed.
        const float target = damage ? -requested : requested;
        if (player)
            mOblivionCombat->requestPlayerStatModifier(*mPlayer, value, modifier, target,
                resolveOblivionPlayerDynamicBaseSettings(mStore));
        else
            mOblivionCombat->requestNonPlayerStatModifier(actor, value, modifier, target);
        return true;
    }

    bool World::requestOblivionStatBase(const Ptr& actor, std::uint8_t value, float requested)
    {
        if (!mOblivionCombat || actor.isEmpty())
            return false;
        const auto key = actor == getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
                                                : actor.getCellRef().getFormKey();
        if (!mOblivionCombat->findActorValues(key))
            return false;
        // The native CRT selects SSE conversion when CPU and OS support SSE2.
        // Use that modern reference behavior explicitly on every host, rather
        // than depending on this port's floating-point cast implementation.
        const auto integer = ESM4::convertActorBaseFloat(requested, ESM4::ActorValueConversionMode::Sse);
        return executeOblivionActorValueCommand(actor, value, ESM4::ActorValueCommand::Set,
            ESM4::ActorValueCommandSource::Script, integer);
    }

    void World::advanceOblivionActorClock(float duration)
    {
        if (mOblivionCombat)
            mOblivionCombat->advanceFrameClock(duration);
    }

    bool World::updateOblivionFrameResources(const Ptr& actor, float duration, bool running)
    {
        if (!mOblivionCombat)
            return false;
        const auto settings = resolveOblivionFrameSettings(mStore);
        const bool player = actor == getPlayerPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1)
                                : ESM4::runtimeReferenceKey(actor.getCellRef().getFormKey());
        std::optional<std::vector<ESM4::FriendHitEntry>> friendHits;
        const auto* life = mOblivionCombat->findActorLife(key);
        // 5FAB5C..5FABB7 admits the living actor's current BASE controller,
        // including an allocated-empty controller. Engagement membership and
        // upper package intent do not satisfy that getter. Player +330 is null.
        // The original Player +6E5/+590 suppression state has no producer in
        // this profile; its constructed-zero branch is the supported state.
        if (!player && life && life->mPhase == ESM4::ActorLifePhase::Alive
            && mOblivionRuntimeState && mOblivionRuntimeState->mCombatControllers.contains(key))
        {
            const auto found = mOblivionRuntimeState->mFriendHitCounters.find(key);
            if (found != mOblivionRuntimeState->mFriendHitCounters.end() && !found->second.empty())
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
            mOblivionCombat->updatePlayerFrameResourcesFromClock(
                *mPlayer, movement, mOblivionCombat->findSpellCast(key) != nullptr, settings, prepareParalysis, processEffects,
                    resolveOblivionEssentialRecoverySettings(mStore), getGodModeState());
        else
            mOblivionCombat->updateNonPlayerFrameResourcesFromClock(
                actor, movement, mOblivionCombat->findSpellCast(key) != nullptr, settings, prepareParalysis, processEffects,
                    resolveOblivionEssentialRecoverySettings(mStore), getGodModeState());
        if (friendHits)
            mOblivionRuntimeState->mFriendHitCounters.at(key).swap(*friendHits);
        // Dead and disabled targets release combat intent so a living actor
        // can resume its package. Essential knockout keeps the target eligible.
        const auto* currentLife = mOblivionCombat->findActorLife(key);
        if (!player && currentLife && currentLife->mPhase == ESM4::ActorLifePhase::Alive
            && mOblivionRuntimeState)
        {
            const auto controller = mOblivionRuntimeState->mCombatControllers.find(key);
            if (controller != mOblivionRuntimeState->mCombatControllers.end() && !controller->second.empty())
            {
                auto remaining = controller->second;
                std::erase_if(remaining, [&](const auto& target) {
                    const auto* targetLife = mOblivionCombat->findActorLife(target.mTarget);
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
                            mOblivionCombat->cancelActorActions(key);
                            mOblivionCombat->clearMeleeAiIntent(key);
                        }
                        controller->second.swap(remaining);
                    }
                    if (retarget)
                    {
                        actor.getClass().getCreatureStats(actor).setAttackingOrSpell(false);
                        auto& combatMovement = actor.getClass().getMovementSettings(actor);
                        std::fill(std::begin(combatMovement.mPosition), std::end(combatMovement.mPosition), 0.f);
                        std::fill(std::begin(combatMovement.mRotation), std::end(combatMovement.mRotation), 0.f);
                        if (mOblivionAi) mOblivionAi->clearCombatRoute(actor);
                    }
                    Log(Debug::Info) << "M15 terminal combat targets retired: actor=" << key.serialize()
                                     << " remaining=" << (getOblivionCombatTarget(key).has_value()
                                             ? mOblivionRuntimeState->mCombatControllers.at(key).size() : 0);
                }
            }
        }
        if (processEffects)
        {
            updateOblivionWornFireDamage(*this, actor, key, player, duration);
            if (!player && duration > 0.f)
            {
                const auto* activeLife = mOblivionCombat->findActorLife(key);
                const bool alive = activeLife && activeLife->mPhase == ESM4::ActorLifePhase::Alive;
                if (mOblivionScriptManager)
                    mOblivionScriptManager->updateCreatureWaterHealing(actor, alive);
                const auto* state = mOblivionCombat->findActorValues(key);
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
                        mOblivionCombat->changeNonPlayerHealth(actor,
                            static_cast<float>(std::min(change, deficit)), {}, false, {});
                    else if (change < 0)
                    {
                        const bool essential = actor.getClass().isEssential(actor);
                        const auto recovery = essential ? resolveOblivionEssentialRecoverySettings(mStore)
                                                        : ESM4::EssentialRecoverySettings{};
                        mOblivionCombat->changeNonPlayerHealth(actor, static_cast<float>(change), {}, essential, recovery);
                    }
                }
            }
            if (player && !getGodModeState() && !actor.getClass().getCreatureStats(actor).isDead()
                && duration > 0 && mOblivionScriptManager)
            {
                for (const auto& spellKey : mOblivionScriptManager->playerScriptedAbilities())
                {
                    const auto* spell = mStore.search<ESM4::Spell>(spellKey);
                    if (!spell || spell->mEffects.size() != 1 || spell->mEffects.front().mId != ESM::fourCC("DGFA"))
                        continue;
                    const float damage = spell->mEffects.front().mMagnitude * duration;
                    mOblivionCombat->changePlayerValue(*mPlayer, 10, ESM4::ActorValueModifier::Damage,
                        -damage, settings.mFatigue.mPlayerBase);
                }
            }
        }
        return true;
    }

    bool World::spendOblivionJumpFatigue(const Ptr& actor)
    {
        if (!mOblivionCombat)
            return false;
        // Original jump expenditure is in PlayerCharacter update +228, not
        // the common actor update. Native nonplayers must bypass the TES3 debit.
        if (actor != getPlayerPtr())
        {
            mOblivionCombat->getNonPlayerValue(actor, 10); // Validate native ownership.
            return true;
        }
        const auto settings = resolveOblivionFatigueSettings(mStore);
        const auto encumbrance = ESM4::combatBaseValue(actor.getClass().getEncumbrance(actor));
        mOblivionCombat->spendPlayerJumpFatigue(*mPlayer, encumbrance, !getGodModeState(), settings);
        return true;
    }

    std::optional<bool> World::isOblivionInCombat(const Ptr& actor) const
    {
        if (!mOblivionCombat)
            return std::nullopt;
        if (actor.isEmpty())
            return false;
        const auto key = actor == mPlayer->getPlayer()
            ? ESM::FormKey::dynamic("player", 1) : ESM4::runtimeReferenceKey(actor.getCellRef().getFormKey());
        return isOblivionInCombat(key);
    }

    std::optional<bool> World::isOblivionInCombat(const ESM::FormKey& actor) const
    {
        if (!mOblivionCombat) return std::nullopt;
        const auto key = ESM4::runtimeReferenceKey(actor);
        if (key != ESM::FormKey::dynamic("player", 1))
            return hasOblivionCombatController(key).value_or(false);

        // A pursuer left in an unloaded dungeon no longer counts on the player's
        // active combat list. Resolve registered opponents without loading their cells.
        const auto opponents = mOblivionCombat->combatOpponents(key);
        if (opponents.empty() || !getPlayerConstPtr().isInCell())
            return false;
        const ESM::FormKeyResolver resolver(mContentFiles);
        return std::ranges::any_of(opponents, [&](const ESM::FormKey& opponent) {
            Ptr actorPtr;
            if (opponent.isDynamic())
                actorPtr = mWorldModel.getDynamicNativePtr(opponent);
            else if (const auto id = resolver.toFormId(opponent))
                actorPtr = mWorldModel.getPtr(*id);
            return actorPtr.isInCell() && actorPtr.getRefData().isEnabled() && actorPtr.getCellRef().getCount() != 0
                && (actorPtr.getCell() == getPlayerConstPtr().getCell()
                    || (mWorldScene && mWorldScene->isCellActive(*actorPtr.getCell())));
        });
    }

    std::optional<bool> World::isOblivionInCombatWith(const Ptr& actor, const Ptr& opponent) const
    {
        if (!mOblivionCombat)
            return std::nullopt;
        if (actor.isEmpty() || opponent.isEmpty())
            return false;
        const auto key = [&](const Ptr& ptr) {
            return ptr == mPlayer->getPlayer() ? ESM::FormKey::dynamic("player", 1)
                : ESM4::runtimeReferenceKey(ptr.getCellRef().getFormKey());
        };
        return mOblivionCombat->isInCombatWith(key(actor), key(opponent));
    }

    float World::getOblivionPlayerInventoryWeight() const
    {
        const Ptr player = const_cast<World*>(this)->getPlayerPtr();
        return MWMechanics::oblivionInventoryWeight(*const_cast<World*>(this), player);
    }

    float World::getOblivionPlayerEncumbrance() const
    {
        const float weight = getOblivionPlayerInventoryWeight();
        const auto* values = mOblivionCombat
            ? mOblivionCombat->findActorValues(ESM::FormKey::dynamic("player", 1)) : nullptr;
        return values && values->mBuoyancy ? std::max(0.f, weight - values->mBuoyancy->mMagnitude) : weight;
    }

    namespace
    {
        void validateNativeDropRelations(const ESM4::RuntimeState& state, const ESMStore& store,
            const ESM::FormKeyResolver& resolver, const ESMStore* incoming = nullptr)
        {
            if (std::none_of(state.mReferences.begin(), state.mReferences.end(),
                    [](const auto& reference) { return !reference.mDropRelations.empty(); })) return;
            std::map<ESM::FormKey, ESM::FormKey> relationBases;
            for (const auto& reference : state.mReferences) relationBases.emplace(reference.mKey, reference.mBase);
            const auto relationBase = [&](const ESM::FormKey& key) -> ESM::FormKey {
                if (const auto saved = relationBases.find(key); saved != relationBases.end()) return saved->second;
                if (const auto* npc = store.get<ESM4::ActorCharacter>().search(key)) return npc->mBaseKey;
                if (const auto* creature = store.get<ESM4::ActorCreature>().search(key)) return creature->mBaseKey;
                if (const auto* object = store.get<ESM4::Reference>().search(key)) return object->mBaseKey;
                throw std::invalid_argument("Native drop relation target is missing: " + key.serialize());
            };
            const auto relationActor = [&](const ESM::FormKey& base) {
                return store.get<ESM4::Npc>().search(base) || store.get<ESM4::Creature>().search(base)
                    || (incoming && (incoming->get<ESM4::Npc>().search(base)
                        || incoming->get<ESM4::Creature>().search(base)));
            };
            const auto relationItem = [&](const ESM::FormKey& base) {
                const auto id = resolver.toFormId(base);
                return id && (OblivionProfileServices::itemDefinition(store, ESM::RefId(*id))
                    || (incoming && OblivionProfileServices::itemDefinition(*incoming, ESM::RefId(*id))));
            };
            const auto relationActorTarget = [&](const ESM::FormKey& key) {
                if (key == state.mPlayer.mReference) return true;
                if (key.isContent() && !store.get<ESM4::ActorCharacter>().search(key)
                    && !store.get<ESM4::ActorCreature>().search(key)
                    && !oblivionLevelledActorContains(store, key, relationBase(key))) return false;
                return relationActor(relationBase(key));
            };
            const auto relationItemTarget = [&](const ESM::FormKey& key) {
                if (key.isContent() && !store.get<ESM4::Reference>().search(key)) return false;
                return relationItem(relationBase(key));
            };
            for (const auto& reference : state.mReferences)
            {
                const auto& relations = reference.mDropRelations;
                if (relations.mDropper && (!relationItem(reference.mBase)
                    || !relationActorTarget(*relations.mDropper)))
                    throw std::invalid_argument("Native dropper relation requires a takeable item and actor");
                if (relations.mItems)
                {
                    const auto playerValues = std::find_if(state.mNativeActorValues.begin(), state.mNativeActorValues.end(),
                        [&](const auto& values) { return values.mActor == state.mPlayer.mReference; });
                    const bool player = reference.mKey == state.mPlayer.mReference
                        && playerValues != state.mNativeActorValues.end() && reference.mBase == playerValues->mBase;
                    if (!player && !relationActor(reference.mBase))
                        throw std::invalid_argument("Native dropped-list extra requires an actor reference");
                    for (const auto& item : *relations.mItems)
                        if (!relationItemTarget(item))
                            throw std::invalid_argument("Native dropped-list entry requires a takeable reference");
                }
            }

        }
    }

    static void discardDisabledNativeCombatTargets(ESM4::RuntimeState& state)
    {
        const MWMechanics::OblivionSavedReferenceIndex references(state.mReferences);
        const auto disabled = [&](const ESM::FormKey& key) {
            const auto* reference = references.find(key);
            return reference && !reference->mEnabled;
        };
        std::erase_if(state.mNativeCombatEngagements, [&](const auto& pair) {
            return disabled(pair.first) || disabled(pair.second);
        });
        for (auto it = state.mCombatControllers.begin(); it != state.mCombatControllers.end();)
        {
            auto& targets = it->second;
            const auto removed = std::erase_if(targets, [&](const auto& entry) { return disabled(entry.mTarget); });
            if (disabled(it->first) || (removed && targets.empty()))
                it = state.mCombatControllers.erase(it);
            else
                ++it;
        }
        for (auto& [actor, melee] : state.mNativeMeleeStates)
            if (melee.mAiIntent && (disabled(actor) || disabled(melee.mAiIntent->mTarget)))
                melee.mAiIntent.reset();
    }

    void World::applyOblivionRuntimeState()
    {
        mSharedDefinitionsPrepared = false;
        if (!mPendingOblivionRuntimeState)
        {
            if (mOblivionRuntimeState)
                return; // An accepted snapshot must never be replayed by a second apply.
            // A legacy save may omit T4ST, but cannot then declare owners in
            // the native Lua companion. Do not silently orphan those scripts.
            MWBase::Environment::get().getLuaManager()->validateNativeState({});
            return;
        }
        if (!mPendingOblivionServices)
            migrateOblivionGroveCopy(*mPendingOblivionRuntimeState);
        normalizeOblivionEnableParents(*mPendingOblivionRuntimeState);
        discardDisabledNativeCombatTargets(*mPendingOblivionRuntimeState);
        const ESM4::RuntimeState& state = *mPendingOblivionRuntimeState;
        // A live loose model/body is replaced through scene readmission. Reject
        // direct application before changing references or any native authority.
        if (mPhysics)
            for (const auto& owner : mPhysics->looseObjectOwners())
                if (mPhysics->captureLooseObjectSceneBinding(owner))
                    throw std::runtime_error("native loose weapon restore requires scene readmission");
        validateOblivionLooseWeaponState(state);
        validateOblivionAnimatedReferenceState(state);
        validateNativeDropRelations(state, mStore, ESM::FormKeyResolver(mContentFiles));
        for (const auto& reference : state.mReferences)
            if (const auto marker = reference.mCustomState.find("obscript.dead");
                marker != reference.mCustomState.end() && !std::holds_alternative<bool>(marker->second))
                throw std::invalid_argument("invalid legacy native death marker");
        // This namespace is allocated exclusively by the native World. A
        // restored high-water mark must not reuse a live or deleted identity.
        for (const auto& reference : state.mReferences)
            if (reference.mKey.isDynamic() && reference.mKey.mNamespace == "native-reference"
                && reference.mKey.mValue >= state.mNextDynamicSerial)
                throw std::invalid_argument("native reference serial would reuse a saved identity");
        if (!mPlayer || getPlayerPtr().isEmpty())
            throw std::runtime_error("TES4 runtime-state apply requires ready Player data");
        // Native actor bindings and service allocation must fail before any
        // globals, inventories, serials or projected player stats are changed.
        MWBase::Environment::get().getLuaManager()->validateNativeState(state);
        std::optional<MWMechanics::OblivionCombatService> preparedCombat;
        std::optional<OblivionScriptManager::PreparedRestore> preparedScripts;
        std::optional<MWMechanics::OblivionAiService::PreparedRestore> preparedAi;
        auto retained = std::move(mPendingOblivionServices);
        auto preparedFurnitureResources = retained ? retained->mFurnitureResources : prepareOblivionFurnitureState(state);
        auto preparedGetUpResources = retained && retained->mGetUpResources ? retained->mGetUpResources
            : prepareOblivionGetUpResources(state);
        auto preparedAnimatedReferences = retained && retained->mAnimatedReferences ? retained->mAnimatedReferences
            : std::make_shared<const NativeAnimatedReferenceStates>(state.mNativeAnimatedReferences);
        auto preparedLooseWeapons = retained && retained->mLooseWeapons ? retained->mLooseWeapons
            : std::make_shared<const NativeLooseWeaponStates>(state.mNativeLooseWeapons);
        if (retained)
        {
            // Admission prepared these allocations against immutable content.
            // Consume them only now; pending state was never a live authority.
            preparedCombat = std::move(retained->mCombat);
            preparedScripts = std::move(retained->mScripts);
            preparedAi = std::move(retained->mAi);
        }
        else
        {
            // Direct record readers and retries after a later preparation
            // failure still use the synchronous detached preparation path.
            if (mOblivionCombat)
            {
                preparedCombat.emplace();
                preparedCombat->restore(state, mStore);
                preparedCombat->validateRestoredPlayerBinding();
            }
            else
                state.validate();
            if (mOblivionScriptManager)
                preparedScripts.emplace(mOblivionScriptManager->prepareRestore(state));
            if (mOblivionAi)
                preparedAi.emplace(mOblivionAi->prepareRestore(state));
        }
        const bool nativePlayerValues = preparedCombat
            && preparedCombat->findActorValues(ESM::FormKey::dynamic("player", 1));
        static constexpr std::array attributeNames{ "strength", "intelligence", "willpower", "agility", "speed",
            "endurance", "personality", "luck" };
        static constexpr std::array skillNames{ "armorer", "athletics", "blade", "block", "blunt", "handtohand",
            "heavyarmor", "alchemy", "alteration", "conjuration", "destruction", "illusion", "mysticism",
            "restoration", "acrobatics", "lightarmor", "marksman", "mercantile", "security", "sneak",
            "speechcraft" };
        const auto validateFloatInput = [](double value, std::string_view name) {
            if (!std::isfinite(value) || value < -std::numeric_limits<float>::max()
                || value > std::numeric_limits<float>::max())
                throw std::runtime_error("TES4 runtime-state " + std::string(name)
                    + " exceeds the finite float domain");
        };
        validateFloatInput(state.mClock.mTimeScale, "time scale");
        const auto validatePlayerFloat = [&](std::string_view name) {
            const auto found = state.mPlayer.mActorValues.find(std::string(name));
            if (found != state.mPlayer.mActorValues.end())
                validateFloatInput(found->second, name);
        };
        validatePlayerFloat("breath_time.current");
        if (const auto level = state.mPlayer.mActorValues.find("level"); level != state.mPlayer.mActorValues.end())
        {
            const double integral = std::trunc(level->second);
            if (integral < std::numeric_limits<int>::min() || integral > std::numeric_limits<int>::max())
                throw std::runtime_error("TES4 runtime-state level exceeds the integer conversion domain");
        }
        if (!nativePlayerValues)
        {
            for (const auto* name : {"health", "magicka", "fatigue"})
            {
                const std::string prefix(name);
                validatePlayerFloat(prefix + ".base");
                validatePlayerFloat(prefix + ".current");
                if (state.mPlayer.mActorValues.contains(prefix + ".modifier"))
                    validatePlayerFloat(prefix + ".modifier");
                else
                    validatePlayerFloat(prefix + ".modified");
            }
            const auto validateBaseAndModifier = [&](const auto& names) {
                for (const auto* name : names)
                {
                    const std::string prefix(name);
                    validatePlayerFloat(prefix + ".base");
                    validatePlayerFloat(prefix + ".modifier");
                }
            };
            validateBaseAndModifier(attributeNames);
            validateBaseAndModifier(skillNames);
        }
        std::optional<std::array<MWMechanics::DynamicStat<float>, 3>> preparedLegacyResources;
        if (!nativePlayerValues)
        {
            const auto prepareDynamicStat = [&](std::string_view name,
                                                const MWMechanics::DynamicStat<float>& current) {
                const std::string prefix(name);
                const auto value = [&](std::string_view suffix, double fallback) {
                    const auto found = state.mPlayer.mActorValues.find(prefix + std::string(suffix));
                    const double selected = found != state.mPlayer.mActorValues.end() ? found->second : fallback;
                    validateFloatInput(selected, prefix + std::string(suffix));
                    return static_cast<float>(selected);
                };
                const float base = value(".base", current.getBase());
                float modifier = value(".modifier", current.getModifier());
                if (!state.mPlayer.mActorValues.contains(prefix + ".modifier"))
                {
                    const auto oldModified = state.mPlayer.mActorValues.find(prefix + ".modified");
                    if (oldModified != state.mPlayer.mActorValues.end())
                        modifier = static_cast<float>(oldModified->second) - base;
                }
                validateFloatInput(modifier, prefix + " computed modifier");
                MWMechanics::DynamicStat<float> result(base, modifier, value(".current", current.getCurrent()));
                validateFloatInput(result.getModified(false), prefix + " computed maximum");
                return result;
            };
            const auto player = getPlayerPtr();
            const auto& current = player.getClass().getCreatureStats(player);
            // Legacy snapshots have no authority that can own an existing
            // native projection. Normal load reconstructs plain Player data;
            // reject an in-place downgrade before publishing any World state.
            if (current.getHealth().isNativeProjection() || current.getMagicka().isNativeProjection()
                || current.getFatigue().isNativeProjection())
                throw std::invalid_argument("legacy native restore requires reconstructed Player data");
            preparedLegacyResources.emplace(std::array{
                prepareDynamicStat("health", current.getHealth()), prepareDynamicStat("magicka", current.getMagicka()),
                prepareDynamicStat("fatigue", current.getFatigue())});
        }
        const ESM::FormKeyResolver resolver(mContentFiles);
        auto preparedCharacterGeneration = state.mPlayer.mCharacterGeneration;
        if (preparedCharacterGeneration && !preparedCharacterGeneration->mRecommendedClass.isNull()
            && !mStore.search<ESM4::Class>(preparedCharacterGeneration->mRecommendedClass))
            throw std::runtime_error("native chargen recommendation has no winning CLAS definition");
        std::optional<ESMStore::PreparedPlayerRecord> preparedPlayerRecord;
        ESM::RefId preparedBirthSign = retained ? retained->mPlayerBirthSign : ESM::RefId{};
        if (state.mVersion >= 3 && (!retained || !retained->mPlayerMetadataPrepared))
        {
            const auto race = resolver.toFormId(state.mPlayer.mRace);
            const auto characterClass = resolver.toFormId(state.mPlayer.mClass);
            ESM::NPC candidate = *mStore.get<ESM::NPC>().find(ESM::RefId::stringRefId("Player"));
            if (!characterClass && !state.mPlayer.mClass.isDynamic())
                throw std::runtime_error("TES4 runtime-state player class cannot be resolved");
            const ESM::RefId classId = characterClass ? ESM::RefId(*characterClass) : candidate.mClass;
            if (!race || !mStore.get<ESM::Race>().search(ESM::RefId(*race))
                || !mStore.get<ESM::Class>().search(classId))
                throw std::runtime_error("TES4 runtime-state player race/class cannot be resolved");
            if (!state.mPlayer.mBirthSign.isNull())
            {
                const auto sign = resolver.toFormId(state.mPlayer.mBirthSign);
                if (!sign || !mStore.get<ESM::BirthSign>().search(ESM::RefId(*sign)))
                    throw std::runtime_error("TES4 runtime-state player birthsign cannot be resolved");
                preparedBirthSign = ESM::RefId(*sign);
            }
            candidate.mName = state.mPlayer.mName;
            candidate.mRace = ESM::RefId(*race);
            candidate.mClass = classId;
            candidate.setIsMale(!state.mPlayer.mFemale);
            preparedPlayerRecord.emplace(mStore.preparePlayerRecord(candidate));
        }
        const std::optional<ESM::FormId> playerCellId = resolver.toFormId(state.mPlayer.mCell);
        if (!playerCellId || !playerCellId->hasContentFile())
            throw std::runtime_error("TES4 runtime-state player cell cannot be resolved");
        CellStore& playerCell = mWorldModel.getCell(ESM::RefId(*playerCellId));
        // Resolve all target cells before indexing references so moved actors
        // remain independent of record order. Cell caches may load during preflight.
        for (const auto& reference : state.mReferences)
        {
            const auto cellId = resolver.toFormId(reference.mCell);
            if (!cellId || !cellId->hasContentFile())
                throw std::runtime_error("TES4 runtime-state reference cell cannot be resolved: "
                    + reference.mCell.serialize());
            mWorldModel.getCell(ESM::RefId(*cellId));
        }
        std::map<ESM::FormKey, Ptr> references;
        mWorldModel.forEachLoadedCellStore([&](CellStore& cell) {
            cell.forEach(
                [&](const Ptr& ptr) {
                    const auto key = ptr.getCellRef().getFormKey();
                    if (!key.isNull())
                    {
                        const auto [owner, inserted] = references.emplace(key, ptr);
                        if (!inserted && owner->second != ptr)
                            throw std::invalid_argument("TES4 runtime-state has multiple live owners for reference: "
                                + key.serialize());
                    }
                    return true;
                }, true);
        });
        struct PreparedReferenceBinding
        {
            const ESM4::RuntimeReferenceState* mState;
            Ptr mReference;
            CellStore* mCell;
            std::optional<ESM::RefId> mOwner;
            std::optional<bool> mLocked;
            std::optional<float> mScale;
            std::optional<ESM::AnimationState> mAnimation;
            std::optional<CellRef> mItemCellRef;
            std::unique_ptr<CustomData> mCustomData;
            bool mReplaceCustomData = false;
        };
        std::optional<CellRef> preparedPlayerDropRelations;
        if (state.mVersion >= 47)
        {
            ESM4::DropRelations relations;
            if (const auto saved = std::find_if(state.mReferences.begin(), state.mReferences.end(),
                    [&](const auto& entry) { return entry.mKey == state.mPlayer.mReference; }); saved != state.mReferences.end())
            {
                if (saved->mDropRelations.mItems)
                {
                    const auto* values = preparedCombat ? preparedCombat->findActorValues(state.mPlayer.mReference) : nullptr;
                    // Older reference envelopes may name the content Player
                    // NPC instead of its independent dynamic actor-value base.
                    const auto* contentBase = mStore.get<ESM4::Npc>().search(saved->mBase);
                    const bool legacy = contentBase && contentBase == &oblivionPlayerBase(mStore);
                    if (!values || (saved->mBase != values->mBase && !legacy))
                        throw std::invalid_argument("Player dropped-list envelope disagrees with native base authority");
                }
                relations = saved->mDropRelations;
            }
            preparedPlayerDropRelations.emplace(getPlayerPtr().getCellRef());
            preparedPlayerDropRelations->setNativeDropRelations(std::move(relations));
        }
        std::vector<PreparedReferenceBinding> preparedReferences;
        std::vector<std::unique_ptr<PreparedSavedNativeReference>> reconstructed;
        preparedReferences.reserve(state.mReferences.size());
        for (const auto& reference : state.mReferences)
        {
            if (reference.mKey == state.mPlayer.mReference) continue;
            const bool levelled = validateOblivionLevelledActor(mStore, reference);
            if (levelled && std::get<bool>(reference.mCustomState.at("native.levelled_actor.empty"))) continue;
            if (isUnresolvedOblivionLevelledPlacement(mStore, reference)) continue;
            auto found = references.find(reference.mKey);
            if (found == references.end() && (levelled || (reference.mKey.isDynamic()
                && reference.mKey.mNamespace == "native-reference")))
            {
                const auto base = resolver.toFormId(reference.mBase);
                if (!base)
                    throw std::invalid_argument("native saved reference base cannot be resolved");
                const auto cellId = resolver.toFormId(reference.mCell);
                CellStore& cell = mWorldModel.getCell(ESM::RefId(*cellId));
                ESM4::Reference placed{};
                if (levelled) placed = *mStore.get<ESM4::Reference>().search(reference.mKey);
                placed.mFormKey = reference.mKey;
                placed.mParent = ESM::RefId(*cellId);
                placed.mParentKey = reference.mCell;
                placed.mBaseObj = *base;
                placed.mBaseKey = reference.mBase;
                placed.mPos = reference.mPosition;
                reconstructed.push_back(prepareSavedNativeReference(mStore, cell, placed));
                found = references.emplace(reference.mKey, reconstructed.back()->get()).first;
            }
            if (found == references.end())
            {
                if (reference.mKey.isDynamic())
                    continue; // Retain unprojected dynamic state for its future MWClass.
                // ShowMap can reveal a landmark whose CELL has never been visited.
                // The map reads its reveal flags directly from the accepted snapshot.
                if (reference.mCustomState.contains(mapMarkerRevealKey))
                    if (const auto* marker = mStore.search<ESM4::Reference>(reference.mKey);
                        marker && marker->mIsMapMarker && marker->mBaseKey == reference.mBase)
                        continue;
                throw std::runtime_error("TES4 runtime-state reference is not present: " + reference.mKey.serialize());
            }
            const auto baseId = resolver.toFormId(reference.mBase);
            const auto actualBaseId = found->second.getCellRef().getRefId();
            const auto* actualBase = actualBaseId.getIf<ESM::FormId>();
            if (!baseId || actualBase == nullptr || *baseId != *actualBase)
                throw std::runtime_error("TES4 runtime-state reference base mismatch: " + reference.mKey.serialize());
            if (reference.mActorDrawState)
                savedActorDrawState(mStore, found->second, state); // Validate incoming state, not the accepted cache.
            std::optional<CellRef> itemCellRef;
            const auto lightUsage = savedNativeLightUsageTime(mStore, reference);
            std::unique_ptr<CustomData> customData
                = lightUsage ? MWClass::ESM4Light::prepareRemainingUsageTime(*lightUsage) : nullptr;
            const auto& itemClass = found->second.getClass();
            const bool physicalDoor = itemClass.getType() == ESM::REC_DOOR4 && !found->second.getCellRef().getTeleport();
            if (physicalDoor)
            {
                auto motion = savedDoorMotion(mStore, reference);
                // Older saves recorded the script's default but lost an off-cell Open request.
                // Prefer an explicit animation or hinge position whenever the save has one.
                const auto defaultOpen = reference.mCustomState.find("obscript.door_default_open");
                if (!motion && defaultOpen != reference.mCustomState.end()
                    && std::get<bool>(defaultOpen->second) && !reference.mCustomState.contains("obscript.animation_group")
                    && reference.mPosition.rot[2] == found->second.getCellRef().getPosition().rot[2])
                    motion = DoorState::Opening;
                if (motion && *motion != DoorState::Idle)
                {
                    auto doorData = std::make_unique<MWClass::ESM4DoorCustomData>();
                    doorData->mDoorState = *motion;
                    customData = std::move(doorData);
                }
            }
            const bool hasItemExtras = reference.mItemCondition || reference.mItemCharge
                || !reference.mWeaponPoison.isNull();
            if (hasItemExtras && !itemClass.isItem(found->second))
                throw std::invalid_argument("TES4 loose item extras require a native takeable reference");
            if (itemClass.isItem(found->second))
            {
                const auto definition = OblivionProfileServices::itemDefinition(mStore, actualBaseId);
                if (!definition || (reference.mItemCondition && definition->mMaxCondition < 0)
                    || (reference.mItemCharge && definition->mMaxCharge < 0.f))
                    throw std::invalid_argument("TES4 loose item extras disagree with the winning item category");
                itemCellRef.emplace(found->second.getCellRef());
                itemCellRef->resetNativeItemCondition();
                if (reference.mItemCondition)
                    itemCellRef->setNativeItemCondition(*reference.mItemCondition);
                itemCellRef->setEnchantmentCharge(reference.mItemCharge.value_or(-1.f));
                OblivionProfileServices::validateWeaponPoison(mStore, actualBaseId, reference.mWeaponPoison);
                itemCellRef->setNativeWeaponPoison(reference.mWeaponPoison);
            }

            if (state.mVersion >= 41)
            {
                if (!itemCellRef) itemCellRef.emplace(found->second.getCellRef());
                const auto global = OblivionProfileServices::resolveOwnershipGlobal(mStore, resolver,
                    reference.mOwnershipGlobal);
                itemCellRef->setNativeOwnershipGlobal(global);
                if (itemCellRef->getNativeReference() || !itemClass.isActor())
                    itemCellRef->setNativeOwnershipRank(reference.mOwnershipRank);
                else if (reference.mOwnershipRank)
                    throw std::invalid_argument("Native actor reference cannot own a REFR rank extra");
            }

            if (state.mVersion >= 47)
            {
                if (!itemCellRef) itemCellRef.emplace(found->second.getCellRef());
                itemCellRef->setNativeDropRelations(reference.mDropRelations);
            }

            std::optional<ESM::RefId> owner;
            if (reference.mOwner)
            {
                const auto ownerId = resolver.toFormId(*reference.mOwner);
                if (!ownerId || !ownerId->hasContentFile())
                    throw std::runtime_error("TES4 runtime-state owner cannot be resolved: "
                        + reference.mOwner->serialize());
                owner.emplace(*ownerId);
            }
            std::optional<bool> locked;
            if (const auto saved = reference.mCustomState.find("locked"); saved != reference.mCustomState.end())
            {
                const auto* value = std::get_if<bool>(&saved->second);
                if (value == nullptr)
                    throw std::runtime_error(
                        "TES4 runtime-state locked value is not boolean: " + reference.mKey.serialize());
                locked = *value;
            }
            std::optional<float> scale;
            if (const auto saved = reference.mCustomState.find("scale"); saved != reference.mCustomState.end())
                if (const auto* value = std::get_if<double>(&saved->second))
                {
                    validateFloatInput(*value, "reference scale");
                    scale = static_cast<float>(*value);
                }
            std::optional<ESM::AnimationState> animationState;
            const auto animationGroup = reference.mCustomState.find("obscript.animation_group");
            const auto animationProgress = reference.mCustomState.find("obscript.animation_progress");
            const auto animationScripted = reference.mCustomState.find("obscript.animation_scripted");
            bool scriptedAnimation = true;
            if (animationScripted != reference.mCustomState.end())
            {
                const auto* value = std::get_if<bool>(&animationScripted->second);
                if (value == nullptr)
                    throw std::runtime_error("TES4 runtime-state animation scripted flag has the wrong type: "
                        + reference.mKey.serialize());
                scriptedAnimation = *value;
            }
            std::optional<double> progress;
            if (animationProgress != reference.mCustomState.end())
            {
                if (const auto* value = std::get_if<double>(&animationProgress->second))
                    progress = *value;
                else
                    throw std::runtime_error(
                        "TES4 runtime-state animation value has the wrong type: " + reference.mKey.serialize());
            }
            else if (const auto playing = reference.mCustomState.find("obscript.animation_playing");
                playing != reference.mCustomState.end())
            {
                // Migration for M7 development saves that recorded the group
                // before animation progress became part of native state.
                if (const auto* value = std::get_if<bool>(&playing->second); value != nullptr && *value)
                    progress = 1.0;
            }
            // Earlier builds missed offscreen activators and animated statics.
            // Recover a failed request only if the model contains the requested group.
            const auto recordedPlaying = reference.mCustomState.find("obscript.animation_playing");
            if (!progress && recordedPlaying != reference.mCustomState.end()
                && std::get_if<bool>(&recordedPlaying->second) && !std::get<bool>(recordedPlaying->second)
                && scriptedAnimation && animationGroup != reference.mCustomState.end()
                && (itemClass.getType() == ESM::REC_ACTI4 || itemClass.getType() == ESM::REC_STAT4))
            {
                if (const auto* group = std::get_if<std::string>(&animationGroup->second))
                    if (auto pending = pendingOblivionSceneryAnimation(found->second, mResourceSystem, *group))
                        animationState.emplace().mScriptedAnims.push_back(std::move(*pending));
            }
            if (animationGroup != reference.mCustomState.end() && progress && scriptedAnimation)
            {
                const auto* group = std::get_if<std::string>(&animationGroup->second);
                if (group == nullptr || group->empty())
                    throw std::runtime_error(
                        "TES4 runtime-state animation group has the wrong type: " + reference.mKey.serialize());
                ESM::AnimationState::ScriptedAnimation animation;
                animation.mGroup = Misc::StringUtils::lowerCase(*group);
                animation.mTime = static_cast<float>(std::clamp(*progress, 0.0, 1.0));
                if (const auto loopCount
                    = reference.mCustomState.find("obscript.animation_loop_count");
                    loopCount != reference.mCustomState.end())
                    if (const auto* value = std::get_if<std::int64_t>(&loopCount->second))
                        animation.mLoopCount = static_cast<std::uint64_t>(std::max<std::int64_t>(0, *value));
                if (const auto absolute = reference.mCustomState.find("obscript.animation_absolute");
                    absolute != reference.mCustomState.end())
                    if (const auto* value = std::get_if<bool>(&absolute->second))
                        animation.mAbsolute = *value;
                animationState.emplace();
                animationState->mScriptedAnims.push_back(std::move(animation));
            }
            const auto cellId = resolver.toFormId(reference.mCell);
            preparedReferences.push_back({&reference, found->second,
                &mWorldModel.getCell(ESM::RefId(*cellId)), owner, locked, scale,
                std::move(animationState), std::move(itemCellRef), std::move(customData),
                physicalDoor || itemClass.getType() == ESM::REC_LIGH4});
        }
        // Construct detached replacement items before changing globals, player
        // identity or live inventories. Content/owner/projection errors must not
        // leave an earlier inventory cleared or only partly reconstructed.
        std::vector<std::pair<Ptr, CellStore*>> cellMoves;
        std::vector<Ptr> relocatedReferences;
        std::set<LiveCellRefBase*> relocatedBases;
        for (auto& binding : preparedReferences)
            if (binding.mReference.getCell() != binding.mCell)
            {
                cellMoves.emplace_back(binding.mReference, binding.mCell);
                binding.mReference = Ptr(binding.mReference.getBase(), binding.mCell);
                relocatedReferences.push_back(binding.mReference);
                relocatedBases.insert(binding.mReference.getBase());
            }
        auto preparedCellMoves = CellStore::prepareMoves(cellMoves);
        auto playerInventory = retained ? std::move(retained->mPlayerInventory)
            : OblivionProfileServices::stageActorInventory(OblivionProfileServices::prepareActorInventory(
                mStore, resolver, state.mPlayer.mInventory));
        std::map<ESM::FormKey, std::unique_ptr<InventoryStore>> actorInventories;
        if (retained)
            actorInventories = std::move(retained->mActorInventories);
        else
            for (const auto& reference : state.mReferences)
            {
                const auto base = resolver.toFormId(reference.mBase);
                if (base && (mStore.get<ESM4::Npc>().search(ESM::RefId(*base))
                    || mStore.get<ESM4::Creature>().search(ESM::RefId(*base))))
                {
                    auto inventory = reference.mInventory;
                    if (state.mVersion < 4)
                        migrateLegacyActorEquipment(inventory, mStore, resolver);
                    actorInventories.emplace(reference.mKey, OblivionProfileServices::stageActorInventory(
                        OblivionProfileServices::prepareActorInventory(mStore, resolver, inventory)));
                }
            }
        struct PreparedInventoryBinding
        {
            InventoryStore* mTarget;
            std::unique_ptr<InventoryStore> mContents;
        };
        std::vector<PreparedInventoryBinding> inventories;
        inventories.reserve(preparedReferences.size() + 1);
        std::vector<Ptr> removedItems, insertedItems;
        const auto stageInventory = [&](const Ptr& actor, std::unique_ptr<InventoryStore> contents) {
            auto& target = actor.getClass().getInventoryStore(actor);
            for (auto item = target.begin(); item != target.end(); ++item)
            {
                const Ptr ptr = *item;
                if (ptr.mRef->mWorldModel)
                    removedItems.push_back(ptr);
            }
            for (auto item = contents->begin(); item != contents->end(); ++item)
            {
                Ptr ptr = *item;
                ptr.setContainerStore(&target);
                insertedItems.push_back(ptr);
            }
            inventories.push_back({&target, std::move(contents)});
        };
        stageInventory(getPlayerPtr(), std::move(playerInventory));
        for (const auto& binding : preparedReferences)
            if (binding.mReference.getType() == ESM::REC_NPC_4 || binding.mReference.getType() == ESM::REC_CREA4)
                stageInventory(binding.mReference, std::move(actorInventories.at(binding.mState->mKey)));

        const auto runtimeGlobalName = [](std::string_view nativeName) -> std::string_view {
            if (Misc::StringUtils::ciEqual(nativeName, "GameDaysPassed"))
                return Globals::sDaysPassed.getValue();
            if (Misc::StringUtils::ciEqual(nativeName, "GameDay"))
                return Globals::sDay.getValue();
            if (Misc::StringUtils::ciEqual(nativeName, "GameMonth"))
                return Globals::sMonth.getValue();
            if (Misc::StringUtils::ciEqual(nativeName, "GameYear"))
                return Globals::sYear.getValue();
            return nativeName;
        };
        const auto setVariant = [&validateFloatInput](ESM::Variant& target, const ESM4::RuntimeValue& value) {
            if (target.getType() == ESM::VT_String)
            {
                if (const auto* text = std::get_if<std::string>(&value))
                    target.setString(*text);
                else
                    throw std::runtime_error("TES4 runtime-state string global has a numeric value");
            }
            else if (target.getType() == ESM::VT_Float)
            {
                const double number = std::visit(
                    [](const auto& item) -> double {
                        using T = std::decay_t<decltype(item)>;
                        if constexpr (std::is_same_v<T, std::string>)
                            throw std::runtime_error("TES4 runtime-state numeric global has a string value");
                        else
                            return static_cast<double>(item);
                    },
                    value);
                validateFloatInput(number, "global");
                target.setFloat(static_cast<float>(number));
            }
            else
            {
                const std::int64_t number = std::visit(
                    [](const auto& item) -> std::int64_t {
                        using T = std::decay_t<decltype(item)>;
                        if constexpr (std::is_same_v<T, std::string>)
                            throw std::runtime_error("TES4 runtime-state numeric global has a string value");
                        else if constexpr (std::is_same_v<T, double>)
                        {
                            const double integral = std::trunc(item);
                            // INT64_MAX rounds to the excluded upper bound
                            // when represented as double. Check before casting.
                            if (integral < -0x1p63 || integral >= 0x1p63)
                                throw std::runtime_error("TES4 runtime-state global exceeds the integer conversion domain");
                            return static_cast<std::int64_t>(integral);
                        }
                        else
                            return item;
                    },
                    value);
                target.setInteger(static_cast<std::int32_t>(std::clamp<std::int64_t>(number,
                    std::numeric_limits<std::int32_t>::min(), std::numeric_limits<std::int32_t>::max())));
            }
        };
        std::vector<std::pair<ESM::Variant*, ESM::Variant>> preparedGlobals;
        preparedGlobals.reserve(state.mGlobals.size());
        for (const auto& [key, value] : state.mGlobals)
        {
            const std::optional<ESM::FormId> formId = resolver.toFormId(key);
            if (!formId || !formId->hasContentFile())
                throw std::runtime_error("TES4 runtime-state global cannot be resolved: " + key.serialize());
            const ESM4::GlobalVariable* global
                = mStore.get<ESM4::GlobalVariable>().search(ESM::RefId(*formId));
            if (global == nullptr || global->mEditorId.empty())
                throw std::runtime_error("TES4 runtime-state global is not present: " + key.serialize());
            auto& target = mGlobalVariables[GlobalVariableName(runtimeGlobalName(global->mEditorId))];
            ESM::Variant prepared = target;
            setVariant(prepared, value);
            preparedGlobals.emplace_back(&target, std::move(prepared));
        }
        std::unique_ptr<MWPhysics::PreparedNativeRagdollSnapshotRestore> preparedPhysics;
        if (mPhysics)
        {
            NativePhysicalBindings bound;
            if (preparedCombat)
                bound = resolveNativePhysicalBindings(
                    *mPhysics, *preparedCombat, state, getPlayerPtr(), mResourceSystem->getVFS());
            else if (!mPhysics->actorRagdollOwners().empty())
                throw std::runtime_error("native physical restore requires combat authority");
            // Bare reference relocation/scale changes cannot migrate an already
            // admitted physical graph. Scene unload/readmission owns that path.
            for (const auto& binding : bound.mBindings)
            {
                if (binding.mPtr == getPlayerPtr())
                {
                    const auto* current = binding.mPtr.get<ESM::NPC>()->mBase;
                    const auto* target = mStore.get<ESM::NPC>().find(ESM::RefId::stringRefId("Player"));
                    const auto race = resolver.toFormId(state.mPlayer.mRace);
                    if (binding.mPtr.getCell() != &playerCell
                        || (state.mVersion >= 3 && (!race || ESM::RefId(*race) != current->mRace
                            || current->isMale() == state.mPlayer.mFemale
                            || current->mModel.getNormalized() != target->mModel.getNormalized())))
                        throw std::runtime_error("native physical Player restore requires scene readmission");
                }
                else
                {
                    const auto reference = std::find_if(preparedReferences.begin(), preparedReferences.end(),
                        [&](const auto& item) { return item.mState->mKey == binding.mActor; });
                    if (reference == preparedReferences.end() || reference->mReference != binding.mPtr
                        || reference->mCell != binding.mPtr.getCell() || !reference->mState->mEnabled
                        || reference->mState->mDeleted
                        || (reference->mScale && *reference->mScale != binding.mPtr.getCellRef().getScale()))
                        throw std::runtime_error("native physical actor restore requires scene readmission");
                }
            }
            MWPhysics::NativeRagdollSnapshotGroup physical;
            physical.mTimeCache = state.mNativePhysicalBlendTimeCache;
            for (const auto& binding : bound.mBindings)
                physical.mActors.emplace(binding.mActor, state.mNativeActorRagdolls.at(binding.mActor));
            preparedPhysics = mPhysics->prepareActorRagdollSnapshots(physical, bound.mBindings);
        }
        std::optional<MWMechanics::OblivionCombatService::PreparedRestoredActorState> preparedActorState;
        if (preparedCombat)
        {
            preparedCombat->setPlayerApparelModifiers(state.mPlayer.mInventory, mStore);
            auto residents = mWorldModel.getResidentPtrs();
            std::erase_if(residents, [&](const Ptr& ptr) { return relocatedBases.contains(ptr.mRef); });
            for (const auto& binding : preparedReferences)
                residents.push_back(binding.mReference);
            preparedActorState.emplace(mOblivionCombat->prepareRestoredActorState(
                std::move(*preparedCombat), residents, mPlayer.get()));
        }
        // Prepare one registry replacement after all class/view construction.
        // Incoming item Ptrs already name their final live inventory owner.
        for (const auto& reference : reconstructed)
        {
            if (!reference->isValid())
                throw std::invalid_argument("stale native reference reconstruction");
            insertedItems.push_back(reference->get());
        }
        auto preparedRegistry = mWorldModel.preparePtrReplacement(removedItems, insertedItems, relocatedReferences);
        // Registry preparation assigns IDs to reconstructed references. Their
        // prepared metadata copies must carry those same IDs through the swap.
        for (auto& binding : preparedReferences)
            if (binding.mItemCellRef)
                binding.mItemCellRef->setRefNum(binding.mReference.getCellRef().getRefNum());
        // Character, inventory, registry and native-view preparation completes
        // before any global changes. No acquisition/equipment callbacks run.
        // Preserve FormKey ordering even for editor-ID aliases.
        static_assert(std::is_nothrow_move_assignable_v<ESM::Variant>);
        if (!preparedRegistry.isValid() || !preparedCellMoves.isValid())
            throw std::logic_error("native reference publication preparation is stale");
        if (!preparedCellMoves.commit())
            throw std::logic_error("native cell movement preparation is stale");
        mOblivionRuntimeState = std::move(mPendingOblivionRuntimeState);
        mOblivionReferenceEffects.reset();
        mOblivionLooseWeaponStates = std::move(preparedLooseWeapons);
        mOblivionAnimatedReferenceStates = std::move(preparedAnimatedReferences);
        mOblivionIdleResourceCache = preparedGetUpResources ? preparedGetUpResources->mCache : nullptr;
        mOblivionFurnitureResources = std::move(preparedFurnitureResources);
        mOblivionGetUpResources = std::move(preparedGetUpResources);
        mOblivionGetUpLoads.reset();
        preparedRegistry.commit();
        for (auto& reference : reconstructed)
            reference->commit();
        for (auto& inventory : inventories)
            inventory.mTarget->swapPreparedContents(*inventory.mContents);
        mOblivionDynamicReferenceIdentity.reset();
        mNextOblivionDynamicSerial = state.mNextDynamicSerial;
        for (auto& [target, prepared] : preparedGlobals)
            *target = std::move(prepared);
        mGlobalVariables[Globals::sYear].setInteger(state.mClock.mYear);
        mGlobalVariables[Globals::sMonth].setInteger(state.mClock.mMonth);
        mGlobalVariables[Globals::sDay].setInteger(state.mClock.mDay);
        mGlobalVariables[Globals::sGameHour].setFloat(static_cast<float>(state.mClock.mHour));
        mGlobalVariables[Globals::sTimeScale].setFloat(static_cast<float>(state.mClock.mTimeScale));
        mTimeManager->setup(mGlobalVariables);
        // Typed script globals may intentionally project these floats as integers.
        // Restore the clock owner directly instead of recovering it from that projection.
        mTimeManager->setHour(state.mClock.mHour);
        mTimeManager->updateGlobalFloat(Globals::sTimeScale, static_cast<float>(state.mClock.mTimeScale));
        synchronizeOblivionCalendarGlobals(mGlobalVariables);

        if (preparedPlayerRecord || (retained && retained->mPlayerMetadataPrepared))
        {
            static_assert(std::is_nothrow_copy_assignable_v<ESM::RefId>);
            if (preparedPlayerRecord)
                mPlayer->set(preparedPlayerRecord->commit());
            mPlayer->setBirthSign(preparedBirthSign);
            mPlayer->setOblivionCharacterGenerationFlags(state.mPlayer.mCharacterGenerationFlags);
        }

        mPlayer->swapOblivionCharacterGenerationState(preparedCharacterGeneration);
        mPlayer->setCell(&playerCell);
        const Ptr player = getPlayerPtr();
        player.getRefData().setPosition(state.mPlayer.mPosition);
        MWMechanics::CreatureStats& stats = player.getClass().getCreatureStats(player);
        const auto forcedSneak = state.mPlayer.mActorValues.find("obscript.force_sneak");
        stats.setMovementFlag(MWMechanics::CreatureStats::Flag_ForceSneak,
            forcedSneak != state.mPlayer.mActorValues.end() && forcedSneak->second != 0.);
        // Native channels are installed by the prepared authority/view commit.
        // Legacy telemetry is not an alternate source for those same values.
        if (!nativePlayerValues)
        {
            stats.setHealth((*preparedLegacyResources)[0]);
            stats.setMagicka((*preparedLegacyResources)[1]);
            stats.setFatigue((*preparedLegacyResources)[2]);
        }
        if (const auto level = state.mPlayer.mActorValues.find("level"); level != state.mPlayer.mActorValues.end())
            stats.setLevel(static_cast<int>(level->second));
        if (!nativePlayerValues)
        {
            for (std::size_t i = 0; i < attributeNames.size(); ++i)
            {
                MWMechanics::AttributeValue value = stats.getAttribute(ESM::Attribute::indexToRefId(i));
                const std::string prefix(attributeNames[i]);
                if (const auto found = state.mPlayer.mActorValues.find(prefix + ".base");
                    found != state.mPlayer.mActorValues.end())
                    value.setBase(static_cast<float>(found->second), true);
                if (const auto found = state.mPlayer.mActorValues.find(prefix + ".modifier");
                    found != state.mPlayer.mActorValues.end())
                    value.setModifier(static_cast<float>(found->second));
                stats.setAttribute(ESM::Attribute::indexToRefId(i), value);
            }
        }
        static const std::array skillIds{ ESM::Skill::Armorer, ESM::Skill::Athletics, ESM::Skill::LongBlade,
            ESM::Skill::Block, ESM::Skill::BluntWeapon, ESM::Skill::HandToHand, ESM::Skill::HeavyArmor,
            ESM::Skill::Alchemy, ESM::Skill::Alteration, ESM::Skill::Conjuration, ESM::Skill::Destruction,
            ESM::Skill::Illusion, ESM::Skill::Mysticism, ESM::Skill::Restoration, ESM::Skill::Acrobatics,
            ESM::Skill::LightArmor, ESM::Skill::Marksman, ESM::Skill::Mercantile, ESM::Skill::Security,
            ESM::Skill::Sneak, ESM::Skill::Speechcraft };
        MWMechanics::NpcStats& npcStats = player.getClass().getNpcStats(player);
        if (const auto breath = state.mPlayer.mActorValues.find("breath_time.current");
            breath != state.mPlayer.mActorValues.end())
            npcStats.setTimeToStartDrowning(static_cast<float>(breath->second));
        if (!nativePlayerValues)
        {
            for (std::size_t i = 0; i < skillIds.size(); ++i)
            {
                MWMechanics::SkillValue& value = npcStats.getSkill(ESM::RefId(skillIds[i]));
                const std::string prefix(skillNames[i]);
                if (const auto found = state.mPlayer.mActorValues.find(prefix + ".base");
                    found != state.mPlayer.mActorValues.end())
                    value.setBase(static_cast<float>(found->second), true);
                if (const auto found = state.mPlayer.mActorValues.find(prefix + ".modifier");
                    found != state.mPlayer.mActorValues.end())
                    value.setModifier(static_cast<float>(found->second));
            }
        }

        if (preparedPlayerDropRelations
            && !getPlayerPtr().getCellRef().swapNativeDropRelations(*preparedPlayerDropRelations)) std::terminate();
        for (auto& binding : preparedReferences)
        {
            const auto& reference = *binding.mState;
            Ptr ptr = binding.mReference;
            if (binding.mReplaceCustomData)
                ptr.getRefData().setCustomData(std::move(binding.mCustomData));
            if (binding.mItemCellRef)
            {
                static_assert(std::is_nothrow_swappable_v<CellRef>);
                std::swap(ptr.getCellRef(), *binding.mItemCellRef);
            }
            ptr.getRefData().setPosition(reference.mPosition);
            reference.mEnabled ? ptr.getRefData().enable() : ptr.getRefData().disable();
            ptr.getCellRef().setOwner(binding.mOwner.value_or(ESM::RefId()));
            try
            {
                ptr.getCellRef().setLockLevel(reference.mLockLevel);
            }
            catch (const std::logic_error&)
            {
                if (reference.mLockLevel != 0)
                    throw;
            }
            if (binding.mLocked)
                ptr.getCellRef().setLocked(*binding.mLocked);
            if (mOblivionAi && reference.mCustomState.contains("native.package.lock_projection_pending"))
                mOblivionAi->applyPendingDoorLockProjection(ptr);
            int count = reference.mDeleted ? 0 : 1;
            if (const auto savedCount = reference.mCustomState.find("count");
                savedCount != reference.mCustomState.end())
            {
                if (const auto* number = std::get_if<std::int64_t>(&savedCount->second))
                    count = static_cast<int>(std::clamp<std::int64_t>(*number,
                        std::numeric_limits<int>::min(), std::numeric_limits<int>::max()));
            }
            ptr.getCellRef().setCount(reference.mDeleted ? 0 : count);
            if (binding.mScale)
                ptr.getCellRef().setScale(*binding.mScale);

            if (ptr.getClass().getType() == ESM::REC_NPC_4 || ptr.getClass().getType() == ESM::REC_CREA4)
            {
                restoreOblivionActorDrawState(ptr);
                ptr.getClass().getInventoryStore(ptr).setPtr(ptr);
                if (ptr.getClass().getType() == ESM::REC_NPC_4)
                    MWClass::ESM4Npc::refreshNativeEquipment(ptr);
            }
            else if (ptr.getType() == ESM::REC_CONT4)
            {
                // The restored native stock is authoritative on the next access.
                ptr.getRefData().setCustomData(nullptr);
            }

            if (binding.mAnimation)
            {
                static_assert(std::is_nothrow_move_assignable_v<ESM::AnimationState>);
                ptr.getRefData().getAnimationState() = std::move(*binding.mAnimation);
            }
        }
        Log(Debug::Info) << "Applied TES4 runtime state: " << state.mGlobals.size() << " globals, "
                         << state.mReferences.size() << " references, next dynamic serial "
                         << state.mNextDynamicSerial << ", player fatigue=" << stats.getFatigue().getCurrent() << "/"
                         << stats.getFatigue().getBase() << " speed="
                         << stats.getAttribute(ESM::Attribute::Speed).getBase();
        if (preparedScripts)
            preparedScripts->commit();
        if (preparedAi)
            preparedAi->commit();
        if (preparedActorState)
            preparedActorState->commit();
        // All physical data was prepared before World publication. Commit the
        // complete loaded projection and optional shared clock as one group.
        // Retained unowned poses remain in the restored native authority.
        if (preparedPhysics)
            mPhysics->commitActorRagdollSnapshots(*preparedPhysics);
    }

    void World::addOblivionDeathItems(const ESM::FormKey& actorKey)
    {
        if (actorKey == ESM::FormKey::dynamic("player", 1))
            return;
        const auto* life = mOblivionCombat->findActorLife(actorKey);
        if (!life || life->mPhase != ESM4::ActorLifePhase::Dead)
            return;
        ESM::FormId deathItem;
        if (const auto* npc = mStore.search<ESM4::Npc>(life->mBase))
            deathItem = npc->mDeathItem;
        else if (const auto* creature = mStore.search<ESM4::Creature>(life->mBase))
            deathItem = creature->mDeathItem;
        if (deathItem.isZeroOrUnset())
            return;

        auto actor = oblivionActorQuerySubject(actorKey).value_or(Ptr{});
        const ESM::FormKeyResolver resolver(mContentFiles);
        if (actor.isEmpty() && actorKey.isContent())
        {
            // A pending event can be restored before the corpse's cell is resident.
            const auto* record = mStore.getFormKeyIndex().resolve(actorKey);
            if (record && record->mParent)
                if (const auto cell = resolver.toFormId(*record->mParent))
                    static_cast<void>(mWorldModel.getCell(ESM::RefId(*cell)));
            actor = oblivionActorQuerySubject(actorKey).value_or(Ptr{});
        }
        if (actor.isEmpty())
            return;

        const int level = actor.getClass().getCreatureStats(actor).getLevel();
        // INAM rolls at the dying actor's level. Scripted AddItem rolls at the player's level.
        const auto items = expandOblivionLevelledItems(mStore, {{deathItem.toUint32(), 1}}, level, mPrng);
        for (const auto& item : items)
            oblivionAddNativeInventoryItem(actor, resolver.toFormKey(ESM::FormId::fromUint32(item.item)), item.count);
    }

    bool World::isOblivionPlayerMurder(const ESM4::RuntimeActorDeathEvent& event)
    {
        const auto player = ESM::FormKey::dynamic("player", 1);
        if (event.mKiller != player || event.mActor == player
            || isOblivionCombatTarget(event.mActor, player).value_or(false))
            return false;
        const auto base = getOblivionReferenceBaseKey(event.mActor);
        if (!base || !mStore.search<ESM4::Npc>(*base))
            return false;
        const auto factions = getOblivionReferenceFactions(event.mActor);
        if (!factions.empty() && std::ranges::all_of(factions, [&](const auto& entry) {
                const auto* faction = mStore.get<ESM4::Faction>().search(ESM::FormId::fromUint32(entry.faction));
                return faction && faction->has(ESM4::FactionFlag::Evil);
            }))
            return false;
        const auto victim = oblivionActorQuerySubject(event.mActor);
        if (!victim || victim->isEmpty())
            return false;
        const auto score = MWMechanics::oblivionPlayerFightScore(*this, *victim);
        return score && *score <= 0;
    }

    void World::runOblivionScripts(double secondsPassed)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !mOblivionScriptManager)
            return;
        advanceOblivionBoundEquipment(secondsPassed);
        mOblivionScriptManager->update(secondsPassed);
        if (mDispatchingOblivionDeathEvents)
            return;
        mDispatchingOblivionDeathEvents = true;
        try
        {
            while (mOblivionCombat && mOblivionScriptManager)
            {
                advanceOblivionBoundEquipment(0);
                const auto event = mOblivionCombat->takeNextDeathEvent();
                if (!event)
                    break;
                // Consumption precedes loot and callback execution. Callback-created
                // deaths append behind existing work; callback saves cannot
                // replay this event after a restart.
                addOblivionDeathItems(event->mActor);
                if (event->mKiller == ESM::FormKey::dynamic("player", 1) && event->mKiller != event->mActor)
                    recordOblivionPlayerFactionOffense(event->mActor, ESM4::FactionFlag::PlayerMurder);
                if (isOblivionPlayerMurder(*event))
                    mOblivionScriptManager->notifyPlayerMurder();
                const bool handled = mOblivionScriptManager->dispatchObjectEvent(
                    event->mActor, "ondeath", event->mKiller);
                Log(Debug::Info) << "M15 native death callback: id=" << event->mId
                    << " actor=" << event->mActor.serialize() << " killer=" << event->mKiller.serialize()
                    << " handled=" << (handled ? "true" : "false");
            }
        }
        catch (...)
        {
            mDispatchingOblivionDeathEvents = false;
            throw;
        }
        mDispatchingOblivionDeathEvents = false;
    }

    bool World::dispatchOblivionActivation(const Ptr& ptr, const Ptr& actor)
    {
        return mGameProfile == ESM::GameProfile::Oblivion && mOblivionScriptManager
            && mOblivionScriptManager->dispatchActivation(ptr, actor);
    }

    void World::activateOblivionReferenceDefault(const Ptr& ptr, const Ptr& actor)
    {
        const bool previous = mOblivionDefaultActivation;
        mOblivionDefaultActivation = true;
        try
        {
            std::unique_ptr<Action> action = ptr.getClass().activate(ptr, actor);
            mOblivionDefaultActivation = previous;
            if (action)
                action->execute(actor, true);
        }
        catch (...)
        {
            mOblivionDefaultActivation = previous;
            throw;
        }
    }

    void World::prepareSave()
    {
        if (mGameProfile != ESM::GameProfile::Oblivion)
            return;
        if (!dispatchOblivionEquipmentNotifications())
            throw std::runtime_error("Native equipment notifications changed the world during save preparation");
        if (!mPhysics)
            return;
        mPhysics->synchronizeCompletedMovements();
        mPhysics->moveActors();
        synchronizeLooseWeaponPoses(*this, *mPhysics);
    }

    void World::finishSaveLoad()
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !mOblivionRuntimeState
            || !mOblivionRuntimeState->mNativeMovement)
            return;
        if (!mPhysics || !mOblivionCombat)
            throw std::runtime_error("saved movement requires a restored physics scene and native authority");
        const auto player = getPlayerPtr();
        const auto playerKey = ESM::FormKey::dynamic("player", 1);
        std::map<ESM::FormKey, Ptr> references{{playerKey, player}};
        for (const auto& ptr : mWorldModel.getResidentPtrs())
        {
            if (ptr == player) continue;
            const auto key = ptr.getCellRef().getFormKey();
            if (key.isNull()) continue;
            const auto [found, inserted] = references.emplace(key, ptr);
            if (!inserted && found->second != ptr)
                throw std::runtime_error("movement restore has multiple resident reference owners");
        }
        const auto& saved = *mOblivionRuntimeState->mNativeMovement;
        std::vector<CellStore*> movementCells;
        for (const auto& [key, movement] : saved.mActors)
        {
            const auto actor = references.find(key);
            const auto* values = mOblivionCombat->findActorValues(key);
            if (actor == references.end() || !values || values->mBase != movement.mBase
                || (key != playerKey && nativeActorBase(actor->second) != movement.mBase))
                throw std::runtime_error("movement restore has an unbound actor/base owner: " + key.serialize());
            movementCells.push_back(actor->second.getCell());
            if (!movement.mStandingOn.isNull())
            {
                const auto standing = references.find(movement.mStandingOn);
                if (standing == references.end())
                    throw std::runtime_error("movement restore has an unresolved standing reference");
                movementCells.push_back(standing->second.getCell());
            }
        }
        // The live grid can retain its previous center after the Player crosses
        // a cell boundary. Recenter only as needed to admit the complete saved
        // footprint; keep the strict mechanics/physics ownership checks below.
        if (mWorldScene) mWorldScene->restoreExteriorMovementGrid(movementCells);
        const auto* mechanics = dynamic_cast<const MWMechanics::MechanicsManager*>(
            MWBase::Environment::get().getMechanicsManagerOrNull());
        std::vector<MWPhysics::ActorMovementSnapshot> snapshots;
        snapshots.reserve(saved.mActors.size());
        for (const auto& [key, movement] : saved.mActors)
        {
            const auto found = references.find(key);
            const auto* values = mOblivionCombat->findActorValues(key);
            if (found == references.end() || !values || values->mBase != movement.mBase
                || (key != playerKey && nativeActorBase(found->second) != movement.mBase))
                throw std::runtime_error("movement restore has an unbound actor/base owner");
            if (movement.mPositionAdjusted
                && (!mechanics || !mechanics->getActors().positionAdjusted(found->second).has_value()))
                throw std::runtime_error("movement restore has an unresolved mechanics actor: " + key.serialize());
            Ptr standingOn;
            if (!movement.mStandingOn.isNull())
            {
                const auto standing = references.find(movement.mStandingOn);
                if (standing == references.end())
                    throw std::runtime_error("movement restore has an unresolved standing reference");
                standingOn = standing->second;
            }
            snapshots.push_back({found->second, standingOn, movement});
        }
        mPhysics->restoreActorMovements(snapshots);
        for (const auto& snapshot : snapshots)
            if (snapshot.mState.mPositionAdjusted
                && !mechanics->getActors().restorePositionAdjusted(snapshot.mActor, *snapshot.mState.mPositionAdjusted))
                throw std::logic_error("movement restore lost its validated mechanics actor");
        // Do not discard the first resumed animation movement to initialize
        // newly constructed capsules. Their exact history/skip flags now exist.
        mDiscardMovements = saved.mDiscardMovements;
    }

    void World::write(ESM::ESMWriter& writer, Loading::Listener& progress) const
    {
        if (mGameProfile == ESM::GameProfile::Oblivion)
        {
            const ESM4::RuntimeState state = captureOblivionRuntimeState();
            writer.startRecord(ESM4::RuntimeState::sRecordId);
            state.save(writer);
            writer.endRecord(ESM4::RuntimeState::sRecordId);
        }

        writer.startRecord(ESM::REC_RAND);
        writer.writeHNOString("RAND", Misc::Rng::serialize(mPrng));
        writer.endRecord(ESM::REC_RAND);

        // Active cells could have a dirty fog of war, sync it to the CellStore first
        for (CellStore* cellstore : mWorldScene->getActiveCells())
        {
            MWBase::Environment::get().getWindowManager()->writeFog(cellstore);
        }

        mStore.write(writer, progress); // dynamic Store must be written (and read) before Cells, so that
                                        // references to custom made records will be recognized
        mWorldModel.write(writer, progress); // the player's cell needs to be loaded before the player
        mPlayer->write(writer, progress);
        mGlobalVariables.write(writer, progress);
        mWeatherManager->write(writer, progress);
        mProjectileManager->write(writer, progress);

        writer.startRecord(ESM::REC_ENAB);
        writer.writeHNT("TELE", mTeleportEnabled);
        writer.writeHNT("LEVT", mLevitationEnabled);
        writer.endRecord(ESM::REC_ENAB);

        writer.startRecord(ESM::REC_CAM_);
        writer.writeHNT("FIRS", mRendering->getCamera()->getModeForSave() == MWRender::Camera::Mode::FirstPerson);
        writer.endRecord(ESM::REC_CAM_);
    }

    namespace
    {
        void validateOblivionSnapshotContent(const ESM4::RuntimeState& state,
            const std::vector<std::pair<std::string, std::string>>& identities)
        {
            state.validate();
            std::vector<ESM4::RuntimeContentIdentity> content;
            content.reserve(identities.size());
            for (const auto& [plugin, fingerprint] : identities)
                content.push_back({ plugin, fingerprint });
            state.validateContent(content);
        }
    }

    std::unique_ptr<MWBase::World::PreparedOblivionSaveState> World::prepareOblivionSaveState(
        const ESM4::RuntimeState& state, std::unique_ptr<ESMStore> definitions)
    {
        if (mOblivionClearGeneration == std::numeric_limits<std::uint64_t>::max())
            throw std::overflow_error("TES4 restore clear generation exhausted");
        return std::make_unique<PreparedOblivionSaveStateImpl>(*this, &state, std::move(definitions));
    }

    std::unique_ptr<MWBase::World::PreparedOblivionSaveState> World::prepareOblivionSharedDefinitions(
        std::unique_ptr<ESMStore> definitions)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion)
            throw std::runtime_error("Shared definition staging requires the Oblivion profile");
        if (mOblivionClearGeneration == std::numeric_limits<std::uint64_t>::max())
            throw std::overflow_error("TES4 restore clear generation exhausted");
        return std::make_unique<PreparedOblivionSaveStateImpl>(*this, nullptr, std::move(definitions));
    }

    void World::validateOblivionSaveState(const ESM4::RuntimeState& state) const
    {
        auto candidate = state;
        discardReplacedOblivionReferences(candidate);
        migrateOblivionGroveCopy(candidate);
        validateOblivionSaveStateImpl(candidate, nullptr);
    }

    void World::discardReplacedOblivionReferences(ESM4::RuntimeState& state) const
    {
        if (state.mContent.empty())
            return; // An unversioned content set cannot establish what the save saw.

        std::set<std::string, std::less<>> savedPlugins;
        for (const auto& content : state.mContent)
            savedPlugins.insert(ESM::normalizePluginName(content.mPlugin));

        const auto& index = mStore.getFormKeyIndex();
        std::erase_if(state.mReferences, [&](const auto& reference) {
            if (!reference.mKey.isContent())
                return false;
            const auto* winner = index.winner(reference.mKey);
            if (!winner || winner->mRecordType != ESM4::REC_REFR
                || savedPlugins.contains(winner->mWinningPlugin))
                return false;
            const auto* placed = mStore.get<ESM4::Reference>().searchStatic(reference.mKey);
            if (!winner->mDeleted && (!placed || placed->mBaseKey == reference.mBase))
                return false;

            const auto& history = *index.history(reference.mKey);
            const auto previous = std::find_if(history.rbegin(), history.rend(), [&](const auto& entry) {
                return savedPlugins.contains(entry.mWinningPlugin);
            });
            if (previous == history.rend() || previous->mDeleted || previous->mRecordType != ESM4::REC_REFR)
                return false;

            // A newly installed plugin may replace a placed object or delete it.
            // Discard the old envelope only if NAME agrees with the saved load order.
            return std::ranges::any_of(previous->mReferences, [&](const auto& link) {
                return link.mSubRecordType == ESM::fourCC("NAME") && link.mTarget == reference.mBase;
            });
        });
    }

    void World::validateOblivionSaveStateImpl(
        const ESM4::RuntimeState& state, PreparedOblivionServices* prepared, const ESMStore* incoming) const
    {
        if (mGameProfile != ESM::GameProfile::Oblivion)
            throw std::runtime_error("TES4 runtime state encountered while the Morrowind profile is active");
        validateOblivionSnapshotContent(state, mOblivionContentIdentities);
        ESM4::validatePlayerMiscStats(state.mPlayer.mActorValues);
        ESM4::playerAmountSoldStolen(&state);
        if (const auto flag = state.mPlayer.mActorValues.find(std::string(ESM4::PlayerMurdererKey));
            flag != state.mPlayer.mActorValues.end())
            ESM4::playerMurdererValue(flag->second);
        auto furnitureResources = prepareOblivionFurnitureState(state);
        if (prepared) prepared->mFurnitureResources = std::move(furnitureResources);
        validateOblivionMagicProjectiles(state);
        validateOblivionArrowProjectiles(state);
        validateOblivionEnvironmentalFire(state);
        validateOblivionIngredientRestoration(mStore, state);
        validateOblivionAwardedSkillBooks(mStore, state);
        for (const auto& [base, flag] : state.mQuestBookFlags)
            if (!hasOblivionQuestItemBase(mStore, base))
                throw std::runtime_error("Quest object override has no supported winning base: " + base.serialize());
        for (const auto& [key, flag] : state.mCellPublicFlags)
        {
            const auto* cell = mStore.search<ESM4::Cell>(key);
            if (!cell || (cell->mFlags & ESM4::Rec_Deleted))
                throw std::runtime_error("Public flag override has no winning cell: " + key.serialize());
        }
        for (const auto& [key, owner] : state.mCellOwners)
        {
            const auto* cell = mStore.search<ESM4::Cell>(key);
            const auto* npc = mStore.search<ESM4::Npc>(owner);
            const auto* faction = mStore.search<ESM4::Faction>(owner);
            if (!cell || (cell->mFlags & ESM4::Rec_Deleted)
                || ((!npc || (npc->mFlags & ESM4::Rec_Deleted))
                    && (!faction || (faction->mFlags & ESM4::Rec_Deleted))))
                throw std::runtime_error("Cell owner override has an unresolved cell or owner: " + key.serialize());
        }
        for (const auto& key : state.mPendingInteriorResets)
        {
            const auto* cell = mStore.search<ESM4::Cell>(key);
            if (!cell || cell->isExterior() || (cell->mFlags & ESM4::Rec_Deleted))
                throw std::runtime_error("Pending reset has no winning interior cell: " + key.serialize());
        }
        validateOblivionSelfScrollEffects(mStore, state);
        validateOblivionFortifyEffects(mStore, state);
        validateOblivionPotionAttributes(mStore, state);
        validateOblivionPotionLight(mStore, state);
        for (const auto& actor : state.mNativeActorValues)
            for (const auto& effect : actor.mWeaponPoisonEffects)
                if (!OblivionProfileServices::isCraftedWeaponPoison(mStore, effect.mPoison, incoming))
                    throw std::invalid_argument("saved crafted poison definition no longer resolves");
        auto getupResources = prepareOblivionGetUpResources(state, incoming);
        if (prepared) prepared->mGetUpResources = std::move(getupResources);
        for (const auto& [key, ignored] : state.mIgnoreFriendlyHits)
            if (key.isContent() && !mStore.search<ESM4::ActorCharacter>(key)
                && !mStore.search<ESM4::ActorCreature>(key) && !mStore.search<ESM4::Reference>(key))
                throw std::runtime_error("Friendly-hit flag owner is not a winning placed reference: " + key.serialize());
        const ESM::FormKeyResolver resolver(mContentFiles);
        for (const auto& [pair, value] : state.mFactionReactions)
            for (const auto& key : {pair.first, pair.second})
            {
                const auto* faction = mStore.get<ESM4::Faction>().searchStatic(key);
                if (!faction || (faction->mFlags & ESM4::Rec_Deleted))
                    throw std::runtime_error("Faction reaction requires a winning FACT: " + key.serialize());
            }
        for (const auto& [key, flags] : state.mPlayerFactionFlags)
        {
            const auto* faction = mStore.search<ESM4::Faction>(key);
            if (!faction || (faction->mFlags & ESM4::Rec_Deleted))
                throw std::runtime_error("Player faction flags require a winning FACT: " + key.serialize());
        }
        validateOblivionBoundEquipment(state, mStore, resolver, incoming);
        validateNativeDropRelations(state, mStore, resolver, incoming);
        validateOblivionLooseWeaponState(state);
        if (prepared)
        {
            prepared->mLooseWeapons = std::make_shared<const NativeLooseWeaponStates>(state.mNativeLooseWeapons);
            prepared->mAnimatedReferences = std::make_shared<const NativeAnimatedReferenceStates>(state.mNativeAnimatedReferences);
        }

        const auto validateFloat = [](double value, std::string_view name) {
            if (!std::isfinite(value) || value < -std::numeric_limits<float>::max()
                || value > std::numeric_limits<float>::max())
                throw std::runtime_error("TES4 runtime-state " + std::string(name)
                    + " exceeds the finite float domain");
        };
        validateFloat(state.mClock.mTimeScale, "time scale");
        if (state.mVersion >= 3)
        {
            const auto race = resolver.toFormId(state.mPlayer.mRace);
            const auto characterClass = resolver.toFormId(state.mPlayer.mClass);
            if (!race || !mStore.get<ESM::Race>().search(ESM::RefId(*race))
                || (characterClass && !mStore.get<ESM::Class>().search(ESM::RefId(*characterClass)))
                || (!characterClass && !state.mPlayer.mClass.isDynamic()))
                throw std::runtime_error("TES4 runtime-state player race/class cannot be resolved");
            // Dynamic class records are supplied by shared save restoration.
            if (!state.mPlayer.mBirthSign.isNull())
            {
                const auto sign = resolver.toFormId(state.mPlayer.mBirthSign);
                if (!sign || !mStore.get<ESM::BirthSign>().search(ESM::RefId(*sign)))
                    throw std::runtime_error("TES4 runtime-state player birthsign cannot be resolved");
            }
        }
        const auto validateInventory = [&](const auto& items, bool actor, const ESM::FormKey& key) {
            auto migrated = items;
            if (actor && state.mVersion < 4)
                migrateLegacyActorEquipment(migrated, mStore, resolver);
            auto refs = OblivionProfileServices::prepareActorInventory(mStore, resolver, migrated, incoming);
            if (prepared)
            {
                auto contents = OblivionProfileServices::stageActorInventory(refs);
                if (actor)
                    prepared->mActorInventories.emplace(key, std::move(contents));
                else
                    prepared->mPlayerInventory = std::move(contents);
            }
        };
        validateInventory(state.mPlayer.mInventory, false, {});
        const auto validateCell = [&](const ESM::FormKey& key) {
            if (!mStore.get<ESM4::Cell>().search(key))
                throw std::runtime_error("TES4 runtime-state cell is not present: " + key.serialize());
        };
        validateCell(state.mPlayer.mCell);
        if (!state.mNativeCrime.mIncidents.empty() || !state.mNativeCrime.mArrests.empty()
            || !state.mNativeCrime.mJails.empty())
        {
            std::map<ESM::FormKey, const ESM4::RuntimeReferenceState*> references;
            for (const auto& reference : state.mReferences) references.emplace(reference.mKey, &reference);
            const auto playerReference = [&](const ESM::FormKey& key) {
                const auto identity = ESM4::runtimeReferenceKey(key);
                return identity == ESM4::runtimeReferenceKey(state.mPlayer.mReference)
                    || identity == ESM::FormKey::dynamic("player", 1);
            };
            const auto actor = [&](const ESM::FormKey& key) {
                const auto identity = ESM4::runtimeReferenceKey(key);
                if (key.isNull() || playerReference(key))
                    return;
                const auto* character = mStore.search<ESM4::ActorCharacter>(identity);
                const auto* creature = mStore.search<ESM4::ActorCreature>(identity);
                const auto validBase = [&](const ESM::FormKey& base, std::optional<bool> expectedCreature) {
                    const auto* npc = mStore.search<ESM4::Npc>(base);
                    const auto* crea = mStore.search<ESM4::Creature>(base);
                    return (npc != nullptr) != (crea != nullptr)
                        && (!expectedCreature || *expectedCreature == (crea != nullptr))
                        && (!npc || (npc->mIsTES4 && npc->mFormKey == base))
                        && (!crea || (crea->mAttackReach && crea->mFormKey == base));
                };
                if (character || creature)
                {
                    const auto* placed = character ? character : creature;
                    if (!(character && creature) && placed->mFormKey == identity
                        && validBase(placed->mBaseKey, creature != nullptr))
                        return;
                }
                else if (const auto found = references.find(identity); found != references.end()
                    && validBase(found->second->mBase, std::nullopt))
                    return;
                throw std::runtime_error("Native crime actor has no winning actor binding: " + key.serialize());
            };
            const auto reference = [&](const ESM::FormKey& key) {
                if (key.isNull() || playerReference(key)) return;
                if (!references.contains(key) && !mStore.get<ESM4::Reference>().search(key)
                    && !mStore.get<ESM4::ActorCharacter>().search(key) && !mStore.get<ESM4::ActorCreature>().search(key))
                    throw std::runtime_error("Native crime reference has no winning binding: " + key.serialize());
            };
            const auto owner = [&](const ESM::FormKey& key) {
                if (key.isNull()) return;
                const auto id = resolver.toFormId(key);
                if (!id || (!mStore.get<ESM4::Npc>().search(ESM::RefId(*id))
                    && !mStore.get<ESM4::Faction>().search(ESM::RefId(*id))))
                    throw std::runtime_error("Native crime owner has no winning NPC/faction: " + key.serialize());
            };
            for (const auto& incident : state.mNativeCrime.mIncidents)
            {
                actor(incident.mRequest.mPerpetrator);
                actor(incident.mRequest.mVictim);
                reference(incident.mRequest.mAffectedReference);
                validateCell(incident.mRequest.mCell);
                owner(incident.mRequest.mOwnership.mOwner);
                OblivionProfileServices::resolveOwnershipGlobal(mStore, resolver, incident.mRequest.mOwnership.mGlobal);
                for (const auto& witness : incident.mOutcome.mWitnesses) actor(witness.mWitness);
                for (const auto& delta : incident.mOutcome.mFactionDeltas)
                    if (!mStore.get<ESM4::Faction>().search(delta.mFaction))
                        throw std::runtime_error("Native crime faction delta has no winning faction");
            }
            for (const auto& arrest : state.mNativeCrime.mArrests)
            {
                actor(arrest.mActor);
                actor(arrest.mAuthority);
                if (!arrest.mDestination.isNull()) validateCell(arrest.mDestination);
            }
            for (const auto& jail : state.mNativeCrime.mJails)
            {
                actor(jail.mActor);
                for (const auto& key : {jail.mPrison, jail.mEvidence, jail.mBelongings, jail.mRelease}) reference(key);
                for (const auto& item : jail.mProperty)
                {
                    // Instance/owner metadata describes original property; an
                    // instance may no longer exist after a committed transfer.
                    ESM4::RuntimeInventoryItem metadata;
                    metadata.mBase = item.mBase;
                    metadata.mCount = item.mCount;
                    metadata.mCondition = item.mCondition.value_or(-1.f);
                    metadata.mCharge = item.mCharge.value_or(-1.f);
                    (void)OblivionProfileServices::prepareActorInventory(mStore, resolver, {metadata}, incoming);
                    owner(item.mOriginalOwner);
                    OblivionProfileServices::resolveOwnershipGlobal(mStore, resolver, item.mOriginalOwnershipGlobal);
                }
            }
        }
        for (const auto& reference : state.mReferences)
        {
            validateCell(reference.mCell);
            validateOblivionSpawn(reference);
            const bool levelled = validateOblivionLevelledActor(mStore, reference);
            const bool levelledActor = levelled
                && !std::get<bool>(reference.mCustomState.at("native.levelled_actor.empty"));
            if (reference.mKey.isDynamic() && reference.mKey.mNamespace == "native-reference"
                && reference.mKey.mValue >= state.mNextDynamicSerial)
                throw std::invalid_argument("native reference serial would reuse a saved identity");
            const auto baseId = resolver.toFormId(reference.mBase);
            if (reference.mKey.isDynamic() && reference.mKey.mNamespace == "native-reference")
            {
                if (!baseId)
                    throw std::invalid_argument("native saved reference base cannot be resolved");
                const auto type = savedNativeReferenceType(mStore, ESM::RefId(*baseId));
                if ((type == ESM::REC_NPC_4 || type == ESM::REC_CREA4) && reference.mOwnershipRank)
                    throw std::invalid_argument("Native actor reference cannot own a REFR rank extra");
            }
            const bool actor = baseId && (mStore.get<ESM4::Npc>().search(ESM::RefId(*baseId))
                || mStore.get<ESM4::Creature>().search(ESM::RefId(*baseId)));
            if (actor)
                validateInventory(reference.mInventory, true, reference.mKey);
            else
                for (const auto& item : reference.mInventory)
                {
                    // Retained container contents can still be leveled templates.
                    // Their expansion belongs to the shared inventory authority.
                    if (item.mBase.isDynamic())
                        continue; // Requires incoming shared dynamic records.
                    const auto id = resolver.toFormId(item.mBase);
                    if (!id || (!OblivionProfileServices::itemDefinition(mStore, ESM::RefId(*id))
                        && !mStore.get<ESM4::LevelledItem>().search(ESM::RefId(*id))))
                        throw std::runtime_error("TES4 retained inventory item has no winning item/list: "
                            + item.mBase.serialize());
                    OblivionProfileServices::resolveOwnershipGlobal(mStore, resolver, item.mOwnershipGlobal);
                }
            OblivionProfileServices::resolveOwnershipGlobal(mStore, resolver, reference.mOwnershipGlobal);
            if (reference.mOwner)
            {
                const auto owner = resolver.toFormId(*reference.mOwner);
                if (!owner || !owner->hasContentFile())
                    throw std::runtime_error("TES4 runtime-state owner cannot be resolved: "
                        + reference.mOwner->serialize());
            }
            for (const auto name : {"obscript.dead", "locked", "obscript.animation_scripted", "obscript.door_default_open",
                     "native.dialogue.talked_to_player"})
                if (const auto value = reference.mCustomState.find(name); value != reference.mCustomState.end()
                    && !std::holds_alternative<bool>(value->second))
                    throw std::invalid_argument("TES4 runtime-state " + std::string(name) + " is not boolean");
            if (reference.mCustomState.contains("native.dialogue.talked_to_player"))
            {
                const auto& definitions = incoming && reference.mBase.isDynamic() ? *incoming : mStore;
                if (!definitions.search<ESM4::Npc>(reference.mBase)
                    && !definitions.search<ESM4::Creature>(reference.mBase))
                    throw std::invalid_argument("Native dialogue history requires an actor reference");
            }
            if (const auto scale = reference.mCustomState.find("scale"); scale != reference.mCustomState.end())
                if (const auto* value = std::get_if<double>(&scale->second))
                    validateFloat(*value, "reference scale");
            const auto progress = reference.mCustomState.find("obscript.animation_progress");
            if (progress != reference.mCustomState.end() && !std::holds_alternative<double>(progress->second))
                throw std::runtime_error("TES4 runtime-state animation value has the wrong type: "
                    + reference.mKey.serialize());
            const auto group = reference.mCustomState.find("obscript.animation_group");
            const auto scripted = reference.mCustomState.find("obscript.animation_scripted");
            const auto playing = reference.mCustomState.find("obscript.animation_playing");
            const bool hasProgress = progress != reference.mCustomState.end()
                || (playing != reference.mCustomState.end() && std::get_if<bool>(&playing->second)
                    && std::get<bool>(playing->second));
            if (group != reference.mCustomState.end() && hasProgress
                && (scripted == reference.mCustomState.end() || std::get<bool>(scripted->second)))
            {
                const auto* name = std::get_if<std::string>(&group->second);
                if (!name || name->empty())
                    throw std::runtime_error("TES4 runtime-state animation group has the wrong type: "
                        + reference.mKey.serialize());
            }
            if (!reference.mWeaponPoison.isNull())
            {
                if (!baseId)
                    throw std::invalid_argument("native coating weapon base cannot be resolved");
                OblivionProfileServices::validateWeaponPoison(mStore, ESM::RefId(*baseId), reference.mWeaponPoison, incoming);
            }
            if (reference.mItemCondition || reference.mItemCharge)
            {
                const auto item = baseId ? OblivionProfileServices::itemDefinition(mStore, ESM::RefId(*baseId))
                                         : std::nullopt;
                if (!item || (reference.mItemCondition && item->mMaxCondition < 0)
                    || (reference.mItemCharge && item->mMaxCharge < 0.f))
                    throw std::invalid_argument("TES4 loose item extras disagree with the winning item category");
            }
            const auto& definitions = incoming && reference.mBase.isDynamic() ? *incoming : mStore;
            savedNativeLightUsageTime(definitions, reference);
            savedDoorMotion(definitions, reference);
            if (const auto it = reference.mCustomState.find(mapMarkerRevealKey); it != reference.mCustomState.end())
            {
                const auto* marker = mStore.search<ESM4::Reference>(reference.mKey);
                const auto* flags = std::get_if<std::int64_t>(&it->second);
                if (!marker || !marker->mIsMapMarker || !flags || (*flags != 1 && *flags != 3))
                    throw std::invalid_argument("TES4 revealed map marker has invalid reference or flags");
            }
            if (reference.mKey.isDynamic())
                continue; // Dynamic references are reconstructed from shared save records.
            const auto* npc = mStore.get<ESM4::ActorCharacter>().search(reference.mKey);
            const auto* creature = mStore.get<ESM4::ActorCreature>().search(reference.mKey);
            const auto* object = mStore.get<ESM4::Reference>().search(reference.mKey);
            const auto* base = npc ? &npc->mBaseKey : creature ? &creature->mBaseKey
                : object ? &object->mBaseKey : nullptr;
            if (!base)
                throw std::runtime_error("TES4 runtime-state reference is not present: " + reference.mKey.serialize());
            if (*base != reference.mBase && !levelledActor)
                throw std::runtime_error("TES4 runtime-state reference base mismatch: " + reference.mKey.serialize());
            if ((npc && !mStore.get<ESM4::Npc>().search(*base))
                || (creature && !mStore.get<ESM4::Creature>().search(*base)))
                throw std::runtime_error("TES4 runtime-state actor base is not present: " + base->serialize());
            if (reference.mActorDrawState && !npc && !creature && !levelledActor)
                throw std::runtime_error("TES4 runtime-state actor draw state requires an actor reference");
            if (reference.mDropRelations.mItems && !npc && !creature && !levelledActor)
                throw std::invalid_argument("Native dropped-list owner requires ACHR/ACRE");
            if (reference.mDropRelations.mDropper && !object)
                throw std::invalid_argument("Native dropper extra requires REFR");
            if ((npc || creature || levelledActor) && reference.mOwnershipRank)
                throw std::invalid_argument("Native actor reference cannot own a REFR rank extra");
        }
        // Exercise the same detached preparations used by restore. Admission
        // retains these plans; validation-only callers discard them. Neither
        // path publishes services, graphs, registry entries or queued events.
        MWMechanics::OblivionCombatService combat;
        combat.restore(state, mStore);
        combat.validateRestoredPlayerBinding();
        const auto validatePlayerFloat = [&](std::string_view name) {
            if (const auto value = state.mPlayer.mActorValues.find(name); value != state.mPlayer.mActorValues.end())
                validateFloat(value->second, name);
        };
        validatePlayerFloat("breath_time.current");
        if (const auto level = state.mPlayer.mActorValues.find("level"); level != state.mPlayer.mActorValues.end())
            if (std::trunc(level->second) < std::numeric_limits<int>::min()
                || std::trunc(level->second) > std::numeric_limits<int>::max())
                throw std::runtime_error("TES4 runtime-state level exceeds the integer conversion domain");
        if (!combat.findActorValues(ESM::FormKey::dynamic("player", 1)))
        {
            for (const auto name : {"health", "magicka", "fatigue"})
            {
                const std::string prefix(name);
                validatePlayerFloat(prefix + ".base");
                validatePlayerFloat(prefix + ".current");
                validatePlayerFloat(prefix + (state.mPlayer.mActorValues.contains(prefix + ".modifier")
                    ? ".modifier" : ".modified"));
            }
            for (const auto name : {"strength", "intelligence", "willpower", "agility", "speed", "endurance",
                     "personality", "luck", "armorer", "athletics", "blade", "block", "blunt", "handtohand",
                     "heavyarmor", "alchemy", "alteration", "conjuration", "destruction", "illusion", "mysticism",
                     "restoration", "acrobatics", "lightarmor", "marksman", "mercantile", "security", "sneak",
                     "speechcraft"})
                for (const auto suffix : {".base", ".modifier"})
                    validatePlayerFloat(std::string(name) + suffix);
        }
        for (const auto& [key, value] : state.mGlobals)
        {
            const auto id = resolver.toFormId(key);
            if (!id || !mStore.get<ESM4::GlobalVariable>().search(ESM::RefId(*id)))
                throw std::runtime_error("TES4 runtime-state global is not present: " + key.serialize());
            if (std::holds_alternative<std::string>(value))
                throw std::runtime_error("TES4 runtime-state numeric global has a string value");
        }
        if (prepared && mOblivionCombat)
            prepared->mCombat.emplace(std::move(combat));
        if (mOblivionScriptManager)
        {
            auto scripts = mOblivionScriptManager->prepareRestore(state);
            if (prepared)
                prepared->mScripts.emplace(std::move(scripts));
        }
        if (mOblivionAi)
        {
            auto ai = mOblivionAi->prepareRestore(state, prepared != nullptr);
            if (prepared)
                prepared->mAi.emplace(std::move(ai));
        }
    }

    std::function<bool()> World::prepareProjectiles(const std::vector<ESM::ProjectileState>& projectiles,
        const std::vector<ESM::MagicBoltState>& bolts, const ESMStore& incoming)
    {
        if (projectiles.empty() && bolts.empty())
            return {};
        if (mGameProfile != ESM::GameProfile::Oblivion || !mProjectileManager)
            throw std::runtime_error("Native projectile preparation requires an initialized Oblivion World");
        return mProjectileManager->prepareRead(projectiles, bolts, mStore, incoming);
    }

    std::function<bool()> World::prepareWeather(const ESM::WeatherState& state)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !mWeatherManager)
            throw std::runtime_error("Native weather preparation requires an initialized Oblivion World");
        return mWeatherManager->prepareRead(state);
    }

    void World::readRecord(ESM::ESMReader& reader, uint32_t type)
    {
        if (mSharedDefinitionsPrepared && ESMStore::isSavedDynamicRecord(type))
        {
            reader.skipRecord();
            return;
        }
        switch (type)
        {
            case ESM::REC_ACTC:
                reader.skipRecord();
                return;
            case ESM::REC_ENAB:
                reader.getHNT(mTeleportEnabled, "TELE");
                reader.getHNT(mLevitationEnabled, "LEVT");
                return;
            case ESM::REC_RAND:
            {
                auto data = reader.getHNOString("RAND");
                Misc::Rng::deserialize(data, mPrng);
            }
            break;
            case ESM::REC_T4ST:
            {
                if (mGameProfile != ESM::GameProfile::Oblivion)
                    throw std::runtime_error("TES4 runtime state encountered while the Morrowind profile is active");
                auto state = std::make_unique<ESM4::RuntimeState>();
                state->load(reader);
                // Shared records are still being restored here. Admission already
                // checked immutable bindings; direct readers retain schema/content validation.
                validateOblivionSnapshotContent(*state, mOblivionContentIdentities);
                discardReplacedOblivionReferences(*state);
                restoreLegacyOblivionLevelledEquipment(mStore, ESM::FormKeyResolver(mContentFiles), *state);
                mPendingOblivionServices.reset();
                mSharedDefinitionsPrepared = false;
                mPendingOblivionRuntimeState = std::move(state);
            }
            break;
            case ESM::REC_PLAY:
                if (reader.getFormatVersion() <= ESM::MaxPlayerBeforeCellDataFormatVersion && !mIdsRebuilt)
                {
                    mStore.rebuildIdsIndex();
                    mIdsRebuilt = true;
                }

                mStore.checkPlayer();
                mPlayer->readRecord(reader, type);
                break;
            case ESM::REC_CSTA:
                // We need to rebuild the ESMStore index in order to be able to lookup dynamic records while loading the
                // WorldModel and, afterwards, the player.
                if (!mIdsRebuilt)
                {
                    mStore.rebuildIdsIndex();
                    mIdsRebuilt = true;
                }
                mWorldModel.readRecord(reader, type);
                break;
            default:
                if (!mStore.readRecord(reader, type) && !mGlobalVariables.readRecord(reader, type)
                    && !mWeatherManager->readRecord(reader, type) && !mProjectileManager->readRecord(reader, type))
                {
                    throw std::runtime_error("unknown record in saved game");
                }
                break;
        }
    }

    void World::ensureNeededRecords()
    {
        for (const auto& [name, value] : generateDefaultGlobals())
        {
            if (mStore.get<ESM::Global>().search(ESM::RefId::stringRefId(name.getValue())) == nullptr)
            {
                ESM::Global record;
                record.mId = ESM::RefId::stringRefId(name.getValue());
                record.mValue = value;
                record.mRecordFlags = 0;
                mStore.insertStatic(record);
            }
        }
    }

    void World::installOblivionProfileServices()
    {
        OblivionProfileServices::install(mStore);
    }

    World::~World()
    {
        // Invalidate borrowed World transactions before backend/payload teardown.
        mOblivionRestoreIdentity.reset();
        if (mRetainedSimulation && mRetainedSimulation->mBackend)
            destroyRetainedBackends();
        else
            cancelPreparedBackend();
        mBackendConfiguration.reset();
        if (mRetainedSimulation)
        {
            mRetainedSimulation->ownerDestroyed();
            mRetainedSimulation = nullptr;
        }
        // Must be cleared before mRendering is destroyed
        if (mProjectileManager)
            mProjectileManager->clear();

        if (Settings::navigator().mWaitForAllJobsOnExit && mNavigator != nullptr)
        {
            Log(Debug::Verbose) << "Waiting for all navmesh jobs to be done...";
            mNavigator->wait(DetourNavigator::WaitConditionType::allJobsDone, nullptr);
        }
    }

    void World::setRandomSeed(uint32_t seed)
    {
        mRandomSeed = seed;
    }

    void World::useDeathCamera()
    {
        mRendering->getCamera()->setMode(MWRender::Camera::Mode::ThirdPerson);
    }

    MWWorld::Player& World::getPlayer()
    {
        return *mPlayer;
    }

    const std::vector<int>& World::getESMVersions() const
    {
        return mESMVersions;
    }

    LocalScripts& World::getLocalScripts()
    {
        return mLocalScripts;
    }

    void World::setGlobalInt(GlobalVariableName name, int value)
    {
        const GlobalVariableName canonical = mGameProfile == ESM::GameProfile::Oblivion
            ? canonicalOblivionGlobal(name)
            : name;
        mTimeManager->updateGlobalInt(canonical, value);
        mGlobalVariables[canonical].setInteger(value);
        if (mGameProfile == ESM::GameProfile::Oblivion)
            synchronizeOblivionCalendarGlobals(mGlobalVariables);
    }

    void World::setGlobalFloat(GlobalVariableName name, float value)
    {
        const GlobalVariableName canonical = mGameProfile == ESM::GameProfile::Oblivion
            ? canonicalOblivionGlobal(name)
            : name;
        mTimeManager->updateGlobalFloat(canonical, value);
        mGlobalVariables[canonical].setFloat(value);
        if (mGameProfile == ESM::GameProfile::Oblivion)
            synchronizeOblivionCalendarGlobals(mGlobalVariables);
    }

    int World::getGlobalInt(GlobalVariableName name) const
    {
        const GlobalVariableName canonical = mGameProfile == ESM::GameProfile::Oblivion
            ? canonicalOblivionGlobal(name)
            : name;
        return mGlobalVariables[canonical].getInteger();
    }

    float World::getGlobalFloat(GlobalVariableName name) const
    {
        const GlobalVariableName canonical = mGameProfile == ESM::GameProfile::Oblivion
            ? canonicalOblivionGlobal(name)
            : name;
        return mGlobalVariables[canonical].getFloat();
    }

    char World::getGlobalVariableType(GlobalVariableName name) const
    {
        return mGlobalVariables.getType(name);
    }

    std::string_view World::getCellName(const MWWorld::CellStore* cell) const
    {
        if (!cell)
            cell = mWorldScene->getCurrentCell();
        return getCellName(*cell->getCell());
    }

    std::string_view World::getCellName(const MWWorld::Cell& cell) const
    {
        if (!cell.isExterior() || !cell.getDisplayName().empty())
            return cell.getDisplayName();

        if (!cell.getRegion().empty())
        {
            std::string_view regionName
                = ESM::visit(ESM::VisitOverload{
                                 [&](const ESM::Cell& cellIn) -> std::string_view {
                                     if (const ESM::Region* region = mStore.get<ESM::Region>().search(cell.getRegion()))
                                         return !region->mName.empty() ? region->mName : region->mId.getRefIdString();
                                     return {};
                                 },
                                 [&](const ESM4::Cell& cellIn) -> std::string_view { return {}; },
                             },
                    cell);
            if (!regionName.empty())
                return regionName;
        }

        if (!cell.getWorldSpace().empty() && ESM::isEsm4Ext(cell.getWorldSpace()))
        {
            if (const ESM4::World* worldspace = mStore.get<ESM4::World>().search(cell.getWorldSpace()))
                if (!worldspace->mFullName.empty())
                    return worldspace->mFullName;
        }

        return mStore.get<ESM::GameSetting>().find("sDefaultCellname")->mValue.getString();
    }

    void World::removeRefScript(const MWWorld::CellRef* ref)
    {
        mLocalScripts.remove(ref);
    }

    Ptr World::searchPtr(const ESM::RefId& name, bool activeOnly, bool searchInContainers)
    {
        Ptr ret;
        // the player is always in an active cell.
        if (name == "Player")
        {
            return mPlayer->getPlayer();
        }

        for (CellStore* cellstore : mWorldScene->getActiveCells())
        {
            // TODO: caching still doesn't work efficiently here (only works for the one CellStore that the reference is
            // in)
            Ptr ptr = cellstore->getPtr(name);

            if (!ptr.isEmpty())
                return ptr;
        }

        if (!activeOnly)
        {
            ret = mWorldModel.getPtrByRefId(name);
            if (!ret.isEmpty())
                return ret;
        }

        if (searchInContainers)
        {
            for (CellStore* cellstore : mWorldScene->getActiveCells())
            {
                Ptr ptr = cellstore->searchInContainer(name);
                if (!ptr.isEmpty())
                    return ptr;
            }
        }

        Ptr ptr = mPlayer->getPlayer().getClass().getContainerStore(mPlayer->getPlayer()).search(name);

        return ptr;
    }

    Ptr World::getPtr(const ESM::RefId& name, bool activeOnly)
    {
        Ptr ret = searchPtr(name, activeOnly);
        if (!ret.isEmpty())
            return ret;
        std::string error = "Failed to find an instance of object " + name.toDebugString();
        if (activeOnly)
            error += " in active cells";
        throw std::runtime_error(error);
    }

    struct FindContainerVisitor
    {
        ConstPtr mContainedPtr;
        Ptr mResult;

        FindContainerVisitor(const ConstPtr& containedPtr)
            : mContainedPtr(containedPtr)
        {
        }

        bool operator()(const Ptr& ptr)
        {
            if (mContainedPtr.getContainerStore() == &ptr.getClass().getContainerStore(ptr))
            {
                mResult = ptr;
                return false;
            }

            return true;
        }
    };

    Ptr World::findContainer(const ConstPtr& ptr)
    {
        if (ptr.isInCell())
            return Ptr();

        Ptr player = getPlayerPtr();
        if (ptr.getContainerStore() == &player.getClass().getContainerStore(player))
            return player;

        for (CellStore* cellstore : mWorldScene->getActiveCells())
        {
            FindContainerVisitor visitor(ptr);
            cellstore->forEachType<ESM::Container>(visitor);
            if (visitor.mResult.isEmpty())
                cellstore->forEachType<ESM::Creature>(visitor);
            if (visitor.mResult.isEmpty())
                cellstore->forEachType<ESM::NPC>(visitor);

            if (!visitor.mResult.isEmpty())
                return visitor.mResult;
        }

        return Ptr();
    }

    void World::addContainerScripts(const Ptr& reference, CellStore* cell)
    {
        if (reference.getType() == ESM::Container::sRecordId || reference.getType() == ESM::NPC::sRecordId
            || reference.getType() == ESM::Creature::sRecordId)
        {
            MWWorld::ContainerStore& container = reference.getClass().getContainerStore(reference);
            for (MWWorld::ContainerStoreIterator it = container.begin(); it != container.end(); ++it)
            {
                const auto& script = it->getClass().getScript(*it);
                if (!script.empty())
                {
                    MWWorld::Ptr item = *it;
                    item.mCell = cell;
                    mLocalScripts.add(script, item);
                }
            }
        }
    }

    void World::enable(const Ptr& reference)
    {
        if (!reference.isInCell())
            return;

        if (!reference.getRefData().isEnabled())
        {
            reference.getRefData().enable();

            // A script may have removed an NPC's outfit and supplied a replacement
            // before disabling them. Restored inventories skip initial apparel
            // selection, so dress an unequipped NPC before inserting the model.
            if (mOblivionCombat && reference.getType() == ESM::REC_NPC_4)
            {
                const auto* life = mOblivionCombat->findActorLife(reference.getCellRef().getFormKey());
                if (life && life->mPhase == ESM4::ActorLifePhase::Alive)
                {
                    auto& inventory = reference.getClass().getInventoryStore(reference);
                    int slot = 0;
                    while (slot < InventoryStore::Slot_CarriedRight && inventory.getSlot(slot) == inventory.end())
                        ++slot;
                    if (slot == InventoryStore::Slot_CarriedRight)
                        OblivionProfileServices::equipNativeApparel(inventory, mStore);
                }
            }

            if (mWorldScene && mWorldScene->getActiveCells().find(reference.getCell()) != mWorldScene->getActiveCells().end()
                && reference.getCellRef().getCount())
            {
                if (mOblivionAi && reference.getClass().isActor())
                    mOblivionAi->onExternalPlacement(reference);
                mWorldScene->addObjectToScene(reference);
            }

            if (mRendering && mWorldScene && reference.getCellRef().getRefNum().hasContentFile())
            {
                int type = mStore.find(reference.getCellRef().getRefId());
                if (mRendering->pagingEnableObject(type, reference, true))
                    mWorldScene->reloadTerrain();
            }
        }
        propagateOblivionEnableChange(reference.getCellRef().getFormKey(), true);
    }

    void World::removeContainerScripts(const Ptr& reference)
    {
        if (reference.getType() == ESM::Container::sRecordId || reference.getType() == ESM::NPC::sRecordId
            || reference.getType() == ESM::Creature::sRecordId)
        {
            MWWorld::ContainerStore& container = reference.getClass().getContainerStore(reference);
            for (MWWorld::ContainerStoreIterator it = container.begin(); it != container.end(); ++it)
            {
                const ESM::RefId& script = it->getClass().getScript(*it);
                if (!script.empty())
                {
                    MWWorld::Ptr item = *it;
                    mLocalScripts.remove(item);
                }
            }
        }
    }

    void World::disable(const Ptr& reference)
    {
        if (!reference.getRefData().isEnabled() || !reference.isInCell())
            return;
        if (reference == getPlayerPtr())
            throw std::runtime_error("can not disable player object");
        reference.getRefData().disable();
        if (mOblivionCombat && reference.getClass().isActor())
        {
            const auto key = ESM4::runtimeReferenceKey(reference.getCellRef().getFormKey());
            mOblivionCombat->stopCombat(key);
            mOblivionCombat->cancelActorActions(key);
        }
        if (mRendering && mWorldScene && reference.getCellRef().getRefNum().hasContentFile())
        {
            int type = mStore.find(reference.getCellRef().getRefId());
            if (mRendering->pagingEnableObject(type, reference, false))
                mWorldScene->reloadTerrain();
        }
        if (mWorldScene && mWorldScene->getActiveCells().find(reference.getCell()) != mWorldScene->getActiveCells().end()
            && reference.getCellRef().getCount())
        {
            mWorldScene->removeObjectFromScene(reference);
            mWorldScene->addPostponedPhysicsObjects();
        }
        propagateOblivionEnableChange(reference.getCellRef().getFormKey(), false);
    }

    void World::advanceTime(double hours, bool incremental)
    {
        if (!incremental)
        {
            // When we fast-forward time, we should recharge magic items
            // in all loaded cells, using game world time
            float duration = static_cast<float>(hours * 3600);
            const float timeScaleFactor = mTimeManager->getGameTimeScale();
            if (timeScaleFactor != 0.0f)
                duration /= timeScaleFactor;

            rechargeItems(duration, false);
            if (mGameProfile == ESM::GameProfile::Oblivion)
            {
                advanceOblivionBoundEquipment(duration);
                updateOblivionAccessionSummons(duration);
            }
        }

        mWeatherManager->advanceTime(hours, incremental);
        mTimeManager->advanceTime(hours, mGlobalVariables);
        if (mGameProfile == ESM::GameProfile::Oblivion)
            synchronizeOblivionCalendarGlobals(mGlobalVariables);

        if (!incremental)
        {
            mRendering->notifyWorldSpaceChanged();
            mProjectileManager->clear();
            mDiscardMovements = true;
        }
    }

    TimeStamp World::getTimeStamp() const
    {
        return mTimeManager->getTimeStamp();
    }

    bool World::toggleSky()
    {
        mSky = !mSky;
        mRendering->setSkyEnabled(mSky);
        return mSky;
    }

    int World::getMasserPhase() const
    {
        return mRendering->skyGetMasserPhase();
    }

    int World::getSecundaPhase() const
    {
        return mRendering->skyGetSecundaPhase();
    }

    std::vector<MWWorld::Moon> World::getCurrentMoons() const
    {
        return mWeatherManager->getCurrentMoons(getTimeStamp());
    }

    void World::setMoonColour(bool red)
    {
        mRendering->skySetMoonColour(red);
    }

    void World::changeToInteriorCell(
        const std::string_view cellName, const ESM::Position& position, bool adjustPlayerPos, bool changeEvent)
    {
        mPhysics->clearQueuedMovement();
        mDiscardMovements = true;

        if (changeEvent && mCurrentWorldSpace != cellName)
        {
            // changed worldspace
            mProjectileManager->clear();
            mRendering->notifyWorldSpaceChanged();

            mCurrentWorldSpace = cellName;
        }

        removeContainerScripts(getPlayerPtr());
        mWorldScene->changeToInteriorCell(cellName, position, adjustPlayerPos, changeEvent);
        addContainerScripts(getPlayerPtr(), getPlayerPtr().getCell());
    }

    namespace
    {
        osg::Vec3f doorArrivalBounds(MWWorld::World& world, MWPhysics::PhysicsSystem& physics,
            const MWWorld::Ptr& actor)
        {
            const auto resident = physics.getHalfExtents(actor);
            if (resident.length2() > 0) return resident;
            // Native multipart NPC movement uses these profile bounds, not
            // the skeleton's animation envelope. Match Actor::updateScale.
            auto bounds = world.getPathfindingAgentBounds(actor).mHalfExtents;
            bounds.x() = bounds.y() = std::max(bounds.x(), bounds.y());
            const float scale = actor.getCellRef().getScale();
            osg::Vec3f scaled(scale, scale, scale);
            actor.getClass().adjustScale(actor, scaled, false);
            return osg::componentMultiply(bounds, scaled);
        }

        float doorArrivalBound(const osg::Vec3f& bounds)
        {
            return 4.f * std::max({bounds.x(), bounds.y(), bounds.z()}) + 128.f;
        }
    }

    float World::getDoorArrivalSearchRadius(const Ptr& actor)
    {
        return doorArrivalBound(doorArrivalBounds(*this, *mPhysics, actor));
    }

    std::optional<osg::Vec3f> World::findClearDoorArrival(const Ptr& actor, osg::Vec3f authored, ESM::FormId destinationDoor)
    {
        const auto bounds = doorArrivalBounds(*this, *mPhysics, actor);
        auto& physics = *mPhysics;
        const int staticMask = MWPhysics::CollisionType_World | MWPhysics::CollisionType_Door
            | MWPhysics::CollisionType_HeightMap;
        if (!destinationDoor.isZeroOrUnset())
        {
            // Some XTEL markers intersect the return door. Sweep back from the room side to find
            // its actual face before movement can push the player behind the doorway.
            const float radius = std::max(bounds.x(), bounds.y());
            const float yaw = actor.getRefData().getPosition().rot[2];
            const osg::Vec3f forward(std::sin(yaw), std::cos(yaw), 0.f);
            const osg::Vec3f center = authored + osg::Vec3f(0, 0, bounds.z());
            const auto face = physics.castSphere(center + forward * (3.f * radius), center, radius, staticMask);
            if (!face.mHitObject.isEmpty() && face.mHitObject.getCellRef().getRefNum() == destinationDoor
                && face.mHitNormal * forward > 0.5f
                && std::abs((center - face.mHitPos) * face.mHitNormal) < radius)
            {
                osg::Vec3f candidate = face.mHitPos + face.mHitNormal * (radius + 1.f);
                candidate.z() = authored.z();
                const auto floor = physics.castRay(candidate + osg::Vec3f(0, 0, 16),
                    candidate - osg::Vec3f(0, 0, 32), staticMask);
                if (floor.mHit && MWPhysics::isWalkableSlope(floor.mHitNormal))
                {
                    candidate.z() = floor.mHitPos.z() + 1.f;
                    if (physics.isActorPlacementClear(actor, candidate, candidate, bounds))
                        authored = candidate;
                }
            }
        }
        // A cell transition can register actors before Bullet publishes their
        // new transforms. Include resident positions when a party arrives together.
        std::vector<Ptr> residents;
        if (auto* mechanics = MWBase::Environment::get().getMechanicsManagerOrNull())
            mechanics->getActorsInRange(authored, doorArrivalBound(bounds), residents);
        const auto overlapsResident = [&](const osg::Vec3f& feet) {
            for (const Ptr& other : residents)
            {
                if (other == actor || !other.getRefData().isEnabled() || other.getClass().getCreatureStats(other).isDead())
                    continue;
                const auto offset = other.getRefData().getPosition().asVec3() - feet;
                const auto otherBounds = doorArrivalBounds(*this, physics, other);
                const float separation = std::max(bounds.x(), bounds.y()) + std::max(otherBounds.x(), otherBounds.y());
                if (offset.z() < 2.f * bounds.z() && offset.z() > -2.f * otherBounds.z()
                    && offset.x() * offset.x() + offset.y() * offset.y() < separation * separation)
                    return true;
            }
            return false;
        };
        if (!overlapsResident(authored) && physics.isActorPlacementClear(actor, authored, authored, bounds, true))
            return authored;
        const float radius = 2.f * std::max({bounds.x(), bounds.y(), bounds.z()}) + 2.f;
        constexpr float diagonal = .70710678f;
        const std::array<osg::Vec3f, 8> directions{{
            {-1, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, -1, 0},
            {-diagonal, diagonal, 0}, {diagonal, diagonal, 0},
            {-diagonal, -diagonal, 0}, {diagonal, -diagonal, 0}}};
        const float bound = doorArrivalBound(bounds);
        for (float ring : {1.f, 1.5f, 2.f})
            for (const auto& direction : directions)
            {
                auto candidate = authored + direction * (radius * ring);
                const auto ground = physics.castRay(candidate + osg::Vec3f(0, 0, 64),
                    candidate - osg::Vec3f(0, 0, 128), staticMask);
                if (!ground.mHit || !MWPhysics::isWalkableSlope(ground.mHitNormal)) continue;
                // The normal movement solver owns final floor settling.
                candidate.z() = ground.mHitPos.z() + 20.f;
                if ((candidate - authored).length2() > bound * bound) continue;
                if (!overlapsResident(candidate) && physics.isActorPlacementClear(actor, authored, candidate, bounds))
                    return candidate;
            }
        return std::nullopt;
    }

    void World::changeToCell(
        const ESM::RefId& cellId, const ESM::Position& position, bool adjustPlayerPos, bool changeEvent)
    {
        const MWWorld::Cell* destinationCell = getWorldModel().getCell(cellId).getCell();
        bool exteriorCell = destinationCell->isExterior();

        mPhysics->clearQueuedMovement();
        mDiscardMovements = true;

        if (changeEvent && mCurrentWorldSpace != destinationCell->getNameId())
        {
            // changed worldspace
            mProjectileManager->clear();
            mRendering->notifyWorldSpaceChanged();
            mCurrentWorldSpace = destinationCell->getNameId();
        }
        removeContainerScripts(getPlayerPtr());
        if (exteriorCell)
            mWorldScene->changeToExteriorCell(cellId, position, adjustPlayerPos, changeEvent);
        else
            mWorldScene->changeToInteriorCell(destinationCell->getNameId(), position, adjustPlayerPos, changeEvent);
        addContainerScripts(getPlayerPtr(), getPlayerPtr().getCell());
    }

    float World::getMaxActivationDistance() const
    {
        if (mActivationDistanceOverride >= 0)
            return static_cast<float>(mActivationDistanceOverride);

        static const int iMaxActivateDist
            = mStore.get<ESM::GameSetting>().find("iMaxActivateDist")->mValue.getInteger();
        return static_cast<float>(iMaxActivateDist);
    }

    MWWorld::Ptr World::getFocusObject()
    {
        if (MWBase::Environment::get().getStateManager()->getState() == MWBase::StateManager::State_NoGame)
            return {};

        float maxDistance;
        const bool inGui = MWBase::Environment::get().getWindowManager()->isGuiMode();
        if (inGui)
        {
            if (MWBase::Environment::get().getWindowManager()->isConsoleMode())
                return getFocusObject(getMaxActivationDistance() * 50, false);
            static const int iMaxInfoDist = mStore.get<ESM::GameSetting>().find("iMaxInfoDist")->mValue.getInteger();
            maxDistance = static_cast<float>(iMaxInfoDist);
        }
        else
            maxDistance = getMaxActivationDistance();

        const MWWorld::Ptr player = mPlayer->getPlayer();
        const float telekinesisMagnitude = player.getClass()
                                               .getCreatureStats(player)
                                               .getMagicEffects()
                                               .getOrDefault(ESM::MagicEffect::Telekinesis)
                                               .getMagnitude();
        MWWorld::Ptr focusObject = getFocusObject(maxDistance + feetToGameUnits(telekinesisMagnitude), true);

        if (!focusObject.isEmpty() && mDistanceToFocusObject > maxDistance
            && !focusObject.getClass().allowTelekinesis(focusObject) && !inGui)
            return {};
        return focusObject;
    }

    float World::getDistanceToFocusObject()
    {
        return mDistanceToFocusObject;
    }

    osg::Matrixf World::getActorHeadTransform(const MWWorld::ConstPtr& actor) const
    {
        const MWRender::Animation* anim = mRendering->getAnimation(actor);
        if (anim)
        {
            const osg::Node* node = anim->getNode("Head");
            if (!node)
                node = anim->getNode("Bip01 Head");
            if (node)
            {
                osg::NodePathList nodepaths = node->getParentalNodePaths();
                if (!nodepaths.empty())
                    return osg::computeLocalToWorld(nodepaths[0]);
            }
        }
        return osg::Matrixf::translate(actor.getRefData().getPosition().asVec3());
    }

    void World::deleteObject(const Ptr& ptr)
    {
        if (!ptr.mRef->isDeleted() && ptr.getContainerStore() == nullptr)
        {
            if (ptr == getPlayerPtr())
                throw std::runtime_error("can not delete player object");

            ptr.getCellRef().setCount(0);

            if (ptr.isInCell()
                && mWorldScene->getActiveCells().find(ptr.getCell()) != mWorldScene->getActiveCells().end()
                && ptr.getRefData().isEnabled())
            {
                mWorldScene->removeObjectFromScene(ptr);
                mLocalScripts.remove(ptr);
                removeContainerScripts(ptr);
            }
        }
    }

    void World::undeleteObject(const Ptr& ptr)
    {
        if (!ptr.getCellRef().hasContentFile())
            return;
        if (ptr.mRef->isDeleted())
        {
            ptr.getCellRef().setCount(1);
            if (mWorldScene->getActiveCells().find(ptr.getCell()) != mWorldScene->getActiveCells().end()
                && ptr.getRefData().isEnabled())
            {
                mWorldScene->addObjectToScene(ptr);
                const auto& script = ptr.getClass().getScript(ptr);
                if (!script.empty())
                    mLocalScripts.add(script, ptr);
                addContainerScripts(ptr, ptr.getCell());
            }
        }
    }

    MWWorld::Ptr World::moveObject(
        const Ptr& ptr, CellStore* newCell, const osg::Vec3f& position, bool movePhysics, bool keepActive)
    {
        ESM::Position pos = ptr.getRefData().getPosition();
        std::memcpy(pos.pos, &position, sizeof(osg::Vec3f));
        ptr.getRefData().setPosition(pos);

        CellStore* currCell = ptr.isInCell()
            ? ptr.getCell()
            : nullptr; // currCell == nullptr should only happen for player, during initial startup
        bool isPlayer = ptr == mPlayer->getPlayer();
        bool haveToMove = isPlayer || (currCell && mWorldScene->isCellActive(*currCell));
        MWWorld::Ptr newPtr = ptr;

        if (!isPlayer && !currCell)
            throw std::runtime_error("Can not move actor " + ptr.getCellRef().getRefId().toDebugString()
                + " to another cell: current cell is nullptr");

        if (!newCell)
            throw std::runtime_error("Can not move actor " + ptr.getCellRef().getRefId().toDebugString()
                + " to another cell: new cell is nullptr");

        if (currCell != newCell)
        {
            removeContainerScripts(ptr);

            if (isPlayer)
            {
                if (!newCell->isExterior())
                {
                    changeToInteriorCell(newCell->getCell()->getNameId(), pos, false);
                    removeContainerScripts(getPlayerPtr());
                }
                else
                {
                    if (mWorldScene->isCellActive(*newCell))
                        mWorldScene->changePlayerCell(*newCell, pos, false);
                    else
                        mWorldScene->changeToExteriorCell(newCell->getCell()->getId(), pos, false);
                }
                addContainerScripts(getPlayerPtr(), newCell);
                newPtr = getPlayerPtr();
            }
            else
            {
                bool currCellActive = mWorldScene->isCellActive(*currCell);
                bool newCellActive = mWorldScene->isCellActive(*newCell);
                if (!currCellActive && newCellActive)
                {
                    newPtr = currCell->moveTo(ptr, newCell);
                    if (newPtr.getRefData().isEnabled())
                        mWorldScene->addObjectToScene(newPtr);

                    const auto& script = newPtr.getClass().getScript(newPtr);
                    if (!script.empty())
                    {
                        mLocalScripts.add(script, newPtr);
                    }
                    addContainerScripts(newPtr, newCell);
                }
                else if (!newCellActive && currCellActive)
                {
                    mWorldScene->removeObjectFromScene(ptr, keepActive);
                    mLocalScripts.remove(ptr);
                    removeContainerScripts(ptr);
                    haveToMove = false;

                    newPtr = currCell->moveTo(ptr, newCell);
                    newPtr.getRefData().setBaseNode(nullptr);
                }
                else if (!currCellActive && !newCellActive)
                    newPtr = currCell->moveTo(ptr, newCell);
                else // both cells active
                {
                    newPtr = currCell->moveTo(ptr, newCell);

                    mRendering->updatePtr(ptr, newPtr);
                    MWBase::Environment::get().getSoundManager()->updatePtr(ptr, newPtr);
                    mPhysics->updatePtr(ptr, newPtr);

                    MWBase::MechanicsManager* mechMgr = MWBase::Environment::get().getMechanicsManager();
                    mechMgr->updateCell(ptr, newPtr);

                    const auto& script = ptr.getClass().getScript(ptr);
                    if (!script.empty())
                    {
                        mLocalScripts.remove(ptr);
                        removeContainerScripts(ptr);
                        mLocalScripts.add(script, newPtr);
                        addContainerScripts(newPtr, newCell);
                    }
                }
            }

            MWBase::Environment::get().getWindowManager()->updateConsoleObjectPtr(ptr, newPtr);
            MWBase::Environment::get().getScriptManager()->getGlobalScripts().updatePtrs(ptr, newPtr);
        }
        if (haveToMove && newPtr.getRefData().getBaseNode())
        {
            mRendering->moveObject(newPtr, position);
            if (movePhysics)
            {
                mPhysics->updatePosition(newPtr);
                if (const MWPhysics::Object* object = mPhysics->getObject(newPtr))
                    updateNavigatorObject(*object);
            }
        }

        if (isPlayer)
            mWorldScene->playerMoved(position);
        else
        {
            mRendering->pagingBlacklistObject(mStore.find(ptr.getCellRef().getRefId()), ptr);
            mWorldScene->removeFromPagedRefs(newPtr);
        }

        return newPtr;
    }

    MWWorld::Ptr World::moveObject(const Ptr& ptr, const osg::Vec3f& position, bool movePhysics, bool moveToActive)
    {
        CellStore* cell = ptr.getCell();
        ESM::RefId worldspaceId
            = cell->isExterior() ? cell->getCell()->getWorldSpace() : ESM::Cell::sDefaultWorldspaceId;
        const ESM::ExteriorCellLocation index
            = ESM::positionToExteriorCellLocation(position.x(), position.y(), worldspaceId);

        CellStore* newCell = cell->isExterior() ? &mWorldModel.getExterior(index) : nullptr;
        bool isCellActive = getPlayerPtr().isInCell() && getPlayerPtr().getCell()->isExterior()
            && (newCell && mWorldScene->isCellActive(*newCell));

        if (cell->isExterior() || (moveToActive && isCellActive && ptr.getClass().isActor()))
            cell = newCell;

        return moveObject(ptr, cell, position, movePhysics);
    }

    MWWorld::Ptr World::moveObjectBy(const Ptr& ptr, const osg::Vec3f& vec, bool moveToActive)
    {
        auto* actor = mPhysics->getActor(ptr);
        osg::Vec3f newpos = ptr.getRefData().getPosition().asVec3() + vec;
        if (actor)
            actor->adjustPosition(vec);
        if (ptr.getClass().isActor())
            return moveObject(ptr, newpos, false, moveToActive && ptr != getPlayerPtr());
        return moveObject(ptr, newpos);
    }

    void World::scaleObject(const Ptr& ptr, float scale, bool force)
    {
        if (!force && scale == ptr.getCellRef().getScale())
            return;
        if (mPhysics->getActor(ptr))
            mNavigator->removeAgent(getPathfindingAgentBounds(ptr));

        ptr.getCellRef().setScale(scale);
        mRendering->pagingBlacklistObject(mStore.find(ptr.getCellRef().getRefId()), ptr);
        mWorldScene->removeFromPagedRefs(ptr);

        if (ptr.getRefData().getBaseNode() != nullptr)
            mWorldScene->updateObjectScale(ptr);

        if (mPhysics->getActor(ptr))
        {
            const DetourNavigator::AgentBounds agentBounds = getPathfindingAgentBounds(ptr);
            if (!mNavigator->addAgent(agentBounds))
                Log(Debug::Warning) << "Scaled agent bounds are not supported by navigator: " << agentBounds;
        }
        else if (const auto object = mPhysics->getObject(ptr))
            updateNavigatorObject(*object);
    }

    void World::rotateObject(const Ptr& ptr, const osg::Vec3f& rot, MWBase::RotationFlags flags)
    {
        ESM::Position pos = ptr.getRefData().getPosition();
        float* objRot = pos.rot;
        if (flags & MWBase::RotationFlag_adjust)
        {
            objRot[0] += rot.x();
            objRot[1] += rot.y();
            objRot[2] += rot.z();
        }
        else
        {
            objRot[0] = rot.x();
            objRot[1] = rot.y();
            objRot[2] = rot.z();
        }

        if (ptr.getClass().isActor())
        {
            /* HACK? Actors shouldn't really be rotating around X (or Y), but
             * currently it's done so for rotating the camera, which needs
             * clamping.
             */
            objRot[0] = std::clamp(objRot[0], -osg::PI_2f, osg::PI_2f);
            objRot[1] = static_cast<float>(Misc::normalizeAngle(objRot[1]));
            objRot[2] = static_cast<float>(Misc::normalizeAngle(objRot[2]));
        }

        ptr.getRefData().setPosition(pos);

        mRendering->pagingBlacklistObject(mStore.find(ptr.getCellRef().getRefId()), ptr);
        mWorldScene->removeFromPagedRefs(ptr);

        if (ptr.getRefData().getBaseNode() != nullptr)
        {
            const auto order
                = flags & MWBase::RotationFlag_inverseOrder ? RotationOrder::inverse : RotationOrder::direct;
            mWorldScene->updateObjectRotation(ptr, order);

            if (const auto object = mPhysics->getObject(ptr))
                updateNavigatorObject(*object);
        }
    }

    void World::adjustPosition(const Ptr& ptr, bool force)
    {
        if (ptr.isEmpty())
        {
            Log(Debug::Warning) << "Unable to adjust position for empty object";
            return;
        }

        osg::Vec3f pos(ptr.getRefData().getPosition().asVec3());

        if (!ptr.getRefData().getBaseNode())
        {
            // will be adjusted when Ptr's cell becomes active
            return;
        }

        if (!ptr.isInCell())
        {
            Log(Debug::Warning) << "Unable to adjust position for object '" << ptr.getCellRef().getRefId()
                                << "' - it has no cell";
            return;
        }

        const float terrainHeight = ptr.getCell()->isExterior()
            ? getTerrainHeightAt(pos, ptr.getCell()->getCell()->getWorldSpace())
            : -std::numeric_limits<float>::max();
        pos.z() = std::max(pos.z(), terrainHeight)
            + 20; // place slightly above terrain. will snap down to ground with code below

        // We still should trace down dead persistent actors - they do not use the "swimdeath" animation.
        bool swims = ptr.getClass().isActor() && isSwimming(ptr)
            && !(ptr.getClass().isPersistent(ptr) && ptr.getClass().getCreatureStats(ptr).isDeathAnimationFinished());
        if (force || !ptr.getClass().isActor() || (!isFlying(ptr) && !swims && isActorCollisionEnabled(ptr)))
        {
            float height = static_cast<float>(ESM::getCellSize(ptr.getCell()->getCell()->getWorldSpace()));
            osg::Vec3f traced = mPhysics->traceDown(ptr, pos, height);
            pos.z() = std::min(pos.z(), traced.z());
        }

        moveObject(ptr, ptr.getCell(), pos);
    }

    void World::fixPosition()
    {
        const MWWorld::Ptr actor = getPlayerPtr();
        const float distance = 128.f;
        ESM::Position esmPos = actor.getRefData().getPosition();
        osg::Quat orientation(esmPos.rot[2], osg::Vec3f(0, 0, -1));
        osg::Vec3f pos(esmPos.asVec3());

        int direction = 0;
        int fallbackDirections[4] = { direction, (direction + 3) % 4, (direction + 2) % 4, (direction + 1) % 4 };

        osg::Vec3f targetPos = pos;
        for (int i = 0; i < 4; ++i)
        {
            direction = fallbackDirections[i];
            if (direction == 0)
                targetPos = pos + (orientation * osg::Vec3f(0, 1, 0)) * distance;
            else if (direction == 1)
                targetPos = pos - (orientation * osg::Vec3f(0, 1, 0)) * distance;
            else if (direction == 2)
                targetPos = pos - (orientation * osg::Vec3f(1, 0, 0)) * distance;
            else if (direction == 3)
                targetPos = pos + (orientation * osg::Vec3f(1, 0, 0)) * distance;

            // destination is free
            if (!mPhysics->castRay(pos, targetPos, MWPhysics::CollisionType_World | MWPhysics::CollisionType_Door).mHit)
                break;
        }
        targetPos.z() += distance / 2.f; // move up a bit to get out from geometry, will snap down later
        float height = static_cast<float>(ESM::getCellSize(actor.getCell()->getCell()->getWorldSpace()));
        osg::Vec3f traced = mPhysics->traceDown(actor, targetPos, height);
        if (traced != pos)
        {
            esmPos.pos[0] = traced.x();
            esmPos.pos[1] = traced.y();
            esmPos.pos[2] = traced.z();
            ESM::RefId cell = actor.getCell()->getCell()->getId();
            MWWorld::ActionTeleport(cell, esmPos, false).execute(actor);
        }
    }

    void World::rotateWorldObject(const Ptr& ptr, const osg::Quat& rotate)
    {
        if (ptr.getRefData().getBaseNode() != nullptr)
        {
            mRendering->pagingBlacklistObject(mStore.find(ptr.getCellRef().getRefId()), ptr);
            mWorldScene->removeFromPagedRefs(ptr);

            mRendering->rotateObject(ptr, rotate);
            mPhysics->updateRotation(ptr, rotate);

            if (const auto object = mPhysics->getObject(ptr))
                updateNavigatorObject(*object);
        }
    }

    MWWorld::Ptr World::placeObject(const MWWorld::ConstPtr& ptr, MWWorld::CellStore* cell, const ESM::Position& pos)
    {
        return copyObjectToCell(ptr, cell, pos, ptr.getCellRef().getCount(), false);
    }

    MWWorld::Ptr World::safePlaceObject(const ConstPtr& ptr, const ConstPtr& referenceObject,
        MWWorld::CellStore* referenceCell, int direction, float distance)
    {
        ESM::Position ipos = referenceObject.getRefData().getPosition();
        osg::Vec3f pos(ipos.asVec3());
        osg::Quat orientation(ipos.rot[2], osg::Vec3f(0, 0, -1));

        int fallbackDirections[4] = { direction, (direction + 3) % 4, (direction + 2) % 4, (direction + 1) % 4 };

        osg::Vec3f spawnPoint = pos;

        for (int i = 0; i < 4; ++i)
        {
            direction = fallbackDirections[i];
            if (direction == 0)
                spawnPoint = pos + (orientation * osg::Vec3f(0, 1, 0)) * distance;
            else if (direction == 1)
                spawnPoint = pos - (orientation * osg::Vec3f(0, 1, 0)) * distance;
            else if (direction == 2)
                spawnPoint = pos - (orientation * osg::Vec3f(1, 0, 0)) * distance;
            else if (direction == 3)
                spawnPoint = pos + (orientation * osg::Vec3f(1, 0, 0)) * distance;

            if (!ptr.getClass().isActor())
                break;

            // check if spawn point is safe, fall back to another direction if not
            spawnPoint.z() += 30; // move up a little to account for slopes, will snap down later

            if (!mPhysics
                     ->castRay(spawnPoint, osg::Vec3f(pos.x(), pos.y(), pos.z() + 20),
                         MWPhysics::CollisionType_World | MWPhysics::CollisionType_Door)
                     .mHit)
            {
                // safe
                break;
            }
        }
        ipos.pos[0] = spawnPoint.x();
        ipos.pos[1] = spawnPoint.y();
        ipos.pos[2] = spawnPoint.z();

        if (referenceObject.getClass().isActor())
        {
            ipos.rot[0] = 0;
            ipos.rot[1] = 0;
        }

        MWWorld::Ptr placed = copyObjectToCell(ptr, referenceCell, ipos, ptr.getCellRef().getCount(), false);
        adjustPosition(placed, true); // snap to ground
        return placed;
    }

    void World::queueMovement(const Ptr& ptr, const osg::Vec3f& velocity)
    {
        mPhysics->queueObjectMovement(ptr, velocity);
        if (ptr == MWMechanics::getPlayer())
            MWBase::Environment::get().getSoundManager()->setListenerVel(velocity);
    }

    void World::updateAnimatedCollisionShape(const Ptr& ptr)
    {
        updateOblivionAnimatedReference(ptr);
        mPhysics->updateAnimatedCollisionShape(ptr);
    }

    void World::doPhysics(float duration, osg::Timer_t frameStart, unsigned int frameNumber, osg::Stats& stats,
        const ESM4::PhysicalFrameResult* nativeFrame, float remaining)
    {
        processDoors(duration);
        mProjectileManager->update(duration);
        if (nativeFrame)
            mPhysics->stepPreparedNativeFrame(*nativeFrame, remaining, mDiscardMovements,
                frameStart, frameNumber, stats);
        else
            mPhysics->stepSimulation(duration, mDiscardMovements, frameStart, frameNumber, stats);
        mProjectileManager->processHits();
        mDiscardMovements = false;
        mPhysics->moveActors();
        synchronizeLooseWeaponPoses(*this,*mPhysics);
        synchronizeOblivionAnimatedReferencePoses();
        processOblivionTrapContacts();
        updateOblivionAccessionSummons(duration);
        updateOblivionMagicProjectiles(duration);
        updateOblivionArrowProjectiles(duration);
        updateOblivionEnvironmentalFire(duration);
    }

    void World::updateNavigator()
    {
        auto navigatorUpdateGuard = mNavigator->makeUpdateGuard();

        mPhysics->forEachAnimatedObject([&](const auto& pair) {
            const auto [object, changed] = pair;
            if (changed)
                updateNavigatorObject(*object, navigatorUpdateGuard.get());
        });

        for (const auto& door : mDoorStates)
            if (const auto object = mPhysics->getObject(door.first))
                updateNavigatorObject(*object, navigatorUpdateGuard.get());

        mNavigator->update(getPlayerPtr().getRefData().getPosition().asVec3(), navigatorUpdateGuard.get());
    }

    void World::updateNavigatorObject(
        const MWPhysics::Object& object, const DetourNavigator::UpdateGuard* navigatorUpdateGuard)
    {
        if (object.getShapeInstance()->mVisualCollisionType != Resource::VisualCollisionType::None)
            return;
        const MWWorld::Ptr ptr = object.getPtr();
        const DetourNavigator::ObjectShapes shapes(object.getShapeInstance(),
            DetourNavigator::ObjectTransform{ ptr.getRefData().getPosition(), ptr.getCellRef().getScale() });
        mNavigator->updateObject(
            DetourNavigator::ObjectId(&object), shapes, object.getTransform(), navigatorUpdateGuard);
    }

    const MWPhysics::RayCastingInterface* World::getRayCasting() const
    {
        return mPhysics.get();
    }

    bool World::rotateDoor(const Ptr door, MWWorld::DoorState state, float duration)
    {
        const ESM::Position& objPos = door.getRefData().getPosition();
        auto oldRot = objPos.asRotationVec3();
        auto newRot = oldRot;

        float minRot = door.getCellRef().getPosition().rot[2];
        float maxRot = minRot + osg::DegreesToRadians(90.f);

        float diff = duration * osg::DegreesToRadians(90.f) * (state == MWWorld::DoorState::Opening ? 1 : -1);
        float targetRot = std::clamp(oldRot.z() + diff, minRot, maxRot);
        newRot.z() = targetRot;
        rotateObject(door, newRot, MWBase::RotationFlag_none);

        bool reached = (targetRot == maxRot && state != MWWorld::DoorState::Idle) || targetRot == minRot;

        /// \todo should use convexSweepTest here
        bool collisionWithActor = false;
        for (auto& [ptr, point, normal] :
            mPhysics->getCollisionsPoints(door, MWPhysics::CollisionType_Door, MWPhysics::CollisionType_Actor))
        {

            if (ptr.getClass().isActor())
            {
                auto localPoint = objPos.asVec3() - point;
                osg::Vec3f direction = osg::Quat(diff, osg::Vec3f(0, 0, 1)) * localPoint - localPoint;
                direction.normalize();
                mPhysics->reportCollision(Misc::Convert::toBullet(point), Misc::Convert::toBullet(normal));
                if (direction * normal < 0) // door is turning away from actor
                    continue;

                collisionWithActor = true;

                // Collided with actor, ask actor to try to avoid door
                if (ptr != getPlayerPtr())
                {
                    MWMechanics::AiSequence& seq = ptr.getClass().getCreatureStats(ptr).getAiSequence();
                    if (seq.getTypeId() != MWMechanics::AiPackageTypeId::AvoidDoor) // Only add it once
                        seq.stack(MWMechanics::AiAvoidDoor(door), ptr);
                }

                // we need to undo the rotation
                reached = false;
            }
        }

        // Cancel door closing sound if collision with actor is detected
        if (collisionWithActor)
        {
            // TES4 door sounds are selected by ESM4Door::activate. Avoid the
            // TES3-only record cast when collision reverses a native door.
            const ESM::Door* ref = door.getClass().getType() == ESM::REC_DOOR
                ? door.get<ESM::Door>()->mBase
                : nullptr;

            if (ref && state == MWWorld::DoorState::Opening)
            {
                const ESM::RefId& openSound = ref->mOpenSound;
                if (!openSound.empty()
                    && MWBase::Environment::get().getSoundManager()->getSoundPlaying(door, openSound))
                    MWBase::Environment::get().getSoundManager()->stopSound3D(door, openSound);
            }
            else if (ref && state == MWWorld::DoorState::Closing)
            {
                const ESM::RefId& closeSound = ref->mCloseSound;
                if (!closeSound.empty()
                    && MWBase::Environment::get().getSoundManager()->getSoundPlaying(door, closeSound))
                    MWBase::Environment::get().getSoundManager()->stopSound3D(door, closeSound);
            }

            rotateObject(door, oldRot, MWBase::RotationFlag_none);
        }

        return reached;
    }

    void World::processDoors(float duration)
    {
        auto it = mDoorStates.begin();
        while (it != mDoorStates.end())
        {
            if (!mWorldScene->isCellActive(*it->first.getCell()) || !it->first.getRefData().getBaseNode())
            {
                // The door is no longer in an active cell, or it was disabled.
                // Erase from mDoorStates, since we no longer need to move it.
                // Once we load the door's cell again (or re-enable the door), Door::insertObject will reinsert to
                // mDoorStates.
                mDoorStates.erase(it++);
            }
            else
            {
                bool reached = rotateDoor(it->first, it->second, duration);

                if (reached)
                {
                    // Mark as non-moving
                    it->first.getClass().setDoorState(it->first, MWWorld::DoorState::Idle);
                    mDoorStates.erase(it++);
                }
                else
                    ++it;
            }
        }
    }

    void World::setActorCollisionMode(const MWWorld::Ptr& ptr, bool internal, bool external)
    {
        MWPhysics::Actor* physicActor = mPhysics->getActor(ptr);
        if (physicActor && physicActor->getCollisionMode() != internal)
        {
            physicActor->enableCollisionMode(internal);
            physicActor->enableCollisionBody(external);
        }
    }

    bool World::isActorCollisionEnabled(const MWWorld::Ptr& ptr)
    {
        MWPhysics::Actor* physicActor = mPhysics->getActor(ptr);
        return physicActor && physicActor->getCollisionMode();
    }

    bool World::toggleCollisionMode()
    {
        if (mPhysics->toggleCollisionMode())
        {
            adjustPosition(getPlayerPtr(), true);
            return true;
        }

        return false;
    }

    bool World::toggleRenderMode(MWRender::RenderMode mode)
    {
        switch (mode)
        {
            case MWRender::Render_CollisionDebug:
                return mPhysics->toggleDebugRendering();
            default:
                return mRendering->toggleRenderMode(mode);
        }
    }

    void World::updateOblivionLevelledActors()
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || mPendingOblivionRuntimeState
            || !mPlayer || !mWorldScene || !mOblivionCombat || getPlayerPtr().isEmpty()) return;
        const int level = getPlayerPtr().getClass().getCreatureStats(getPlayerPtr()).getLevel();
        std::optional<MWMechanics::OblivionSavedReferenceIndex> enableStates;
        const auto placementEnabled = [&](const ESM4::Reference& placed) {
            // Unresolved leveled markers often have no save row. Share the
            // lookup across their enable-parent chains for this update.
            if (mOblivionRuntimeState && (!enableStates || !enableStates->matches(mOblivionRuntimeState->mReferences)))
                enableStates.emplace(mOblivionRuntimeState->mReferences);
            return getOblivionReferenceEnabled(placed.mFormKey, enableStates ? &*enableStates : nullptr).value_or(false);
        };
        for (CellStore* cell : mWorldScene->getActiveCells())
        {
            const auto* cellId = cell->getCell()->getId().getIf<ESM::FormId>();
            if (!cellId) continue;
            for (const auto* original : mStore.get<ESM4::Reference>().getByCell(*cellId))
            {
                const auto* list = mStore.get<ESM4::LevelledCreature>().search(original->mBaseObj);
                if (!list || (original->mFlags & ESM4::Rec_Deleted))
                    continue;
                const auto finishInventory = [&](ESM4::RuntimeReferenceState& saved, const Ptr& actor) {
                    // A fresh choice is already durable in the cache, but its
                    // inventory is not a saved empty store. Retry construction
                    // after a failure without rolling another actor or list.
                    actor.getClass().getInventoryStore(actor);
                    saved.mInventory = captureOblivionInventory(actor);
                    saved.mCustomState.erase("native.levelled_actor.inventory_pending");
                };
                if (mOblivionRuntimeState)
                {
                    const auto found = std::lower_bound(mOblivionRuntimeState->mReferences.begin(),
                        mOblivionRuntimeState->mReferences.end(), original->mFormKey,
                        [](const auto& ref, const auto& key) { return ref.mKey < key; });
                    if (found != mOblivionRuntimeState->mReferences.end() && found->mKey == original->mFormKey
                        && found->mCustomState.contains("native.levelled_actor.level"))
                    {
                        if (found->mCustomState.contains("native.levelled_actor.inventory_pending"))
                        {
                            const Ptr actor = mWorldModel.getPtr(original->mId);
                            finishInventory(*found, actor);
                            mWorldScene->addObjectToScene(actor);
                        }
                        continue;
                    }
                }
                if (!placementEnabled(*original))
                    continue;
                if (!supportsOblivionLevelledActor(mStore, original->mBaseKey, level, true, true))
                    continue;
                auto random = getPrng();
                const auto selected = selectOblivionLevelledActor(mStore, original->mBaseKey, level, random);
                ESM4::RuntimeReferenceState saved;
                saved.mKey = original->mFormKey;
                saved.mBase = original->mBaseKey;
                saved.mCell = original->mParentKey;
                saved.mPosition = original->mPos;
                saved.mEnabled = true;
                saved.mCustomState["native.levelled_actor.level"] = std::int64_t(level);
                saved.mCustomState["native.levelled_actor.empty"] = !selected;
                std::unique_ptr<PreparedSavedNativeReference> prepared;
                if (selected)
                {
                    ESM4::Reference placed = *original;
                    placed.mBaseObj = *selected;
                    placed.mBaseKey = ESM::FormKeyResolver(mContentFiles).toFormKey(*selected);
                    saved.mBase = placed.mBaseKey;
                    saved.mCustomState["native.levelled_actor.inventory_pending"] = true;
                    prepared = prepareSavedNativeReference(mStore, *cell, placed);
                    // The parent can have changed since the original cell was authored.
                    prepared->get().getRefData().enable();
                }
                if (!mOblivionRuntimeState) mOblivionRuntimeState = std::make_unique<ESM4::RuntimeState>();
                mOblivionRuntimeState->mReferences.reserve(mOblivionRuntimeState->mReferences.size() + 1);
                if (prepared)
                {
                    const std::array<Ptr, 1> inserted{prepared->get()};
                    auto registry = mWorldModel.preparePtrReplacement({}, inserted);
                    if (!prepared->isValid() || !registry.isValid())
                        throw std::logic_error("stale native leveled placement preparation");
                    prepared->commit();
                    registry.commit();
                }
                auto& references = mOblivionRuntimeState->mReferences;
                auto inserted = std::lower_bound(references.begin(), references.end(), saved.mKey,
                    [](const auto& ref, const auto& key) { return ref.mKey < key; });
                // Enable and Disable can leave a placement state before the
                // list is drawn. Replace that state with the selection.
                if (inserted == references.end() || inserted->mKey != saved.mKey)
                    inserted = references.insert(inserted, std::move(saved));
                else
                    *inserted = std::move(saved);
                getPrng() = random;
                if (prepared)
                {
                    const Ptr actor = prepared->get();
                    finishInventory(*inserted, actor);
                    mWorldScene->addObjectToScene(actor);
                    Log(Debug::Info) << "Native leveled placement " << original->mFormKey.serialize()
                        << " selected " << actor.getCellRef().getRefId() << " at Player level " << level;
                }
                else Log(Debug::Info) << "Native leveled placement " << original->mFormKey.serialize()
                    << " selected none at Player level " << level;
            }
        }
    }

    void World::update(float duration, bool paused)
    {
        if (!paused && duration > 0.f) updateOblivionLevelledActors();
        if (!dispatchOblivionEquipmentNotifications()) return;
        if (mGameProfile == ESM::GameProfile::Oblivion && mRendering && mRendering->getWorkQueue())
            updateOblivionPendingGetUpLoads(*mRendering->getWorkQueue());
        if (mGoToJail && !paused)
            goToJail();

        // Reset "traveling" flag - there was a frame to detect traveling.
        mPlayerTraveling = false;

        // The same thing for "in jail" flag: reset it if:
        // 1. Player was in jail
        // 2. Jailing window was closed
        if (mPlayerInJail && !mGoToJail && !MWBase::Environment::get().getWindowManager()->containsMode(MWGui::GM_Jail))
            mPlayerInJail = false;

        updateWeather(duration, paused);

        updateNavigator();

        mPlayer->update();

        mPhysics->debugDraw();

        mWorldScene->update(duration);

        mRendering->update(duration, paused);

        updateSoundListener();

        mSpellPreloadTimer -= duration;
        if (mSpellPreloadTimer <= 0.f)
        {
            mSpellPreloadTimer = 0.1f;
            preloadSpells();
        }

        if (mWorldScene->hasCellLoaded())
        {
            mNavigator->wait(DetourNavigator::WaitConditionType::requiredTilesPresent,
                MWBase::Environment::get().getWindowManager()->getLoadingScreen());
            mWorldScene->resetCellLoaded();
        }
    }

    void World::updatePhysics(
        float duration, bool paused, osg::Timer_t frameStart, unsigned int frameNumber, osg::Stats& stats)
    {
        updatePhysicsImpl(duration, paused, frameStart, frameNumber, stats, nullptr, 0.f);
    }

    void World::updatePreparedNativePhysics(const ESM4::PhysicalFrameResult& frame, float remaining,
        bool paused, osg::Timer_t frameStart, unsigned int frameNumber, osg::Stats& stats)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion)
            throw std::invalid_argument("prepared native physics requires an Oblivion World");
        const auto prepared = frame;
        MWPhysics::PhysicsTaskScheduler::validatePreparedNativeFrame(prepared, remaining);
        if (!mPhysics || (!paused && !mProjectileManager))
            throw std::logic_error("prepared native physics requires initialized World services");
        updatePhysicsImpl(prepared.mInputDelta, paused, frameStart, frameNumber, stats, &prepared, remaining);
    }

    void World::updatePhysicsImpl(float duration, bool paused, osg::Timer_t frameStart, unsigned int frameNumber,
        osg::Stats& stats, const ESM4::PhysicalFrameResult* nativeFrame, float remaining)
    {
        mOblivionPhysicalFrameSeconds = paused ? 0.f : duration;
        if (mGameProfile == ESM::GameProfile::Oblivion && mRendering)
            mRendering->updateNativeScenesBeforePhysics();
        if (!paused)
        {
            doPhysics(duration, frameStart, frameNumber, stats, nativeFrame, remaining);
        }
        else
        {
            // zero the async stats if we are paused
            stats.setAttribute(frameNumber, "physicsworker_time_begin", 0);
            stats.setAttribute(frameNumber, "physicsworker_time_taken", 0);
            stats.setAttribute(frameNumber, "physicsworker_time_end", 0);
        }
    }

    void World::preloadSpells()
    {
        const ESM::RefId& selectedSpell = MWBase::Environment::get().getWindowManager()->getSelectedSpell();
        if (!selectedSpell.empty())
        {
            const ESM::Spell* spell = mStore.get<ESM::Spell>().search(selectedSpell);
            if (spell)
                preloadEffects(&spell->mEffects);
        }
        const MWWorld::Ptr& selectedEnchantItem
            = MWBase::Environment::get().getWindowManager()->getSelectedEnchantItem();
        if (!selectedEnchantItem.isEmpty())
        {
            const ESM::RefId& enchantId = selectedEnchantItem.getClass().getEnchantment(selectedEnchantItem);
            if (!enchantId.empty())
            {
                const ESM::Enchantment* ench = mStore.get<ESM::Enchantment>().search(enchantId);
                if (ench)
                    preloadEffects(&ench->mEffects);
            }
        }
        const MWWorld::Ptr& selectedWeapon = MWBase::Environment::get().getWindowManager()->getSelectedWeapon();
        if (!selectedWeapon.isEmpty())
        {
            const ESM::RefId& enchantId = selectedWeapon.getClass().getEnchantment(selectedWeapon);
            if (!enchantId.empty())
            {
                const ESM::Enchantment* ench = mStore.get<ESM::Enchantment>().search(enchantId);
                if (ench && ench->mData.mType == ESM::Enchantment::WhenStrikes)
                    preloadEffects(&ench->mEffects);
            }
        }
    }

    void World::updateSoundListener()
    {
        const MWRender::Camera* camera = mRendering->getCamera();
        const auto& player = getPlayerPtr();
        const ESM::Position& refpos = player.getRefData().getPosition();
        osg::Vec3f listenerPos, up, forward;
        osg::Quat listenerOrient;

        if (isFirstPerson() || Settings::sound().mCameraListener)
            listenerPos = camera->getPosition();
        else
            listenerPos = refpos.asVec3() + osg::Vec3f(0, 0, 1.85f * mPhysics->getHalfExtents(player).z());

        if (isFirstPerson() || Settings::sound().mCameraListener)
            listenerOrient = camera->getOrient();
        else
            listenerOrient = osg::Quat(refpos.rot[1], osg::Vec3f(0, -1, 0))
                * osg::Quat(refpos.rot[0], osg::Vec3f(-1, 0, 0)) * osg::Quat(refpos.rot[2], osg::Vec3f(0, 0, -1));

        forward = listenerOrient * osg::Vec3f(0, 1, 0);
        up = listenerOrient * osg::Vec3f(0, 0, 1);

        bool underwater = isUnderwater(player.getCell(), camera->getPosition());

        MWBase::Environment::get().getSoundManager()->setListenerPosDir(listenerPos, forward, up, underwater);
    }

    void World::updateFocusObject()
    {
        try
        {
            // inform the GUI about focused object
            MWWorld::Ptr object = getFocusObject();

            // retrieve the object's top point's screen position so we know where to place the floating label
            if (!object.isEmpty())
            {
                osg::BoundingBox bb = mPhysics->getBoundingBox(object);
                if (!bb.valid() && object.getRefData().getBaseNode())
                {
                    osg::ComputeBoundsVisitor computeBoundsVisitor;
                    computeBoundsVisitor.setTraversalMask(~(MWRender::Mask_ParticleSystem | MWRender::Mask_Effect));
                    object.getRefData().getBaseNode()->accept(computeBoundsVisitor);
                    bb = computeBoundsVisitor.getBoundingBox();
                }
                const osg::Vec2f pos = mRendering->getScreenCoords(bb);
                MWBase::Environment::get().getWindowManager()->setFocusObjectScreenCoords(pos.x(), pos.y());
            }

            MWBase::Environment::get().getWindowManager()->setFocusObject(object);
        }
        catch (std::exception& e)
        {
            Log(Debug::Error) << "Error updating focus object: " << e.what();
        }
    }

    MWWorld::Ptr World::getFocusObject(float maxDistance, bool ignorePlayer)
    {
        const float camDist = mRendering->getCamera()->getCameraDistance();
        maxDistance += camDist;
        MWWorld::Ptr focusObject;
        MWRender::RenderingManager::RayResult rayToObject;

        const bool ignoreTerrain = !Settings::game().mTerrainObstructsFocus;

        const bool inGui = MWBase::Environment::get().getWindowManager()->isGuiMode();
        if (inGui)
        {
            float x, y;
            MWBase::Environment::get().getWindowManager()->getMousePosition(x, y);
            rayToObject = mRendering->castCameraToViewportRay(x, y, maxDistance, ignorePlayer, false, ignoreTerrain);
        }
        else
            rayToObject
                = mRendering->castCameraToViewportRay(0.5f, 0.5f, maxDistance, ignorePlayer, false, ignoreTerrain);

        focusObject = rayToObject.mHitObject;
        if (focusObject.isEmpty() && rayToObject.mHitRefnum.isSet())
            focusObject = MWBase::Environment::get().getWorldModel()->getPtr(rayToObject.mHitRefnum);
        static const auto cistern = ESM::FormKey::content("Oblivion.esm", 0x07a8a0);
        static const auto poolFlames = ESM::FormKey::content("Oblivion.esm", 0x07a89d);
        const auto fixtureTarget = [&](const Ptr& surface, const ESM::FormKeyResolver& resolver,
                                       const ESM::FormKey& activator) -> Ptr {
            const auto id = resolver.toFormId(activator);
            if (!id)
                return {};
            const Ptr target = mWorldModel.getPtr(*id);
            if (target.isEmpty() || target.mRef->isDeleted() || !target.getRefData().isEnabled()
                || target.getCell() != surface.getCell() || !target.getClass().hasToolTip(target)
                || target.getRefData().getPosition().asVec3() != surface.getRefData().getPosition().asVec3())
                return {};
            if (activator == cistern)
            {
                // The animated lid and flames can rise almost to eye level. Only pick
                // through them when the crosshair reaches the pool at the player's feet.
                const osg::Vec3f eye = mRendering->getCamera()->getPosition();
                const osg::Vec3f direction = mRendering->getCamera()->getOrient() * osg::Vec3f(0, 1, 0);
                const float height = eye.z() - target.getRefData().getPosition().asVec3().z();
                if (height <= 0 || direction.z() >= 0)
                    return {};
                const auto point = eye - direction * (height / direction.z());
                if ((point - getPlayerConstPtr().getRefData().getPosition().asVec3()).length() > maxDistance - camDist)
                    return {};
            }
            return target;
        };
        if (mGameProfile == ESM::GameProfile::Oblivion && !inGui && !focusObject.isEmpty()
            && !focusObject.getClass().hasToolTip(focusObject))
        {
            const ESM::FormKeyResolver resolver(mContentFiles);
            const auto rootDoorFrame = resolver.toFormId(ESM::FormKey::content("Oblivion.esm", 0x044c8e));
            if (rootDoorFrame && focusObject.getCellRef().getRefId() == *rootDoorFrame)
            {
                // The static Root Hall Skin Doorway shares the hinged leaf's origin.
                // A ray can hit its skin before the usable door, especially from behind.
                const auto origin = focusObject.getRefData().getPosition().asVec3();
                focusObject.getCell()->forEachType<ESM4::Door>([&](const Ptr& door) {
                    if (door.mRef->isDeleted() || !door.getRefData().isEnabled() || !door.getClass().hasToolTip(door)
                        || door.getRefData().getPosition().asVec3() != origin)
                        return true;
                    focusObject = door;
                    return false;
                });
            }
            // The visual pieces of these fixtures overlap their named activators.
            // Keep the surface hit's distance for the activation pick.
            static const std::pair<ESM::FormKey, ESM::FormKey> focusProxies[] = {
                // Xeddefen's lightning effect and its obelisk.
                { ESM::FormKey::content("Oblivion.esm", 0x08da0a), ESM::FormKey::content("Oblivion.esm", 0x04fe0a) },
                // The lid retracts to expose the Cistern's flame effect.
                { ESM::FormKey::content("Oblivion.esm", 0x07a898), cistern },
                { poolFlames, cistern },
            };
            for (const auto& [surface, activator] : focusProxies)
            {
                if (focusObject.getCellRef().getFormKey() != surface)
                    continue;
                if (const Ptr target = fixtureTarget(focusObject, resolver, activator); !target.isEmpty())
                    focusObject = target;
                break;
            }
        }
        bool usedOblivionFocusFallback = false;
        if (mGameProfile == ESM::GameProfile::Oblivion
            && (focusObject.isEmpty() || !focusObject.getClass().hasToolTip(focusObject)))
        {
            const osg::Vec3f cameraPosition = mRendering->getCamera()->getPosition();
            if (!inGui && mActivationDistanceOverride < 0)
            {
                // Reuse the actor pick for the open Cistern. Once the lid retracts the
                // exposed surface is within reach of the player's feet, but beyond
                // the normal eye ray from the rim. Keep the actor allowance unchanged.
                constexpr float pickRadius = 16.f;
                const float actorReach = maxDistance + pickRadius;
                const auto player = getPlayerConstPtr();
                const auto feet = player.getRefData().getPosition().asVec3();
                const float reach = maxDistance - camDist;
                const bool checkPool = !rayToObject.mHit && ignorePlayer && player.isInCell()
                    && player.getCell()->isExterior()
                    && (mRendering->getCamera()->getOrient() * osg::Vec3f(0, 1, 0)).z() < 0;
                const float rayLength = checkPool
                    ? std::max(actorReach, std::hypot(reach, cameraPosition.z() - feet.z()) + camDist)
                    : actorReach;
                const auto hit = mRendering->castCameraToViewportRay(
                    0.5f, 0.5f, rayLength, ignorePlayer, false, ignoreTerrain);
                const auto object = hit.mHitObject.isEmpty() && hit.mHitRefnum.isSet()
                    ? mWorldModel.getPtr(hit.mHitRefnum)
                    : hit.mHitObject;
                if (!object.isEmpty() && object.getClass().isActor() && object.getClass().hasToolTip(object))
                {
                    const float distance = (hit.mHitPointWorld - cameraPosition).length();
                    if (distance <= actorReach)
                    {
                        mDistanceToFocusObject = std::max(0.f, distance - camDist - pickRadius);
                        return object;
                    }
                }
                if (checkPool && !object.isEmpty() && object.getCellRef().getFormKey() == poolFlames
                    && (hit.mHitPointWorld - feet).length() <= reach)
                {
                    const ESM::FormKeyResolver resolver(mContentFiles);
                    if (const Ptr target = fixtureTarget(object, resolver, cistern); !target.isEmpty())
                    {
                        mDistanceToFocusObject = (hit.mHitPointWorld - feet).length();
                        return target;
                    }
                }
            }
            const osg::Vec3f cameraForward
                = mRendering->getCamera()->getOrient() * osg::Vec3f(0.f, 1.f, 0.f);
            if (!inGui && ignorePlayer && mPhysics)
            {
                const int mask = ignoreTerrain ? MWPhysics::CollisionType_Default & ~MWPhysics::CollisionType_HeightMap
                                               : MWPhysics::CollisionType_Default;
                // Oblivion can pick load doors and activators through their collision surfaces.
                // The Essence of Breath uses a hull around its effect, and ladders have gaps between rungs.
                const auto surfaceHit = mPhysics->castRay(cameraPosition, cameraPosition + cameraForward * maxDistance,
                    {getPlayerConstPtr()}, {}, mask);
                const auto& object = surfaceHit.mHitObject;
                if (!object.isEmpty()
                    && (object.getCellRef().getTeleport() || object.getClass().getType() == ESM::REC_ACTI4)
                    && !object.mRef->isDeleted() && object.getRefData().isEnabled()
                    && object.getClass().hasToolTip(object))
                {
                    mDistanceToFocusObject = (surfaceHit.mHitPos - cameraPosition).length() - camDist;
                    return object;
                }

                const auto ragdolls = mPhysics->actorRagdollOwners();
                if (!ragdolls.empty())
                {
                    // The render pick can miss a deformed corpse. Test its
                    // current bodies with world occlusion and skip the actor
                    // capsules, which can still be at the original positions.
                    std::vector<ConstPtr> ignoredCapsules(ragdolls.begin(), ragdolls.end());
                    ignoredCapsules.push_back(getPlayerConstPtr());
                    const auto hit = mPhysics->castRay(cameraPosition, cameraPosition + cameraForward * maxDistance,
                        ignoredCapsules, {}, mask);
                    const auto& corpse = hit.mHitObject;
                    if (!corpse.isEmpty() && corpse != getPlayerPtr() && std::ranges::find(ragdolls, corpse) != ragdolls.end()
                        && !corpse.mRef->isDeleted() && corpse.getRefData().isEnabled()
                        && corpse.getClass().getCreatureStats(corpse).isDead() && corpse.getClass().hasToolTip(corpse))
                    {
                        mDistanceToFocusObject = (hit.mHitPos - cameraPosition).length() - camDist;
                        return corpse;
                    }
                }
            }
            float bestScore = 0.9f;
            for (CellStore* cell : mWorldScene->getActiveCells())
            {
                cell->forEach(
                    [&](const Ptr& candidate) {
                        // Deleted content references remain script-accessible,
                        // but must not regain a world interaction label.
                        if (candidate.mRef->isDeleted() || !candidate.getRefData().isEnabled()
                            || !candidate.getClass().hasToolTip(candidate))
                            return true;
                        const osg::Vec3f delta
                            = candidate.getRefData().getPosition().asVec3() - cameraPosition;
                        const float distance = delta.length();
                        if (distance <= 0.f || distance > maxDistance)
                            return true;
                        const float score = (delta / distance) * cameraForward;
                        if (score > bestScore)
                        {
                            bestScore = score;
                            mDistanceToFocusObject = distance - camDist;
                            focusObject = candidate;
                            usedOblivionFocusFallback = true;
                        }
                        return true;
                    },
                    false);
            }
        }
        if (rayToObject.mHit && !usedOblivionFocusFallback)
            mDistanceToFocusObject = (rayToObject.mRatio * maxDistance) - camDist;
        else if (!usedOblivionFocusFallback)
            mDistanceToFocusObject = -1;
        return focusObject;
    }

    bool World::castRenderingRay(MWPhysics::RayCastingResult& res, const osg::Vec3f& from, const osg::Vec3f& to,
        bool ignorePlayer, bool ignoreActors, bool ignoreTerrain, std::span<const MWWorld::Ptr> ignoreList)
    {
        MWRender::RenderingManager::RayResult rayRes
            = mRendering->castRay(from, to, ignorePlayer, ignoreActors, ignoreTerrain, ignoreList);
        res.mHit = rayRes.mHit;
        res.mHitPos = rayRes.mHitPointWorld;
        res.mHitNormal = rayRes.mHitNormalWorld;
        res.mHitObject = rayRes.mHitObject;
        if (res.mHitObject.isEmpty() && rayRes.mHitRefnum.isSet())
            res.mHitObject = MWBase::Environment::get().getWorldModel()->getPtr(rayRes.mHitRefnum);
        return res.mHit;
    }

    bool World::isCellExterior() const
    {
        const CellStore* currentCell = mWorldScene->getCurrentCell();
        if (currentCell)
        {
            return currentCell->getCell()->isExterior();
        }
        return false;
    }

    bool World::isCellQuasiExterior() const
    {
        const CellStore* currentCell = mWorldScene->getCurrentCell();
        if (currentCell)
        {
            return currentCell->getCell()->isQuasiExterior();
        }
        return false;
    }

    ESM::RefId World::getCurrentWorldspace() const
    {
        const CellStore* cellStore = mWorldScene->getCurrentCell();
        if (cellStore)
            return cellStore->getCell()->getWorldSpace();
        return ESM::Cell::sDefaultWorldspaceId;
    }

    const std::vector<MWWorld::Weather>& World::getAllWeather() const
    {
        return mWeatherManager->getAllWeather();
    }

    int World::getCurrentWeatherScriptId() const
    {
        return mWeatherManager->getWeather().mScriptId;
    }

    const MWWorld::Weather& World::getCurrentWeather() const
    {
        return mWeatherManager->getWeather();
    }

    const MWWorld::Weather* World::getWeather(size_t index) const
    {
        return mWeatherManager->getWeather(index);
    }

    const MWWorld::Weather* World::getWeather(const ESM::RefId& id) const
    {
        return mWeatherManager->getWeather(id);
    }

    int World::getNextWeatherScriptId() const
    {
        auto next = mWeatherManager->getNextWeather();
        if (next == nullptr)
            return -1;

        return next->mScriptId;
    }

    const MWWorld::Weather* World::getNextWeather() const
    {
        return mWeatherManager->getNextWeather();
    }

    float World::getWeatherTransition() const
    {
        return mWeatherManager->getTransitionFactor();
    }

    unsigned int World::getNightDayMode() const
    {
        return mWeatherManager->getNightDayMode();
    }

    void World::changeWeather(const ESM::RefId& region, const unsigned int id)
    {
        mWeatherManager->changeWeather(region, id);
    }

    void World::changeWeather(const ESM::RefId& region, const ESM::RefId& id)
    {
        mWeatherManager->changeWeather(region, id);
    }

    void World::modRegion(const ESM::RefId& regionid, std::span<const uint8_t> chances)
    {
        mWeatherManager->modRegion(regionid, chances);
    }

    std::span<const uint8_t> World::getRegionWeatherChances(const ESM::RefId& regionid) const
    {
        return mWeatherManager->getRegionChances(regionid);
    }

    struct GetDoorMarkerVisitor
    {
        std::vector<World::DoorMarker>& mOut;

        bool operator()(const MWWorld::Ptr& ptr)
        {
            MWWorld::LiveCellRef<ESM::Door>& ref = *static_cast<MWWorld::LiveCellRef<ESM::Door>*>(ptr.getBase());

            if (!ref.mData.isEnabled() || ref.isDeleted())
                return true;

            if (ref.mRef.getTeleport())
            {
                World::DoorMarker newMarker;
                newMarker.name = MWClass::Door::getDestination(ref);
                newMarker.dest = ref.mRef.getDestCell();

                ESM::Position pos = ref.mData.getPosition();

                newMarker.x = pos.pos[0];
                newMarker.y = pos.pos[1];
                mOut.push_back(std::move(newMarker));
            }
            return true;
        }
    };

    void World::getDoorMarkers(CellStore& cell, std::vector<World::DoorMarker>& out)
    {
        GetDoorMarkerVisitor visitor{ out };
        cell.forEachType<ESM::Door>(visitor);
    }

    void World::setWaterHeight(const float height)
    {
        mPhysics->setWaterHeight(height);
        mRendering->setWaterHeight(height);
    }

    bool World::toggleWater()
    {
        return mRendering->toggleRenderMode(MWRender::Render_Water);
    }

    bool World::toggleWorld()
    {
        return mRendering->toggleRenderMode(MWRender::Render_Scene);
    }

    bool World::toggleBorders()
    {
        return mRendering->toggleBorders();
    }

    void World::PCDropped(const Ptr& item)
    {
        const auto& script = item.getClass().getScript(item);

        // Set OnPCDrop Variable on item's script, if it has a script with that variable declared
        if (!script.empty())
            item.getRefData().getLocals().setVarByInt(script, "onpcdrop", 1);
    }

    MWWorld::Ptr World::placeObject(const MWWorld::Ptr& object, float cursorX, float cursorY, int amount, bool copy)
    {
        const float maxDist = 200.f;

        MWRender::RenderingManager::RayResult result
            = mRendering->castCameraToViewportRay(cursorX, cursorY, maxDist, true, true, false);

        CellStore* cell = getPlayerPtr().getCell();

        ESM::Position pos = getPlayerPtr().getRefData().getPosition();
        if (result.mHit)
        {
            pos.pos[0] = result.mHitPointWorld.x();
            pos.pos[1] = result.mHitPointWorld.y();
            pos.pos[2] = result.mHitPointWorld.z();
        }
        // We want only the Z part of the player's rotation
        pos.rot[0] = 0;
        pos.rot[1] = 0;

        // copy the object and set its count
        Ptr dropped
            = copy ? copyObjectToCell(object, cell, pos, amount, true) : moveObjectToCell(object, cell, pos, true);

        // only the player place items in the world, so no need to check actor
        PCDropped(dropped);

        MWBase::Environment::get().getLuaManager()->objectPlaced(
            dropped, getPlayerPtr(), pos.asVec3(), Misc::Convert::makeOsgQuat(pos.rot));

        return dropped;
    }

    bool World::canPlaceObject(float cursorX, float cursorY)
    {
        const float maxDist = 200.f;
        MWRender::RenderingManager::RayResult result
            = mRendering->castCameraToViewportRay(cursorX, cursorY, maxDist, true, true, false);

        if (result.mHit)
        {
            // check if the wanted position is on a flat surface, and not e.g. against a vertical wall
            if (std::acos((result.mHitNormalWorld / result.mHitNormalWorld.length()) * osg::Vec3f(0, 0, 1))
                >= osg::DegreesToRadians(30.f))
                return false;

            return true;
        }
        else
            return false;
    }

    Ptr World::copyObjectToCell(const ConstPtr& object, CellStore* cell, ESM::Position pos, int count, bool adjustPos)
    {
        if (!cell)
            throw std::runtime_error("copyObjectToCell(): cannot copy object to null cell");
        if (cell->isExterior())
        {
            const ESM::ExteriorCellLocation index
                = ESM::positionToExteriorCellLocation(pos.pos[0], pos.pos[1], cell->getCell()->getWorldSpace());
            cell = &mWorldModel.getExterior(index);
        }

        MWWorld::Ptr dropped = object.getClass().copyToCell(object, *cell, pos, count);

        initObjectInCell(dropped, *cell, adjustPos);

        return dropped;
    }

    Ptr World::moveObjectToCell(const Ptr& object, CellStore* cell, ESM::Position pos, bool adjustPos)
    {
        if (!cell)
            throw std::runtime_error("moveObjectToCell(): cannot move object to null cell");
        if (cell->isExterior())
        {
            const ESM::ExteriorCellLocation index
                = ESM::positionToExteriorCellLocation(pos.pos[0], pos.pos[1], cell->getCell()->getWorldSpace());
            cell = &mWorldModel.getExterior(index);
        }

        MWWorld::Ptr dropped = object.getClass().moveToCell(object, *cell, pos);

        initObjectInCell(dropped, *cell, adjustPos);

        return dropped;
    }

    void World::initObjectInCell(const Ptr& object, CellStore& cell, bool adjustPos)
    {
        if (mWorldScene->isCellActive(cell))
        {
            if (object.getRefData().isEnabled())
            {
                mWorldScene->addObjectToScene(object);
            }
            const auto& script = object.getClass().getScript(object);
            if (!script.empty())
            {
                mLocalScripts.add(script, object);
            }
            addContainerScripts(object, &cell);
        }

        if (!object.getClass().isActor() && adjustPos && object.getRefData().getBaseNode())
        {
            // Adjust position so the location we wanted ends up in the middle of the object bounding box
            osg::ComputeBoundsVisitor computeBounds;
            computeBounds.setTraversalMask(~MWRender::Mask_ParticleSystem);
            object.getRefData().getBaseNode()->accept(computeBounds);
            osg::BoundingBox bounds = computeBounds.getBoundingBox();
            if (bounds.valid())
            {
                ESM::Position pos = object.getRefData().getPosition();
                bounds.set(bounds._min - pos.asVec3(), bounds._max - pos.asVec3());

                osg::Vec3f adjust(
                    (bounds.xMin() + bounds.xMax()) / 2, (bounds.yMin() + bounds.yMax()) / 2, bounds.zMin());
                pos.pos[0] -= adjust.x();
                pos.pos[1] -= adjust.y();
                pos.pos[2] -= adjust.z();
                moveObject(object, pos.asVec3());
            }
        }
    }

    MWWorld::Ptr World::dropObjectOnGround(const Ptr& actor, const Ptr& object, int amount, bool copy)
    {
        MWWorld::CellStore* cell = actor.getCell();

        ESM::Position pos = actor.getRefData().getPosition();
        // We want only the Z part of the actor's rotation
        pos.rot[0] = 0;
        pos.rot[1] = 0;

        osg::Vec3f orig = pos.asVec3();
        orig.z() += 20;
        osg::Vec3f dir(0, 0, -1);

        float len = 1000000.0;

        MWRender::RenderingManager::RayResult result = mRendering->castRay(orig, orig + dir * len, true, true, false);
        if (result.mHit)
            pos.pos[2] = result.mHitPointWorld.z();

        // copy the object and set its count
        Ptr dropped
            = copy ? copyObjectToCell(object, cell, pos, amount, true) : moveObjectToCell(object, cell, pos, true);

        if (actor == mPlayer->getPlayer()) // Only call if dropped by player
            PCDropped(dropped);

        MWBase::Environment::get().getLuaManager()->objectDropped(
            dropped, actor, pos.asVec3(), Misc::Convert::makeOsgQuat(pos.rot));

        return dropped;
    }

    void World::processChangedSettings(const Settings::CategorySettingVector& settings)
    {
        mRendering->processChangedSettings(settings);
    }

    bool World::isFlying(const MWWorld::Ptr& ptr) const
    {
        if (!ptr.getClass().isActor())
            return false;

        const MWMechanics::CreatureStats& stats = ptr.getClass().getCreatureStats(ptr);

        if (stats.isDead())
            return false;

        const bool isPlayer = ptr == getPlayerConstPtr();
        if (!(isPlayer && mGodMode)
            && stats.getMagicEffects().getOrDefault(ESM::MagicEffect::Paralyze).getModifier() > 0)
            return false;

        if (ptr.getClass().canFly(ptr))
            return true;

        if (stats.getMagicEffects().getOrDefault(ESM::MagicEffect::Levitate).getMagnitude() > 0
            && isLevitationEnabled())
            return true;

        const MWPhysics::Actor* actor = mPhysics->getActor(ptr);
        if (!actor)
            return true;

        return false;
    }

    bool World::isSlowFalling(const MWWorld::Ptr& ptr) const
    {
        if (!ptr.getClass().isActor())
            return false;

        const MWMechanics::CreatureStats& stats = ptr.getClass().getCreatureStats(ptr);
        if (stats.getMagicEffects().getOrDefault(ESM::MagicEffect::SlowFall).getMagnitude() > 0)
            return true;

        return false;
    }

    bool World::isSubmerged(const MWWorld::ConstPtr& object) const
    {
        return isUnderwater(object, 1.0f / mSwimHeightScale);
    }

    bool World::isSwimming(const MWWorld::ConstPtr& object) const
    {
        return isUnderwater(object, mSwimHeightScale);
    }

    bool World::isWading(const MWWorld::ConstPtr& object) const
    {
        const float kneeDeep = 0.25f;
        return isUnderwater(object, kneeDeep);
    }

    bool World::isUnderwater(const MWWorld::ConstPtr& object, const float heightRatio) const
    {
        osg::Vec3f pos(object.getRefData().getPosition().asVec3());

        pos.z() += heightRatio * 2 * mPhysics->getRenderingHalfExtents(object).z();

        const CellStore* currCell = object.isInCell()
            ? object.getCell()
            : nullptr; // currCell == nullptr should only happen for player, during initial startup

        return isUnderwater(currCell, pos);
    }

    bool World::isUnderwater(const MWWorld::CellStore* cell, const osg::Vec3f& pos) const
    {
        if (!cell)
            return false;

        if (!(cell->getCell()->hasWater()))
        {
            return false;
        }
        return pos.z() < cell->getWaterLevel();
    }

    bool World::isWaterWalkingCastableOnTarget(const MWWorld::ConstPtr& target) const
    {
        const MWWorld::CellStore* cell = target.getCell();
        if (!cell->getCell()->hasWater())
            return true;

        float waterlevel = cell->getWaterLevel();

        // SwimHeightScale affects the upper z position an actor can swim to
        // while in water. Based on observation from the original engine,
        // the upper z position you get with a +1 SwimHeightScale is the depth
        // limit for being able to cast water walking on an underwater target.
        if (isUnderwater(target, mSwimHeightScale + 1)
            || (isUnderwater(cell, target.getRefData().getPosition().asVec3())
                && !mPhysics->canMoveToWaterSurface(target, waterlevel)))
            return false; // not castable if too deep or if not enough room to move actor to surface
        else
            return true;
    }

    bool World::isOnGround(const MWWorld::Ptr& ptr) const
    {
        return mPhysics->isOnGround(ptr);
    }

    void World::togglePOV(bool force)
    {
        mRendering->getCamera()->toggleViewMode(force);
    }

    bool World::isFirstPerson() const
    {
        return mRendering && mRendering->getCamera()->getMode() == MWRender::Camera::Mode::FirstPerson;
    }

    bool World::isPreviewModeEnabled() const
    {
        return mRendering->getCamera()->getMode() == MWRender::Camera::Mode::Preview;
    }

    bool World::toggleVanityMode(bool enable)
    {
        return mRendering->getCamera()->toggleVanityMode(enable);
    }

    void World::disableDeferredPreviewRotation()
    {
        mRendering->getCamera()->disableDeferredPreviewRotation();
    }

    void World::applyDeferredPreviewRotationToPlayer(float dt)
    {
        mRendering->getCamera()->applyDeferredPreviewRotationToPlayer(dt);
    }

    MWRender::Camera* World::getCamera()
    {
        return mRendering->getCamera();
    }

    bool World::vanityRotateCamera(const float* rot)
    {
        auto* camera = mRendering->getCamera();
        if (!camera->isVanityOrPreviewModeEnabled())
            return false;

        camera->setPitch(camera->getPitch() + rot[0]);
        camera->setYaw(camera->getYaw() + rot[2]);
        return true;
    }

    void World::saveLoaded(const ESM::ESMReader& reader)
    {
        mSharedDefinitionsPrepared = false;
        mStore.rebuildIdsIndex();
        mStore.validateDynamic();
        mTimeManager->setup(mGlobalVariables);
        mProjectileManager->saveLoaded(reader);
        if (mGameProfile == ESM::GameProfile::Oblivion)
            applyOblivionRuntimeState();
    }

    void World::setupPlayer()
    {
        const ESM::NPC* player = mStore.get<ESM::NPC>().find(ESM::RefId::stringRefId("Player"));
        if (!mPlayer)
            mPlayer = std::make_unique<MWWorld::Player>(player);
        else
        {
            if (mRendering)
            {
                // Remove the old CharacterController and scene attachment.
                MWBase::Environment::get().getMechanicsManager()->remove(getPlayerPtr(), true);
                mNavigator->removeAgent(getPathfindingAgentBounds(getPlayerConstPtr()));
                mPhysics->remove(getPlayerPtr());
                mRendering->removePlayer(getPlayerPtr());
                MWBase::Environment::get().getLuaManager()->objectRemovedFromScene(getPlayerPtr());
            }

            mPlayer->set(player);
        }

        Ptr ptr = mPlayer->getPlayer();
        // Player data also supports construction/load validation before scene
        // initialization. Normal engine startup attaches the renderer here.
        if (mRendering)
            mRendering->setupPlayer(ptr);
        MWBase::Environment::get().getLuaManager()->setupPlayer(ptr);
    }

    void World::renderPlayer()
    {
        MWBase::Environment::get().getMechanicsManager()->remove(getPlayerPtr(), true);

        MWWorld::Ptr player = getPlayerPtr();

        mRendering->renderPlayer(player);
        MWRender::NpcAnimation* anim = static_cast<MWRender::NpcAnimation*>(mRendering->getAnimation(player));
        player.getClass().getInventoryStore(player).setInvListener(anim);
        player.getClass().getInventoryStore(player).setContListener(anim);

        scaleObject(player, player.getCellRef().getScale(), true); // apply race height
        rotateObject(player, osg::Vec3f(), MWBase::RotationFlag_inverseOrder | MWBase::RotationFlag_adjust);

        MWBase::Environment::get().getMechanicsManager()->add(getPlayerPtr());
        MWBase::Environment::get().getWindowManager()->watchActor(getPlayerPtr());

        mPhysics->remove(getPlayerPtr());
        mPhysics->addActor(getPlayerPtr(), getPlayerPtr().getClass().getCorrectedModel(getPlayerPtr()));

        applyLoopingParticles(player);

        const DetourNavigator::AgentBounds agentBounds = getPathfindingAgentBounds(getPlayerConstPtr());
        if (!mNavigator->addAgent(agentBounds))
            Log(Debug::Warning) << "Player agent bounds are not supported by navigator: " << agentBounds;
    }

    int World::canRest() const
    {
        int result = 0;

        CellStore* currentCell = mWorldScene->getCurrentCell();

        Ptr player = mPlayer->getPlayer();

        const MWPhysics::Actor* actor = mPhysics->getActor(player);
        if (!actor)
            throw std::runtime_error("can't find player");

        const osg::Vec3f playerPos(player.getRefData().getPosition().asVec3());
        if (isUnderwater(currentCell, playerPos) || isWalkingOnWater(player))
            result |= Rest_PlayerIsUnderwater;

        float fallHeight = player.getClass().getCreatureStats(player).getFallHeight();
        float epsilon = 1e-4f;
        if ((actor->getCollisionMode() && (!mPhysics->isOnSolidGround(player) || fallHeight >= epsilon))
            || isFlying(player))
            result |= Rest_PlayerIsInAir;

        if (mPlayer->enemiesNearby())
            result |= Rest_EnemiesAreNearby;

        if (!currentCell->getCell()->noSleep() && !player.getClass().getNpcStats(player).isWerewolf())
            result |= Rest_CanSleep;

        if (mGameProfile == ESM::GameProfile::Oblivion)
            Log(Debug::Info) << "M16 native wait eligibility: flags=" << result
                << " solid_ground=" << mPhysics->isOnSolidGround(player) << " fall_height=" << fallHeight;
        return result;
    }

    MWRender::Animation* World::getAnimation(const MWWorld::Ptr& ptr)
    {
        if (!mRendering)
            return nullptr;
        auto* animation = mRendering->getAnimation(ptr);
        if (!animation)
        {
            mWorldScene->removeFromPagedRefs(ptr);
            animation = mRendering->getAnimation(ptr);
            if (animation)
                mRendering->pagingBlacklistObject(mStore.find(ptr.getCellRef().getRefId()), ptr);
        }
        return animation;
    }

    const MWRender::Animation* World::getAnimation(const MWWorld::ConstPtr& ptr) const
    {
        return mRendering ? mRendering->getAnimation(ptr) : nullptr;
    }

    void World::screenshot(osg::Image* image, int w, int h)
    {
        mRendering->screenshot(image, w, h);
    }

    void World::activateDoor(const MWWorld::Ptr& door)
    {
        if (const auto animated = oblivionAnimatedDoorState(*this, door))
        {
            const auto next = *animated <= 2 ? DoorState::Closing : DoorState::Opening;
            if (playOblivionDoorAnimation(*this, door, next))
            {
                door.getClass().setDoorState(door, DoorState::Idle);
                mDoorStates.erase(door);
                return;
            }
        }
        auto state = door.getClass().getDoorState(door);
        switch (state)
        {
            case MWWorld::DoorState::Idle:
                if (door.getRefData().getPosition().rot[2] == door.getCellRef().getPosition().rot[2])
                    state = MWWorld::DoorState::Opening; // if closed, then open
                else
                    state = MWWorld::DoorState::Closing; // if open, then close
                break;
            case MWWorld::DoorState::Closing:
                state = MWWorld::DoorState::Opening; // if closing, then open
                break;
            case MWWorld::DoorState::Opening:
            default:
                state = MWWorld::DoorState::Closing; // if opening, then close
                break;
        }
        door.getClass().setDoorState(door, state);
        mDoorStates[door] = state;
    }

    void World::activateDoor(const Ptr& door, MWWorld::DoorState state)
    {
        if (playOblivionDoorAnimation(*this, door, state))
        {
            door.getClass().setDoorState(door, DoorState::Idle);
            mDoorStates.erase(door);
            return;
        }
        door.getClass().setDoorState(door, state);
        mDoorStates[door] = state;
        if (state == MWWorld::DoorState::Idle)
        {
            mDoorStates.erase(door);
            rotateDoor(door, state, 1);
        }
    }

    bool World::getPlayerStandingOn(const MWWorld::ConstPtr& object)
    {
        MWWorld::Ptr player = getPlayerPtr();
        return mPhysics->isActorStandingOn(player, object);
    }

    bool World::getActorStandingOn(const MWWorld::ConstPtr& object)
    {
        std::vector<MWWorld::Ptr> actors;
        mPhysics->getActorsStandingOn(object, actors);
        return !actors.empty();
    }

    void World::getActorsStandingOn(const MWWorld::ConstPtr& object, std::vector<MWWorld::Ptr>& actors)
    {
        mPhysics->getActorsStandingOn(object, actors);
    }

    bool World::getPlayerCollidingWith(const MWWorld::ConstPtr& object)
    {
        return mPhysics->isObjectCollidingWith(object, MWPhysics::ScriptedCollisionType_Player);
    }

    bool World::getActorCollidingWith(const MWWorld::ConstPtr& object)
    {
        return mPhysics->isObjectCollidingWith(object, MWPhysics::ScriptedCollisionType_Actor);
    }

    void World::hurtStandingActors(const ConstPtr& object, float healthPerSecond)
    {
        if (MWBase::Environment::get().getWindowManager()->isGuiMode())
            return;

        std::vector<MWWorld::Ptr> actors;
        mPhysics->getActorsStandingOn(object, actors);
        for (const Ptr& actor : actors)
        {
            MWMechanics::CreatureStats& stats = actor.getClass().getCreatureStats(actor);
            if (stats.isDead())
                continue;

            mPhysics->markAsNonSolid(object);

            if (actor == getPlayerPtr() && mGodMode)
                continue;

            MWMechanics::DynamicStat<float> health = stats.getHealth();
            health.setCurrent(health.getCurrent() - healthPerSecond * MWBase::Environment::get().getFrameDuration());
            stats.setHealth(health);

            if (healthPerSecond > 0.0f)
            {
                if (actor == getPlayerPtr())
                    MWBase::Environment::get().getWindowManager()->activateHitOverlay(false);

                auto healthDamage = ESM::RefId::stringRefId("Health Damage");
                if (!MWBase::Environment::get().getSoundManager()->getSoundPlaying(actor, healthDamage))
                    MWBase::Environment::get().getSoundManager()->playSound3D(actor, healthDamage, 1.0f, 1.0f);
            }
        }
    }

    void World::hurtCollidingActors(const ConstPtr& object, float healthPerSecond)
    {
        if (MWBase::Environment::get().getWindowManager()->isGuiMode())
            return;

        std::vector<Ptr> actors;
        mPhysics->getActorsCollidingWith(object, actors);
        for (const Ptr& actor : actors)
        {
            MWMechanics::CreatureStats& stats = actor.getClass().getCreatureStats(actor);
            if (stats.isDead())
                continue;

            mPhysics->markAsNonSolid(object);

            if (actor == getPlayerPtr() && mGodMode)
                continue;

            MWMechanics::DynamicStat<float> health = stats.getHealth();
            health.setCurrent(health.getCurrent() - healthPerSecond * MWBase::Environment::get().getFrameDuration());
            stats.setHealth(health);

            if (healthPerSecond > 0.0f)
            {
                if (actor == getPlayerPtr())
                    MWBase::Environment::get().getWindowManager()->activateHitOverlay(false);

                auto healthDamage = ESM::RefId::stringRefId("Health Damage");
                if (!MWBase::Environment::get().getSoundManager()->getSoundPlaying(actor, healthDamage))
                    MWBase::Environment::get().getSoundManager()->playSound3D(actor, healthDamage, 1.0f, 1.0f);
            }
        }
    }

    float World::getWindSpeed() const
    {
        if (isCellExterior() || isCellQuasiExterior())
            return mWeatherManager->getWindSpeed();
        else
            return 0.f;
    }

    bool World::isInStorm() const
    {
        if (isCellExterior() || isCellQuasiExterior())
            return mWeatherManager->isInStorm();
        else
            return false;
    }

    osg::Vec3f World::getStormDirection() const
    {
        if (isCellExterior() || isCellQuasiExterior())
            return mWeatherManager->getStormDirection();
        else
            return osg::Vec3f(0, 1, 0);
    }

    struct GetContainersOwnedByVisitor
    {
        GetContainersOwnedByVisitor(const MWWorld::ConstPtr& owner, std::vector<MWWorld::Ptr>& out)
            : mOwner(owner)
            , mOut(out)
        {
        }

        MWWorld::ConstPtr mOwner;
        std::vector<MWWorld::Ptr>& mOut;

        bool operator()(const MWWorld::Ptr& ptr)
        {
            if (ptr.mRef->isDeleted())
                return true;

            // vanilla Morrowind does not allow to sell items from containers with zero capacity
            if (ptr.getClass().getCapacity(ptr) <= 0.f)
                return true;

            if (ptr.getCellRef().getOwner() == mOwner.getCellRef().getRefId())
                mOut.push_back(ptr);

            return true;
        }
    };

    Ptr World::getOblivionMerchantContainer(const ConstPtr& merchant)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || merchant.isEmpty()
            || merchant.getType() != ESM::REC_NPC_4)
            return {};
        const auto* placement = mStore.get<ESM4::ActorCharacter>().search(merchant.getCellRef().getFormKey());
        if (!placement || placement->mBaseKey != merchant.get<ESM4::Npc>()->mBase->mFormKey
            || placement->mMerchantContainerKey.isNull())
            return {};
        const auto id = ESM::FormKeyResolver(mContentFiles).toFormId(placement->mMerchantContainerKey);
        if (!id) return {};
        const Ptr chest = mWorldModel.getResidentPtr(*id);
        if (chest.isEmpty() || chest.getType() != ESM::REC_CONT4
            || chest.getCellRef().getFormKey() != placement->mMerchantContainerKey
            || chest.getCellRef().getOwner() != merchant.getCellRef().getRefId())
            return {};
        return chest;
    }

    void World::getContainersOwnedBy(const MWWorld::ConstPtr& owner, std::vector<MWWorld::Ptr>& out)
    {
        if (mGameProfile == ESM::GameProfile::Oblivion)
        {
            const Ptr chest = getOblivionMerchantContainer(owner);
            if (!chest.isEmpty()) out.push_back(chest);
            return;
        }
        for (CellStore* cellstore : mWorldScene->getActiveCells())
        {
            GetContainersOwnedByVisitor visitor(owner, out);
            cellstore->forEachType<ESM::Container>(visitor);
        }
    }

    void World::getItemsOwnedBy(const MWWorld::ConstPtr& npc, std::vector<MWWorld::Ptr>& out)
    {
        if (mGameProfile == ESM::GameProfile::Oblivion) return;
        for (CellStore* cellstore : mWorldScene->getActiveCells())
        {
            cellstore->forEach([&](const auto& ptr) {
                if (ptr.getRefData().getBaseNode() && ptr.getCellRef().getOwner() == npc.getCellRef().getRefId())
                    out.push_back(ptr);
                return true;
            });
        }
    }

    bool World::getLOS(const MWWorld::ConstPtr& actor, const MWWorld::ConstPtr& targetActor)
    {
        if (!targetActor.getRefData().isEnabled() || !actor.getRefData().isEnabled())
            return false; // cannot get LOS unless both NPC's are enabled
        if (!targetActor.getRefData().getBaseNode() || !actor.getRefData().getBaseNode())
            return false; // not in active cell

        if (mOblivionCombat && mOblivionCombat->allVisible()
            && actor.getClass().isActor() && targetActor.getClass().isActor())
            return true;
        return mPhysics->getLineOfSight(actor, targetActor);
    }

    float World::getDistToNearestRayHit(const osg::Vec3f& from, const osg::Vec3f& dir, float maxDist, bool includeWater)
    {
        osg::Vec3f to(dir);
        to.normalize();
        to = from + (to * maxDist);

        int collisionTypes
            = MWPhysics::CollisionType_World | MWPhysics::CollisionType_HeightMap | MWPhysics::CollisionType_Door;
        if (includeWater)
        {
            collisionTypes |= MWPhysics::CollisionType_Water;
        }
        MWPhysics::RayCastingResult result
            = mPhysics->castRay(from, to, { MWWorld::Ptr() }, std::vector<MWWorld::Ptr>(), collisionTypes);

        if (!result.mHit)
            return maxDist;
        else
            return (result.mHitPos - from).length();
    }

    void World::enableActorCollision(const MWWorld::Ptr& actor, bool enable)
    {
        MWPhysics::Actor* physicActor = mPhysics->getActor(actor);
        if (physicActor)
            physicActor->enableCollisionBody(enable);
    }

    static std::optional<ESM::Position> searchMarkerPosition(const CellStore& cellStore, std::string_view editorId)
    {
        for (const MWWorld::LiveCellRef<ESM4::Static>& stat4 : cellStore.getReadOnlyEsm4Statics().mList)
        {
            if (Misc::StringUtils::lowerCase(stat4.mBase->mEditorId) == editorId)
                return stat4.mRef.getPosition();
        }
        return std::nullopt;
    }

    static std::optional<ESM::Position> searchPlacedReferencePosition(
        const CellStore& cellStore, std::string_view editorId)
    {
        std::optional<ESM::Position> result;
        cellStore.forEachConst(
            [&](const ConstPtr& ptr) {
                if (Misc::StringUtils::ciEqual(ptr.getCellRef().getEditorId(), editorId))
                {
                    result = ptr.getCellRef().getPosition();
                    return false;
                }
                return true;
            },
            true);
        return result;
    }

    static std::optional<ESM::Position> searchDoorDestInCell(const CellStore& cellStore)
    {
        ESM::RefId cellId = cellStore.getCell()->getId();
        std::vector<const MWWorld::CellRef*> sortedDoors;
        for (const MWWorld::LiveCellRef<ESM::Door>& door : cellStore.getReadOnlyDoors().mList)
        {
            if (!door.mRef.getTeleport())
                continue;
            sortedDoors.push_back(&door.mRef);
        }
        for (const MWWorld::LiveCellRef<ESM4::Door>& door : cellStore.getReadOnlyEsm4Doors().mList)
        {
            if (!door.mRef.getTeleport())
                continue;
            sortedDoors.push_back(&door.mRef);
        }

        // Sort teleporting doors alphabetically, first by ID, then by destination cell to make search consistent
        std::sort(sortedDoors.begin(), sortedDoors.end(), [](const MWWorld::CellRef* lhs, const MWWorld::CellRef* rhs) {
            if (lhs->getRefId() != rhs->getRefId())
                return lhs->getRefId() < rhs->getRefId();

            return lhs->getDestCell() < rhs->getDestCell();
        });

        WorldModel* worldModel = MWBase::Environment::get().getWorldModel();
        for (const MWWorld::CellRef* door : sortedDoors)
        {
            const MWWorld::CellStore& source = worldModel->getCell(door->getDestCell());

            // Find door leading to our current teleport door
            // and use its destination to position inside cell.
            // \note Using _any_ door pointed to the cell,
            // not the one pointed to current door.
            for (const MWWorld::LiveCellRef<ESM::Door>& destDoor : source.getReadOnlyDoors().mList)
            {
                if (cellId == destDoor.mRef.getDestCell())
                {
                    ESM::Position doorDest = destDoor.mRef.getDoorDest();
                    doorDest.rot[0] = doorDest.rot[1] = doorDest.rot[2] = 0;
                    return doorDest;
                }
            }
            for (const MWWorld::LiveCellRef<ESM4::Door>& destDoor : source.getReadOnlyEsm4Doors().mList)
            {
                if (cellId == destDoor.mRef.getDestCell())
                    return destDoor.mRef.getDoorDest();
            }
        }

        return std::nullopt;
    }

    ESM::RefId World::findInteriorPosition(std::string_view name, ESM::Position& pos)
    {
        pos.rot[0] = pos.rot[1] = pos.rot[2] = 0;
        pos.pos[0] = pos.pos[1] = pos.pos[2] = 0;

        const MWWorld::CellStore* cellStore = mWorldModel.findInterior(name);
        if (!cellStore)
            return ESM::RefId();
        ESM::RefId cellId = cellStore->getCell()->getId();

        // The Oblivion tutorial cell has many generic XMarkerHeading records. The
        // authored player marker is the only deterministic, grounded entry point
        // for the first interactive slice; choosing the first generic marker can
        // place the compatibility player in another cell or below geometry.
        if (mGameProfile == ESM::GameProfile::Oblivion && Misc::StringUtils::ciEqual(name, "ImperialDungeon01"))
        {
            if (std::optional<ESM::Position> destPos
                = searchPlacedReferencePosition(*cellStore, "CGPlayerStartMarker"))
            {
                pos = *destPos;
                return cellId;
            }
        }

        if (std::optional<ESM::Position> destPos = searchMarkerPosition(*cellStore, "cocmarkerheading"))
        {
            pos = *destPos;
            return cellId;
        }
        if (std::optional<ESM::Position> destPos = searchDoorDestInCell(*cellStore))
        {
            pos = *destPos;
            return cellId;
        }
        if (std::optional<ESM::Position> destPos = searchMarkerPosition(*cellStore, "xmarkerheading"))
        {
            pos = *destPos;
            return cellId;
        }

        // Fall back to the first static location.
        const MWWorld::CellRefList<ESM4::Static>::List& statics4 = cellStore->getReadOnlyEsm4Statics().mList;
        if (!statics4.empty())
        {
            pos = statics4.begin()->mRef.getPosition();
            pos.rot[0] = pos.rot[1] = pos.rot[2] = 0;
            return cellId;
        }
        const MWWorld::CellRefList<ESM::Static>::List& statics = cellStore->getReadOnlyStatics().mList;
        if (!statics.empty())
        {
            pos = statics.begin()->mRef.getPosition();
            pos.rot[0] = pos.rot[1] = pos.rot[2] = 0;
            return cellId;
        }

        return ESM::RefId();
    }

    ESM::RefId World::findExteriorPosition(std::string_view nameId, ESM::Position& pos)
    {
        pos.rot[0] = pos.rot[1] = pos.rot[2] = 0;

        const MWWorld::CellStore* cellStore = mWorldModel.findCell(nameId);

        if (cellStore != nullptr && !cellStore->isExterior())
            return ESM::RefId();

        if (!cellStore)
        {
            size_t comma = nameId.find(',');
            if (comma != std::string::npos)
            {
                int x, y;
                std::from_chars_result xResult = std::from_chars(nameId.data(), nameId.data() + comma, x);
                std::from_chars_result yResult
                    = std::from_chars(nameId.data() + comma + 1, nameId.data() + nameId.size(), y);
                if (xResult.ec == std::errc::result_out_of_range || yResult.ec == std::errc::result_out_of_range)
                    throw std::runtime_error("Cell coordinates out of range.");
                else if (xResult.ec == std::errc{} && yResult.ec == std::errc{})
                {
                    ESM::RefId worldspace = ESM::Cell::sDefaultWorldspaceId;
                    if (mGameProfile == ESM::GameProfile::Oblivion)
                    {
                        // Oblivion's ordinary exterior grid is the TES4
                        // Tamriel worldspace, not the legacy TES3 default
                        // worldspace used by the coordinate shorthand.
                        // Keep the shorthand stable while selecting the real
                        // ESM4 CELL/PGRD records behind it.
                        if (const std::optional<ESM::FormKey> key = mStore.findEsm4FormKey("Tamriel"))
                        {
                            const ESM::FormKeyResolver resolver(mContentFiles);
                            if (const std::optional<ESM::FormId> id = resolver.toFormId(*key))
                                worldspace = ESM::RefId(*id);
                        }
                    }
                    cellStore = &mWorldModel.getExterior(ESM::ExteriorCellLocation(x, y, worldspace));
                }
                // ignore std::errc::invalid_argument, as this means that name probably refers to a interior cell
                // instead of comma separated coordinates
            }
        }

        if (!cellStore)
            return ESM::RefId();
        const MWWorld::Cell* ext = cellStore->getCell();

        if (std::optional<ESM::Position> destPos = searchMarkerPosition(*cellStore, "cocmarkerheading"))
        {
            pos = *destPos;
            return ext->getId();
        }
        if (std::optional<ESM::Position> destPos = searchMarkerPosition(*cellStore, "xmarkerheading"))
        {
            pos = *destPos;
            return ext->getId();
        }

        int x = ext->getGridX();
        int y = ext->getGridY();
        const osg::Vec2f posFromIndex = indexToPosition(ESM::ExteriorCellLocation(x, y, ext->getWorldSpace()), true);
        pos.pos[0] = posFromIndex.x();
        pos.pos[1] = posFromIndex.y();

        // Note: Z pos will be adjusted by adjustPosition later
        pos.pos[2] = 0;

        return ext->getId();
    }

    void World::enableTeleporting(bool enable)
    {
        mTeleportEnabled = enable;
    }

    bool World::isTeleportingEnabled() const
    {
        return mTeleportEnabled;
    }

    void World::enableLevitation(bool enable)
    {
        mLevitationEnabled = enable;
    }

    bool World::isLevitationEnabled() const
    {
        return mLevitationEnabled;
    }

    void World::reattachPlayerCamera()
    {
        mRendering->rebuildPtr(getPlayerPtr());
    }

    bool World::getGodModeState() const
    {
        return mGodMode;
    }

    bool World::toggleGodMode()
    {
        mGodMode = !mGodMode;

        return mGodMode;
    }

    bool World::toggleScripts()
    {
        mScriptsEnabled = !mScriptsEnabled;
        return mScriptsEnabled;
    }

    bool World::getScriptsEnabled() const
    {
        return mScriptsEnabled;
    }

    void World::loadContentFiles(const Files::Collections& fileCollections, const std::vector<std::string>& content,
        ToUTF8::Utf8Encoder* encoder, Loading::Listener* listener)
    {
        GameContentLoader gameContentLoader;
        EsmLoader esmLoader(mStore, mReaders, encoder, mESMVersions, mRequestedGameProfile);

        gameContentLoader.addLoader(".esm", esmLoader);
        gameContentLoader.addLoader(".esp", esmLoader);
        gameContentLoader.addLoader(".omwgame", esmLoader);
        gameContentLoader.addLoader(".omwaddon", esmLoader);
        gameContentLoader.addLoader(".project", esmLoader);

        OMWScriptsLoader omwScriptsLoader(mStore);
        gameContentLoader.addLoader(".omwscripts", omwScriptsLoader);

        int idx = 0;
        for (const std::string& file : content)
        {
            const Files::MultiDirCollection& col = fileCollections.getCollection(Misc::getFileExtension(file));
            if (col.doesExist(file))
            {
                gameContentLoader.load(col.getPath(file), idx, listener);
            }
            else
            {
                std::string message = "Failed loading " + file + ": the content file does not exist";
                throw std::runtime_error(message);
            }
            idx++;
        }

        mGameProfile = esmLoader.getGameProfile();
        if (mGameProfile == ESM::GameProfile::Auto)
            throw std::runtime_error("Unable to detect a game profile because no ESM content file was loaded");
        Log(Debug::Info) << "Selected game profile: " << ESM::toString(mGameProfile);

        if (const auto v = esmLoader.getMasterFileFormat(); v.has_value() && *v == 0)
            ensureNeededRecords(); // Insert records that may not be present in all versions of master files.
    }

    void World::loadGroundcoverFiles(const Files::Collections& fileCollections,
        const std::vector<std::string>& groundcoverFiles, ToUTF8::Utf8Encoder* encoder, Loading::Listener* listener)
    {
        if (!Settings::groundcover().mEnabled)
            return;

        Log(Debug::Info) << "Loading groundcover:";

        mGroundcoverStore.init(mStore.get<ESM::Static>(), fileCollections, groundcoverFiles, encoder, listener);
    }

    MWWorld::SpellCastState World::startSpellCast(const Ptr& actor)
    {
        if (mGameProfile == ESM::GameProfile::Oblivion)
        {
            Log(Debug::Warning) << "M16 native magic: spell execution is unsupported";
            return MWWorld::SpellCastState::Unsupported;
        }

        MWMechanics::CreatureStats& stats = actor.getClass().getCreatureStats(actor);

        std::string_view message;
        MWWorld::SpellCastState result = MWWorld::SpellCastState::Success;
        bool isPlayer = (actor == getPlayerPtr());

        const ESM::RefId& selectedSpell = stats.getSpells().getSelectedSpell();

        if (!selectedSpell.empty())
        {
            const ESM::Spell* spell = mStore.get<ESM::Spell>().find(selectedSpell);
            int spellCost = MWMechanics::calcSpellCost(*spell);

            // Check mana
            bool godmode = (isPlayer && mGodMode);
            MWMechanics::DynamicStat<float> magicka = stats.getMagicka();
            if (spellCost > 0 && magicka.getCurrent() < spellCost && !godmode)
            {
                message = "#{sMagicInsufficientSP}";
                result = MWWorld::SpellCastState::InsufficientMagicka;
            }

            // If this is a power, check if it was already used in the last 24h
            if (result == MWWorld::SpellCastState::Success && spell->mData.mType == ESM::Spell::ST_Power
                && !stats.getSpells().canUsePower(spell))
            {
                message = "#{sPowerAlreadyUsed}";
                result = MWWorld::SpellCastState::PowerAlreadyUsed;
            }

            if (result == MWWorld::SpellCastState::Success && !godmode)
            {
                // Reduce mana
                magicka.setCurrent(magicka.getCurrent() - spellCost);
                stats.setMagicka(magicka);

                // Reduce fatigue (note that in the vanilla game, both GMSTs are 0, and there's no fatigue loss)
                static const float fFatigueSpellBase
                    = mStore.get<ESM::GameSetting>().find("fFatigueSpellBase")->mValue.getFloat();
                static const float fFatigueSpellMult
                    = mStore.get<ESM::GameSetting>().find("fFatigueSpellMult")->mValue.getFloat();
                MWMechanics::DynamicStat<float> fatigue = stats.getFatigue();
                const float normalizedEncumbrance = actor.getClass().getNormalizedEncumbrance(actor);

                float fatigueLoss = spellCost * (fFatigueSpellBase + normalizedEncumbrance * fFatigueSpellMult);
                fatigue.setCurrent(fatigue.getCurrent() - fatigueLoss);
                stats.setFatigue(fatigue);
            }
        }

        if (isPlayer && result != MWWorld::SpellCastState::Success)
            MWBase::Environment::get().getWindowManager()->messageBox(message);

        return result;
    }

    void World::castSpell(const Ptr& actor, bool scriptedSpell)
    {
        if (mGameProfile == ESM::GameProfile::Oblivion)
        {
            Log(Debug::Warning) << "M16 native magic: spell execution is unsupported";
            return;
        }

        MWMechanics::CreatureStats& stats = actor.getClass().getCreatureStats(actor);

        const bool casterIsPlayer = actor == MWMechanics::getPlayer();
        MWWorld::Ptr target;
        // For scripted spells we should not use hit contact
        if (scriptedSpell)
        {
            if (!casterIsPlayer)
            {
                for (const auto& package : stats.getAiSequence())
                {
                    if (package->getTypeId() == MWMechanics::AiPackageTypeId::Cast)
                    {
                        target = package->getTarget();
                        break;
                    }
                }
            }
        }
        else
        {
            if (casterIsPlayer)
                target = getFocusObject();

            if (target.isEmpty() || !target.getClass().hasToolTip(target))
            {
                // For actor targets, we want to use melee hit contact.
                // This is to give a slight tolerance for errors, especially with creatures like the Skeleton that would
                // be very hard to aim at otherwise.
                // For object targets, we want the detailed shapes (rendering raycast).
                // If we used the bounding boxes for static objects, then we would not be able to target e.g.
                // objects lying on a shelf.
                const float fCombatDistance = mStore.get<ESM::GameSetting>().find("fCombatDistance")->mValue.getFloat();
                target = MWMechanics::getHitContact(actor, fCombatDistance).first;

                if (target.isEmpty())
                {
                    // Get the target using the facing direction from Head node
                    const osg::Vec3f origin = getActorHeadTransform(actor).getTrans();
                    const osg::Quat orient = osg::Quat(actor.getRefData().getPosition().rot[0], osg::Vec3f(-1, 0, 0))
                        * osg::Quat(actor.getRefData().getPosition().rot[2], osg::Vec3f(0, 0, -1));
                    const osg::Vec3f direction = orient * osg::Vec3f(0, 1, 0);
                    const osg::Vec3f dest = origin + direction * getMaxActivationDistance();
                    const MWRender::RenderingManager::RayResult result
                        = mRendering->castRay(origin, dest, true, true, false);
                    if (result.mHit)
                        target = result.mHitObject;
                }
            }
        }

        osg::Vec3f hitPosition = actor.getRefData().getPosition().asVec3();
        if (!target.isEmpty())
        {
            // Touch explosion placement doesn't depend on where the target was "touched".
            // In Morrowind, it's at 0.7 of the actor's AABB height for actors
            // or at 0.7 of the player's height for non-actors if the player is the caster
            // This is probably meant to prevent the explosion from being too far above on large objects
            // but it often puts the explosions way above small objects, so we'll deviate here
            // and use the object's bounds when reasonable (it's $CURRENT_YEAR, we can afford that)
            // Note collision object origin is intentionally not used
            hitPosition = target.getRefData().getPosition().asVec3();
            constexpr float explosionHeight = 0.7f;
            float targetHeight = getHalfExtents(target).z() * 2.f;
            if (!target.getClass().isActor() && casterIsPlayer)
            {
                const float playerHeight = getHalfExtents(actor).z() * 2.f;
                targetHeight = std::min(targetHeight, playerHeight);
            }
            hitPosition.z() += targetHeight * explosionHeight;
        }

        const ESM::RefId& selectedSpell = stats.getSpells().getSelectedSpell();

        MWMechanics::CastSpell cast(actor, target, false, scriptedSpell);
        cast.mHitPosition = hitPosition;

        if (!selectedSpell.empty())
        {
            const ESM::Spell* spell = mStore.get<ESM::Spell>().find(selectedSpell);
            cast.cast(spell);
        }
        else
        {
            MWWorld::ContainerStore& inv = actor.getClass().getContainerStore(actor);
            if (inv.getSelectedEnchantItem() != inv.end())
            {
                const auto& itemPtr = *inv.getSelectedEnchantItem();
                cast.cast(itemPtr);
            }
        }
    }

    void World::launchProjectile(MWWorld::Ptr& actor, MWWorld::Ptr& projectile, const osg::Vec3f& worldPos,
        const osg::Quat& orient, MWWorld::Ptr& bow, float speed, float attackStrength, float attackWindUp)
    {
        // An initial position of projectile can be outside shooter's collision box, so any object between shooter and
        // launch position will be ignored. To avoid this issue, we should check for impact immediately before launch
        // the projectile. So we cast a 1-yard-length ray from shooter to launch position and check if there are
        // collisions in this area.
        // TODO: as a better solutuon we should handle projectiles during physics update, not during world update.
        const osg::Vec3f sourcePos = worldPos + orient * osg::Vec3f(0, -1, 0) * 64.f;

        // For AI actors, get combat targets to use in the ray cast. Only those targets will return a positive hit
        // result.
        std::vector<MWWorld::Ptr> targetActors;
        if (!actor.isEmpty() && actor.getClass().isActor() && actor != MWMechanics::getPlayer())
            actor.getClass().getCreatureStats(actor).getAiSequence().getCombatTargets(targetActors);

        // Check for impact, if yes, handle hit
        MWPhysics::RayCastingResult result = mPhysics->castRay(
            sourcePos, worldPos, { actor }, targetActors, 0xff, MWPhysics::CollisionType_Projectile);

        if (result.mHit)
        {
            MWMechanics::projectileHit(
                actor, result.mHitObject, bow, projectile, result.mHitPos, attackStrength, attackWindUp);
            return;
        }

        // Bail out if the launch position is underwater
        if (isUnderwater(MWMechanics::getPlayer().getCell(), worldPos))
        {
            MWMechanics::projectileHit(actor, Ptr(), bow, projectile, worldPos, attackStrength, attackWindUp);
            mRendering->emitWaterRipple(worldPos);
            return;
        }

        mProjectileManager->launchProjectile(
            actor, projectile, worldPos, orient, bow, speed, attackStrength, attackWindUp);
    }

    void World::launchMagicBolt(
        const ESM::RefId& spellId, const MWWorld::Ptr& caster, const osg::Vec3f& fallbackDirection, ESM::RefNum item)
    {
        mProjectileManager->launchMagicBolt(spellId, caster, fallbackDirection, item);
    }

    void World::updateProjectilesCasters()
    {
        mProjectileManager->updateCasters();
    }

    void World::applyLoopingParticles(const MWWorld::Ptr& ptr) const
    {
        const MWWorld::Class& cls = ptr.getClass();
        if (cls.isActor())
        {
            std::set<ESM::RefId> playing;
            for (const auto& params : cls.getCreatureStats(ptr).getActiveSpells())
            {
                for (const auto& effect : params.getEffects())
                {
                    if (playing.insert(effect.mEffectId).second)
                    {
                        const auto magicEffect = mStore.get<ESM::MagicEffect>().find(effect.mEffectId);
                        if (magicEffect->mData.mFlags & ESM::MagicEffect::ContinuousVfx)
                            MWMechanics::playEffects(ptr, *magicEffect, false);
                    }
                }
            }
        }
    }

    const std::vector<std::string>& World::getContentFiles() const
    {
        return mContentFiles;
    }

    void World::breakInvisibility(const Ptr& actor)
    {
        actor.getClass().getCreatureStats(actor).getActiveSpells().purgeEffect(actor, ESM::MagicEffect::Invisibility);

        // Normally updated once per frame, but here it is kinda important to do it right away.
        MWBase::Environment::get().getMechanicsManager()->updateMagicEffects(actor);
    }

    bool World::useTorches() const
    {
        // If we are in exterior, check the weather manager.
        // In interiors there are no precipitations and sun, so check the ambient
        // Looks like pseudo-exteriors considered as interiors in this case
        MWWorld::CellStore* cell = mPlayer->getPlayer().getCell();
        if (cell->isExterior())
        {
            float hour = getTimeStamp().getHour();
            return mWeatherManager->useTorches(hour);
        }
        else
        {
            const MWWorld::Cell& cellVariant = *cell->getCell();
            uint32_t ambient = cellVariant.getMood().mAmbiantColor;
            int ambientTotal = (ambient & 0xff) + ((ambient >> 8) & 0xff) + ((ambient >> 16) & 0xff);
            return !cell->getCell()->noSleep() && ambientTotal <= 201;
        }
    }

    const osg::Vec4f& World::getSunLightPosition() const
    {
        return mRendering->getSunLightPosition();
    }

    float World::getSunVisibility() const
    {
        return mWeatherManager->getSunVisibility();
    }

    float World::getSunPercentage() const
    {
        return mWeatherManager->getSunPercentage(getTimeStamp().getHour());
    }

    float World::getPhysicsFrameRateDt() const
    {
        return mPhysics->mPhysicsDt;
    }

    bool World::findInteriorPositionInWorldSpace(const MWWorld::CellStore* cell, osg::Vec3f& result)
    {
        if (cell->isExterior())
            return false;

        // Search for a 'nearest' exterior, counting each cell between the starting
        // cell and the exterior as a distance of 1.  Will fail for isolated interiors.
        std::set<ESM::RefId> checkedCells;
        std::set<ESM::RefId> currentCells;
        std::set<ESM::RefId> nextCells;
        nextCells.insert(cell->getCell()->getId());

        while (!nextCells.empty())
        {
            currentCells = nextCells;
            nextCells.clear();
            for (const auto& currentCell : currentCells)
            {
                MWWorld::CellStore& next = mWorldModel.getCell(currentCell);

                // Check if any door in the cell leads to an exterior directly
                for (const MWWorld::LiveCellRef<ESM::Door>& ref : next.getReadOnlyDoors().mList)
                {
                    if (!ref.mRef.getTeleport())
                        continue;

                    if (ref.mRef.getDestCell().is<ESM::ESM3ExteriorCellRefId>())
                    {
                        ESM::Position pos = ref.mRef.getDoorDest();
                        result = pos.asVec3();
                        return true;
                    }
                    else
                    {
                        ESM::RefId dest = ref.mRef.getDestCell();
                        if (!checkedCells.count(dest) && !currentCells.count(dest))
                            nextCells.insert(dest);
                    }
                }

                checkedCells.insert(currentCell);
            }
        }

        // No luck :(
        return false;
    }

    MWWorld::ConstPtr World::getClosestMarker(const MWWorld::ConstPtr& ptr, const ESM::RefId& id)
    {
        if (ptr.getCell()->isExterior())
        {
            return getClosestMarkerFromExteriorPosition(mPlayer->getLastKnownExteriorPosition(), id);
        }

        // Search for a 'nearest' marker, counting each cell between the starting
        // cell and the exterior as a distance of 1.  If an exterior is found, jump
        // to the nearest exterior marker, without further interior searching.
        std::set<ESM::RefId> checkedCells;
        std::set<ESM::RefId> currentCells;
        std::set<ESM::RefId> nextCells;
        MWWorld::ConstPtr closestMarker;

        nextCells.insert(ptr.getCell()->getCell()->getId());
        while (!nextCells.empty())
        {
            currentCells.clear();
            std::swap(currentCells, nextCells);
            for (const auto& cell : currentCells)
            {
                MWWorld::CellStore& next = mWorldModel.getCell(cell);
                checkedCells.insert(cell);

                closestMarker = next.searchConst(id);
                if (!closestMarker.isEmpty())
                {
                    return closestMarker;
                }

                // Check if any door in the cell leads to an exterior directly
                for (const MWWorld::LiveCellRef<ESM::Door>& ref : next.getReadOnlyDoors().mList)
                {
                    if (!ref.mRef.getTeleport())
                        continue;

                    if (ref.mRef.getDestCell().is<ESM::ESM3ExteriorCellRefId>())
                    {
                        osg::Vec3f worldPos = ref.mRef.getDoorDest().asVec3();
                        return getClosestMarkerFromExteriorPosition(worldPos, id);
                    }
                    else
                    {
                        const auto& dest = ref.mRef.getDestCell();
                        if (!checkedCells.contains(dest) && !currentCells.contains(dest))
                            nextCells.insert(dest);
                    }
                }
            }
        }
        return MWWorld::Ptr();
    }

    MWWorld::ConstPtr World::getClosestMarkerFromExteriorPosition(const osg::Vec3f& worldPos, const ESM::RefId& id)
    {
        const ESM::ExteriorCellLocation posIndex = ESM::positionToExteriorCellLocation(worldPos.x(), worldPos.y());

        // Potential optimization: don't scan the entire world for markers and actually do the Todd spiral
        std::vector<Ptr> markers;
        mWorldModel.getExteriorPtrs(id, markers);

        struct MarkerInfo
        {
            Ptr mPtr;
            int mColumn, mRow; // Local coordinates in the valid marker grid
        };
        std::vector<MarkerInfo> validMarkers;
        validMarkers.reserve(markers.size());

        // The idea is to collect all markers that belong to the smallest possible square grid around worldPos
        // They are grouped with their position on that grid's edge where the origin is the SW corner
        int minGridSize = std::numeric_limits<int>::max();
        for (const Ptr& marker : markers)
        {
            const osg::Vec3f markerPos = marker.getRefData().getPosition().asVec3();
            const ESM::ExteriorCellLocation index = ESM::positionToExteriorCellLocation(markerPos.x(), markerPos.y());

            const int deltaX = index.mX - posIndex.mX;
            const int deltaY = index.mY - posIndex.mY;
            const int gridSize = std::max(std::abs(deltaX), std::abs(deltaY)) * 2;
            if (gridSize == 0)
                return marker;

            if (gridSize <= minGridSize)
            {
                if (gridSize < minGridSize)
                {
                    validMarkers.clear();
                    minGridSize = gridSize;
                }
                validMarkers.push_back({ marker, gridSize / 2 + deltaX, gridSize / 2 + deltaY });
            }
        }

        ConstPtr closestMarker;
        if (validMarkers.empty())
            return closestMarker;
        if (validMarkers.size() == 1)
            return validMarkers[0].mPtr;

        // All the markers are on the edge of the grid
        // Break ties by picking the earliest marker on SW -> SE -> NE -> NW -> SW path
        int earliestDistance = std::numeric_limits<int>::max();
        for (const MarkerInfo& marker : validMarkers)
        {
            int distance = 0;
            if (marker.mRow == 0) // South edge (plus SW and SE corners)
                distance = marker.mColumn;
            else if (marker.mColumn == minGridSize) // East edge and NE corner
                distance = minGridSize + marker.mRow;
            else if (marker.mRow == minGridSize) // North edge and NW corner
                distance = minGridSize * 3 - marker.mColumn;
            else // West edge
                distance = minGridSize * 4 - marker.mRow;
            if (distance < earliestDistance)
            {
                closestMarker = marker.mPtr;
                earliestDistance = distance;
            }
        }
        return closestMarker;
    }

    bool World::restOblivionHour(bool sleeping)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion)
            return false;
        if (!mOblivionCombat)
            throw std::logic_error("native rest requires the native actor authority");
        if (isPlayerInJail())
            throw std::logic_error("native jail sentence requires its dedicated transition");
        mOblivionCombat->getPlayerValue(8); // Never silently skip an unregistered Player.
        const float timeScale = mTimeManager->getGameTimeScale();
        if (!std::isfinite(timeScale))
            throw std::invalid_argument("native hourly rest requires a finite time scale");
        // Compute without publishing: resources and every completed actor time
        // must commit together. The native setter resets overflow/nonfinite
        // division results, but retains a finite negative clock.
        const float nextManagerTime = ESM4::actorManagerTimeAfterHour(mOblivionCombat->actorManagerTime(), timeScale);
        const auto frameSettings = resolveOblivionFrameSettings(mStore);
        const MWMechanics::OblivionRestorationSettings settings{
            frameSettings.mMagicka, frameSettings.mFatigue.mRegeneration, frameSettings.mFatigue.mPlayerBase};
        const auto player = getPlayerPtr();
        const bool chargen = getGlobalInt(Globals::sCharGenState) > 0;
        const bool dispatchActors = !chargen && MWBase::Environment::get().getMechanicsManager()->isAIActive();
        const auto playerPosition = player.getRefData().getPosition().asVec3();
        const float range = Settings::game().mActorsProcessingRange;
        std::map<ESM::FormKey, Ptr> residents;
        // Disabled actors may still reside in a loaded cell after leaving the public registry.
        for (const auto& ptr : mWorldModel.getResidentPtrs())
            if (ptr != player && mOblivionCombat->findActorValues(ptr.getCellRef().getFormKey()))
                residents.emplace(ptr.getCellRef().getFormKey(), ptr);
        std::map<ESM::FormKey, const ESM4::RuntimeReferenceState*> savedReferences;
        if (mOblivionRuntimeState)
            for (const auto& reference : mOblivionRuntimeState->mReferences)
                savedReferences.emplace(reference.mKey, &reference);

        ESM4::RuntimeState snapshot;
        mOblivionCombat->capture(snapshot);
        std::vector<MWMechanics::OblivionActorRestoration> updates;
        std::vector<Ptr> projections;
        for (const auto& values : snapshot.mNativeActorValues)
        {
            MWMechanics::OblivionActorRestoration update{values.mActor, {}};
            if (values.mOwner == ESM4::ActorValueOwner::Player)
            {
                update.mUpdates.push_back({3600.f, true, false});
                // Ordinary rest restores Player resources even during chargen
                // or with AI disabled, then invokes the common +368 update.
                update.mUpdates.push_back({mOblivionCombat->elapsedSinceActorUpdate(values.mActor, nextManagerTime),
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
                else if (const auto saved = savedReferences.find(values.mActor); saved != savedReferences.end())
                {
                    if (!saved->second->mEnabled || saved->second->mDeleted)
                        continue;
                }
                else
                    throw std::invalid_argument("native rest has no reference state for unloaded actor");
                // The ordinary actor update runs even for distant actors. The
                // High dispatcher additionally restores H/M/F for two seconds.
                // No native casting item exists before M16's effect integration.
                update.mUpdates.push_back({mOblivionCombat->elapsedSinceActorUpdate(values.mActor, nextManagerTime),
                    sleeping, false});
                if (high)
                    update.mUpdates.push_back({2.f, true, false});
            }
            if (!update.mUpdates.empty())
                updates.push_back(std::move(update));
        }
        mOblivionCombat->restoreResourceBatch(*mPlayer, updates, projections, settings, nextManagerTime);
        // Each admitted Charm lasts30 simulation seconds; a completed ordinary
        // hour expires it without touching permanent script disposition changes.
        if (mOblivionRuntimeState)
            for (auto& reference : mOblivionRuntimeState->mReferences)
                std::erase_if(reference.mCustomState,
                    [](const auto& entry) { return entry.first.starts_with("native.charm."); });
        advanceTime(1);
        if (mOblivionAi && MWBase::Environment::get().getMechanicsManager()->isAIActive())
            mOblivionAi->fastForward(1.f);
        return true;
    }

    void World::rest(double hours)
    {
        mWorldModel.forEachLoadedCellStore([hours](CellStore& store) { store.rest(hours); });
    }

    void World::rechargeItems(float duration, bool activeOnly)
    {
        MWWorld::Ptr player = getPlayerPtr();
        player.getClass().getInventoryStore(player).rechargeItems(duration);

        if (activeOnly)
        {
            for (auto& cell : mWorldScene->getActiveCells())
            {
                cell->recharge(duration);
            }
        }
        else
            mWorldModel.forEachLoadedCellStore([duration](CellStore& store) { store.recharge(duration); });
    }

    void World::teleportToClosestMarker(const MWWorld::Ptr& ptr, const ESM::RefId& id)
    {
        MWWorld::ConstPtr closestMarker = getClosestMarker(ptr, id);

        if (closestMarker.isEmpty())
        {
            Log(Debug::Warning) << "Failed to teleport: no closest marker found";
            return;
        }

        ESM::RefId cellId = closestMarker.mCell->getCell()->getId();

        MWWorld::ActionTeleport action(cellId, closestMarker.getRefData().getPosition(), false);
        action.execute(ptr);
    }

    void World::updateWeather(float duration, bool paused)
    {
        bool isExterior = isCellExterior() || isCellQuasiExterior();
        if (mPlayer->wasTeleported())
        {
            mPlayer->setTeleported(false);

            const ESM::RefId& playerRegion = getPlayerPtr().getCell()->getCell()->getRegion();
            mWeatherManager->playerTeleported(playerRegion, isExterior);
        }

        const TimeStamp time = getTimeStamp();
        mWeatherManager->update(duration, paused, time, isExterior);
    }

    struct AddDetectedReferenceVisitor
    {
        std::vector<Ptr>& mOut;
        Ptr mDetector;
        float mSquaredDist;
        World::DetectionType mType;
        const MWWorld::ESMStore& mStore;

        bool operator()(const MWWorld::Ptr& ptr)
        {
            if ((ptr.getRefData().getPosition().asVec3() - mDetector.getRefData().getPosition().asVec3()).length2()
                >= mSquaredDist)
                return true;

            if (!ptr.getRefData().isEnabled() || ptr.mRef->isDeleted())
                return true;

            // Consider references inside containers as well (except if we are looking for a Creature, they cannot be in
            // containers)
            bool isContainer = ptr.getClass().getType() == ESM::Container::sRecordId;
            if (mType != World::Detect_Creature && (ptr.getClass().isActor() || isContainer))
            {
                // but ignore containers without resolved content
                if (isContainer && ptr.getRefData().getCustomData() == nullptr)
                {
                    for (const auto& containerItem : ptr.get<ESM::Container>()->mBase->mInventory.mList)
                    {
                        if (containerItem.mCount)
                        {
                            try
                            {
                                ManualRef ref(mStore, containerItem.mItem, containerItem.mCount);
                                if (needToAdd(ref.getPtr(), mDetector))
                                {
                                    mOut.push_back(ptr);
                                    return true;
                                }
                            }
                            catch (const std::exception& e)
                            {
                                Log(Debug::Warning)
                                    << "Failed to process container item " << containerItem.mItem << ": " << e.what();
                            }
                        }
                    }
                    return true;
                }

                MWWorld::ContainerStore& store = ptr.getClass().getContainerStore(ptr);
                {
                    for (MWWorld::ContainerStoreIterator it = store.begin(); it != store.end(); ++it)
                    {
                        if (needToAdd(*it, mDetector))
                        {
                            mOut.push_back(ptr);
                            return true;
                        }
                    }
                }
            }

            if (needToAdd(ptr, mDetector))
                mOut.push_back(ptr);

            return true;
        }

        bool needToAdd(const MWWorld::Ptr& ptr, const MWWorld::Ptr& detector)
        {
            if (mType == World::Detect_Creature)
            {
                // If in werewolf form, this detects only NPCs, otherwise only creatures
                if (detector.getClass().isNpc() && detector.getClass().getNpcStats(detector).isWerewolf())
                {
                    if (ptr.getClass().getType() != ESM::NPC::sRecordId)
                        return false;
                }
                else if (ptr.getClass().getType() != ESM::Creature::sRecordId)
                    return false;

                if (ptr.getClass().getCreatureStats(ptr).isDead())
                    return false;
            }
            if (mType == World::Detect_Key && !ptr.getClass().isKey(ptr))
                return false;
            if (mType == World::Detect_Enchantment && ptr.getClass().getEnchantment(ptr).empty())
                return false;
            return true;
        }
    };

    void World::listDetectedReferences(const Ptr& ptr, std::vector<Ptr>& out, DetectionType type)
    {
        const MWMechanics::MagicEffects& effects = ptr.getClass().getCreatureStats(ptr).getMagicEffects();
        float dist = 0;
        if (type == World::Detect_Creature)
            dist = effects.getOrDefault(ESM::MagicEffect::DetectAnimal).getMagnitude();
        else if (type == World::Detect_Key)
            dist = effects.getOrDefault(ESM::MagicEffect::DetectKey).getMagnitude();
        else if (type == World::Detect_Enchantment)
            dist = effects.getOrDefault(ESM::MagicEffect::DetectEnchantment).getMagnitude();

        if (!dist)
            return;

        dist = feetToGameUnits(dist);

        AddDetectedReferenceVisitor visitor{ out, ptr, dist * dist, type, mStore };

        for (CellStore* cellStore : mWorldScene->getActiveCells())
        {
            cellStore->forEach(visitor);
        }
    }

    float World::feetToGameUnits(float feet)
    {
        // Original engine rounds size upward
        static const float unitsPerFoot = std::ceil(Constants::UnitsPerFoot);
        return feet * unitsPerFoot;
    }

    MWWorld::Ptr World::getPlayerPtr()
    {
        return mPlayer ? mPlayer->getPlayer() : MWWorld::Ptr{};
    }

    MWWorld::ConstPtr World::getPlayerConstPtr() const
    {
        return mPlayer ? mPlayer->getConstPlayer() : MWWorld::ConstPtr{};
    }

    void World::updateDialogueGlobals()
    {
        MWWorld::Ptr player = getPlayerPtr();
        int bounty = player.getClass().getNpcStats(player).getBounty();
        int playerGold = player.getClass().getContainerStore(player).count(ContainerStore::sGoldId);

        static float fCrimeGoldDiscountMult
            = mStore.get<ESM::GameSetting>().find("fCrimeGoldDiscountMult")->mValue.getFloat();
        static float fCrimeGoldTurnInMult
            = mStore.get<ESM::GameSetting>().find("fCrimeGoldTurnInMult")->mValue.getFloat();

        int discount = static_cast<int>(bounty * fCrimeGoldDiscountMult);
        int turnIn = static_cast<int>(bounty * fCrimeGoldTurnInMult);

        if (bounty > 0)
        {
            discount = std::max(1, discount);
            turnIn = std::max(1, turnIn);
        }

        mGlobalVariables[Globals::sPCHasCrimeGold].setInteger((bounty <= playerGold) ? 1 : 0);

        mGlobalVariables[Globals::sPCHasGoldDiscount].setInteger((discount <= playerGold) ? 1 : 0);
        mGlobalVariables[Globals::sCrimeGoldDiscount].setInteger(discount);

        mGlobalVariables[Globals::sCrimeGoldTurnIn].setInteger(turnIn);
        mGlobalVariables[Globals::sPCHasTurnIn].setInteger((turnIn <= playerGold) ? 1 : 0);
    }

    void World::confiscateStolenItems(const Ptr& ptr)
    {
        MWWorld::ConstPtr prisonMarker = getClosestMarker(ptr, ESM::RefId::stringRefId("prisonmarker"));
        if (prisonMarker.isEmpty())
        {
            Log(Debug::Warning) << "Failed to confiscate items: no closest prison marker found.";
            return;
        }
        ESM::RefId prisonName = prisonMarker.getCellRef().getDestCell();
        if (prisonName.empty())
        {
            Log(Debug::Warning) << "Failed to confiscate items: prison marker not linked to prison interior";
            return;
        }
        MWWorld::CellStore& prison = mWorldModel.getCell(prisonName);

        MWWorld::Ptr closestChest = prison.search(ESM::RefId::stringRefId("stolen_goods"));
        if (!closestChest.isEmpty()) // Found a close chest
        {
            MWBase::Environment::get().getMechanicsManager()->confiscateStolenItems(ptr, closestChest);
        }
        else
            Log(Debug::Warning) << "Failed to confiscate items: no stolen_goods container found";
    }

    void World::goToJail()
    {
        if (mGameProfile == ESM::GameProfile::Oblivion)
            throw std::logic_error("TES4 custody cannot use the TES3 jail transition");
        const MWWorld::Ptr player = getPlayerPtr();
        if (!mGoToJail)
        {
            // Reset bounty and forget the crime now, but don't change cell yet (the player should be able to read the
            // dialog text first)
            mGoToJail = true;
            mPlayerInJail = true;

            int bounty = player.getClass().getNpcStats(player).getBounty();
            player.getClass().getNpcStats(player).setBounty(0);
            mPlayer->recordCrimeId();
            confiscateStolenItems(player);

            static int iDaysinPrisonMod = mStore.get<ESM::GameSetting>().find("iDaysinPrisonMod")->mValue.getInteger();
            mDaysInPrison = std::max(1, bounty / iDaysinPrisonMod);

            return;
        }
        else
        {
            if (MWBase::Environment::get().getMechanicsManager()->isAttackPreparing(player))
            {
                player.getClass().getCreatureStats(player).setAttackingOrSpell(false);
            }

            mPlayer->setDrawState(MWMechanics::DrawState::Nothing);
            mGoToJail = false;

            MWBase::Environment::get().getWindowManager()->removeGuiMode(MWGui::GM_Dialogue);

            MWBase::Environment::get().getWindowManager()->goToJail(mDaysInPrison);
        }
    }

    bool World::isPlayerInJail() const
    {
        if (mGameProfile == ESM::GameProfile::Oblivion && mOblivionCombat)
            return std::any_of(mOblivionCombat->crimeContracts().mJails.begin(),
                mOblivionCombat->crimeContracts().mJails.end(), [&](const auto& jail) {
                    return jail.mPhase == ESM4::JailPhase::Serving
                        && (ESM4::runtimeReferenceKey(jail.mActor) == ESM::FormKey::dynamic("player", 1)
                            || (mOblivionRuntimeState && ESM4::runtimeReferenceKey(jail.mActor)
                                == ESM4::runtimeReferenceKey(mOblivionRuntimeState->mPlayer.mReference)));
                });
        return mPlayerInJail;
    }

    void World::setPlayerTraveling(bool traveling)
    {
        mPlayerTraveling = traveling;
    }

    bool World::isPlayerTraveling() const
    {
        return mPlayerTraveling;
    }

    float World::getTerrainHeightAt(const osg::Vec3f& worldPos, ESM::RefId worldspace) const
    {
        return mRendering->getTerrainHeightAt(worldPos, worldspace);
    }

    osg::Vec3f World::getHalfExtents(const ConstPtr& object, bool rendering) const
    {
        if (!object.getClass().isActor())
            return mRendering->getHalfExtents(object);

        // Handle actors separately because of bodyparts
        if (rendering)
            return mPhysics->getRenderingHalfExtents(object);
        else
            return mPhysics->getHalfExtents(object);
    }

    std::filesystem::path World::exportSceneGraph(const Ptr& ptr)
    {
        auto file = mUserDataPath / "openmw.osgt";
        if (!ptr.isEmpty())
        {
            mRendering->pagingBlacklistObject(mStore.find(ptr.getCellRef().getRefId()), ptr);
            mWorldScene->removeFromPagedRefs(ptr);
        }
        mRendering->exportSceneGraph(ptr, file, "Ascii");
        return file;
    }

    void World::spawnRandomCreature(const ESM::RefId& creatureList)
    {
        const ESM::CreatureLevList* list = mStore.get<ESM::CreatureLevList>().find(creatureList);

        static int iNumberCreatures = mStore.get<ESM::GameSetting>().find("iNumberCreatures")->mValue.getInteger();
        int numCreatures = 1 + Misc::Rng::rollDice(iNumberCreatures, mPrng); // [1, iNumberCreatures]

        for (int i = 0; i < numCreatures; ++i)
        {
            const ESM::RefId& selectedCreature = MWMechanics::getLevelledItem(list, true, mPrng);
            if (selectedCreature.empty())
                continue;

            MWWorld::ManualRef ref(mStore, selectedCreature, 1);

            safePlaceObject(ref.getPtr(), getPlayerPtr(), getPlayerPtr().getCell(), 0, 220.f);
        }
    }

    void World::spawnEffect(VFS::Path::NormalizedView model, const std::string& textureOverride,
        const osg::Vec3f& worldPos, float scale, bool isMagicVFX, bool useAmbientLight, std::string_view effectId,
        bool loop)
    {
        mRendering->spawnEffect(model, textureOverride, worldPos, scale, isMagicVFX, useAmbientLight, effectId, loop);
    }

    void World::removeEffect(std::string_view effectId)
    {
        mRendering->removeEffect(effectId);
    }

    struct ResetActorsVisitor
    {
        World& mWorld;

        bool operator()(const Ptr& ptr)
        {
            if (ptr.getClass().isActor() && ptr.getCellRef().hasContentFile())
            {
                if (ptr.getCell()->movedHere(ptr))
                    return true;

                const ESM::Position& origPos = ptr.getCellRef().getPosition();
                mWorld.moveObject(ptr, origPos.asVec3());
                mWorld.rotateObject(ptr, origPos.asRotationVec3());
                ptr.getClass().adjustPosition(ptr, true);
            }
            return true;
        }
    };

    void World::resetActors()
    {
        for (CellStore* cellstore : mWorldScene->getActiveCells())
        {
            ResetActorsVisitor visitor{ *this };
            cellstore->forEach(visitor);
        }
    }

    bool World::isWalkingOnWater(const ConstPtr& actor) const
    {
        const MWPhysics::Actor* physicActor = mPhysics->getActor(actor);
        if (physicActor && physicActor->isWalkingOnWater())
            return true;
        return false;
    }

    osg::Vec3f World::aimToTarget(const ConstPtr& actor, const ConstPtr& target, bool isRangedCombat)
    {
        osg::Vec3f weaponPos = actor.getRefData().getPosition().asVec3();
        float heightRatio = isRangedCombat ? 2.f * Constants::TorsoHeight : 1.f;
        weaponPos.z() += mPhysics->getHalfExtents(actor).z() * heightRatio;
        osg::Vec3f targetPos = mPhysics->getCollisionObjectPosition(target);
        return (targetPos - weaponPos);
    }

    namespace
    {
        void preload(MWWorld::Scene* scene, const ESMStore& store, const ESM::RefId& obj)
        {
            if (obj.empty())
                return;
            try
            {
                MWWorld::ManualRef ref(store, obj);
                std::string model = ref.getPtr().getClass().getCorrectedModel(ref.getPtr());
                if (!model.empty())
                    scene->preload(model, ref.getPtr().getClass().useAnim());
            }
            catch (const std::exception& e)
            {
                Log(Debug::Warning) << "Failed to preload scene object " << obj << ": " << e.what();
            }
        }
    }

    void World::preloadEffects(const ESM::EffectList* effectList)
    {
        for (const ESM::IndexedENAMstruct& effectInfo : effectList->mList)
        {
            const ESM::MagicEffect* effect = mStore.get<ESM::MagicEffect>().find(effectInfo.mData.mEffectID);

            if (MWMechanics::isSummoningEffect(effectInfo.mData.mEffectID))
            {
                preload(mWorldScene.get(), mStore, ESM::RefId::stringRefId("VFX_Summon_Start"));
                preload(mWorldScene.get(), mStore, MWMechanics::getSummonedCreature(effectInfo.mData.mEffectID));
            }

            preload(mWorldScene.get(), mStore, effect->mCasting);
            preload(mWorldScene.get(), mStore, effect->mHit);

            if (effectInfo.mData.mArea > 0)
                preload(mWorldScene.get(), mStore, effect->mArea);
            if (effectInfo.mData.mRange == ESM::RT_Target)
                preload(mWorldScene.get(), mStore, effect->mBolt);
        }
    }

    DetourNavigator::Navigator* World::getNavigator() const
    {
        return mNavigator.get();
    }

    void World::updateActorPath(const MWWorld::ConstPtr& actor, const std::deque<osg::Vec3f>& path,
        const DetourNavigator::AgentBounds& agentBounds, const osg::Vec3f& start, const osg::Vec3f& end) const
    {
        mRendering->updateActorPath(actor, path, agentBounds, start, end);
    }

    void World::removeActorPath(const MWWorld::ConstPtr& actor) const
    {
        mRendering->removeActorPath(actor);
    }

    void World::setNavMeshNumberToRender(const std::size_t value)
    {
        mRendering->setNavMeshNumber(value);
    }

    DetourNavigator::AgentBounds World::getPathfindingAgentBounds(const MWWorld::ConstPtr& actor) const
    {
        const MWPhysics::Actor* physicsActor = mPhysics->getActor(actor);
        if (physicsActor == nullptr || !actor.isInCell() || actor.getCell()->isExterior())
            return DetourNavigator::AgentBounds{ Settings::game().mActorCollisionShapeType,
                Settings::game().mDefaultActorPathfindHalfExtents };
        else
            return DetourNavigator::AgentBounds{ physicsActor->getCollisionShapeType(),
                physicsActor->getHalfExtents() };
    }

    bool World::hasCollisionWithDoor(
        const MWWorld::ConstPtr& door, const osg::Vec3f& position, const osg::Vec3f& destination) const
    {
        const auto object = mPhysics->getObject(door);

        if (!object)
            return false;

        btVector3 aabbMin;
        btVector3 aabbMax;
        object->getShapeInstance()->mCollisionShape->getAabb(btTransform::getIdentity(), aabbMin, aabbMax);

        const auto toLocal = object->getTransform().inverse();
        const auto localFrom = toLocal(Misc::Convert::toBullet(position));
        const auto localTo = toLocal(Misc::Convert::toBullet(destination));

        btScalar hitDistance = 1;
        btVector3 hitNormal;
        return btRayAabb(localFrom, localTo, aabbMin, aabbMax, hitDistance, hitNormal);
    }

    bool World::isAreaOccupiedByOtherActor(const MWWorld::ConstPtr& actor, const osg::Vec3f& position) const
    {
        const osg::Vec3f halfExtents = getPathfindingAgentBounds(actor).mHalfExtents;
        const float maxHalfExtent = std::max(halfExtents.x(), std::max(halfExtents.y(), halfExtents.z()));
        return mPhysics->isAreaOccupiedByOtherActor(actor.mRef, position, 2 * maxHalfExtent);
    }

    void World::reportStats(unsigned int frameNumber, osg::Stats& stats) const
    {
        DetourNavigator::reportStats(mNavigator->getStats(), frameNumber, stats);
        mPhysics->reportStats(frameNumber, stats);
        mWorldScene->reportStats(frameNumber, stats);
    }

    std::vector<MWWorld::Ptr> World::getAll(const ESM::RefId& id)
    {
        return mWorldModel.getAll(id);
    }

    Misc::Rng::Generator& World::getPrng()
    {
        return mPrng;
    }

    MWRender::PostProcessor* World::getPostProcessor()
    {
        return mRendering->getPostProcessor();
    }

    void World::setActorActive(const MWWorld::Ptr& ptr, bool value)
    {
        if (MWPhysics::Actor* const actor = mPhysics->getActor(ptr))
            actor->setActive(value);
    }
}
