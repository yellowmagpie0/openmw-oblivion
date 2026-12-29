/*
  Copyright (C) 2026 OpenMW contributors

  This file is part of OpenMW.

  OpenMW is free software: you can redistribute it and/or modify it under the
  terms of the GNU General Public License version 3, or (at your option) any
  later version.
*/
#ifndef OPENMW_MWMECHANICS_OBLIVIONAI_H
#define OPENMW_MWMECHANICS_OBLIVIONAI_H

#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <osg/Vec3f>

#include <components/esm4/actor.hpp>
#include <games/oblivion/rules/aiselection.hpp>
#include <games/oblivion/rules/aiphase.hpp>
#include <games/oblivion/rules/detection.hpp>
#include <components/esm4/loadpack.hpp>
#include <games/oblivion/rules/pathgriddata.hpp>
#include <games/oblivion/state/runtimestate.hpp>

#include <apps/openmw/mwworld/ptr.hpp>
#include <games/oblivion/rules/detection.hpp>
#include <components/esm4/aiconditions.hpp>
#include <apps/openmw/mwworld/ptr.hpp>
#include <apps/openmw/mwmechanics/obstacle.hpp>
#include <games/oblivion/mechanics/oblivionpackageevents.hpp>
#include "obliviondoorstate.hpp"
#include <games/oblivion/mechanics/oblivionquestguidance.hpp>

namespace MWWorld
{
    class World;
}

namespace MWMechanics
{
    /// Native TES4 package/process coordinator.
    ///
    /// This is intentionally the only runtime owner of an Oblivion actor's
    /// active package and phase.  Ptrs, controller paths, and navmesh handles
    /// remain ephemeral; the maps below contain only stable state and the
    /// small amount of high-process intent needed for the current frame.
    class OblivionAiService final
    {
    public:
        explicit OblivionAiService(MWWorld::World& world);
        struct DialogueConditionInputs
        {
            // Original raw CRT sample, before modulo100. A supplied context
            // without a draw provider rejects a reached random condition.
            std::function<unsigned()> mRandomDraw;
            // nullopt uses the normal native query. A supplied MissingContext
            // rejects an expired projection instead of reading pre-hit state.
            std::function<std::optional<ESM4::ConditionValue>(const MWWorld::Ptr&, std::uint8_t)> mActorValue;
        };

        ~OblivionAiService();

        // Retain actual live actors/routes and event FIFO while World retains
        // their original cells, pathgrid runtime and physics graph. No callbacks or collision
        // projections run during detach/rollback. Diagnostic streams remain
        // process-wide. All retention operations belong between simulation/dispatch passes.
        class RetainedRuntime
        {
            friend class OblivionAiService;
            struct Data;
            std::unique_ptr<Data> mData;
            explicit RetainedRuntime(std::unique_ptr<Data> data);
        public:
            ~RetainedRuntime();
            RetainedRuntime(RetainedRuntime&&) noexcept;
            RetainedRuntime& operator=(RetainedRuntime&&) noexcept;
            RetainedRuntime(const RetainedRuntime&) = delete;
            bool detach() noexcept;
            // Coordinator-only temporary selection for outgoing graph disposal.
            // World must exchange its other services/graphs at the same boundary.
            bool exchange() noexcept;
            bool restore() noexcept;
            void discard() noexcept;
        };
        RetainedRuntime retainRuntime();

        void clear();

        bool handles(const MWWorld::ConstPtr& actor) const;
        void update(const MWWorld::Ptr& actor, float duration, bool highProcess);
        void onExternalPlacement(const MWWorld::Ptr& actor);
        // Advance actors whose CellStore is not resident.  This is a state-
        // only low-process pass; promotion to high process resumes the same
        // stable package/route intent through update().
        void updateUnloaded(float duration);
        // Publish a deferred lock into a newly materialized native door.
        void applyPendingDoorLockProjection(const MWWorld::Ptr& door);
        // A proprietor can admit customers without surrendering ownership or
        // changing a script's Public flag. Picking a lock grants no such access.
        static constexpr const char* DoorAccessKey = "native.door.admit_visitors";
        bool admitsVisitors(const ESM::FormKey& cell) const;
        // Door activation can move an actor between CellStores.  The actor
        // list commits those transitions after its iteration has finished.
        void commitPendingTransitions();
        void fastForward(float gameHours);
        // Conditions and faction checks enter the world through the same
        // reference queries as scripts. Borrow the index only in this pass.
        const OblivionSavedReferenceIndex* lowProcessReferenceIndex() const { return mLowProcessReferenceIndex; }

