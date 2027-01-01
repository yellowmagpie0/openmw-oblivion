#ifndef GAME_MWWORLD_OBLIVIONSCRIPTMANAGER_H
#define GAME_MWWORLD_OBLIVIONSCRIPTMANAGER_H

#include <games/oblivion/state/runtimestate.hpp>
#include <games/oblivion/obscript/compiler.hpp>
#include <games/oblivion/obscript/vm.hpp>

#include <array>
#include <filesystem>
#include <functional>
#include <iosfwd>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <vector>

#include <games/oblivion/mechanics/obliviondoorstate.hpp>
#include <apps/openmw/mwworld/ptr.hpp>
#include <games/oblivion/world/oblivionmaptravel.hpp>

namespace ESM4 { class IdleTree; struct Ingredient; struct Potion; struct Reference; struct Spell; struct SpellEffect; }

namespace MWWorld
{
    class ESMStore;
    class World;

    // Main-thread host for the portable M6 ObScript Program. Commands mutate
    // the native TES4 world immediately; dispatch is synchronous and bounded.
    class OblivionScriptManager final : public ObScript::RuntimeHost
    {
    public:
        OblivionScriptManager(World& world, ESMStore& store, const std::vector<std::string>& contentFiles);

        // Share a saved-reference index across one simulation pass. Structural
        // edits discard the borrowed view, so subsequent queries see new rows.
        class ScopedReferenceQueries
        {
            friend class OblivionScriptManager;
            OblivionScriptManager& mOwner;
            ScopedReferenceQueries* mPrevious;
            std::optional<MWMechanics::OblivionSavedReferenceIndex> mIndex;

        public:
            explicit ScopedReferenceQueries(OblivionScriptManager& owner);
            ~ScopedReferenceQueries();
            ScopedReferenceQueries(const ScopedReferenceQueries&) = delete;
            ScopedReferenceQueries& operator=(const ScopedReferenceQueries&) = delete;
        };

        // Keep actual locals, quest nodes, speech queues and diagnostic state.
        // Prepare while dispatch is idle; mutation is blocked until detach.
        // Scope exit restores without dispatching callbacks. Process-local
        // scheduled-event flags and command telemetry never roll back.
        // Caller must retain World services and audio alongside this handle.
        class RetainedRuntime
        {
            friend class OblivionScriptManager;
            struct Data;
            std::unique_ptr<Data> mData;
            explicit RetainedRuntime(std::unique_ptr<Data> data);
        public:
            ~RetainedRuntime();
            RetainedRuntime(RetainedRuntime&&) noexcept;
            RetainedRuntime& operator=(RetainedRuntime&&) noexcept;
            RetainedRuntime(const RetainedRuntime&) = delete;
            bool detach() noexcept;
            // Coordinator-only selection during discarded-runtime disposal.
            // Exchange the other World services at the same idle boundary.
            bool exchange() noexcept;
            bool restore() noexcept;
            void discard() noexcept;
        };
        RetainedRuntime retainRuntime();

        ~OblivionScriptManager() override;

        void clear();
        void startNewGame();
        // Full script phase including bound equipment and queued death callbacks.
        void runPhase(double secondsPassed);
        void dispatchBlockingMenu(int menu);
        void update(double secondsPassed);
        void dispatchDeathEvents();
        void usePrisonBed(const Ptr& bed);
        void usePrisonDoor(const Ptr& door);
        class PreparedItemScriptTransfer
        {
        public:
            virtual ~PreparedItemScriptTransfer() = default;
            virtual bool isValid() const noexcept = 0;
            virtual bool commit() noexcept = 0;
        };

