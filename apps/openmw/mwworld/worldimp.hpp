#ifndef GAME_MWWORLD_WORLDIMP_H
#define GAME_MWWORLD_WORLDIMP_H

#include "contentsetup.hpp"
#include "equipmentnotification.hpp"
#include <osg/Timer>
#include <osg/Vec2f>
#include <osg/ref_ptr>

#include <array>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include <components/debug/debuglog.hpp>
#include <components/esm3/readerscache.hpp>
#include <components/esm/gameprofile.hpp>
#include <components/esm4/actorvalues.hpp>
#include <components/esm4/physicalblendsettings.hpp>
#include <components/misc/rng.hpp>
#include <components/settings/settings.hpp>
#include <components/vfs/pathutil.hpp>

#include "../mwbase/world.hpp"

#include "contentloader.hpp"
#include "esmstore.hpp"
#include "globals.hpp"
#include "groundcoverstore.hpp"
#include "localscripts.hpp"
#include "ptr.hpp"
#include "scene.hpp"
#include "timestamp.hpp"
#include "worldmodel.hpp"
namespace MWWorld { struct OblivionVisualAbility; }

namespace Nif { struct NiTransform; }
namespace NifBullet
{
    enum class RagdollNativeKnockdownBlendDisposition;
    enum class RagdollNativeHitBlendDisposition;
    struct ActorRagdollDefinition;
    struct RagdollInternalCollisionFilter;
    struct RagdollNativeGetUpNodeResult;
}

namespace osg
{
    class Group;
    class Stats;
}

namespace osgViewer
{
    class Viewer;
}

namespace Resource
{
    class ResourceSystem;
}

namespace SceneUtil
{
    class WorkQueue;
    class UnrefQueue;
}

namespace ESM
{
    struct Miscellaneous;
    struct Book;
    struct Position;
    class RefId;
}

namespace ESM
{
    struct WeatherState;
    struct ProjectileState;
    struct MagicBoltState;
}

namespace Debug { struct EventRecorder; }

namespace ESM4
{
    struct Book;
    struct Cell;
    struct Key;
    struct ActorFaction;
    enum class FactionFlag : std::uint8_t;
    enum class ActorDrawState : std::uint8_t;
    enum class MeleeReactionKind : std::uint8_t;
    struct RuntimeInventoryItem;
    struct RuntimeReferenceState;
    struct RuntimeActorDeathEvent;
    struct RuntimeActorRagdoll;
    struct RuntimeLooseWeapon;
    struct RuntimePlayerFurniture;
    struct RuntimeState;
    struct PhysicalFrameResult;
}

namespace Files
{
    class Collections;
}

namespace MWRender
{
    class SkyManager;
    class Animation;
    class NativeIdleResourceCache;
    class Camera;
    class PostProcessor;
    class Objects;
}

namespace ToUTF8
{
    class Utf8Encoder;
}

namespace MWPhysics
{
    class Object;
    class PhysicsSystem;
}

namespace MWMechanics
{
    struct OblivionPhysicalContactDeltas;
    class OblivionAiService;
    class OblivionSavedReferenceIndex;
    class OblivionCombatService;
}

namespace MWWorld
{
    struct OblivionPhysicalDownRequest;
    struct OblivionPhysicalHitBlendRequest;
    struct OblivionPhysicalHitVelocityRequest;
    struct OblivionFurnitureResources;
    struct LockpickRequest;
    struct LockpickResult;
    enum class OblivionInteractionKind;
    class DateTimeManager;
    class InventoryStore;
    class WeatherManager;
    class Player;
    class ProjectileManager;
    struct EquippedWeaponDrop;
    struct OblivionNativeIdleSelection;

    /// \brief The game world and its visual representation

    class World final : public MWBase::World
    {
        friend class OblivionScriptManager;
        friend class MWMechanics::OblivionAiService;
        friend bool oblivionPlayerHasDoorOwnershipClaim(World& world, const ConstPtr& door, const Ptr& actor);
    public:
        // Simulation archive under construction for the full load transaction.
        // Callers stop external users and select matching mechanics/Lua/UI/sound owners.
        // Retire candidate Scene before restore, outgoing Scene before discard, and external
        // controllers/widgets before owner destruction. Selection retains actual owners.
        class RetainedSimulation
        {
            friend class World;
            struct Data;
            std::unique_ptr<Data> mData;
            explicit RetainedSimulation(std::unique_ptr<Data> data);
        public:
            ~RetainedSimulation();
            RetainedSimulation(RetainedSimulation&&) noexcept;
            RetainedSimulation& operator=(RetainedSimulation&&) noexcept;
            RetainedSimulation(const RetainedSimulation&) = delete;
            bool detach() noexcept;
            void prepareExchange();
            bool exchange() noexcept;
            bool clearSelectedScene();
            bool restore() noexcept;
            void discard() noexcept;
        };
        RetainedSimulation retainSimulation();

        /// Empty backend candidate for the load transaction. Preparation/cancellation preserves
        /// the original backend. Exchange requires stopped viewer threads and external actor/Lua
        /// users; the caller must select matching cells, Player and managers before resuming them.
        /// Retire a loaded scene while its matching simulation and external managers are selected,
        /// before switching away from it. Cancellation restores the original backend; discard
        /// keeps the incoming backend after the caller has retired the outgoing scene.
        class PreparedBackend
        {
            friend class World;
            struct Data;
            std::unique_ptr<Data> mData;
            explicit PreparedBackend(std::unique_ptr<Data> data);
        public:
            ~PreparedBackend();
            PreparedBackend(PreparedBackend&&) noexcept;
            PreparedBackend& operator=(PreparedBackend&&) noexcept;
            PreparedBackend(const PreparedBackend&) = delete;
            bool ready() const noexcept;
            bool canCancel() const noexcept;
            bool exchange() noexcept;
            bool clearSelectedScene();
            bool discard() noexcept;
            void cancel() noexcept;
        };
        PreparedBackend prepareBackend();
    private:
        struct BackendConfiguration;
        std::shared_ptr<BackendConfiguration> mBackendConfiguration;
        PreparedBackend::Data* mPreparedBackend = nullptr;
        void rememberBackendConfiguration(Debug::Level maxRecastLogLevel, osgViewer::Viewer* viewer,
            osg::ref_ptr<osg::Group> rootNode, SceneUtil::WorkQueue* workQueue, SceneUtil::UnrefQueue& unrefQueue);
        void cancelPreparedBackend() noexcept;
        void destroyRetainedBackends() noexcept;
        // A staged load may outlive its world. Teardown must retire the
        // selected backend before releasing the detached data it references.
        struct SimulationLease
        {
            explicit SimulationLease(std::optional<PreparedBackend> backend) : mBackend(std::move(backend)) {}
            virtual void ownerDestroyed() noexcept = 0;
            std::optional<PreparedBackend> mBackend;
            bool mDetached = false;

        protected:
            ~SimulationLease() = default;
        };
        SimulationLease* mRetainedSimulation = nullptr;
        struct RuntimeFields;
        void swapRuntimeFields(RuntimeFields& fields) noexcept;
        void releaseSimulationUsers() noexcept;
        ESM4::RuntimeReferenceState* adoptOblivionActorLife(const Ptr& actor);
        Resource::ResourceSystem* mResourceSystem;