        bool evaluatePackage(const MWWorld::Ptr& actor);
        void questStageChanged(const ESM::FormKey& quest);
        bool addScriptPackage(const MWWorld::Ptr& actor, const ESM::FormKey& package);
        bool removeScriptPackage(const MWWorld::Ptr& actor);
        bool setPackageWaiting(const MWWorld::Ptr& actor, const ESM::FormKey& package, bool waiting);
        bool isPackageWaiting(const ESM::FormKey& package) const;
        bool forceFlee(const MWWorld::Ptr& actor, const ESM::FormKey& threat, float durationHours);
        bool setRestrained(const MWWorld::Ptr& actor, bool restrained);

        // Horse interaction is kept in the native coordinator so mounted
        // state, rider reciprocity, attachment, and persistence share one
        // authority. The class layer only creates the interaction action.
        bool isHorse(const MWWorld::ConstPtr& actor) const;
        ESM::FormKey playersLastRiddenHorse() const;
        bool isPlayersLastRiddenHorse(const ESM::FormKey& horse) const;
        bool mountHorse(const MWWorld::Ptr& rider, const MWWorld::Ptr& horse);
        bool dismountHorse(const MWWorld::Ptr& rider);
        // Player movement does not run package AI, but must still project an
        // existing rider relationship through the same attachment owner.
        bool updatePlayerMountedAttachment();

        bool setPathPoint(const ESM::FormKey& pathgrid, std::uint32_t node, bool enabled);
        bool hasLinkedPathPoints(const ESM::FormKey& object) const;
        bool setLinkedPathPoints(const ESM::FormKey& object, bool enabled);

        const ESM4::RuntimeActorAiState* state(const MWWorld::ConstPtr& actor) const;
        const ESM4::RuntimeActorAiState* state(const ESM::FormKey& actor) const;
        MWWorld::QuestDestination questDestination(const ESM::FormKey& reference, const MWWorld::Ptr& player) const;
        std::optional<osg::Vec3f> interiorMapPosition(const ESM::FormKey& cell, const ESM::RefId& atlas) const;
        bool referenceInCell(const ESM::FormKey& reference, const ESM::FormKey& cell) const;
        float referenceDistance(const MWWorld::Ptr& left, const MWWorld::Ptr& right) const;
        std::vector<ESM::FormKey> nearbyMapMarkers(const MWWorld::Ptr& player, float radius) const;
        std::optional<ESM::FormKey> currentPackage(const MWWorld::ConstPtr& actor) const;
        bool offersServicesNow(const ESM::FormKey& actor) const;
        ESM4::PackageProcedure currentProcedure(const MWWorld::ConstPtr& actor) const;
        bool isCurrentPackage(const MWWorld::ConstPtr& actor, const ESM::FormKey& package) const;
        bool isRestrained(const MWWorld::ConstPtr& actor) const;
        bool isRidingHorse(const MWWorld::ConstPtr& actor) const;
        // Derived from the current package graph; no extra saved idle/phase flag.
        bool isEscortRecipient(const MWWorld::ConstPtr& actor) const;