        static constexpr char NoRumorsKey[] = "obscript.no_rumors";
        static constexpr char ActorAiDisabledKey[] = "obscript.actor_ai_disabled";
        static constexpr char ActorAlphaKey[] = "obscript.actor_alpha";
        bool dispatchObjectEvent(const Ptr& self, std::string_view event, const Ptr& actionReference = {});
        bool dispatchObjectEvent(const ESM::FormKey& self, std::string_view event,
            const ESM::FormKey& actionReference = {}, const ESM::FormKey& filter = {});
        void dispatchWeaponHit(const Ptr& victim, const Ptr& attacker, const ESM::FormKey& weapon);
        bool dispatchActivation(const Ptr& self, const Ptr& actionReference);
        Ptr dispatchLootedItem(const Ptr& source, const Ptr& item);
        void notifyPlayerEquip(const Ptr& item);
        bool dispatchInventoryEquip(const Ptr& actor, const Ptr& item);
        std::function<void()> prepareInventoryUnequip(const Ptr& actor, const Ptr& item);
        bool deliverPackageItem(const Ptr& source, const Ptr& destination, const ESM::FormKey& item, int count);
        bool hasActorPackageEvent(const ESM::FormKey& actor, const ESM::FormKey& base, std::string_view event) const;
        const std::set<ESM::FormKey>& playerScriptedAbilities() const;
        struct PlayerTimedEffect
        {
            ESM::FormKey mSource;
            ESM::FormKey mScript;
            double mRemainingSeconds;
        };
        std::vector<PlayerTimedEffect> playerTimedEffects() const;
        bool supportsScriptedAbility(const ESM4::Spell& spell) const;
        bool hasInventoryAddEvent(const ESM::FormKey& base) const;
        bool hasPotionPickupScript(const ESM::FormKey& base) const;
        bool hasInventoryFrameEvent(const ESM::FormKey& base) const;
        bool hasOnlyInventoryEvents(const ESM::FormKey& base) const;
        bool supportsInventoryTrade(const ESM::FormKey& base) const;
        bool hasStatelessInventoryEvents(const ESM::FormKey& base) const;
        bool dispatchInventoryAdd(const Ptr& actor, const Ptr& item);
        void dispatchInventorySell(const Ptr& recipient, const ESM::FormKey& owner, const Ptr& seller);
        bool canRetireConsumedInventoryOwner() const { return !mDepth && !mRetainedRuntime; }
        // Caller validates idle admission before publishing its inventory debit.
        void retireConsumedInventoryOwner(const ESM::FormKey& owner);
        // Move existing item locals between inventory and native world identity.
        // Preparation allocates; publication neither dispatches nor allocates.
        // Explicit initialization requires a null source and a supported
        // stateless program; other transfers require an existing owner.
        class ItemTransfer final : public PreparedItemScriptTransfer
        {
            friend class OblivionScriptManager;
            struct Data;
            std::unique_ptr<Data> mData;
            explicit ItemTransfer(std::unique_ptr<Data> data);
        public:
            ~ItemTransfer() override;
            bool isValid() const noexcept override;
            bool commit() noexcept override;
        };
        std::unique_ptr<PreparedItemScriptTransfer> prepareItemScriptTransfer(
            const ESM::FormKey& base, const ESM::FormKey& from, const ESM::FormKey& to,
            bool initializeStateless = false);
        void setStage(const ESM::FormKey& quest, std::int32_t stage);
        MapMarkerReveals revealedMapMarkers() const;
        std::vector<std::string> menuVoiceFiles(const ESM::FormKey& info, const Ptr& actor) const;
        bool hasSpokenDialogueInfo(const ESM::FormKey& info) const;
        void markSpokenDialogueInfo(const ESM::FormKey& info);
        bool hasTalkedToPlayer(const ESM::FormKey& actor) const;
        void markTalkedToPlayer(const ESM::FormKey& actor);
        std::uint32_t playerMiscStat(std::int64_t index) const;
        bool playerIsMurderer() const;
        bool playerCanFeedOn(const Ptr& victim) const;
        bool playerFeedOn(const Ptr& victim);
        bool hasNoRumors(const ESM::FormKey& actor) const;
        const ESM4::Reference* resolveRandomOblivionGate(const ESM4::Reference& entrance);
        bool isUnconscious(const ESM::FormKey& actor) const;
        bool isGhost(const ESM::FormKey& actor) const;
        bool isDead(const ESM::FormKey& actor) const;
        bool isActorAiDisabled(const ESM::FormKey& actor) const;
        float scriptedActorAlpha(const ESM::FormKey& actor) const;
        bool isScriptActivating(const ESM::FormKey& key) const { return mSuppressedActivations.contains(key); }
        std::int64_t playerInfamy() const;
        void notifyPlayerMurder();
        void dispatchDialogueResponseResult(const ESM::FormKey& info, const Ptr& actor);
        // Shared native conditions/order/history selection for speech and
        // interactive menus. Selection alone does not execute a response.
        std::optional<ESM::FormKey> selectNativeDialogueInfo(
            const ESM::FormKey& topic, const Ptr& actor, const Ptr& target,
            std::optional<int> serviceMenu = std::nullopt) const;
        enum class TopicStatus { Unavailable, New, Heard };
        TopicStatus dialogueTopicStatus(const ESM::FormKey& topic, const Ptr& actor, const Ptr& target) const;
        void markHeardDialogue(const Ptr& actor, const ESM::FormKey& topic, const ESM::FormKey& info);
        // Automatic dialogue plays only the first response.
        void dispatchAutomaticDialogueResponse(const ESM::FormKey& topic, const Ptr& actor, const Ptr& target);
        // Resolve a linked NPC conversation against the participants' current conditions.
        std::optional<ESM::FormKey> nextConversationInfo(const ESM::FormKey& previous,
            Ptr& speaker, Ptr& listener) const;
        bool playSelectedIdle(const Ptr& actor, std::optional<unsigned> packageUses);
        std::string_view selectedIdleAnimation(const Ptr& actor) const;
        double playPackageDialogue(const ESM::FormKey& info, const Ptr& speaker, const Ptr& listener);
        void dispatchDialogueResult(const ESM::FormKey& info, std::uint32_t ordinal, const Ptr& actor = {});
        void dispatchEffect(
            const ESM::FormKey& script, std::string_view event, const Ptr& target, const Ptr& caster = {});
        bool supportsInstantWeaponEffect(const ESM::FormKey& script) const;
        void dispatchInstantWeaponEffect(const ESM::FormKey& script, const Ptr& target, const Ptr& caster);
        bool supportsUpdatingEffect(const ESM::FormKey& script) const;
        bool supportsStartFinishEffect(const ESM::FormKey& script) const;
        bool supportsStartEffect(const ESM::FormKey& script) const;
        bool supportsFinishEffect(const ESM::FormKey& script) const;
        void dispatchSelfEffect(const ESM::FormKey& source, const ESM4::SpellEffect& effect);
        bool dispatchTimedEffect(const ESM::FormKey& source, const ESM::FormKey& caster,
            const ESM4::SpellEffect& effect, const Ptr& target);
        bool dispatchVoiceOfSheogorath(const ESM::FormKey& source, const ESM4::SpellEffect& effect, const Ptr& target);
        bool dispatchInstantStaffEffect(const ESM::FormKey& script, const Ptr& target, const Ptr& caster);
        void updateCreatureWaterHealing(const Ptr& actor, bool alive);
        bool supportsScriptedWeaponPoison(const ESM4::Potion& potion) const;
        void dispatchScriptedWeaponPoison(const ESM::FormKey& poison, const Ptr& target, const Ptr& caster);
        bool isActorSpellRemoved(const ESM::FormKey& actor, const ESM::FormKey& spell) const;
        bool consumeInstantScriptedPotion(const Ptr& item, const Ptr& actor, const ESM4::Potion& potion);
        std::optional<std::array<float, 3>> scriptedRestoration(const ESM4::Potion& potion) const;
        static constexpr double sIngredientSeconds = 1;
        bool canUseScriptedIngredient(const ESM::FormKey& source) const;
        double dispatchScriptedIngredient(const ESM::FormKey& source);