        ESM::ReadersCache mReaders;
        MWWorld::ESMStore mStore;
        GroundcoverStore mGroundcoverStore;
        LocalScripts mLocalScripts;
        MWWorld::Globals mGlobalVariables;
        Misc::Rng::Generator mPrng;
        WorldModel mWorldModel;
        std::vector<int> mESMVersions; // the versions of esm files
        ContentSetup mContentSetup;
        ESM::GameProfile mRequestedGameProfile;
        ESM::GameProfile mGameProfile = ESM::GameProfile::Auto;
        struct PreparedOblivionServices;
        // The load module supplies destruction along with the opaque service bundle.
        using PreparedServicesPtr = std::unique_ptr<PreparedOblivionServices, void (*)(PreparedOblivionServices*)>;
        const ESM4::RuntimeReferenceState* findOblivionSavedReference(const ESM::FormKey& key) const;
        ESM4::RuntimeReferenceState* findOblivionSavedReference(const ESM::FormKey& key);
        bool mUpdatingOblivionBoundEquipment = false;
        bool mSynchronizingOblivionEnableParents = false;
        using EnableChildren = std::map<ESM::FormKey, std::vector<std::pair<ESM::FormKey, bool>>>;
        std::optional<EnableChildren> mOblivionEnableChildren;
        static void setOblivionSavedReferenceEnabled(ESM4::RuntimeReferenceState& reference, bool enabled);
        void propagateOblivionEnableChange(const ESM::FormKey& root, bool value);
        void normalizeOblivionEnableParents(ESM4::RuntimeState& state) const;
        void discardReplacedOblivionReferences(ESM4::RuntimeState& state) const;
        using NativeAnimatedReferenceStates = std::map<ESM::FormKey, ESM4::RuntimeActorRagdoll>;
        std::shared_ptr<const NativeAnimatedReferenceStates> mOblivionAnimatedReferenceStates;
        ESM4::RuntimeReferenceState captureOblivionLiveReference(const ConstPtr& ptr,
            const ESM::FormKeyResolver& resolver, const ESM4::RuntimeReferenceState* previous = nullptr) const;
        void captureOblivionAnimatedReferenceState(ESM4::RuntimeState& state) const;
        void validateOblivionAnimatedReferenceState(const ESM4::RuntimeState& state) const;
        void updateOblivionAnimatedReference(const Ptr& ptr);
        void synchronizeOblivionAnimatedReferencePoses();
        void processOblivionTrapContacts();
        using NativeLooseWeaponStates = std::map<ESM::FormKey, ESM4::RuntimeLooseWeapon>;
        // Immutable retained projection also identifies the cache version to
        // detached scene admissions across reentrant callbacks.
        std::shared_ptr<const NativeLooseWeaponStates> mOblivionLooseWeaponStates;
        std::shared_ptr<const OblivionFurnitureResources> chooseOblivionChairMarker(
            const Ptr& furniture, const Ptr& actor, std::string_view actorModel, bool& occupied) const;
        std::shared_ptr<const OblivionFurnitureResources> mOblivionFurnitureResources;
        std::shared_ptr<const OblivionFurnitureResources> prepareOblivionFurnitureResources(
            const ESM4::RuntimePlayerFurniture& seat, bool verifyHashes) const;
        std::shared_ptr<const OblivionFurnitureResources> prepareOblivionFurnitureState(
            const ESM4::RuntimeState& state) const;
        struct OblivionGetUpResources;
        std::shared_ptr<const OblivionGetUpResources> mOblivionGetUpResources;
        struct OblivionGetUpLoads;
        std::shared_ptr<OblivionGetUpLoads> mOblivionGetUpLoads;
        float mOblivionPhysicalFrameSeconds = 0;
        Nif::NiTransform oblivionRecoveryPlacement(const Ptr& actor) const;
        mutable std::shared_ptr<MWRender::NativeIdleResourceCache> mOblivionIdleResourceCache;
        MWRender::NativeIdleResourceCache& oblivionIdleResourceCache() const;
        std::shared_ptr<const OblivionGetUpResources> prepareOblivionGetUpResources(
            const ESM4::RuntimeState& state, const ESMStore* incoming = nullptr) const;
        static std::optional<DoorState> savedDoorMotion(const ESMStore&, const ESM4::RuntimeReferenceState&);
        static std::optional<float> savedNativeLightUsageTime(const ESMStore&, const ESM4::RuntimeReferenceState&);
        static void validateNativeDropRelations(const ESM4::RuntimeState&, const ESMStore&,
            const ESM::FormKeyResolver&, const ESMStore* incoming = nullptr);
        static void validateOblivionSnapshotContent(const ESM4::RuntimeState&,
            const std::vector<std::pair<std::string, std::string>>& identities);
        static void discardDisabledNativeCombatTargets(ESM4::RuntimeState& state);
        bool mSharedDefinitionsPrepared = false;
        std::shared_ptr<const char> mWorldLifetime = std::make_shared<const char>();
        std::uint64_t mClearGeneration = 0;
        void validateOblivionSaveStateImpl(
            const ESM4::RuntimeState& state, PreparedOblivionServices* prepared,
            const ESMStore* incoming = nullptr) const;
        std::vector<std::pair<std::string, std::string>> mOblivionContentIdentities;
        std::uint64_t mNextOblivionDynamicSerial = 1;
        std::shared_ptr<const char> mOblivionDynamicReferenceIdentity;
        ESM4::RuntimeState captureSessionState() const;
        void ensureActiveSnapshot();
        struct RuntimeSnapshots;
        struct RuntimeStorage;

        // The session allocates the storage and provides its deleter. Bind
        // slots, not pointees: rollback exchanges the contents of each slot.
        struct RuntimeBindings
        {
            RuntimeBindings();
            std::unique_ptr<RuntimeStorage, void (*)(RuntimeStorage*)> mStorage;
            std::unique_ptr<ESM4::RuntimeState>& mActive;
            std::unique_ptr<ESM4::RuntimeState>& mPending;
            std::unique_ptr<MWMechanics::OblivionCombatService>& mOblivionCombat;
            std::unique_ptr<Debug::EventRecorder>& mEventRecorder;
            void (World::*mUpdateCollisionShape)(const Ptr&);
            bool (*mBeginFrame)(World&, float duration, bool paused);
            void (*mAfterMovement)(World&, float duration);
            void (*mFastForward)(World&, float duration);
            void (*mBeforeInsertion)(World&, const Ptr&);
            void (*mPlaced)(World&, const Ptr&);
            void (*mRegisteredDoor)(World&, const Ptr&);
            Ptr (*mLootedItem)(World&, const Ptr&, const Ptr&);
            std::optional<bool> (*mDetectActor)(World&, const Ptr&, const Ptr&);
            void (*mAfterDisable)(World&, const Ptr&);
            void (World::*mEnabledChanged)(const ESM::FormKey&, bool);
            Ptr (World::*mMerchantContainer)(const ConstPtr&);
            bool (*mInJail)(const World&);
            const bool* mUnrestrictedSight = nullptr;
            void swapCombat(std::unique_ptr<MWMechanics::OblivionCombatService>& service) noexcept;
        };
        std::optional<RuntimeBindings> mRuntime;

        ESM4::RuntimeState* activeSnapshot() const noexcept
        {
            return mRuntime ? mRuntime->mActive.get() : nullptr;
        }
        ESM4::RuntimeState* pendingSnapshot() const noexcept
        {
            return mRuntime ? mRuntime->mPending.get() : nullptr;
        }
        const ESM4::RuntimeState* incomingOrActive() const noexcept
        {
            if (const auto* pending = pendingSnapshot())
                return pending;
            return activeSnapshot();
        }
        std::unique_ptr<ESM4::PhysicalBlendProfilesConfiguration> mOblivionPhysicalBlendConfiguration;
        double mLastOblivionScriptSeconds = 0;
        std::function<LockpickResult(const LockpickRequest&)> mLockpickPrompt;
        bool mOblivionDefaultActivation = false;
        void takeOblivionReference(const Ptr& ptr);
        struct OblivionEquipmentNotifications;
        std::unique_ptr<OblivionEquipmentNotifications> mOblivionEquipmentNotifications;
        bool mDispatchingOblivionDeathEvents = false;

        std::string mCurrentWorldSpace;

        std::unique_ptr<MWWorld::Player> mPlayer;
        std::unique_ptr<MWPhysics::PhysicsSystem> mPhysics;
        std::unique_ptr<DetourNavigator::Navigator> mNavigator;
        std::unique_ptr<MWRender::RenderingManager> mRendering;
        std::unique_ptr<MWWorld::Scene> mWorldScene;
        std::unique_ptr<MWWorld::WeatherManager> mWeatherManager;
        std::unique_ptr<MWWorld::DateTimeManager> mTimeManager;
        std::unique_ptr<ProjectileManager> mProjectileManager;

        bool mSky;
        bool mGodMode;
        bool mScriptsEnabled;
        bool mDiscardMovements;
        std::vector<std::string> mContentFiles;

        std::filesystem::path mUserDataPath;

        int mActivationDistanceOverride;

        std::string mStartCell;

        float mSwimHeightScale;

        float mDistanceToFocusObject;

        bool mTeleportEnabled;
        bool mLevitationEnabled;
        bool mGoToJail;
        int mDaysInPrison;
        bool mPlayerTraveling;
        bool mPlayerInJail;

        float mSpellPreloadTimer;

        std::map<MWWorld::Ptr, MWWorld::DoorState> mDoorStates;
        ///< only holds doors that are currently moving. 1 = opening, 2 = closing

        uint32_t mRandomSeed{};
        bool mIdsRebuilt{};

        // not implemented
        World(const World&) = delete;
        World& operator=(const World&) = delete;

        void updateWeather(float duration, bool paused = false);

        void initObjectInCell(const Ptr& ptr, CellStore& cell, bool adjustPos);
        Ptr moveObjectToCell(const Ptr& ptr, CellStore* cell, ESM::Position pos, bool adjustPos);
        Ptr copyObjectToCell(const ConstPtr& ptr, CellStore* cell, ESM::Position pos, int count, bool adjustPos);

        void updateSoundListener();

        void preloadSpells();

        MWWorld::Ptr getFocusObject(float maxDistance, bool ignorePlayer = true);

        void PCDropped(const Ptr& item);

        bool rotateDoor(const Ptr door, DoorState state, float duration);

        void processDoors(float duration);
        ///< Run physics simulation and modify \a world accordingly.

        void doPhysics(float duration, osg::Timer_t frameStart, unsigned int frameNumber, osg::Stats& stats,
            const ESM4::PhysicalFrameResult* nativeFrame, float remaining);
        void updatePhysicsImpl(float duration, bool paused, osg::Timer_t frameStart, unsigned int frameNumber,
            osg::Stats& stats, const ESM4::PhysicalFrameResult* nativeFrame, float remaining);
        ///< Run physics simulation and modify \a world accordingly.

        void updateNavigator();

        void updateNavigatorObject(
            const MWPhysics::Object& object, const DetourNavigator::UpdateGuard* navigatorUpdateGuard = nullptr);

        void ensureNeededRecords();

        void fillGlobalVariables();

        void loadContentFiles(const Files::Collections& fileCollections, const std::vector<std::string>& content,
            ToUTF8::Utf8Encoder* encoder, Loading::Listener* listener);

        void loadGroundcoverFiles(const Files::Collections& fileCollections,
            const std::vector<std::string>& groundcoverFiles, ToUTF8::Utf8Encoder* encoder,
            Loading::Listener* listener);

        float feetToGameUnits(float feet);