        bool getLOS(const MWWorld::ConstPtr& observer, const MWWorld::ConstPtr& target) const;
        ESM4::ConditionResult evaluateDialogueConditions(const MWWorld::Ptr& speaker,
            const MWWorld::Ptr& target, std::span<const ESM4::PackageCondition> conditions, bool diagnose = false,
            const DialogueConditionInputs* inputs = nullptr, std::optional<int> serviceMenu = std::nullopt) const;
        // Native IDLE conditions have a genuinely nullable opposite context.
        // Random draws, when reached, belong to the caller's preparation.
        ESM4::ConditionResult evaluateNativeIdleConditions(const MWWorld::Ptr& actor,
            std::span<const ESM4::PackageCondition> conditions, const DialogueConditionInputs& inputs) const;
        ESM4::DetectionResult detection(const MWWorld::ConstPtr& observer, const MWWorld::ConstPtr& target) const;

        // Resolve a stable TES4 reference through the native actor/reference
        // registry. ObScript queries and AI must use the same bridge so that
        // loaded ESM4 actors are addressable by their FormKey.
        MWWorld::Ptr resolveReference(const ESM::FormKey& key) const;

        // Ephemeral resident combat navigation. It never replaces or advances
        // the authored package/route; save restoration rebuilds it from the
        // persisted combat target and current physical positions.
        void approachCombatTarget(const MWWorld::Ptr& actor, const MWWorld::Ptr& target, float duration);
        void retreatFromCombatTarget(const MWWorld::Ptr& actor, const MWWorld::Ptr& target, float duration);
        void clearCombatRoute(const MWWorld::Ptr& actor);

        void capture(ESM4::RuntimeState& state) const;
        class PreparedRestore
        {
        public:
            ~PreparedRestore();
            PreparedRestore(PreparedRestore&&) noexcept;
            PreparedRestore& operator=(PreparedRestore&&) noexcept;
            bool commit() noexcept;
        private:
            friend class OblivionAiService;
            struct Impl;
            explicit PreparedRestore(std::unique_ptr<Impl> impl);
            std::unique_ptr<Impl> mImpl;
        };
        // Borrows this service and synchronous graph/physics registrations.
        // afterWorldClear omits outgoing physics handles and prepares overlays for reset graphs.
        PreparedRestore prepareRestore(const ESM4::RuntimeState& state, bool afterWorldClear = false);
        void restore(const ESM4::RuntimeState& state);
        bool playableRace(const MWWorld::Ptr& actor, const ESM::FormKey& base) const;
        bool matchesRace(const MWWorld::Ptr& actor, const ESM::FormKey& base, const ESM::FormKey& race) const;
        bool matchesClass(const MWWorld::Ptr& actor, const ESM::FormKey& base, const ESM::FormKey& actorClass) const;
        bool isGuard(const MWWorld::Ptr& actor) const;