        void capture(ESM4::RuntimeState& state) const;
        class PreparedRestore
        {
        public:
            ~PreparedRestore();
            PreparedRestore(PreparedRestore&&) noexcept;
            PreparedRestore& operator=(PreparedRestore&&) noexcept;
            bool commit() noexcept;

        private:
            friend class OblivionScriptManager;
            struct Impl;
            explicit PreparedRestore(std::unique_ptr<Impl> impl);
            std::unique_ptr<Impl> mImpl;
        };
        // Synchronous preparation borrows this manager; discard cancels, and
        // commit swaps persistent state once without callbacks; diagnostic
        // logging is best effort and cannot reject the completed replacement.
        PreparedRestore prepareRestore(const ESM4::RuntimeState& state);
        void restore(const ESM4::RuntimeState& state);
        void writeRuntimeReport() const;

        const ESM4::RuntimeQuestState* findQuestState(const ESM::FormKey& quest) const;
        struct QuestStageSource
        {
            ObScript::ScriptUnitId mUnit;
            std::string mEvent;
            std::uint32_t mLine;
            std::optional<int> mStage;
            std::vector<std::uint32_t> mGuardLines;
        };
        std::vector<QuestStageSource> findQuestStageSources(const ESM::FormKey& quest) const;
        std::optional<double> scriptVariable(const ESM::FormKey& target, std::int32_t index) const;
        std::optional<double> scriptVariable(const Ptr& target, std::string_view name) const;
        std::optional<double> questVariable(const ESM::FormKey& quest, std::int32_t index) const;
        // nullopt permits normal head tracking; an empty Ptr retains an
        // explicit Look whose target is currently unavailable.
        std::optional<Ptr> scriptedLookTarget(const Ptr& actor) const;
        void persistAnimationState(const ESM::FormKey& reference, std::string_view group,
            int mode, bool playing, bool scripted);