        std::optional<std::int32_t> getOblivionDispositionWithModifier(const ESM::FormKey& actor,
            const ESM::FormKey& target, std::optional<std::int32_t> modifier) const;
        std::optional<std::int32_t> modifyOblivionDispositionImpl(const ESM::FormKey& actor,
            const ESM::FormKey& target, float delta, bool scriptResult);

        void captureOblivionPhysicalState(ESM4::RuntimeState& state, const Ptr& player) const;
        std::optional<Ptr> placeOblivionInventoryIngredient(const Ptr& actor, const Ptr& item, int count,
            CellStore& destination, ESM::Position position, std::optional<osg::Vec2f> cursor = std::nullopt);
        void captureOblivionLooseWeaponState(ESM4::RuntimeState& state) const;
        void validateOblivionLooseWeaponState(const ESM4::RuntimeState& state) const;

        MWWorld::ConstPtr getClosestMarker(const MWWorld::ConstPtr& ptr, const ESM::RefId& id);
        MWWorld::ConstPtr getClosestMarkerFromExteriorPosition(const osg::Vec3f& worldPos, const ESM::RefId& id);

    public:
        WorldModel& getWorldModel() { return mWorldModel; }
        Scene& getWorldScene() { return *mWorldScene; }

        // FIXME
        void addContainerScripts(const Ptr& reference, CellStore* cell) override;
        void removeContainerScripts(const Ptr& reference) override;

        World(Resource::ResourceSystem* resourceSystem, int activationDistanceOverride, const std::string& startCell,
            const std::filesystem::path& userDataPath, ESM::GameProfile requestedGameProfile);

        MWPhysics::KnockbackView knockbackView();
        const PlayerActions* playerActions() const { return mContentSetup.mPlayerActions; }
        MWMechanics::PlaybackFactory playbackFactory() const { return mContentSetup.mPlayback; }
        const BindingRules* bindingRules() const override { return mContentSetup.mBindings; }
        ESM::GameProfile getGameProfile() const override { return mGameProfile; }
        class PreparedOblivionEquipmentNotification final : public EquipmentNotification
        {
            struct Data;
            std::unique_ptr<Data> mData;
            explicit PreparedOblivionEquipmentNotification(std::unique_ptr<Data> data);
            friend class World;
        public:
            ~PreparedOblivionEquipmentNotification() override;
            bool isValid() const noexcept;
            // Publish only after the associated resource transaction. No
            // allocation or observer runs here; cancellation invokes nothing.
            bool commit() noexcept override;
        };
        // The callback must own its payload and guard any borrowed actor/store.
        // Drained at World::update, after controller/actor and physics updates.
        std::unique_ptr<PreparedOblivionEquipmentNotification> prepareOblivionEquipmentNotification(
            std::function<void()> notification);
        // False means an observer cleared/replaced/destroyed this World; its
        // caller must return without accessing World state. Nested drains do
        // not consume work queued during the current dispatch.
        bool dispatchOblivionEquipmentNotifications();

        class PreparedOblivionSaveState final
        {
            World* mWorld;
            std::weak_ptr<const char> mIdentity;
            std::uint64_t mClearGeneration;
            std::unique_ptr<ESM4::RuntimeState> mState;
            PreparedServicesPtr mServices;

        public:
            PreparedOblivionSaveState(World& world, const ESM4::RuntimeState* sourceState,
                std::unique_ptr<ESMStore> definitions);
            ~PreparedOblivionSaveState();
            // One publication after the next successful clear, never into a different world.
            bool install() noexcept;
        };

        void validateOblivionSaveState(const ESM4::RuntimeState& state) const;
        std::unique_ptr<PreparedOblivionSaveState> prepareOblivionSaveState(
            const ESM4::RuntimeState& state, std::unique_ptr<ESMStore> definitions = {});
        std::unique_ptr<PreparedOblivionSaveState> prepareOblivionSharedDefinitions(
            std::unique_ptr<ESMStore> definitions);
        RuntimeStorage* runtimeStorage() noexcept { return mRuntime ? mRuntime->mStorage.get() : nullptr; }
        const RuntimeStorage* runtimeStorage() const noexcept { return mRuntime ? mRuntime->mStorage.get() : nullptr; }
        void registeredDoor(const Ptr& ptr)
        {
            if (mRuntime)
                mRuntime->mRegisteredDoor(*this, ptr);
        }
        Ptr lootedItem(const Ptr& source, const Ptr& item)
        {
            return mRuntime ? mRuntime->mLootedItem(*this, source, item) : item;
        }
        std::optional<bool> detectActor(const Ptr& observer, const Ptr& target)
        {
            return mRuntime ? mRuntime->mDetectActor(*this, observer, target) : std::nullopt;
        }
        Debug::EventRecorder* eventRecorder() const { return mRuntime ? mRuntime->mEventRecorder.get() : nullptr; }
        float getOblivionPlayerInventoryWeight() const;
        float getOblivionPlayerEncumbrance() const;
        bool updateOblivionBreath(const Ptr& actor, float duration);
        std::optional<std::pair<float, float>> getOblivionBreath(const Ptr& actor) const;
        bool consumeOblivionPotion(const Ptr& item, const Ptr& actor);
        bool requestOblivionResourceCurrent(const Ptr& actor, std::uint8_t value, float requested);
        bool requestOblivionStatModifier(const Ptr& actor, std::uint8_t value, bool damage, float requested);
        bool requestOblivionStatBase(const Ptr& actor, std::uint8_t value, float requested);
        bool initializeOblivionNonPlayerActor(const Ptr& actor, ESM4::ActorValueProcess process, bool activate = false);
        // Scene admission precedes controller replacement. Restored values win;
        // fresh Player construction includes the selected character passives.
        bool activateOblivionActor(const Ptr& actor);
        bool initializeOblivionPlayerActor();
        std::vector<ESM::FormKey> getOblivionPlayerKnownSpells() const;
        // Validate/stage metadata, native bases and self-passive replacement
        // before one synchronous publication. Rendering follows acceptance.
        bool replaceOblivionPlayerCharacter(const ESM::NPC& candidate, const ESM::RefId& birthSign,
            const ESM::Class* customClass = nullptr, std::uint8_t characterGenerationFlags = 0);
        bool updateOblivionFrameResources(const Ptr& actor, float duration, bool running);
        bool spendOblivionJumpFatigue(const Ptr& actor);
        std::optional<bool> isOblivionInCombat(const Ptr& actor) const;
        std::optional<bool> isOblivionInCombat(const ESM::FormKey& actor) const;
        std::optional<bool> isOblivionInCombatWith(const Ptr& actor, const Ptr& opponent) const;
        bool executeOblivionStartCombat(const Ptr& actor, const Ptr& opponent);
        bool executeOblivionStopCombat(const Ptr& actor);
        bool executeOblivionStopCombatAlarmOnActor(const Ptr& actor);