    private:
        struct TargetRoute
        {
            std::vector<osg::Vec3f> mPoints;
            std::size_t mCursor = 0;
            ESM::FormKey mTarget;
            ESM::FormKey mCell;
            osg::Vec3f mDestination;
            float mRepath = 0.f;
            ObstacleCheck mObstacle;
        };
        struct LiveActor
        {
            struct Conversation
            {
                ESM::FormKey mInfo;
                bool mTargetSpeaking = false;
                unsigned mTurns = 0;
            };
            std::optional<Conversation> mConversation;
            ObstacleCheck mFollowObstacle;
            ESM::FormId mPlacedActorId;
            std::optional<bool> mRootEnabledByDefault;
            TargetRoute mCombatRoute;
            TargetRoute mGreetingRoute;
            // Combat cleanup must not erase the peaceful recipient's cursor.
            TargetRoute mEscortRoute;
            std::map<ESM::FormKey, ESM4::CalendarInstant> mCompletedDailyPackages;
            ESM4::RuntimeActorAiState mState;
            std::optional<ESM4::PackageCandidate> mScriptPackage;
            std::optional<ESM4::AIPackage> mTransientPackage;
            std::vector<ESM4::PathgridNodeKey> mRoute;
            // Ephemeral Recast route for continuous same-cell movement. The
            // native pathgrid route remains alongside it for stable node and
            // foreign-door intent, but this route is the primary motion path
            // whenever the resident navmesh can solve the segment.
            std::vector<osg::Vec3f> mContinuousRoute;
            // Native route cursor to resume at after the collision-aware
            // resident-cell segment has been consumed.
            std::optional<std::size_t> mContinuousRouteEndCursor;
            std::optional<osg::Vec3f> mDestination;
            ESM::FormKey mDestinationCell;
            // ACHR.XHRS identifies the actor's last-ridden horse. It is not
            // a mounted-state bit; current mounting is represented by the
            // persisted mState.mMount relationship.
            ESM::FormKey mLastRiddenHorse;
            std::optional<ESM4::ScheduleWindow> mSelectedWindow;
            osg::Vec3f mLastObservedPosition;
            ESM::FormKey mLastObservedCell;
            bool mHasObservedPosition = false;
            std::size_t mRouteCursor = 0;
            std::size_t mContinuousRouteCursor = 0;
            // A resolved PGRI edge is a walkable cell boundary, not a door.
            // Keep its destination while a resident actor physically crosses
            // the boundary; otherwise the next fixed step would see the
            // actor still in the source cell and steer it back to the source
            // node.
            std::optional<ESM4::PathgridNodeKey> mForeignRouteTarget;
            // A cell-to-cell segment may be represented by paired XTEL doors
            // instead of a native PGRI edge. The source-side route ends at
            // the door; this ephemeral marker carries the exact source-door
            // position until the boundary is reached. The stable door key is
            // kept in RuntimeState::mDoor once the segment is prepared.
            std::optional<ESM::FormKey> mRouteDoor;
            osg::Vec3f mRouteDoorPosition;
            // Kept out of RuntimeState because it is a diagnostic for the
            // current route build, not gameplay intent.  The next blocked
            // event uses it to distinguish a disconnected/missing graph from
            // an explicit PGRL edge that needs a door phase.
            std::string mLastRouteFailure;
            float mFixedRemainder = 0.0f;
            float mSelectionCheckTimer = 0.0f;
            bool mPendingDoor = false;
            bool mPendingArmorEquip = false;
            ESM::FormKey mLastApparelPackage; // Recheck the restored inventory on first resident update.
            ESM::FormKey mIgnoredPhysicalDoor;
            bool mPhysicalDoorOpened = false;
            bool mPendingRealization = false;
            bool mNeedsSelection = false;
            bool mStalledRouteRetryPending = false;
            // A restored assignment may predate the quest's current stage.
            bool mCheckPackageAfterStage = true;
            // Low-process movement advances the persisted last-valid position
            // while the resident actor remains at its old render position.
            // This bit makes that abstract position authoritative until the
            // actor is promoted or an external move invalidates it.
            bool mAbstractPositionDirty = false;
        };

        static bool stalledBeforeCrossCellRoute(const ESM4::RuntimeActorAiState& state);

        struct UnloadedLocation
        {
            ESM::FormKey mReference;
            ESM::FormKey mBase;
            ESM::FormKey mCell;
            osg::Vec3f mPosition;
            ESM::RecNameInts mType = ESM::REC_REFR4;
            bool mEnabled = true;
            bool mLocked = false;
            ESM::FormKey mOwner;
            ESM::RefId mKey;
            // Stable XTEL destination data for placed doors. The destination
            // marker's cell is resolved through mUnloadedLocationByReference
            // when a route is built, so no CellStore needs to be loaded just
            // to plan a low-process transition.
            ESM::FormKey mTeleportDoor;
            osg::Vec3f mTeleportPosition;
            ESM::FormId mRuntimeId;
            bool mOpenByDefault = false;
        };
        struct DoorStateCache
        {
            std::map<const UnloadedLocation*, OblivionDoorState> mDoors;
            std::optional<OblivionSavedReferenceIndex> mReferences;
            // A door route is evaluated for a single actor, before callbacks run.
            std::optional<std::vector<ESM4::ActorFaction>> mActorFactions;
        };