        ObScript::Value resolveName(std::string_view name, const ObScript::RuntimeContext& context) override;
        ObScript::Value loadMember(const ObScript::Value& target, std::string_view name,
            const ObScript::RuntimeContext& context) override;
        void storeExternal(std::string_view name, const ObScript::Value& value,
            const ObScript::RuntimeContext& context) override;
        void storeMember(const ObScript::Value& target, std::string_view name, const ObScript::Value& value,
            const ObScript::RuntimeContext& context) override;
        ObScript::Value call(std::string_view name, const std::optional<ObScript::Value>& target,
            const std::vector<ObScript::Value>& arguments, const ObScript::RuntimeContext& context,
            const ObScript::SourceLocation& location) override;

    private:
        std::optional<ESM::FormKey> findDialogueInfo(const ESM::FormKey& topic, const Ptr& actor,
            const Ptr& target, std::optional<int> serviceMenu, bool firstEligible) const;

        std::optional<double> nativeScriptVariable(
            const ObScript::Program& program, const ESM::FormKey& context, std::int32_t index) const;
        struct InstanceKey
        {
            std::string mUnit;
            ESM::FormKey mContext;
            friend bool operator<(const InstanceKey& left, const InstanceKey& right)
            {
                return std::tie(left.mUnit, left.mContext) < std::tie(right.mUnit, right.mContext);
            }
        };

        struct Instance
        {
            std::vector<ObScript::Value> mLocals;
            bool mOnLoadFired = false;
            std::optional<std::uint64_t> mLastLoadedUpdate;
            std::optional<ESM4::RuntimeTimedScriptEffect> mTimedEffect;
            unsigned mAbilityDepth = 0;
            bool mAbilityEnded = false;
        };

        struct ScheduledEvent
        {
            double mAt = 0;
            std::vector<std::string> mWords;
            bool mExecuted = false;
        };

        static constexpr std::string_view sScriptEffectUpdate = "scripteffectupdate";
        void addDeathItems(const ESM::FormKey& actor);
        bool isPlayerMurder(const ESM4::RuntimeActorDeathEvent& event);