        // Bounded native interaction surface for the M5 prison slice.
        void interactWithOblivionReference(const Ptr& ptr, OblivionInteractionKind kind, const Ptr& actor = {});
        void activateOblivionReferenceDefault(const Ptr& ptr, const Ptr& actor);
        void setLockpickPrompt(std::function<LockpickResult(const LockpickRequest&)> prompt)
        {
            mLockpickPrompt = std::move(prompt);
        }
        bool isOblivionDefaultActivation() const { return mOblivionDefaultActivation; }
        bool dispatchOblivionActivation(const Ptr& ptr, const Ptr& actor);
        MWMechanics::OblivionCombatService* getOblivionCombatService() { return mRuntime ? mRuntime->mOblivionCombat.get() : nullptr; }
        const MWMechanics::OblivionCombatService* getOblivionCombatService() const { return mRuntime ? mRuntime->mOblivionCombat.get() : nullptr; }
        bool castOblivionScriptedUtilitySpell(const Ptr& source, const ESM::FormKey& spell, const Ptr& target);
        bool releaseOblivionCreatureSpell(const Ptr& actor, const ESM::FormKey& spell);
        bool castOblivionEnvironmentalFire(const Ptr& source, const ESM::FormKey& spell,
            const ESM::FormKey& target);
        void updateOblivionEnvironmentalFire(float duration);
        void validateOblivionEnvironmentalFire(const ESM4::RuntimeState& state) const;
        // Process-owned configuration, independent of saved actor state. VERSION
        // and OS-processed text are resolved separately by the input adapter.
        const ESM4::PhysicalBlendProfilesConfiguration& getOblivionPhysicalBlendConfiguration() const;
        void loadOblivionPhysicalBlendConfiguration(
            std::uint32_t version, const ESM4::PhysicalBlendProfilesValues& processedValues);
        // Explicit low-level graph adapter; the caller owns saved-state binding.
        void beginOblivionActorPhysicalPose(MWRender::Animation& animation, const Ptr& actor,
            const NifBullet::ActorRagdollDefinition& authored, const Nif::NiTransform& placement,
            std::span<const std::uint32_t> resolvedPackedFilters, int collisionGroup, int collisionMask,
            const NifBullet::RagdollInternalCollisionFilter* internalFilter);
        // Bind the actual rendered NIF, physical owner and saved authority.
        // Selection, native morphology and collision policy belong to the caller.
        void beginOblivionActorPhysicalPose(MWRender::Animation& animation, const Ptr& actor,
            const Nif::NiTransform& placement,
            std::span<const std::uint32_t> resolvedPackedFilters, int collisionGroup, int collisionMask,
            const NifBullet::RagdollInternalCollisionFilter* internalFilter);
        // Explicit discard releases saved ownership too; this does not select
        // native recovery policy. Scene unloading retains its physical snapshot.
        void endOblivionActorPhysicalPose(MWRender::Animation& animation, const Ptr& actor);
        // Apply GetUp to the actual rendered actor scene root, and publish its
        // physical save projection under the worker barrier. Selection, slot5,
        // RNG and knocked-state progression belong to the recovery dispatcher.
        std::vector<NifBullet::RagdollNativeGetUpNodeResult> setupOblivionActorGetUp(
            MWRender::Animation& animation, const Ptr& actor, float startKey);
        std::vector<NifBullet::RagdollNativeKnockdownBlendDisposition> prepareOblivionActorKnockdownControllers(
            const Ptr& actor, std::span<const OblivionPhysicalDownRequest> requests);
        std::vector<NifBullet::RagdollNativeHitBlendDisposition> prepareOblivionActorHitBlendControllers(
            const Ptr& actor, std::span<const OblivionPhysicalHitBlendRequest> requests, bool useQuadHit);
        std::vector<NifBullet::RagdollNativeHitBlendDisposition> prepareOblivionActorHitControllers(
            const Ptr& actor, std::span<const OblivionPhysicalHitBlendRequest> blends, bool useQuadHit,
            std::span<const OblivionPhysicalHitVelocityRequest> velocities);
        void advanceOblivionActorClock(float duration);
        // nullopt only while this actor has not entered native AV authority.
        // Reads resident or saved references without loading a cell.
        std::optional<double> getOblivionScriptActorValue(const ESM::FormKey& actor, std::uint8_t value, bool base);
        std::optional<std::int32_t> getOblivionFactionReaction(
            const ESM::FormKey& from, const ESM::FormKey& to) const;
        bool setOblivionFactionReaction(const ESM::FormKey& from, const ESM::FormKey& to, std::int32_t value);
        const std::map<ESM::FormKey, bool>& oblivionQuestItemFlags() const;
        bool isOblivionQuestBook(const ESM4::Book& book) const;
        float oblivionBookWeight(const ESM::Book& projected) const;
        bool isOblivionQuestKey(const ESM4::Key& key) const;
        float oblivionKeyWeight(const ESM::Miscellaneous& projected) const;
        bool setOblivionQuestItem(const ESM::FormKey& base, bool flag);
        bool setOblivionEssential(const ESM::FormKey& base, bool essential);
        std::optional<bool> getOblivionEssentialOverride(const ESM::FormKey& base) const;
        std::vector<ESM4::ActorFaction> getOblivionReferenceFactions(const ESM::FormKey& actor) const;
        std::optional<ESM::FormKey> getOblivionReferenceScriptOverride(const ESM::FormKey& actor) const;
        std::vector<ESM4::ActorFaction> getOblivionActorFactions(const ESM::FormKey& base) const;
        std::int8_t getOblivionFactionRank(const ESM::FormKey& actor, const ESM::FormKey& faction) const;
        bool isInOblivionFaction(const ESM::FormKey& actor, const ESM::FormKey& faction) const;
        bool setOblivionFactionRank(const ESM::FormKey& actor, const ESM::FormKey& faction, std::int32_t rank);
        std::optional<std::uint8_t> getOblivionPlayerFactionFlags(const ESM::FormKey& faction) const;
        bool setOblivionPlayerFactionFlag(const ESM::FormKey& faction, ESM4::FactionFlag flag, bool enabled);
        void recordOblivionPlayerFactionOffense(const ESM::FormKey& owner, ESM4::FactionFlag offense);
        void recordOblivionFactionTheft(const Ptr& source);
        std::uint16_t getOblivionCellFlags(const ESM4::Cell& cell) const;
        bool setOblivionCellPublicFlag(const ESM::FormKey& cell, bool flag);
        ESM::FormId getOblivionCellOwner(const ESM4::Cell& cell) const;
        bool setOblivionCellOwner(const ESM::FormKey& cell, const ESM::FormKey& owner);
        bool requestOblivionInteriorReset(const ESM::FormKey& cell);
        void applyOblivionInteriorReset(CellStore& cell);
        bool setOblivionAlerted(const ESM::FormKey& actor, std::int32_t value);
        bool getOblivionAlerted(const ESM::FormKey& actor) const;
        std::optional<bool> getOblivionVampire(const ESM::FormKey& actor) const;
        std::optional<double> getOblivionScriptKnockedState(const ESM::FormKey& actor) const;
        std::optional<bool> getOblivionIgnoreFriendlyHits(const ESM::FormKey& reference) const;
        // Generic process package selector includes Player's hidden base package.
        std::optional<bool> hasOblivionBaseCombatPackage(const ESM::FormKey& actor) const;
        std::optional<bool> hasOblivionCombatController(const ESM::FormKey& actor) const;
        std::optional<bool> isOblivionCombatTarget(const ESM::FormKey& actor, const ESM::FormKey& target) const;
        std::optional<ESM::FormKey> getOblivionCombatTarget(const ESM::FormKey& actor) const;
        std::optional<std::uint16_t> getOblivionFriendHit(
            const ESM::FormKey& actor, const ESM::FormKey& target) const;
        std::optional<ESM::FormKey> getOblivionReferenceBaseKey(const ESM::FormKey& reference) const;
        // Direct actor query bypasses the per-frame script cache. Unavailable
        // native ownership/process inputs return nullopt rather than a score.
        std::optional<std::int32_t> getOblivionDisposition(
            const ESM::FormKey& actor, const ESM::FormKey& target) const;
        std::optional<std::int32_t> getOblivionScriptDisposition(
            const ESM::FormKey& actor, const ESM::FormKey& target);
        std::optional<std::int32_t> modifyOblivionDisposition(
            const ESM::FormKey& actor, const ESM::FormKey& target, std::int32_t delta);
        // Native mechanical requests accept a float and leave every script
        // frame-cache pair untouched. The result is the fresh direct score.
        std::optional<std::int32_t> modifyOblivionDispositionModifier(
            const ESM::FormKey& actor, const ESM::FormKey& target, float delta);
        bool setOblivionIgnoreFriendlyHits(const ESM::FormKey& reference, std::int32_t value);
        std::optional<double> getOblivionScriptIsLeftUp(const ESM::FormKey& actor) const;
        std::optional<double> getOblivionScriptIsFacingUp(const ESM::FormKey& actor) const;
        std::optional<double> getOblivionScriptIsWeaponOut(const ESM::FormKey& actor) const;
        std::optional<double> getOblivionScriptWeaponAnimationType(const ESM::FormKey& actor) const;
        // Original521450 uses the raw actor base model and null second
        // reference. This prepares selection only; it does not start recovery.
        OblivionNativeIdleSelection prepareOblivionGetUpIdle(const Ptr& actor) const;
        // Submit outstanding request loads and admit completed results on the
        // main thread. No IDLE selection, NI start, clock advance or RNG draw.
        std::size_t updateOblivionPendingGetUpLoads(SceneUtil::WorkQueue& queue);
        bool advanceOblivionGetUpPlayback(MWRender::Animation& animation, const Ptr& actor, float duration);
        unsigned getOblivionPlayerSitting() const;
        unsigned getOblivionSleeping(const ESM::FormKey& actor, const Ptr& resident) const;
        unsigned getOblivionSitting(const ESM::FormKey& actor, const Ptr& resident) const;
        bool updateOblivionNpcFurniture(MWRender::Animation& animation, const Ptr& actor, float duration, bool interrupted);
        bool rotateOblivionFurnitureView(float yaw, bool absolute = false);
        bool activateOblivionFurniture(const Ptr& furniture, const Ptr& actor);
        bool requestOblivionFurnitureExit();
        bool updateOblivionPlayerFurniture(MWRender::Animation& animation, const Ptr& actor, float duration,
            bool interrupted);
        bool updateOblivionActorRecovery(MWRender::Animation& animation, const Ptr& actor, float duration);
        class PreparedOblivionGetUpIdle
        {
            struct Data;
            std::unique_ptr<Data> mData;
            explicit PreparedOblivionGetUpIdle(std::unique_ptr<Data> data);
            friend class World;
        public:
            ~PreparedOblivionGetUpIdle();
            PreparedOblivionGetUpIdle(const PreparedOblivionGetUpIdle&) = delete;
            PreparedOblivionGetUpIdle& operator=(const PreparedOblivionGetUpIdle&) = delete;
            const OblivionNativeIdleSelection& selection() const;
            bool isValid() const noexcept;
            bool commit() noexcept;
        };
        // Selection/resource preparation only. Caller owns the native raw3
        // eligibility and root/FaceGen prefix. A null selection is inspectable
        // but cannot commit here: its distinct root-reset branch remains caller-owned.
        std::unique_ptr<PreparedOblivionGetUpIdle> prepareOblivionGetUpIdleRequest(
            MWRender::Animation& animation, const Ptr& actor);
        // Borrow the current actor renderer with an already resolved native
        // reference placement. No process/knocked-state predicate participates.
        double getOblivionActorIsLeftUp(const Ptr& actor, const MWRender::Animation& animation,
            const Nif::NiTransform& placement) const;
        double getOblivionActorIsFacingUp(const Ptr& actor, const MWRender::Animation& animation,
            const Nif::NiTransform& placement) const;
        bool setOblivionPlayerCrimeLevel(int amount);
        bool requestOblivionReputation(const Ptr& actor, int amount);
        std::optional<std::int32_t> getOblivionPlayerInfamy() const;
        bool modifyOblivionPlayerInfamy(std::int32_t delta);
        bool modifyOblivionPlayerFame(std::int32_t delta);
        // False only for actors not yet registered with native value authority.
        bool pushOblivionActorAway(const Ptr& source, const Ptr& actor, std::int32_t magnitude);
        bool killOblivionActor(const Ptr& actor, const ESM::FormKey& killer);
        bool resurrectOblivionActor(const Ptr& actor, bool preserveState);
        std::uint64_t beginOblivionPhysicalAction(const Ptr& actor);
        bool cancelOblivionPhysicalAction(std::uint64_t id, const Ptr& actor);
        // Player power-input selection precedes animation admission, including
        // failed starts. Playback is a separate successful-start continuation.
        bool rollOblivionPlayerPowerAttackSpeech();
        void dispatchOblivionPlayerPowerAttackSpeech(const Ptr& speaker);
        class PreparedOblivionPhysicalContact
        {
            struct Data;
            std::unique_ptr<Data> mData;
            explicit PreparedOblivionPhysicalContact(std::unique_ptr<Data> data);
            friend class World;
            std::unique_ptr<PreparedOblivionPhysicalContact> prepareDefaultParalysis(
                const MWMechanics::OblivionPhysicalContactDeltas& deltas,
                bool blockHit, bool attackerRecoil, bool beforeSpeech);
        public:
            ~PreparedOblivionPhysicalContact();
            PreparedOblivionPhysicalContact(const PreparedOblivionPhysicalContact&) = delete;
            PreparedOblivionPhysicalContact& operator=(const PreparedOblivionPhysicalContact&) = delete;
            // Revalidate the selected World simulation after external admission.
            bool isValid() const noexcept;
            unsigned randomDraws() const noexcept;
            // A synchronous callback may change gear, AVs, process state or
            // the active view after damage. Continue using those live inputs,
            // with one shared publication right and no resource replay.
            std::unique_ptr<PreparedOblivionPhysicalContact> prepareContinuation(
                const MWMechanics::OblivionPhysicalContactDeltas& deltas,
                bool blockHit = false, bool attackerRecoil = false);
            // Resolve the default self-PARA profile and current caster power
            // after damage/callbacks, joining this same once-only tail. Caller
            // owns mastery selection; unavailable/unsupported inputs publish
            // nothing and do not consume the continuation capability.
            std::unique_ptr<PreparedOblivionPhysicalContact> prepareDefaultParalysisContinuation(
                const MWMechanics::OblivionPhysicalContactDeltas& deltas,
                bool blockHit = false, bool attackerRecoil = false);
            // Only an owned forward-power prefix can use this pre-speech
            // effect phase; its final reaction tail remains available afterward.
            std::unique_ptr<PreparedOblivionPhysicalContact> prepareDefaultParalysisBeforeSpeech();
            std::unique_ptr<PreparedOblivionPhysicalContact> preparePhysicalKnockdownBeforeSpeech(float force);
            // Scene admission may throw before any contact resources publish.
            bool commit();
        };
        // Attacker Recoil currently requires an intact NPC on a blocked contact.
        std::unique_ptr<PreparedOblivionPhysicalContact> prepareOblivionPhysicalContact(
            std::uint64_t id, const Ptr& attacker, const Ptr& victim,
            const MWMechanics::OblivionPhysicalContactDeltas& deltas, bool blockHit = false,
            bool attackerRecoil = false);
        // Common hit phases for a Player/NPC pair, using the actual resource
        // prefix, synchronous automatic speech and fresh reaction/block queries.
        // One directed enemy with S4's explicit stationary style. Full combat
        // planning and general assault notification belong to later policy.
        bool supportsOblivionEnemyHitNotification(const Ptr& attacker, const Ptr& victim) const;
        std::optional<unsigned> commitOblivionPlayerNpcHit(std::uint64_t id,
            const Ptr& attacker, const Ptr& victim, const MWMechanics::OblivionPhysicalContactDeltas& deltas,
            const std::function<void()>& beforeDamage = {});
        // Ordinary intact drawn NPC blocking. Missing native animation suppresses the
        // animation request; unsupported live bindings reject before contact.
        bool prepareOblivionBlockHitReaction(std::uint64_t id, const Ptr& victim,
            MWMechanics::OblivionPhysicalContactDeltas& deltas);
        bool prepareOblivionStaggerReaction(std::uint64_t id, const Ptr& victim,
            MWMechanics::OblivionPhysicalContactDeltas& deltas);
        // Explicit owned render/animation context, also used by synthetic asset tests.
        // Requests must exactly match Drop dispositions and intact disarms.
        std::unique_ptr<PreparedOblivionPhysicalContact> prepareOblivionPhysicalContactWithWeaponDrops(
            std::uint64_t id, const Ptr& attacker, const Ptr& victim,
            const MWMechanics::OblivionPhysicalContactDeltas& deltas, MWRender::Objects& objects,
            MWPhysics::PhysicsSystem& physics, std::span<const EquippedWeaponDrop> drops);
        bool commitOblivionPhysicalContact(std::uint64_t id, const Ptr& attacker, const Ptr& victim,
            const MWMechanics::OblivionPhysicalContactDeltas& deltas);
        bool executeOblivionActorValueCommand(const ESM::FormKey& actor, std::uint8_t value,
            ESM4::ActorValueCommand command, ESM4::ActorValueCommandSource source, std::int32_t requested);
        bool executeOblivionActorValueCommand(const Ptr& actor, std::uint8_t value,
            ESM4::ActorValueCommand command, ESM4::ActorValueCommandSource source, std::int32_t requested);