        MWWorld::World& mWorld;
        OblivionSavedReferenceIndex* mLowProcessReferenceIndex = nullptr;
        std::map<ESM::FormKey, LiveActor> mActors;
        std::map<ESM::FormKey, bool> mPackageWaiting;
        OblivionPackageDoneQueue mPendingPackageDone;
        std::vector<UnloadedLocation> mUnloadedLocations;
        std::map<ESM::FormKey, std::size_t> mUnloadedLocationByReference;
        std::vector<std::size_t> mNamedMapMarkers;
        std::map<ESM::FormKey, std::set<ESM::FormKey>> mQuestPackageBases;
        std::map<ESM::FormKey, std::vector<std::size_t>> mUnloadedLocationsByBase;
        std::map<std::uint32_t, std::vector<std::size_t>> mUnloadedLocationsByType;
        std::map<ESM::FormKey, std::vector<std::size_t>> mBedsByCell;
        // Package door policies address both the source and destination CELL.
        std::map<ESM::FormKey, std::vector<std::size_t>> mUnloadedDoorsByCell;
        std::map<ESM::FormKey, std::vector<std::size_t>> mUnloadedDoorsByDestinationCell;
        std::map<ESM::RefId, std::vector<std::size_t>> mExteriorGatesByDestination;
        // Strongly connected walking regions preserve disconnected components
        // inside one CELL. Directed PGRI edges and XTEL landings connect these
        // regions. Only topology is cached; access is checked for each plan.
        bool mDoorRegionIndexValid = false;
        bool mDoorQueryBatch = false;
        std::map<ESM::FormKey, std::uint64_t> mDoorGraphGenerations;
        std::map<ESM::FormKey, std::vector<std::size_t>> mDoorNodeRegions;
        std::vector<OblivionDoorRegion> mDoorRegions;
        std::vector<std::optional<std::pair<ESM4::PathgridNodeKey, ESM4::PathgridNodeKey>>> mDoorEndpoints;
        mutable std::map<std::pair<ESM::FormKey, ESM::FormKey>, ESM4::RuntimeDetectionVector> mDetectionVectors;
        mutable std::map<std::string, std::uint64_t> mDiagnosticCounters;
        mutable std::uint64_t mNextEvaluationGeneration = 1;
        mutable std::ofstream mEventStream;
        std::optional<ESM4::CalendarInstant> mSimulationNow;
        RetainedRuntime::Data* mRetainedRuntime = nullptr;
        void requireMutableRuntime() const;

        ESM::FormKey actorKey(const MWWorld::ConstPtr& actor) const;
        ESM::FormKey baseKey(const MWWorld::ConstPtr& actor) const;
        ESM::FormKey cellKey(const MWWorld::ConstPtr& actor) const;
        const ESM4::RuntimeReferenceState* savedReferenceState(const ESM::FormKey& key) const;

        LiveActor& ensure(const MWWorld::ConstPtr& actor);
        static void setPhase(LiveActor& live, ESM4::PackagePhase phase);
        static void clearPackageRoute(LiveActor& live);
        void recordPackageChange(const LiveActor& live, const ESM::FormKey& next);
        void dispatchPendingPackageDone();
        void synchronizeIdentity(LiveActor& live, const MWWorld::ConstPtr& actor);
        const ESM4::AIPackage* package(const ESM::FormKey& key) const;
        std::optional<ESM::FormKey> spawnPackageTemplate(const LiveActor& live) const;
        std::vector<ESM4::PackageCandidate> basePackages(const MWWorld::ConstPtr& actor) const;
        std::optional<ESM4::PackageCandidate> packageCandidate(
            const ESM::FormKey& key, ESM4::PackageSource source = ESM4::PackageSource::Base) const;
        ESM4::CalendarInstant now() const;
        bool reevaluateWaitingPackage(const LiveActor& live, const ESM4::AIPackage* package) const;
        bool hasExpiredOffscreenVisit(const LiveActor& live, const ESM4::AIPackage& package) const;
        ESM4::ConditionValue playerRealmCondition() const;
        ESM4::ConditionEvaluationContext conditionContext(
            const MWWorld::Ptr& actor, const LiveActor& live, const DialogueConditionInputs* dialogue = nullptr,
            const MWWorld::Ptr* boundTarget = nullptr) const;
        ESM4::PackageSelection select(const MWWorld::Ptr& actor, LiveActor& live, bool restart = true);