        World& mWorld;
        ESMStore& mStore;
        ScopedReferenceQueries* mReferenceQueries = nullptr;
        ESM::FormKeyResolver mResolver;
        ObScript::CoverageRegistry mCoverage;
        ObScript::CompilationCache mCache;
        ObScript::VirtualMachine mVm;
        std::map<std::string, std::shared_ptr<const ObScript::Program>, std::less<>> mProgramsByUnit;
        std::map<ESM::FormKey, std::shared_ptr<const ObScript::Program>> mScripts;
        std::map<ESM::FormKey, std::shared_ptr<const ObScript::Program>> mBaseScripts;
        std::map<ESM::FormKey, ESM::FormKey> mReferenceBases;
        std::map<ESM::FormKey, std::vector<std::shared_ptr<const ObScript::Program>>> mDialogueResults;
        std::map<ESM::FormKey, std::vector<std::string>> mNativeVoiceFiles;
        struct NativeVoice
        {
            ESM::FormKey mInfo;
            std::vector<std::string> mFiles;
        };
        struct NativeSpeech
        {
            ESM::FormKey mInfo;
            std::vector<std::pair<std::string, double>> mResponses;
            std::size_t mIndex = 0;
            double mRemaining = 0;
            ESM::FormKey mListener;
        };
        std::unique_ptr<ESM4::IdleTree> mIdleTree;
        bool mShowDialogSubtitles = false;
        void showSpeechSubtitle(const ESM::FormKey& info, std::size_t response, const Ptr& speaker, double duration);
        double playNativeVoiceFiles(const Ptr& speaker, const ESM::FormKey& info, const std::vector<std::string>& files,
            const Ptr& listener);
        // Playback only: result scripts execute when Say starts, never from
        // this queue. Loading cancels audio without repeating quest effects.
        std::map<ESM::FormKey, NativeSpeech> mNativeSpeech;
        struct Conversation
        {
            ESM::FormKey mPartner;
            std::vector<std::pair<ESM::FormKey, bool>> mTurns; // INFO and whether the partner spoke
            std::string encode() const;
            static Conversation decode(const std::string& data);
        };
        std::map<ESM::FormKey, Conversation> mConversations;
        ESM::FormKey mPendingPlayerGreeting;
        bool openPlayerGreeting(const Ptr& speaker);
        std::int64_t advanceConversation(const ESM::FormKey& owner, Conversation conversation,
            std::optional<ESM::FormKey> first);
        void updateConversations();
        void dispatchImmediateDialogueResult(const ESM::FormKey& info, const Ptr& speaker);
        mutable std::set<std::pair<ESM::FormKey, ESM::FormKey>> mDiagnosedVoiceTopics;
        std::map<ESM::FormKey, std::vector<std::shared_ptr<const ObScript::Program>>> mQuestResults;
        std::map<ESM::FormKey, ESM::FormKey> mQuestScripts;
        std::map<InstanceKey, Instance> mInstances;
        std::shared_ptr<const char> mItemTransferIdentity;
        std::map<ESM::FormKey, ESM4::RuntimeQuestState> mQuests;
        // Interactive UI is not saveable; retain its polling identity across
        // temporary runtime detachment and clear it on game restore/reset.
        ESM::FormKey mMessageBoxOwner;
        std::set<ESM::FormKey> mSpokenDialogueInfos;
        std::vector<ObScript::RuntimeDiagnostic> mDiagnostics;
        std::vector<std::string> mTrace;
        std::vector<ScheduledEvent> mScheduledEvents;
        std::filesystem::path mReportPath;
        std::filesystem::path mShaderReportPath;
        std::uint64_t mSequence = 0;
        std::uint32_t mDepth = 0;
        std::uint64_t mObjectUpdate = 0;
        void activateFromScript(const ESM::FormKey& key, const Ptr& target, const Ptr& activator);
        double mElapsed = 0;
        std::size_t mCompiledUnits = 0;
        std::size_t mCompilationFailures = 0;
        std::map<std::string, std::uint64_t, std::less<>> mCommandCounts;
        std::set<ESM::FormKey> mSuppressedActivations;
        // Temporary model visuals on the dedicated player reference.
        decltype(ESM4::RuntimeReferenceState::mCustomState) mPlayerModelVisuals;
        // Ephemeral index into player and reference-owned visual state.
        std::set<ESM::FormKey> mEffectVisualOwners;
        bool mEffectVisualSceneReset = false;
        void updateEffectVisuals(double seconds);
        void writeEffectShaderReport(std::ostream& out) const;
        RetainedRuntime::Data* mRetainedRuntime = nullptr;
        void requireMutableRuntime() const;