        // Explicit native Player skill use; fractional XP lives in shared NPC stats.
        void useOblivionPlayerSkill(unsigned skill, unsigned usage, float scale = 1.f);
        void updateOblivionPlayerSkill(unsigned skill, std::int32_t count, float experience = 0.f,
            const ESM::FormKey& skillBook = {});
        bool readOblivionSkillBook(const Ptr& book);

        bool oblivionPlayerHasItem(const ESM::RefId& id);
        int oblivionPlayerItemCount(const ESM::FormKey& key);
        int oblivionChangePlayerInventory(
            const ESM::FormKey& key, int delta, const ESM::FormKey& owner = {}, bool dispatchAddEvent = false);
        std::optional<Ptr> dropOblivionInventoryIngredient(
            const Ptr& actor, const Ptr& item, size_t count, float cursorX, float cursorY);
        bool dropOblivionPackageIngredient(
            const Ptr& actor, const ESM::FormKey& ingredient, int count, const Ptr& marker);
        std::optional<Ptr> dropOblivionInventoryLooseItem(
            const Ptr& actor, const Ptr& item, size_t count, float cursorX, float cursorY);
        int oblivionAddPlayerInventoryItem(ESM4::RuntimeInventoryItem item, bool dispatchAddEvent = false);
        bool oblivionEquipPlayerItem(const ESM::FormKey& key, bool equip);
        void notifyOblivionItemEquipped(const Ptr& actor, const Ptr& item);
        bool oblivionEquipActorItem(const Ptr& actor, const ESM::FormKey& key, bool equip);
        int oblivionAddNativeInventoryItem(const Ptr& actor, const ESM::FormKey& key, int count);
        int oblivionRemoveNativeInventoryItem(const Ptr& actor, const ESM::FormKey& key, int count);
        std::vector<ESM4::RuntimeInventoryItem> captureOblivionInventory(const Ptr& actor) const;
        void updateOblivionBoundEquipment(const Ptr& actor, bool castPower = false, bool expirePower = false);
        void advanceOblivionBoundEquipment(double seconds);
        bool updateOblivionPlayerBoundSpells(const ESM::FormKey& cast, double elapsed);
        std::unique_ptr<InventoryStore> prepareOblivionSavedActorInventory(const Ptr& actor) const;
        std::unique_ptr<InventoryStore> prepareOblivionContainerInventory(const Ptr& container);
        bool oblivionActorItemEquipped(const Ptr& actor, const ESM::FormKey& key) const;
        std::uint32_t oblivionEquipmentSlots(const Ptr& item, int sharedSlot) const;
        void oblivionPlayerEquipmentChanged();
        bool oblivionSetPlayerHotkey(const ESM::RefId& sharedId, int hotkey);
        std::optional<std::array<ESM::RefId, 8>> oblivionPlayerItemHotkeys() const;
        std::optional<std::vector<std::pair<ESM::RefId, std::uint32_t>>>
            oblivionReferenceEquipment(const Ptr& actor) const;
        std::optional<ESM4::ActorDrawState> captureOblivionActorDrawState(const Ptr& actor) const;
        std::optional<ESM4::ActorDrawState> oblivionSavedActorDrawState(const Ptr& actor) const;
        bool restoreOblivionActorDrawState(const Ptr& actor) const;

        // Defined and selected only by the optional game module.
        static ContentSetup oblivionContentSetup();
        void loadData(const Files::Collections& fileCollections, const std::vector<std::string>& contentFiles,
            const std::vector<std::string>& groundcoverFiles, ToUTF8::Utf8Encoder* encoder,
            Loading::Listener* listener, const ContentSetup& setup);

        // Must be called after loadData. Physics can be initialized without rendering.
        MWPhysics::PhysicsSystem& initializePhysics(osg::ref_ptr<osg::Group> rootNode);

        // Must be called after `loadData`.
        void init(Debug::Level maxRecastLogLevel, osgViewer::Viewer* viewer, osg::ref_ptr<osg::Group> rootNode,
            SceneUtil::WorkQueue* workQueue, SceneUtil::UnrefQueue& unrefQueue);

