#pragma once

#include <games/oblivion/rules/inventorylimits.hpp>
#include <games/oblivion/world/runtimestorage.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>

namespace ESM4 { struct WeatherState; }

namespace Nif { struct NiTransform; }
namespace NifBullet
{
    enum class RagdollNativeKnockdownBlendDisposition;
    enum class RagdollNativeHitBlendDisposition;
    struct ActorRagdollDefinition;
    struct RagdollInternalCollisionFilter;
    struct RagdollNativeGetUpNodeResult;
}

namespace MWMechanics
{
    struct OblivionPhysicalContactDeltas;
    class OblivionSavedReferenceIndex;
}

namespace MWWorld
{
    struct OblivionVisualAbility;
    struct OblivionPhysicalDownRequest;
    struct OblivionPhysicalHitBlendRequest;
    struct OblivionPhysicalHitVelocityRequest;
    enum class OblivionInteractionKind;
    struct EquippedWeaponDrop;
    struct OblivionNativeIdleSelection;

    // The optional game supplies these operations. The caller passes the actual
    // world, including the detached world used during save validation.
    struct World::Game
    {
        // The headless validation world can lack live scene services.
        static void publishInventory(const Ptr& actor, ContainerStore& target, InventoryStore& staged);
        static MWPhysics::PhysicsSystem* physics(World& world) { return world.mPhysics.get(); }
        static Scene* scene(World& world) { return world.mWorldScene.get(); }
        static std::function<bool()> prepareWeather(World& world, const ESM4::WeatherState& state);
        static WeatherManager* weather(World& world) { return world.mWeatherManager.get(); }
        static Globals& globals(World& world) { return world.mGlobalVariables; }
        static Resource::ResourceSystem* resources(World& world) { return world.mResourceSystem; }

        class PreparedOblivionEquipmentNotification final : public EquipmentNotification
        {
            struct Data;
            std::unique_ptr<Data> mData;
            explicit PreparedOblivionEquipmentNotification(std::unique_ptr<Data> data);
            friend struct Game;
        public:
            ~PreparedOblivionEquipmentNotification() override;
            bool isValid() const noexcept;
            // Publish only after the associated resource transaction. No
            // allocation or observer runs here; cancellation invokes nothing.
            bool commit() noexcept override;
        };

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

        class PreparedOblivionGetUpIdle
        {
            struct Data;
            std::unique_ptr<Data> mData;
            explicit PreparedOblivionGetUpIdle(std::unique_ptr<Data> data);
            friend struct Game;
        public:
            ~PreparedOblivionGetUpIdle();
            PreparedOblivionGetUpIdle(const PreparedOblivionGetUpIdle&) = delete;
            PreparedOblivionGetUpIdle& operator=(const PreparedOblivionGetUpIdle&) = delete;
            const OblivionNativeIdleSelection& selection() const;
            bool isValid() const noexcept;
            bool commit() noexcept;
        };

        class PreparedOblivionPhysicalContact
        {
            struct Data;
            std::unique_ptr<Data> mData;
            explicit PreparedOblivionPhysicalContact(std::unique_ptr<Data> data);
            friend struct Game;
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

        class PreparedOblivionDynamicReferenceKey
        {
            friend struct Game;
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

        struct OblivionActorCopyIdentity
        {
            std::string mName;
            ESM::FormKey mRace;
            bool mFemale = false;
            int mLevel = 1;
        };