        MWWorld::Ptr ptrFor(const ESM::FormKey& key) const;
        MWWorld::Ptr loadedPtrFor(const ESM::FormKey& key) const;
        MWWorld::Ptr loadedActivatorFor(const ESM::FormKey& key) const;
        OblivionDoorState currentDoorState(const UnloadedLocation& door, DoorStateCache* cache = nullptr,
            const OblivionSavedReferenceIndex* references = nullptr) const;
        bool doorInterruptionResolved(const LiveActor& live, const MWWorld::Ptr* actor = nullptr) const;
        void buildUnloadedLocationIndex();
        void ensureDoorRegionIndex();
        void seedActors();
        void seedActors(std::map<ESM::FormKey, LiveActor>& actors);
        std::vector<ESM4::PackageCandidate> basePackages(const ESM::FormKey& base) const;
        ESM4::ConditionEvaluationContext unloadedConditionContext(
            const LiveActor& live, const ESM::FormKey& boundTarget = {}) const;
        ESM4::PackageSelection selectUnloaded(LiveActor& live, bool restart = true);
        bool approachesDisabledActivator(const ESM4::AIPackage& record) const;
        bool prepareEscortCompletion(LiveActor& live, const ESM4::AIPackage& package, bool arrived);
        void retryInterruptedLocation(LiveActor& live) const;
        std::optional<osg::Vec3f> resolveUnloadedDestination(const ESM4::AIPackage& package,
            LiveActor& live) const;
        bool prepareUnloadedRoute(LiveActor& live);
        bool prepareDoorRoute(LiveActor& live, const ESM4::PathgridNodeKey& start,
            const ESM::FormKey& destinationCell, const MWWorld::Ptr* actor = nullptr);
        void invalidateOverlayRoutes(const std::set<ESM::FormKey>& changedPathgrids);
        float unloadedMovementSpeed(const LiveActor& live) const;
        float travelArrivalRadius(const LiveActor& live) const;
        osg::Vec3f clearDiningPosition(const MWWorld::Ptr& actor, const LiveActor& live,
            const osg::Vec3f& position) const;
        osg::Vec3f clearFollowerPosition(const MWWorld::Ptr& actor, const LiveActor& live,
            const osg::Vec3f& position) const;
        bool refreshMovingTargetRoute(LiveActor& live, const ESM4::AIPackage& current,
            const MWWorld::Ptr& residentActor = {});
        bool shouldRunPackage(const LiveActor& live, const ESM4::AIPackage* current,
            const osg::Vec3f& position) const;
        bool waitsForEscortedPlayer(const ESM4::RuntimeActorAiState& state, const ESM4::AIPackage& package,
            const osg::Vec3f& position) const;
        bool advanceUnloadedMovement(LiveActor& live, float duration, bool& reached,
            std::optional<float> movementSpeed = std::nullopt);
        bool transitionUnloaded(LiveActor& live, const ESM4::PackagePhaseInput& input);
        void executeUnloadedFixedStep(LiveActor& live, float duration);
        void refreshCreatureGroupTarget(LiveActor& live, const ESM4::AIPackage& package);
        std::optional<MWWorld::Ptr> findReference(const MWWorld::ConstPtr& actor,
            const ESM::FormKey& key, std::optional<std::uint32_t> objectType) const;
        std::optional<osg::Vec3f> resolveTarget(const MWWorld::Ptr& actor, const ESM4::AIPackage& package,
            LiveActor& live, ESM::FormKey& targetKey) const;
        std::optional<osg::Vec3f> resolveDestination(const MWWorld::Ptr& actor,
            const ESM4::AIPackage& package, LiveActor& live, ESM::FormKey& targetKey) const;
        bool followDestinationReached(const MWWorld::Ptr& actor,
            const ESM4::AIPackage& package, const LiveActor& live, bool highProcess) const;
        bool prepareRoute(const MWWorld::Ptr& actor, LiveActor& live, const osg::Vec3f& destination,
            const ESM::FormKey& destinationCell);
        bool requestBlockingDoor(const MWWorld::Ptr& actor, LiveActor& live, const osg::Vec3f& target);
        bool advanceMovement(const MWWorld::Ptr& actor, LiveActor& live, float duration, bool highProcess,
            bool& reached);
        bool reconcileAbstractPosition(const MWWorld::Ptr& actor, LiveActor& live, bool allowCellChange = false);
        bool updateMountedAttachment(const MWWorld::Ptr& rider, LiveActor& live, bool highProcess);
        bool updateDialogueApproach(const MWWorld::Ptr& actor, LiveActor& live);
        bool updateNpcGreeting(const MWWorld::Ptr& actor, LiveActor& live, float duration);
        bool executeFixedStep(const MWWorld::Ptr& actor, LiveActor& live, float duration, bool highProcess);
        std::optional<ESM::FormKey> doorForEdge(const ESM4::PathgridNodeKey& source,
            const ESM4::PathgridNodeKey& destination) const;
        bool canUseDoor(const MWWorld::Ptr& actor, const LiveActor& live, const ESM::FormKey& doorKey, bool& locked) const;
        bool hasDoorOwnershipPermission(const LiveActor& live, const ESM::FormKey& owner,
            const MWWorld::Ptr* actor = nullptr, DoorStateCache* cache = nullptr) const;
        bool hasCellOwnershipPermission(const LiveActor& live, const ESM::FormKey& cell,
            const MWWorld::Ptr* actor = nullptr, DoorStateCache* cache = nullptr) const;
        bool canUseUnloadedDoor(const LiveActor& live, const UnloadedLocation& door, bool& locked,
            const MWWorld::Ptr* actor = nullptr, DoorStateCache* cache = nullptr) const;
        MWWorld::Ptr findMealContainer(const MWWorld::Ptr& actor, const LiveActor& live,
            const ESM4::AIPackage& package) const;
        bool hasMealEvent(const LiveActor& live) const;
        bool reserveAction(const MWWorld::Ptr& actor, LiveActor& live, const ESM4::AIPackage& package);
        bool canReadPlacedBook(const LiveActor& live, const ESM4::AIPackage& package) const;
        bool completeAction(const MWWorld::Ptr& actor, LiveActor& live);
        void releasePhysicalDoorCollision(const MWWorld::Ptr& actor, LiveActor& live) const;
        void stopMovement(const MWWorld::Ptr& actor) const;
        void recordDailyCompletion(LiveActor& live, bool onlyIfMissing = false);
        void prepareDailySelection(LiveActor& live, ESM4::PackageSelectionRequest& request);
        enum class DoorPolicyEvent { Start, Location, End };
        void applyPackageDoorPolicy(const LiveActor& live, DoorPolicyEvent event);
        void approachResidentTarget(const MWWorld::Ptr& actor, const MWWorld::Ptr& target,
            float duration, bool escort, bool retreat = false);
        void faceAndMove(const MWWorld::Ptr& actor, const osg::Vec3f& destination, bool run, bool sneak = false) const;
        bool transitionPackage(const MWWorld::Ptr& actor, LiveActor& live, const ESM4::PackagePhaseInput& input);
        void reportPhysicalDoorTransition(const LiveActor& initiator,
            const ESM::FormKey& door, const ESM::FormKey& cell, std::string_view reason) const;
        void logTransition(const LiveActor& live, ESM4::PackagePhase oldPhase, std::string_view reason) const;
        void logEvent(std::string_view event, const LiveActor& live, std::string_view reason = {}) const;
        void flushDiagnosticCounters();
        std::uint64_t stableChoice(const ESM::FormKey& actor, std::uint64_t generation) const;
        std::optional<ESM4::PathgridNodeKey> chooseWanderNode(const MWWorld::Ptr& actor,
            const ESM4::AIPackage& package, const LiveActor& live) const;
    };

    OblivionAiService* packageService(MWWorld::World& world);
    const OblivionAiService* packageService(const MWWorld::World& world);
}

#endif