        osgViewer::Viewer* getRuntimeViewer() const noexcept;

        virtual ~World();

        void setRandomSeed(uint32_t seed) override;

        void startNewGame(bool bypass) override;
        ///< \param bypass Bypass regular game start.

        void clear() override;

        size_t countSavedGameRecords() const override;
        size_t countSavedGameCells() const override;

        void prepareSave();
        void finishSaveLoad();
        void write(ESM::ESMWriter& writer, Loading::Listener& progress) const override;

        void readRecord(ESM::ESMReader& reader, uint32_t type) override;
        void readOblivionState(ESM::ESMReader& reader);
        std::function<bool()> prepareWeather(const ESM::WeatherState& state);
        std::function<bool()> prepareProjectiles(const std::vector<ESM::ProjectileState>& projectiles,
            const std::vector<ESM::MagicBoltState>& bolts, const ESMStore& incoming);

        // switch to POV before showing player's death animation
        void useDeathCamera() override;

        void setWaterHeight(const float height) override;

        void rotateWorldObject(const MWWorld::Ptr& ptr, const osg::Quat& rotate) override;

        bool toggleWater() override;
        bool toggleWorld() override;
        bool toggleBorders() override;

        void adjustSky();

        Player& getPlayer() override;
        MWWorld::Ptr getPlayerPtr() override;
        MWWorld::ConstPtr getPlayerConstPtr() const override;

        MWWorld::ESMStore& getStore() override { return mStore; }

        const MWWorld::ESMStore& getStore() const override { return mStore; }

        const std::vector<int>& getESMVersions() const override;

        LocalScripts& getLocalScripts() override;

        bool isCellExterior() const override;

        bool isCellQuasiExterior() const override;

        ESM::RefId getCurrentWorldspace() const;

        void getDoorMarkers(MWWorld::CellStore& cell, std::vector<DoorMarker>& out) override;
        ///< get a list of teleport door markers for a given cell, to be displayed on the local map

        void setGlobalInt(GlobalVariableName name, int value) override;
        ///< Set value independently from real type.

        void setGlobalFloat(GlobalVariableName name, float value) override;
        ///< Set value independently from real type.

        int getGlobalInt(GlobalVariableName name) const override;
        ///< Get value independently from real type.

        float getGlobalFloat(GlobalVariableName name) const override;
        ///< Get value independently from real type.

        char getGlobalVariableType(GlobalVariableName name) const override;
        ///< Return ' ', if there is no global variable with this name.

        std::string_view getCellName(const MWWorld::CellStore* cell = nullptr) const override;
        ///< Return name of the cell.
        ///
        /// \note If cell==0, the cell the player is currently in will be used instead to
        /// generate a name.
        std::string_view getCellName(const MWWorld::Cell& cell) const override;

        void removeRefScript(const MWWorld::CellRef* ref) override;
        //< Remove the script attached to ref from mLocalScripts

        Ptr getPtr(const ESM::RefId& name, bool activeOnly) override;
        ///< Return a pointer to a liveCellRef with the given name.
        /// \param activeOnly do non search inactive cells.

        Ptr searchPtr(const ESM::RefId& name, bool activeOnly, bool searchInContainers = false) override;
        ///< Return a pointer to a liveCellRef with the given name.
        /// \param activeOnly do not search inactive cells.

        MWWorld::Ptr findContainer(const MWWorld::ConstPtr& ptr) override;
        ///< Return a pointer to a liveCellRef which contains \a ptr.
        /// \note Search is limited to the active cells.

        void adjustPosition(const Ptr& ptr, bool force) override;
        ///< Adjust position after load to be on ground. Must be called after model load.
        /// @param force do this even if the ptr is flying

        void fixPosition() override;
        ///< Attempt to fix position so that the player is not stuck inside the geometry.

        std::optional<bool> getOblivionReferenceEnabled(const ESM::FormKey& key,
            const MWMechanics::OblivionSavedReferenceIndex* references = nullptr) const;
        void synchronizeOblivionEnableParents(CellStore* loadingCell = nullptr);
        void enable(const Ptr& ptr) override;

        void disable(const Ptr& ptr) override;

        void advanceTime(double hours, bool incremental = false) override;
        ///< Advance in-game time.

        TimeStamp getTimeStamp() const override;
        ///< Return current in-game time and number of day since new game start.

        bool toggleSky() override;
        ///< \return Resulting mode

        void changeWeather(const ESM::RefId& region, const unsigned int id) override;

        void changeWeather(const ESM::RefId& region, const ESM::RefId& id) override;

        const std::vector<MWWorld::Weather>& getAllWeather() const override;

        int getCurrentWeatherScriptId() const override;
        const MWWorld::Weather& getCurrentWeather() const override;
        const MWWorld::Weather* getWeather(size_t index) const override;
        const MWWorld::Weather* getWeather(const ESM::RefId& id) const override;
        int getNextWeatherScriptId() const override;
        const MWWorld::Weather* getNextWeather() const override;

        float getWeatherTransition() const override;

        unsigned int getNightDayMode() const override;

        int getMasserPhase() const override;

        int getSecundaPhase() const override;

        std::vector<MWWorld::Moon> getCurrentMoons() const override;

        void setMoonColour(bool red) override;

        void modRegion(const ESM::RefId& regionid, std::span<const uint8_t> chances) override;
        std::span<const uint8_t> getRegionWeatherChances(const ESM::RefId& regionid) const override;

        void changeToInteriorCell(const std::string_view cellName, const ESM::Position& position, bool adjustPlayerPos,
            bool changeEvent = true) override;
        ///< Move to interior cell.
        ///< @param changeEvent If false, do not trigger cell change flag or detect worldspace changes

        float getDoorArrivalSearchRadius(const Ptr& actor);
        std::optional<osg::Vec3f> findClearDoorArrival(const Ptr& actor, osg::Vec3f authored,
            ESM::FormId destinationDoor = {});

        void changeToCell(const ESM::RefId& cellId, const ESM::Position& position, bool adjustPlayerPos,
            bool changeEvent = true) override;
        ///< @param changeEvent If false, do not trigger cell change flag or detect worldspace changes

        MWWorld::Ptr getFocusObject() override;
        ///< Return pointer to the object the player is looking at, if it is within activation range

        float getDistanceToFocusObject() override;

        /// @note No-op for items in containers. Use ContainerStore::removeItem instead.
        void deleteObject(const Ptr& ptr) override;

        void undeleteObject(const Ptr& ptr) override;

        MWWorld::Ptr moveObject(
            const Ptr& ptr, const osg::Vec3f& position, bool movePhysics = true, bool moveToActive = false) override;
        ///< @return an updated Ptr in case the Ptr's cell changes

        MWWorld::Ptr moveObject(const Ptr& ptr, CellStore* newCell, const osg::Vec3f& position, bool movePhysics = true,
            bool keepActive = false) override;
        ///< @return an updated Ptr

        MWWorld::Ptr moveObjectBy(const Ptr& ptr, const osg::Vec3f& vec, bool moveToActive) override;
        ///< @return an updated Ptr

        void scaleObject(const Ptr& ptr, float scale, bool force = false) override;

        /// World rotates object, uses radians
        /// @note Rotations via this method use a different rotation order than the initial rotations in the CS. This
        /// could be considered a bug, but is needed for MW compatibility.
        /// \param adjust indicates rotation should be set or adjusted
        void rotateObject(const Ptr& ptr, const osg::Vec3f& rot,
            MWBase::RotationFlags flags = MWBase::RotationFlag_inverseOrder) override;

        MWWorld::Ptr placeObject(
            const MWWorld::ConstPtr& ptr, MWWorld::CellStore* cell, const ESM::Position& pos) override;
        ///< Place an object. Makes a copy of the Ptr.

        MWWorld::Ptr safePlaceObject(const MWWorld::ConstPtr& ptr, const MWWorld::ConstPtr& referenceObject,
            MWWorld::CellStore* referenceCell, int direction, float distance) override;
        ///< Place an object in a safe place next to \a referenceObject. \a direction and \a distance specify the wanted
        ///< placement
        /// relative to \a referenceObject (but the object may be placed somewhere else if the wanted location is
        /// obstructed).

        float getMaxActivationDistance() const override;

        void queueMovement(const Ptr& ptr, const osg::Vec3f& velocity) override;
        ///< Queues movement for \a ptr (in local space), to be applied in the next call to
        /// doPhysics.

        void updateAnimatedCollisionShape(const Ptr& ptr) override;

        const MWPhysics::RayCastingInterface* getRayCasting() const override;

        bool castRenderingRay(MWPhysics::RayCastingResult& res, const osg::Vec3f& from, const osg::Vec3f& to,
            bool ignorePlayer, bool ignoreActors, bool ignoreTerrain,
            std::span<const MWWorld::Ptr> ignoreList) override;

        void setActorCollisionMode(const Ptr& ptr, bool internal, bool external) override;
        bool isActorCollisionEnabled(const Ptr& ptr) override;

        bool toggleCollisionMode() override;
        ///< Toggle collision mode for player. If disabled player object should ignore
        /// collisions and gravity.
        ///< \return Resulting mode

        bool toggleRenderMode(MWRender::RenderMode mode) override;
        ///< Toggle a render mode.
        ///< \return Resulting mode