        static ESM4::RuntimeReferenceState* adoptActorLife(World& gameWorld, const Ptr& actor);
        static const ESM4::RuntimeReferenceState* findSavedReference(const World& gameWorld, const ESM::FormKey& key);
        static ESM4::RuntimeReferenceState* findSavedReference(World& gameWorld, const ESM::FormKey& key);
        static void setSavedReferenceEnabled(ESM4::RuntimeReferenceState& reference, bool enabled);
        static void propagateEnableChange(World& gameWorld, const ESM::FormKey& root, bool value);
        static void normalizeEnableParents(const World& gameWorld, ESM4::RuntimeState& state);
        static void discardReplacedReferences(const World& gameWorld, ESM4::RuntimeState& state);
        static ESM4::RuntimeReferenceState captureLiveReference(const World& gameWorld, const ConstPtr& ptr,
            const ESM::FormKeyResolver& resolver, const ESM4::RuntimeReferenceState* previous = nullptr);
        static void captureAnimatedReferenceState(const World& gameWorld, ESM4::RuntimeState& state);
        static void validateAnimatedReferenceState(const World& gameWorld, const ESM4::RuntimeState& state);
        static void updateAnimatedReference(World& gameWorld, const Ptr& ptr);
        static void synchronizeAnimatedReferencePoses(World& gameWorld);
        static void processTrapContacts(World& gameWorld);
        static std::shared_ptr<const OblivionFurnitureResources> chooseChairMarker(const World& gameWorld,
            const Ptr& furniture, const Ptr& actor, std::string_view actorModel, bool& occupied);
        static std::shared_ptr<const OblivionFurnitureResources> prepareFurnitureResources(const World& gameWorld,
            const ESM4::RuntimePlayerFurniture& seat, bool verifyHashes);
        static std::shared_ptr<const OblivionFurnitureResources> prepareFurnitureState(const World& gameWorld,
            const ESM4::RuntimeState& state);
        static Nif::NiTransform recoveryPlacement(const World& gameWorld, const Ptr& actor);
        static MWRender::NativeIdleResourceCache& idleResourceCache(const World& gameWorld);
        static std::shared_ptr<const OblivionGetUpResources> prepareGetUpResources(const World& gameWorld,
            const ESM4::RuntimeState& state, const ESMStore* incoming = nullptr);
        static void validateSnapshotContent(const ESM4::RuntimeState&,
            const std::vector<std::pair<std::string, std::string>>& identities);
        static void validateSaveStateImpl(const World& gameWorld,
            const ESM4::RuntimeState& state, PreparedOblivionServices* prepared,
            const ESMStore* incoming = nullptr);
        static void takeReference(World& gameWorld, const Ptr& ptr);
        static void takeReference(World& gameWorld, const Ptr& ptr, const Ptr& recipient);
        static std::optional<std::int32_t> getDispositionWithModifier(const World& gameWorld, const ESM::FormKey& actor,
            const ESM::FormKey& target, std::optional<std::int32_t> modifier);
        static std::optional<std::int32_t> modifyDispositionImpl(World& gameWorld, const ESM::FormKey& actor,
            const ESM::FormKey& target, float delta, bool scriptResult);
        static void capturePhysicalState(const World& gameWorld, ESM4::RuntimeState& state, const Ptr& player);
        static std::optional<Ptr> placeInventoryIngredient(World& gameWorld, const Ptr& actor, const Ptr& item, int count,
            CellStore& destination, ESM::Position position, std::optional<osg::Vec2f> cursor = std::nullopt);
        static void captureLooseWeaponState(const World& gameWorld, ESM4::RuntimeState& state);
        static void validateLooseWeaponState(const World& gameWorld, const ESM4::RuntimeState& state);
        // The callback must own its payload and guard any borrowed actor/store.
        // Drained at World::update, after controller/actor and physics updates.
        static std::unique_ptr<PreparedOblivionEquipmentNotification> prepareEquipmentNotification(World& gameWorld,
            std::function<void()> notification);
        // False means an observer cleared/replaced/destroyed this World; its
        // caller must return without accessing World state. Nested drains do
        // not consume work queued during the current dispatch.
        static bool dispatchEquipmentNotifications(World& gameWorld);
        static void validateSaveState(const World& gameWorld, const ESM4::RuntimeState& state);
        static std::unique_ptr<PreparedOblivionSaveState> prepareSaveState(World& gameWorld,
            const ESM4::RuntimeState& state, std::unique_ptr<ESMStore> definitions = {});
        static std::unique_ptr<PreparedOblivionSaveState> prepareSharedDefinitions(World& gameWorld,
            std::unique_ptr<ESMStore> definitions);
        static float getPlayerInventoryWeight(const World& gameWorld);
        static float getPlayerEncumbrance(const World& gameWorld);
        static bool updateBreath(World& gameWorld, const Ptr& actor, float duration);
        static std::optional<std::pair<float, float>> getBreath(const World& gameWorld, const Ptr& actor);
        static bool consumePotion(World& gameWorld, const Ptr& item, const Ptr& actor);
        static bool requestResourceCurrent(World& gameWorld, const Ptr& actor, std::uint8_t value, float requested);
        static bool requestStatModifier(World& gameWorld, const Ptr& actor, std::uint8_t value, bool damage, float requested);
        static bool requestStatBase(World& gameWorld, const Ptr& actor, std::uint8_t value, float requested);
        static bool initializeNonPlayerActor(World& gameWorld, const Ptr& actor, ESM4::ActorValueProcess process, bool activate = false);
        // Scene admission precedes controller replacement. Restored values win;
        // fresh Player construction includes the selected character passives.
        static bool activateActor(World& gameWorld, const Ptr& actor);
        static bool initializePlayerActor(World& gameWorld);
        static std::vector<ESM::FormKey> getPlayerKnownSpells(const World& gameWorld);
        // Validate/stage metadata, native bases and self-passive replacement
        // before one synchronous publication. Rendering follows acceptance.
        static bool replacePlayerCharacter(World& gameWorld, const ESM::NPC& candidate, const ESM::RefId& birthSign,
            const ESM::Class* customClass = nullptr, std::uint8_t characterGenerationFlags = 0);
        static bool updateFrameResources(World& gameWorld, const Ptr& actor, float duration, bool running);
        static bool spendJumpFatigue(World& gameWorld, const Ptr& actor);
        static std::optional<bool> isInCombat(const World& gameWorld, const Ptr& actor);
        static std::optional<bool> isInCombat(const World& gameWorld, const ESM::FormKey& actor);
        static std::optional<bool> isInCombatWith(const World& gameWorld, const Ptr& actor, const Ptr& opponent);
        static bool executeStartCombat(World& gameWorld, const Ptr& actor, const Ptr& opponent);
        static bool executeStopCombat(World& gameWorld, const Ptr& actor);
        static bool executeStopCombatAlarmOnActor(World& gameWorld, const Ptr& actor);
        // Bounded native interaction surface for the M5 prison slice.
        static void interactWithReference(World& gameWorld, const Ptr& ptr, OblivionInteractionKind kind, const Ptr& actor = {});
        static void activateReferenceDefault(World& gameWorld, const Ptr& ptr, const Ptr& actor);
        static void setLockpickPrompt(World& world, std::function<LockpickResult(const LockpickRequest&)> prompt);
        static bool isDefaultActivation(const World& gameWorld)
        {
            return gameWorld.runtimeStorage() && gameWorld.runtimeStorage()->mOblivionDefaultActivation;
        }
        static bool dispatchActivation(World& gameWorld, const Ptr& ptr, const Ptr& actor);
        static bool castScriptedUtilitySpell(World& gameWorld, const Ptr& source, const ESM::FormKey& spell, const Ptr& target);
        static bool releaseCreatureSpell(World& gameWorld, const Ptr& actor, const ESM::FormKey& spell);
        static bool castEnvironmentalFire(World& gameWorld, const Ptr& source, const ESM::FormKey& spell,
            const ESM::FormKey& target);
        static void updateEnvironmentalFire(World& gameWorld, float duration);
        static void validateEnvironmentalFire(const World& gameWorld, const ESM4::RuntimeState& state);
        // Process-owned configuration, independent of saved actor state. VERSION
        // and OS-processed text are resolved separately by the input adapter.
        static const ESM4::PhysicalBlendProfilesConfiguration& getPhysicalBlendConfiguration(const World& gameWorld);
        static void loadPhysicalBlendConfiguration(World& gameWorld,
            std::uint32_t version, const ESM4::PhysicalBlendProfilesValues& processedValues);
        // Explicit low-level graph adapter; the caller owns saved-state binding.
        static void beginActorPhysicalPose(World& gameWorld, MWRender::Animation& animation, const Ptr& actor,
            const NifBullet::ActorRagdollDefinition& authored, const Nif::NiTransform& placement,
            std::span<const std::uint32_t> resolvedPackedFilters, int collisionGroup, int collisionMask,
            const NifBullet::RagdollInternalCollisionFilter* internalFilter);
        // Bind the actual rendered NIF, physical owner and saved authority.
        // Selection, native morphology and collision policy belong to the caller.
        static void beginActorPhysicalPose(World& gameWorld, MWRender::Animation& animation, const Ptr& actor,
            const Nif::NiTransform& placement,
            std::span<const std::uint32_t> resolvedPackedFilters, int collisionGroup, int collisionMask,
            const NifBullet::RagdollInternalCollisionFilter* internalFilter);
        // Explicit discard releases saved ownership too; this does not select
        // native recovery policy. Scene unloading retains its physical snapshot.
        static void endActorPhysicalPose(World& gameWorld, MWRender::Animation& animation, const Ptr& actor);
        // Apply GetUp to the actual rendered actor scene root, and publish its
        // physical save projection under the worker barrier. Selection, slot5,
        // RNG and knocked-state progression belong to the recovery dispatcher.
        static std::vector<NifBullet::RagdollNativeGetUpNodeResult> setupActorGetUp(World& gameWorld,
            MWRender::Animation& animation, const Ptr& actor, float startKey);
        static std::vector<NifBullet::RagdollNativeKnockdownBlendDisposition> prepareActorKnockdownControllers(World& gameWorld,
            const Ptr& actor, std::span<const OblivionPhysicalDownRequest> requests);
        static std::vector<NifBullet::RagdollNativeHitBlendDisposition> prepareActorHitBlendControllers(World& gameWorld,
            const Ptr& actor, std::span<const OblivionPhysicalHitBlendRequest> requests, bool useQuadHit);
        static std::vector<NifBullet::RagdollNativeHitBlendDisposition> prepareActorHitControllers(World& gameWorld,
            const Ptr& actor, std::span<const OblivionPhysicalHitBlendRequest> blends, bool useQuadHit,
            std::span<const OblivionPhysicalHitVelocityRequest> velocities);
        static void advanceActorClock(World& gameWorld, float duration);
        // nullopt only while this actor has not entered native AV authority.
        // Reads resident or saved references without loading a cell.
        static std::optional<double> getScriptActorValue(World& gameWorld, const ESM::FormKey& actor, std::uint8_t value, bool base);
        static std::optional<std::int32_t> getFactionReaction(const World& gameWorld,
            const ESM::FormKey& from, const ESM::FormKey& to);
        static bool setFactionReaction(World& gameWorld, const ESM::FormKey& from, const ESM::FormKey& to, std::int32_t value);
        static const std::map<ESM::FormKey, bool>& questItemFlags(const World& gameWorld);
        static bool isQuestBook(const World& gameWorld, const ESM4::Book& book);
        static float bookWeight(const World& gameWorld, const ESM::Book& projected);
        static bool isQuestKey(const World& gameWorld, const ESM4::Key& key);
        static float keyWeight(const World& gameWorld, const ESM::Miscellaneous& projected);
        static bool setQuestItem(World& gameWorld, const ESM::FormKey& base, bool flag);
        static bool questItemsHidden(const World& gameWorld);
        static void setQuestItemsHidden(World& gameWorld, bool hidden);
        static bool setEssential(World& gameWorld, const ESM::FormKey& base, bool essential);
        static std::optional<bool> getEssentialOverride(const World& gameWorld, const ESM::FormKey& base);
        static std::vector<ESM4::ActorFaction> getReferenceFactions(const World& gameWorld, const ESM::FormKey& actor);
        static std::optional<ESM::FormKey> getReferenceScriptOverride(const World& gameWorld, const ESM::FormKey& actor);
        static std::vector<ESM4::ActorFaction> getActorFactions(const World& gameWorld, const ESM::FormKey& base);
        static std::int8_t getFactionRank(const World& gameWorld, const ESM::FormKey& actor, const ESM::FormKey& faction);
        static bool isInFaction(const World& gameWorld, const ESM::FormKey& actor, const ESM::FormKey& faction);
        static bool setFactionRank(World& gameWorld, const ESM::FormKey& actor, const ESM::FormKey& faction, std::int32_t rank);
        static std::optional<std::uint8_t> getPlayerFactionFlags(const World& gameWorld, const ESM::FormKey& faction);
        static bool setPlayerFactionFlag(World& gameWorld, const ESM::FormKey& faction, ESM4::FactionFlag flag, bool enabled);
        static void recordPlayerFactionOffense(World& gameWorld, const ESM::FormKey& owner, ESM4::FactionFlag offense);
        static void recordFactionTheft(World& gameWorld, const Ptr& source);
        static std::uint16_t getCellFlags(const World& gameWorld, const ESM4::Cell& cell);
        static bool setCellPublicFlag(World& gameWorld, const ESM::FormKey& cell, bool flag);
        static std::optional<std::string_view> getCellDisplayNameOverride(const World& gameWorld, const ESM4::Cell& cell);
        static bool setCellDisplayName(World& gameWorld, const ESM::FormKey& cell, std::string_view name);
        static ESM::FormId getCellOwner(const World& gameWorld, const ESM4::Cell& cell);
        static bool setCellOwner(World& gameWorld, const ESM::FormKey& cell, const ESM::FormKey& owner);
        static bool requestInteriorReset(World& gameWorld, const ESM::FormKey& cell);
        static void applyInteriorReset(World& gameWorld, CellStore& cell);
        static bool setAlerted(World& gameWorld, const ESM::FormKey& actor, std::int32_t value);
        static bool getAlerted(const World& gameWorld, const ESM::FormKey& actor);
        static std::optional<bool> getVampire(const World& gameWorld, const ESM::FormKey& actor);
        static std::optional<double> getScriptKnockedState(const World& gameWorld, const ESM::FormKey& actor);
        static std::optional<bool> getIgnoreFriendlyHits(const World& gameWorld, const ESM::FormKey& reference);
        // Generic process package selector includes Player's hidden base package.
        static std::optional<bool> hasBaseCombatPackage(const World& gameWorld, const ESM::FormKey& actor);
        static std::optional<bool> hasCombatController(const World& gameWorld, const ESM::FormKey& actor);
        static std::optional<bool> isCombatTarget(const World& gameWorld, const ESM::FormKey& actor, const ESM::FormKey& target);
        static std::optional<ESM::FormKey> getCombatTarget(const World& gameWorld, const ESM::FormKey& actor);
        static std::optional<std::uint16_t> getFriendHit(const World& gameWorld,
            const ESM::FormKey& actor, const ESM::FormKey& target);
        static std::optional<ESM::FormKey> getReferenceBaseKey(const World& gameWorld, const ESM::FormKey& reference);
        // Direct actor query bypasses the per-frame script cache. Unavailable
        // native ownership/process inputs return nullopt rather than a score.
        static std::optional<std::int32_t> getDisposition(const World& gameWorld,
            const ESM::FormKey& actor, const ESM::FormKey& target);
        static std::optional<std::int32_t> getScriptDisposition(World& gameWorld,
            const ESM::FormKey& actor, const ESM::FormKey& target);
        static std::optional<std::int32_t> modifyDisposition(World& gameWorld,
            const ESM::FormKey& actor, const ESM::FormKey& target, std::int32_t delta);
        // Native mechanical requests accept a float and leave every script
        // frame-cache pair untouched. The result is the fresh direct score.
        static std::optional<std::int32_t> modifyDispositionModifier(World& gameWorld,
            const ESM::FormKey& actor, const ESM::FormKey& target, float delta);
        static bool setIgnoreFriendlyHits(World& gameWorld, const ESM::FormKey& reference, std::int32_t value);
        static std::optional<double> getScriptIsLeftUp(const World& gameWorld, const ESM::FormKey& actor);
        static std::optional<double> getScriptIsFacingUp(const World& gameWorld, const ESM::FormKey& actor);
        static std::optional<double> getScriptIsWeaponOut(const World& gameWorld, const ESM::FormKey& actor);
        static std::optional<double> getScriptWeaponAnimationType(const World& gameWorld, const ESM::FormKey& actor);
        // Use the raw base model for idle lookup.
        static OblivionNativeIdleSelection prepareGetUpIdle(const World& gameWorld, const Ptr& actor);
        // Submit outstanding request loads and admit completed results on the
        // main thread. No IDLE selection, NI start, clock advance or RNG draw.
        static std::size_t updatePendingGetUpLoads(World& gameWorld, SceneUtil::WorkQueue& queue);
        static bool advanceGetUpPlayback(World& gameWorld, MWRender::Animation& animation, const Ptr& actor, float duration);
        static unsigned getPlayerSitting(const World& gameWorld);
        static unsigned getSleeping(const World& gameWorld, const ESM::FormKey& actor, const Ptr& resident);
        static unsigned getSitting(const World& gameWorld, const ESM::FormKey& actor, const Ptr& resident);
        static bool updateNpcFurniture(World& gameWorld, MWRender::Animation& animation, const Ptr& actor, float duration, bool interrupted);
        static bool rotateFurnitureView(World& gameWorld, float yaw, bool absolute = false);
        static bool activateFurniture(World& gameWorld, const Ptr& furniture, const Ptr& actor);
        static bool requestFurnitureExit(World& gameWorld);
        static bool updatePlayerFurniture(World& gameWorld, MWRender::Animation& animation, const Ptr& actor, float duration,
            bool interrupted);
        static bool updateActorRecovery(World& gameWorld, MWRender::Animation& animation, const Ptr& actor, float duration);
        // Selection/resource preparation only. Caller owns the native raw3
        // eligibility and root/FaceGen prefix. A null selection is inspectable
        // but cannot commit here: its distinct root-reset branch remains caller-owned.
        static std::unique_ptr<PreparedOblivionGetUpIdle> prepareGetUpIdleRequest(World& gameWorld,
            MWRender::Animation& animation, const Ptr& actor);
        // Borrow the current actor renderer with an already resolved native
        // reference placement. No process/knocked-state predicate participates.
        static double getActorIsLeftUp(const World& gameWorld, const Ptr& actor, const MWRender::Animation& animation,
            const Nif::NiTransform& placement);
        static double getActorIsFacingUp(const World& gameWorld, const Ptr& actor, const MWRender::Animation& animation,
            const Nif::NiTransform& placement);
        static bool setPlayerCrimeLevel(World& gameWorld, int amount);
        static bool requestReputation(World& gameWorld, const Ptr& actor, int amount);
        static std::optional<std::int32_t> getPlayerInfamy(const World& gameWorld);
        static bool modifyPlayerInfamy(World& gameWorld, std::int32_t delta);
        static bool modifyPlayerFame(World& gameWorld, std::int32_t delta);
        // False only for actors not yet registered with native value authority.
        static bool pushActorAway(World& gameWorld, const Ptr& source, const Ptr& actor, std::int32_t magnitude);
        static bool killActor(World& gameWorld, const Ptr& actor, const ESM::FormKey& killer);
        static bool resurrectActor(World& gameWorld, const Ptr& actor, bool preserveState);
        static std::uint64_t beginPhysicalAction(World& gameWorld, const Ptr& actor);
        static bool cancelPhysicalAction(World& gameWorld, std::uint64_t id, const Ptr& actor);
        // Player power-input selection precedes animation admission, including
        // failed starts. Playback is a separate successful-start continuation.
        static bool rollPlayerPowerAttackSpeech(World& gameWorld);
        static void dispatchPlayerPowerAttackSpeech(World& gameWorld, const Ptr& speaker);
        // Attacker Recoil currently requires an intact NPC on a blocked contact.
        static std::unique_ptr<PreparedOblivionPhysicalContact> preparePhysicalContact(World& gameWorld,
            std::uint64_t id, const Ptr& attacker, const Ptr& victim,
            const MWMechanics::OblivionPhysicalContactDeltas& deltas, bool blockHit = false,
            bool attackerRecoil = false);
        // Common hit phases for a Player/NPC pair, using the actual resource
        // prefix, synchronous automatic speech and fresh reaction/block queries.
        // One directed enemy with S4's explicit stationary style. Full combat
        // planning and general assault notification belong to later policy.
        static bool supportsEnemyHitNotification(const World& gameWorld, const Ptr& attacker, const Ptr& victim);
        static std::optional<unsigned> commitPlayerNpcHit(World& gameWorld, std::uint64_t id,
            const Ptr& attacker, const Ptr& victim, const MWMechanics::OblivionPhysicalContactDeltas& deltas,
            const std::function<void()>& beforeDamage = {});
        // Ordinary intact drawn NPC blocking. Missing native animation suppresses the
        // animation request; unsupported live bindings reject before contact.
        static bool prepareBlockHitReaction(World& gameWorld, std::uint64_t id, const Ptr& victim,
            MWMechanics::OblivionPhysicalContactDeltas& deltas);
        static bool prepareStaggerReaction(World& gameWorld, std::uint64_t id, const Ptr& victim,
            MWMechanics::OblivionPhysicalContactDeltas& deltas);
        // Explicit owned render/animation context, also used by synthetic asset tests.
        // Requests must exactly match Drop dispositions and intact disarms.
        static std::unique_ptr<PreparedOblivionPhysicalContact> preparePhysicalContactWithWeaponDrops(World& gameWorld,
            std::uint64_t id, const Ptr& attacker, const Ptr& victim,
            const MWMechanics::OblivionPhysicalContactDeltas& deltas, MWRender::Objects& objects,
            MWPhysics::PhysicsSystem& physics, std::span<const EquippedWeaponDrop> drops);
        static bool commitPhysicalContact(World& gameWorld, std::uint64_t id, const Ptr& attacker, const Ptr& victim,
            const MWMechanics::OblivionPhysicalContactDeltas& deltas);
        static bool executeActorValueCommand(World& gameWorld, const ESM::FormKey& actor, std::uint8_t value,
            ESM4::ActorValueCommand command, ESM4::ActorValueCommandSource source, std::int32_t requested);
        static bool executeActorValueCommand(World& gameWorld, const Ptr& actor, std::uint8_t value,
            ESM4::ActorValueCommand command, ESM4::ActorValueCommandSource source, std::int32_t requested);
        // Explicit native Player skill use; fractional XP lives in shared NPC stats.
        static void usePlayerSkill(World& gameWorld, unsigned skill, unsigned usage, float scale = 1.f);
        static void updatePlayerSkill(World& gameWorld, unsigned skill, std::int32_t count, float experience = 0.f,
            const ESM::FormKey& skillBook = {});
        static bool readSkillBook(World& gameWorld, const Ptr& book);
        static bool playerHasItem(World& gameWorld, const ESM::RefId& id);
        static int playerItemCount(World& gameWorld, const ESM::FormKey& key);
        static int changePlayerInventory(World& gameWorld,
            const ESM::FormKey& key, int delta, const ESM::FormKey& owner = {}, bool dispatchAddEvent = false);
        static std::optional<Ptr> dropInventoryIngredient(World& gameWorld,
            const Ptr& actor, const Ptr& item, size_t count, float cursorX, float cursorY);
        static bool dropPackageIngredient(World& gameWorld,
            const Ptr& actor, const ESM::FormKey& ingredient, int count, const Ptr& marker);
        static std::optional<Ptr> dropInventoryLooseItem(World& gameWorld,
            const Ptr& actor, const Ptr& item, size_t count, float cursorX, float cursorY);
        static int addPlayerInventoryItem(World& gameWorld, ESM4::RuntimeInventoryItem item, bool dispatchAddEvent = false);
        static bool equipPlayerItem(World& gameWorld, const ESM::FormKey& key, bool equip);
        static void notifyItemEquipped(World& gameWorld, const Ptr& actor, const Ptr& item);
        static bool equipActorItem(World& gameWorld, const Ptr& actor, const ESM::FormKey& key, bool equip);
        static int addNativeInventoryItem(World& gameWorld, const Ptr& actor, const ESM::FormKey& key, int count);
        static int removeNativeInventoryItem(World& gameWorld, const Ptr& actor, const ESM::FormKey& key, int count);
        static std::vector<ESM4::RuntimeInventoryItem> captureInventory(const World& gameWorld, const Ptr& actor);
        static void updateBoundEquipment(World& gameWorld, const Ptr& actor, bool castPower = false, bool expirePower = false);
        static void advanceBoundEquipment(World& gameWorld, double seconds);
        static bool updatePlayerBoundSpells(World& gameWorld, const ESM::FormKey& cast, double elapsed);
        static std::unique_ptr<InventoryStore> prepareSavedActorInventory(const World& gameWorld, const Ptr& actor);
        static std::unique_ptr<InventoryStore> prepareContainerInventory(World& gameWorld, const Ptr& container);
        static bool actorItemEquipped(const World& gameWorld, const Ptr& actor, const ESM::FormKey& key);
        static std::uint32_t equipmentSlots(const World& gameWorld, const Ptr& item, int sharedSlot);
        static void playerEquipmentChanged(World& gameWorld);
        static bool setPlayerHotkey(World& gameWorld, const ESM::RefId& sharedId, int hotkey);
        static std::optional<std::array<ESM::RefId, Oblivion::InventoryHotkeyCount>> playerItemHotkeys(
            const World& gameWorld);
        static std::optional<std::vector<std::pair<ESM::RefId, std::uint32_t>>>
            referenceEquipment(const World& gameWorld, const Ptr& actor);
        static std::optional<ESM4::ActorDrawState> captureActorDrawState(const World& gameWorld, const Ptr& actor);
        static std::optional<ESM4::ActorDrawState> savedActorDrawState(const World& gameWorld, const Ptr& actor);
        static bool restoreActorDrawState(const World& gameWorld, const Ptr& actor);
        // Defined and selected only by the optional game module.
        static ContentSetup contentSetup();
        static void readState(World& gameWorld, ESM::ESMReader& reader);
        static std::optional<bool> getReferenceEnabled(const World& gameWorld, const ESM::FormKey& key,
            const MWMechanics::OblivionSavedReferenceIndex* references = nullptr);
        static void synchronizeEnableParents(World& gameWorld, CellStore* loadingCell = nullptr);
        // Apply the validated native snapshot read by readRecord. World data
        // restoration precedes optional scene attachment in saveLoaded.
        static void updateLevelledActors(World& gameWorld);
        static void applyRuntimeState(World& gameWorld);
        static ESM4::RuntimeState captureRuntimeState(const World& gameWorld);
        static bool releaseStaffProjectile(World& gameWorld, const Ptr& actor, const ESM::FormKey& enchantment, float chargeCost);
        static bool releasePlayerSpellProjectile(World& gameWorld, const ESM::FormKey& spell, float power);
        static bool releasePlayerAbsorbFatiguePower(World& gameWorld, const ESM::FormKey& spell, Ptr& hitTarget);
        static bool releasePlayerTouchCharm(World& gameWorld, const ESM::FormKey& spell, float power, bool& applied);
        static bool releaseAccessionSummon(World& gameWorld, const ESM4::Spell& spell);
        static bool isPlayerSummon(const World& gameWorld, const ESM::FormKey& actor);
        static bool isDemoralized(const World& gameWorld, const ESM::FormKey& actor);
        static void updateAccessionSummons(World& gameWorld, float duration);
        static void updateMagicProjectiles(World& gameWorld, float duration);
        static void validateMagicProjectiles(const World& gameWorld, const ESM4::RuntimeState& state);
        static bool releaseArrow(World& gameWorld, std::uint64_t draw, MWRender::Animation& animation);
        static void updateArrowProjectiles(World& gameWorld, float duration);
        static void validateArrowProjectiles(
            const World& gameWorld, const ESM4::RuntimeState& state, const ESMStore* incoming);
        static bool beginHeldBlock(World& gameWorld, const Ptr& actor, std::string_view group);
        static bool releaseHeldBlock(World& gameWorld, const Ptr& actor);
        static bool cancelHeldBlock(World& gameWorld, const Ptr& actor);
        static bool releaseCounterBlock(World& gameWorld, const Ptr& actor, std::string_view heldGroup);
        // Preparation/cancellation do not advance the serial saved in T4ST.
        // Keys belong to the fixed native-reference namespace. Clear, successful
        // restore, registry changes and owner destruction retire old handles.
        static std::unique_ptr<PreparedOblivionDynamicReferenceKey> prepareDynamicReferenceKey(World& gameWorld);
        // Reserve a contiguous group without advancing the saved serial. One
        // successful commit advances by the entire group, including exhaustion.
        static std::unique_ptr<PreparedOblivionDynamicReferenceKey> prepareDynamicReferenceKeys(World& gameWorld, std::size_t count);
        static void validateSpawn(const World& gameWorld, const ESM4::RuntimeReferenceState& reference);
        static std::optional<OblivionActorCopyIdentity> getActorCopyIdentity(const World& gameWorld, const ESM::FormKey& actor);
        static std::optional<OblivionVisualAbility> getActorVisualAbility(const World& gameWorld, const ESM::FormKey& actor);
        static std::optional<ESM::FormKey> getCopiedActorCombatStyle(const World& gameWorld, const ESM::FormKey& actor);
        static bool setCopiedActorCombatStyle(World& gameWorld, const ESM::FormKey& actor, const ESM::FormKey& style);
        static ESM::FormKey placeActorAt(World& gameWorld, const Ptr& anchor, const ESM::FormKey& base, bool copyActor = false,
            std::optional<ESM::Position> position = std::nullopt);
        static std::optional<ESM::FormKey> placeItemAt(World& gameWorld,
            const Ptr& anchor, const ESM::FormKey& base, const Ptr& source = {}, int count = 1);
        // Retain current physical projections before scene ownership is released.
        // Validation failure leaves native authority and physical owners intact.
        static void retainPhysicalState(World& gameWorld);
        // Scene-resource admission for an existing registered native reference.
        // Returning false leaves ordinary static insertion to the caller.
        static bool restoreLooseWeaponScene(const World& gameWorld, const Ptr& ptr, MWRender::Objects& objects,
            MWPhysics::PhysicsSystem& physics, const VFS::Path::Normalized& model,
            const osg::Quat& rotation);
        static bool restoreAnimatedReferenceScene(const World& gameWorld, const Ptr& ptr);
        static Ptr getMerchantContainer(World& gameWorld, const ConstPtr& merchant);
        static void getMerchantContainers(World& world, const ConstPtr& merchant, std::vector<Ptr>& out);
        static bool tradeMerchantItem(World& gameWorld, const Ptr& merchant, const Ptr& item, int count,
            int price, bool buying, int haggle = 0);
        static void restHour(World& gameWorld, bool sleeping);
        // Engaged empty Ptr means a known actor without a resident scene.
        static std::optional<Ptr> actorQuerySubject(const World& gameWorld, const ESM::FormKey& actor);
        static std::optional<double> scriptSpineUp(const World& gameWorld, const ESM::FormKey& actor, bool facing);
        static double actorSpineUp(const World& gameWorld, const Ptr& actor, const MWRender::Animation& animation,
            const Nif::NiTransform& placement, bool facing);
        static void validateContactDisarms(const World& gameWorld, const MWMechanics::OblivionPhysicalContactDeltas& deltas);
        static bool prepareCounterStrike(World& gameWorld, const Ptr& actor, MWMechanics::OblivionPhysicalContactDeltas& deltas);
        static bool prepareContactReaction(World& gameWorld, std::uint64_t id, const Ptr& actor,
            ESM4::MeleeReactionKind kind, bool attacking, MWMechanics::OblivionPhysicalContactDeltas& deltas);
        static std::unique_ptr<PreparedOblivionPhysicalContact> preparePhysicalContactImpl(World& gameWorld,
            std::uint64_t id, const Ptr& attacker, const Ptr& victim,
            const MWMechanics::OblivionPhysicalContactDeltas& deltas, bool blockHit,
            bool attackerRecoil, PreparedOblivionPhysicalContact* previous, bool preSpeechParalysis = false,
            bool preSpeechPhysicalHit = false);
        static std::unique_ptr<PreparedOblivionPhysicalContact> preparePhysicalContactResources(World& gameWorld,
            std::uint64_t id, const Ptr& attacker, const Ptr& victim,
            const MWMechanics::OblivionPhysicalContactDeltas& deltas, bool blockHit = false,
            bool attackerRecoil = false, PreparedOblivionPhysicalContact* previous = nullptr,
            bool preSpeechParalysis = false, bool preSpeechPhysicalHit = false);
    };

    using Game = World::Game;
}