        void compileCorpus();
        void discoverMapMarkers();
        void checkForArrest();
        void removeAllItems(const Ptr& source, const Ptr& destination, bool retainOwnership);
        void publishInventoryTransfer(const Ptr& source, const Ptr& destination,
            std::vector<ESM4::RuntimeInventoryItem>& kept, std::vector<ESM4::RuntimeInventoryItem>& received);
        std::vector<ESM::FormKey> mDiscardedItemScripts;
        const SafePtr* mInventoryEventItem = nullptr;
        void indexNativeVoices();
        NativeVoice findNativeVoice(const ESM::FormKey& info, const Ptr& actor, const ESM::FormKey& voiceType,
            bool firstResponseOnly = false) const;
        void loadScheduledEvents();
        void runScheduledEvents();
        void updateTimedEffects(double secondsPassed);
        void dispatchAbilityEffect(const ESM::FormKey& script, std::string_view event);
        std::map<ESM::FormKey, std::set<ESM::FormKey>> mInactiveQuestActors;
        void updateInactiveQuestActors();
        void executeScheduledEvent(const ScheduledEvent& event);
        const ESM4::SpellEffect* scriptedIngredient(const ESM::FormKey& source) const;
        bool supportsInstantEffect(const ESM::FormKey& script) const;
        void dispatchInstantEffect(const ESM::FormKey& script, const ESM::FormKey& target, const ESM::FormKey& caster);
        void dispatchQuestScripts(std::string_view event, int menuOnly = 0);
        bool execute(const std::shared_ptr<const ObScript::Program>& program, const ESM::FormKey& instance,
            const ESM::FormKey& self, std::string_view event, const ESM::FormKey& actionReference = {},
            const ESM::FormKey& filter = {}, std::vector<ObScript::Value>* transientLocals = nullptr, int menuOnly = 0);
        Instance& instanceFor(const ObScript::Program& program, const ESM::FormKey& context);
        std::shared_ptr<const ObScript::Program> scriptFor(const Ptr& ptr) const;
        std::shared_ptr<const ObScript::Program> levelledPlacementScript(const ESM::FormKey& key) const;
        std::shared_ptr<const ObScript::Program> scriptFor(const ESM::FormKey& key);
        bool dispatchBaseEvent(const ESM::FormKey& base, std::string_view event,
            const ESM::FormKey& actionReference);
        ESM::FormKey ensureInventoryScriptOwner(const Ptr& item);
        bool dispatchInventoryEvent(const Ptr& actor, const Ptr& item, std::string_view event, const Ptr& actionReference);
        Ptr ptrFor(const ESM::FormKey& key);
        ESM::FormKey keyFor(const Ptr& ptr) const;
        std::optional<ESM::FormKey> keyFromValue(const ObScript::Value& value) const;
        ESM::FormKey keyArgument(const std::optional<ObScript::Value>& target,
            const std::vector<ObScript::Value>& arguments, std::size_t argument,
            const ObScript::RuntimeContext& context) const;
        bool actorFlag(const ESM::FormKey& actor, const char* flag) const;
        const MWMechanics::OblivionSavedReferenceIndex* referenceQueryIndex() const;
        ESM4::RuntimeReferenceState* referenceState(const ESM::FormKey& key);
        const ESM4::RuntimeReferenceState* referenceState(const ESM::FormKey& key) const;
        ESM4::RuntimeQuestState& questState(const ESM::FormKey& key);
        ObScript::Value loadScriptLocal(const ESM::FormKey& target, std::string_view name);
        bool storeScriptLocal(const ESM::FormKey& target, std::string_view name, const ObScript::Value& value);
        void trace(std::string value);
        void recordDiagnostic(const ObScript::RuntimeDiagnostic& diagnostic);

        // A dialogue result can change the inventory immediately. Travel must
        // wait until the speaker and dialogue camera have both been released.
        struct PrisonTravel
        {
            ESM::FormId mDoor;
            std::map<std::uint8_t, int> mSkillLosses;
        };
        std::optional<PrisonTravel> mPendingPrisonTravel;
        bool resolveArrest(const ESM::FormKey& authority, bool jail);
        void finishPrisonTravel();
    };

    // Only the Oblivion session installs this host. A TES3 world has no native runtime.
    OblivionScriptManager* scriptHost(World& world);
    const OblivionScriptManager* scriptHost(const World& world);
}

#endif