        void update(float duration, bool paused);
        void updatePhysics(
            float duration, bool paused, osg::Timer_t frameStart, unsigned int frameNumber, osg::Stats& stats);
        // Consume a frame from the authoritative native process clock. World
        // updates use its input delta; shared physics uses its prepared steps.
        // Validate/profile-check before renderer, World or physics mutations.
        void updatePreparedNativePhysics(const ESM4::PhysicalFrameResult& frame, float remaining,
            bool paused, osg::Timer_t frameStart, unsigned int frameNumber, osg::Stats& stats);

        void updateFocusObject();

        MWWorld::Ptr placeObject(
            const MWWorld::Ptr& object, float cursorX, float cursorY, int amount, bool copy = true) override;
        ///< copy and place an object into the gameworld at the specified cursor position
        /// @param object
        /// @param cursor X (relative 0-1)
        /// @param cursor Y (relative 0-1)
        /// @param number of objects to place

        MWWorld::Ptr dropObjectOnGround(
            const MWWorld::Ptr& actor, const MWWorld::Ptr& object, int amount, bool copy = true) override;
        ///< copy and place an object into the gameworld at the given actor's position
        /// @param actor giving the dropped object position
        /// @param object
        /// @param number of objects to place

        bool canPlaceObject(float cursorX, float cursorY) override;
        ///< @return true if it is possible to place on object at specified cursor location

        void processChangedSettings(const Settings::CategorySettingVector& settings) override;

        bool isFlying(const MWWorld::Ptr& ptr) const override;
        bool isSlowFalling(const MWWorld::Ptr& ptr) const override;
        /// Is the head of the creature underwater?
        bool isSubmerged(const MWWorld::ConstPtr& object) const override;
        bool isSwimming(const MWWorld::ConstPtr& object) const override;
        bool isUnderwater(const MWWorld::CellStore* cell, const osg::Vec3f& pos) const override;
        bool isUnderwater(const MWWorld::ConstPtr& object, const float heightRatio) const override;
        bool isWading(const MWWorld::ConstPtr& object) const override;
        bool isWaterWalkingCastableOnTarget(const MWWorld::ConstPtr& target) const override;
        bool isOnGround(const MWWorld::Ptr& ptr) const override;

        osg::Matrixf getActorHeadTransform(const MWWorld::ConstPtr& actor) const override;

        void togglePOV(bool force = false) override;

        bool isFirstPerson() const override;
        bool isPreviewModeEnabled() const override;

        bool toggleVanityMode(bool enable) override;

        MWRender::Camera* getCamera() override;
        bool vanityRotateCamera(const float* rot) override;

        void applyDeferredPreviewRotationToPlayer(float dt) override;
        void disableDeferredPreviewRotation() override;

        void saveLoaded(const ESM::ESMReader& reader) override;

        void setupPlayer() override;

        // Apply the validated native snapshot read by readRecord. World data
        // restoration precedes optional scene attachment in saveLoaded.
        void updateOblivionLevelledActors();
        void applyOblivionRuntimeState();
        ESM4::RuntimeState captureOblivionRuntimeState() const;
        bool releaseOblivionStaffProjectile(const Ptr& actor, const ESM::FormKey& enchantment, float chargeCost);
        bool releaseOblivionPlayerSpellProjectile(const ESM::FormKey& spell, float power);
        bool releaseOblivionPlayerAbsorbFatiguePower(const ESM::FormKey& spell, Ptr& hitTarget);
        bool releaseOblivionPlayerTouchCharm(const ESM::FormKey& spell, float power, bool& applied);
        bool releaseOblivionAccessionSummon(const ESM4::Spell& spell);
        bool isOblivionPlayerSummon(const ESM::FormKey& actor) const;
        bool isOblivionDemoralized(const ESM::FormKey& actor) const;
        void updateOblivionAccessionSummons(float duration);
        void updateOblivionMagicProjectiles(float duration);
        void validateOblivionMagicProjectiles(const ESM4::RuntimeState& state) const;
        bool releaseOblivionArrow(std::uint64_t draw, MWRender::Animation& animation);
        void updateOblivionArrowProjectiles(float duration);
        void validateOblivionArrowProjectiles(const ESM4::RuntimeState& state) const;
        bool beginOblivionHeldBlock(const Ptr& actor, std::string_view group);
        bool releaseOblivionHeldBlock(const Ptr& actor);
        bool cancelOblivionHeldBlock(const Ptr& actor);
        bool releaseOblivionCounterBlock(const Ptr& actor, std::string_view heldGroup);
        class PreparedOblivionDynamicReferenceKey
        {
            friend class World;
            World* mOwner;
            std::weak_ptr<const char> mIdentity;
            std::vector<ESM::FormKey> mKeys;
            std::unique_ptr<WorldModel::PreparedPtrReplacement> mRegistry;
            bool mCommitted = false;
            PreparedOblivionDynamicReferenceKey(World& owner, std::vector<ESM::FormKey> keys,
                std::unique_ptr<WorldModel::PreparedPtrReplacement> registry);
        public:
            PreparedOblivionDynamicReferenceKey(const PreparedOblivionDynamicReferenceKey&) = delete;
            PreparedOblivionDynamicReferenceKey& operator=(const PreparedOblivionDynamicReferenceKey&) = delete;
            const ESM::FormKey& key() const noexcept { return mKeys.front(); }
            std::span<const ESM::FormKey> keys() const noexcept { return mKeys; }
            bool isValid() const noexcept;
            // Serial publication only. The compound reference transaction must
            // validate every participant first, then commit without callbacks.
            bool commit() noexcept;
        };
        // Preparation/cancellation do not advance the serial saved in T4ST.
        // Keys belong to the fixed native-reference namespace. Clear, successful
        // restore, registry changes and owner destruction retire old handles.
        std::unique_ptr<PreparedOblivionDynamicReferenceKey> prepareOblivionDynamicReferenceKey();
        // Reserve a contiguous group without advancing the saved serial. One
        // successful commit advances by the entire group, including exhaustion.
        std::unique_ptr<PreparedOblivionDynamicReferenceKey> prepareOblivionDynamicReferenceKeys(std::size_t count);
        void validateOblivionSpawn(const ESM4::RuntimeReferenceState& reference) const;
        struct OblivionActorCopyIdentity
        {
            std::string mName;
            ESM::FormKey mRace;
            bool mFemale = false;
            int mLevel = 1;
        };
        std::optional<OblivionActorCopyIdentity> getOblivionActorCopyIdentity(const ESM::FormKey& actor) const;
        std::optional<OblivionVisualAbility> getOblivionActorVisualAbility(const ESM::FormKey& actor) const;
        std::optional<ESM::FormKey> getOblivionCopiedActorCombatStyle(const ESM::FormKey& actor) const;
        bool setOblivionCopiedActorCombatStyle(const ESM::FormKey& actor, const ESM::FormKey& style);
        ESM::FormKey placeOblivionActorAt(const Ptr& anchor, const ESM::FormKey& base, bool copyActor = false,
            std::optional<ESM::Position> position = std::nullopt);
        std::optional<ESM::FormKey> placeOblivionItemAt(
            const Ptr& anchor, const ESM::FormKey& base, const Ptr& source = {}, int count = 1);

        // Retain current physical projections before scene ownership is released.
        // Validation failure leaves native authority and physical owners intact.
        void retainOblivionPhysicalState();
        // Scene-resource admission for an existing registered native reference.
        // Returning false leaves ordinary static insertion to the caller.
        bool restoreOblivionLooseWeaponScene(const Ptr& ptr, MWRender::Objects& objects,
            MWPhysics::PhysicsSystem& physics, const VFS::Path::Normalized& model,
            const osg::Quat& rotation) const;
        bool restoreOblivionAnimatedReferenceScene(const Ptr& ptr) const;
        void renderPlayer() override;

        /// open or close a non-teleport door (depending on current state)
        void activateDoor(const MWWorld::Ptr& door) override;

        /// update movement state of a non-teleport door as specified
        /// @param state see MWClass::setDoorState
        /// @note throws an exception when invoked on a teleport door
        void activateDoor(const MWWorld::Ptr& door, MWWorld::DoorState state) override;

        void getActorsStandingOn(const MWWorld::ConstPtr& object,
            std::vector<MWWorld::Ptr>& actors) override; ///< get a list of actors standing on \a object
        bool getPlayerStandingOn(
            const MWWorld::ConstPtr& object) override; ///< @return true if the player is standing on \a object
        bool getActorStandingOn(
            const MWWorld::ConstPtr& object) override; ///< @return true if any actor is standing on \a object
        bool getPlayerCollidingWith(
            const MWWorld::ConstPtr& object) override; ///< @return true if the player is colliding with \a object
        bool getActorCollidingWith(
            const MWWorld::ConstPtr& object) override; ///< @return true if any actor is colliding with \a object
        void hurtStandingActors(const MWWorld::ConstPtr& object, float dmgPerSecond) override;
        ///< Apply a health difference to any actors standing on \a object.
        /// To hurt actors, healthPerSecond should be a positive value. For a negative value, actors will be healed.
        void hurtCollidingActors(const MWWorld::ConstPtr& object, float dmgPerSecond) override;
        ///< Apply a health difference to any actors colliding with \a object.
        /// To hurt actors, healthPerSecond should be a positive value. For a negative value, actors will be healed.

        float getWindSpeed() const override;

        void getContainersOwnedBy(const MWWorld::ConstPtr& npc, std::vector<MWWorld::Ptr>& out) override;
        Ptr getOblivionMerchantContainer(const ConstPtr& merchant);
        bool tradeOblivionMerchantItem(const Ptr& merchant, const Ptr& item, int count, int price, bool buying);
        ///< get all containers in active cells owned by this Npc
        void getItemsOwnedBy(const MWWorld::ConstPtr& npc, std::vector<MWWorld::Ptr>& out) override;
        ///< get all items in active cells owned by this Npc

        bool getLOS(const MWWorld::ConstPtr& actor, const MWWorld::ConstPtr& targetActor) override;
        ///< get Line of Sight (morrowind stupid implementation)

        float getDistToNearestRayHit(
            const osg::Vec3f& from, const osg::Vec3f& dir, float maxDist, bool includeWater = false) override;

        void enableActorCollision(const MWWorld::Ptr& actor, bool enable) override;

        int canRest() const override;
        ///< check if the player is allowed to rest

        void rest(double hours) override;
        void restOblivionHour(bool sleeping);
        void rechargeItems(float duration, bool activeOnly);

        /// \todo Probably shouldn't be here
        MWRender::Animation* getAnimation(const MWWorld::Ptr& ptr) override;
        const MWRender::Animation* getAnimation(const MWWorld::ConstPtr& ptr) const override;
        void reattachPlayerCamera() override;

        /// \todo this does not belong here
        void screenshot(osg::Image* image, int w, int h) override;

        /// Find center of exterior cell above land surface
        /// \return false if exterior with given name not exists, true otherwise
        ESM::RefId findExteriorPosition(std::string_view nameId, ESM::Position& pos) override;

        /// Find position in interior cell near door entrance
        /// \return false if interior with given name not exists, true otherwise
        ESM::RefId findInteriorPosition(std::string_view name, ESM::Position& pos) override;

        /// Enables or disables use of teleport spell effects (recall, intervention, etc).
        void enableTeleporting(bool enable) override;

        /// Returns true if teleport spell effects are allowed.
        bool isTeleportingEnabled() const override;

        /// Enables or disables use of levitation spell effect.
        void enableLevitation(bool enable) override;

        /// Returns true if levitation spell effect is allowed.
        bool isLevitationEnabled() const override;

        bool getGodModeState() const override;

        bool toggleGodMode() override;

        bool toggleScripts() override;
        bool getScriptsEnabled() const override;

        /**
         * @brief startSpellCast attempt to start casting a spell. Might fail immediately if conditions are not met.
         * @param actor
         * @return Success or the failure condition.
         */
        MWWorld::SpellCastState startSpellCast(const MWWorld::Ptr& actor) override;

        /**
         * @brief Cast the actual spell, should be called mid-animation
         * @param actor
         */
        void castSpell(const MWWorld::Ptr& actor, bool manualSpell = false) override;

        void launchMagicBolt(const ESM::RefId& spellId, const MWWorld::Ptr& caster, const osg::Vec3f& fallbackDirection,
            ESM::RefNum item) override;
        void launchProjectile(MWWorld::Ptr& actor, MWWorld::Ptr& projectile, const osg::Vec3f& worldPos,
            const osg::Quat& orient, MWWorld::Ptr& bow, float speed, float attackStrength, float attackWindUp) override;
        void updateProjectilesCasters() override;

        void applyLoopingParticles(const MWWorld::Ptr& ptr) const override;

        const std::vector<std::string>& getContentFiles() const override;
        void breakInvisibility(const MWWorld::Ptr& actor) override;

        // Allow NPCs to use torches?
        bool useTorches() const override;

        const osg::Vec4f& getSunLightPosition() const override;
        float getSunVisibility() const override;
        float getSunPercentage() const override;

        float getPhysicsFrameRateDt() const override;

        bool findInteriorPositionInWorldSpace(const MWWorld::CellStore* cell, osg::Vec3f& result) override;

        /// Teleports \a ptr to the closest reference of \a id (e.g. DivineMarker, PrisonMarker, TempleMarker)
        /// @note id must be lower case
        void teleportToClosestMarker(const MWWorld::Ptr& ptr, const ESM::RefId& id) override;

        /// List all references (filtered by \a type) detected by \a ptr. The range
        /// is determined by the current magnitude of the "Detect X" magic effect belonging to \a type.
        /// @note This also works for references in containers.
        void listDetectedReferences(
            const MWWorld::Ptr& ptr, std::vector<MWWorld::Ptr>& out, DetectionType type) override;

        /// Update the value of some globals according to the world state, which may be used by dialogue entries.
        /// This should be called when initiating a dialogue.
        void updateDialogueGlobals() override;

        /// Moves all stolen items from \a ptr to the closest evidence chest.
        void confiscateStolenItems(const MWWorld::Ptr& ptr) override;

        void goToJail() override;

        /// Spawn a random creature from a levelled list next to the player
        void spawnRandomCreature(const ESM::RefId& creatureList) override;

        void spawnEffect(VFS::Path::NormalizedView model, const std::string& textureOverride,
            const osg::Vec3f& worldPos, float scale = 1.f, bool isMagicVFX = true, bool useAmbientLight = true,
            std::string_view effectId = {}, bool loop = false) override;

        void removeEffect(std::string_view effectId) override;

        /// @see MWWorld::WeatherManager::isInStorm
        bool isInStorm() const override;

        /// @see MWWorld::WeatherManager::getStormDirection
        osg::Vec3f getStormDirection() const override;

        /// Resets all actors in the current active cells to their original location within that cell.
        void resetActors() override;

        bool isWalkingOnWater(const MWWorld::ConstPtr& actor) const override;

        /// Return a vector aiming the actor's weapon towards a target.
        /// @note The length of the vector is the distance between actor and target.
        osg::Vec3f aimToTarget(
            const MWWorld::ConstPtr& actor, const MWWorld::ConstPtr& target, bool isRangedCombat) override;

        bool isPlayerInJail() const override;

        void setPlayerTraveling(bool traveling) override;
        bool isPlayerTraveling() const override;

        /// Return terrain height at \a worldPos position.
        float getTerrainHeightAt(const osg::Vec3f& worldPos, ESM::RefId worldspace) const override;

        /// Return physical or rendering half extents of the given actor.
        osg::Vec3f getHalfExtents(const MWWorld::ConstPtr& actor, bool rendering = false) const override;

        /// Export scene graph to a file and return the filename.
        /// \param ptr object to export scene graph for (if empty, export entire scene graph)
        std::filesystem::path exportSceneGraph(const MWWorld::Ptr& ptr) override;

        /// Preload VFX associated with this effect list
        void preloadEffects(const ESM::EffectList* effectList) override;

        DetourNavigator::Navigator* getNavigator() const override;

        void updateActorPath(const MWWorld::ConstPtr& actor, const std::deque<osg::Vec3f>& path,
            const DetourNavigator::AgentBounds& agentBounds, const osg::Vec3f& start,
            const osg::Vec3f& end) const override;

        void removeActorPath(const MWWorld::ConstPtr& actor) const override;

        void setNavMeshNumberToRender(const std::size_t value) override;

        DetourNavigator::AgentBounds getPathfindingAgentBounds(const MWWorld::ConstPtr& actor) const override;

        bool hasCollisionWithDoor(
            const MWWorld::ConstPtr& door, const osg::Vec3f& position, const osg::Vec3f& destination) const override;

        bool isAreaOccupiedByOtherActor(const MWWorld::ConstPtr& actor, const osg::Vec3f& position) const override;

        void reportStats(unsigned int frameNumber, osg::Stats& stats) const override;

        std::vector<MWWorld::Ptr> getAll(const ESM::RefId& id) override;

        Misc::Rng::Generator& getPrng() override;

        MWRender::RenderingManager* getRenderingManager() override { return mRendering.get(); }

        MWRender::PostProcessor* getPostProcessor() override;

        DateTimeManager* getTimeManager() override { return mTimeManager.get(); }

        void setActorActive(const MWWorld::Ptr& ptr, bool value) override;
    private:
        // Engaged empty Ptr means a known actor without a resident scene.
        std::optional<Ptr> oblivionActorQuerySubject(const ESM::FormKey& actor) const;
        std::optional<double> oblivionScriptSpineUp(const ESM::FormKey& actor, bool facing) const;
        double oblivionActorSpineUp(const Ptr& actor, const MWRender::Animation& animation,
            const Nif::NiTransform& placement, bool facing) const;
        void validateOblivionContactDisarms(const MWMechanics::OblivionPhysicalContactDeltas& deltas) const;
        bool prepareOblivionCounterStrike(const Ptr& actor, MWMechanics::OblivionPhysicalContactDeltas& deltas);
        bool prepareOblivionContactReaction(std::uint64_t id, const Ptr& actor,
            ESM4::MeleeReactionKind kind, bool attacking, MWMechanics::OblivionPhysicalContactDeltas& deltas);
        std::unique_ptr<PreparedOblivionPhysicalContact> prepareOblivionPhysicalContactImpl(
            std::uint64_t id, const Ptr& attacker, const Ptr& victim,
            const MWMechanics::OblivionPhysicalContactDeltas& deltas, bool blockHit,
            bool attackerRecoil, PreparedOblivionPhysicalContact* previous, bool preSpeechParalysis = false,
            bool preSpeechPhysicalHit = false);
        std::unique_ptr<PreparedOblivionPhysicalContact> prepareOblivionPhysicalContactResources(
            std::uint64_t id, const Ptr& attacker, const Ptr& victim,
            const MWMechanics::OblivionPhysicalContactDeltas& deltas, bool blockHit = false,
            bool attackerRecoil = false, PreparedOblivionPhysicalContact* previous = nullptr,
            bool preSpeechParalysis = false, bool preSpeechPhysicalHit = false);
    };
}

#endif
