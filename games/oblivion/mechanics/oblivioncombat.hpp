#ifndef OPENMW_MWMECHANICS_OBLIVIONCOMBAT_H
#define OPENMW_MWMECHANICS_OBLIVIONCOMBAT_H

#include <components/esm4/actorvalueids.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <games/oblivion/rules/actorvalues.hpp>
#include <games/oblivion/rules/physicalcombat.hpp>
#include <components/esm/refid.hpp>

#include <apps/openmw/mwmechanics/stat.hpp>
#include <apps/openmw/mwworld/ptr.hpp>
#include <vector>

#include <array>
#include <map>
#include <memory>
#include <deque>
#include <span>
#include <set>
#include <string_view>

namespace ESM4
{
    struct ActorCharacterBaseStats;
    struct PassiveAbilityInput;
    enum class BowAnimationPhase : std::uint8_t;
}

namespace MWBase { class World; }
namespace MWPhysics { class KnockbackView; }

namespace MWWorld
{
    class Ptr;
    class Player;
    class ESMStore;
    class InventoryStore;
    struct OblivionArrowLaunch;
    struct OblivionCombatPolicy;
}

namespace MWMechanics
{
    class CreatureStats;
    class NpcStats;
    class OblivionCombatService;

    struct OblivionMeleeSequenceMetadata
    {
        std::string_view mGroup;
        float mFrequency = 1;
        float mBegin = 0, mEnd = 0;
        float mTimelineBegin = 0, mTimelineEnd = 0;
        std::optional<std::array<float, 2>> mReactionKeys = std::nullopt;
        float mRetirementDuration = 0;
        std::uint8_t mBlendFrames = 0;
        bool mFirstPerson = false;
        std::optional<std::array<float, 4>> mOrdinaryKeys = std::nullopt;
        std::optional<std::array<float, 3>> mPowerKeys = std::nullopt;
        ESM4::MeleeSequenceCycle mCycle = ESM4::MeleeSequenceCycle::Clamp;
        float rendererTime(float time) const;
        void validate() const;
    };

    // Adopt a steady legacy slot0 sample at a clock-stamped transition.
    // Its subsequent NI timing is service-owned and saved in the outgoing layer.
    struct OblivionMeleeSlot0Source
    {
        std::string mGroup;
        std::string mSequenceName;
        float mClock = 0, mAnimationTime = 0;
        float mFrequency = 1, mBegin = 0, mEnd = 0;
        float mTimelineBegin = 0, mTimelineEnd = 0;
        ESM4::MeleeSequenceCycle mCycle = ESM4::MeleeSequenceCycle::Clamp;
        std::uint8_t mBlendFrames = 0;
        void validate() const;
        ESM4::RuntimeRetiringMeleeSequence retire(std::uint64_t cause, float duration) const;
    };

    // A steady resident BlockIdle sample at input release. As with slot0
    // adoption, this establishes a canonical phase for subsequent NI updates;
    // it does not reconstruct the legacy adapter's past loop count.
    struct OblivionMeleeSlot1Source
    {
        std::string mGroup;
        std::string mSequenceName;
        float mClock = 0, mAnimationTime = 0;
        float mFrequency = 1, mBegin = 0, mEnd = 0;
        float mTimelineBegin = 0, mTimelineEnd = 0;
        ESM4::MeleeSequenceCycle mCycle = ESM4::MeleeSequenceCycle::Loop;
        std::uint8_t mBlendFrames = 0;
        void validate() const;
        ESM4::RuntimeRetiringMeleeSequence retire(std::uint64_t cause, float duration) const;
    };

    struct OblivionHeldBlockActivation
    {
        OblivionMeleeSlot1Source mSource;
        // Zero for the direct branch; positive with a captured NI4/5 pair.
        float mDuration = 0;
        std::optional<ESM4::RuntimeMeleePoseSnapshot> mPose = std::nullopt;
        void validate() const;
    };

    // Prepared native resources for equipment-driven slot1 changes. The
    // service derives release versus reset from the actual equipment/action.
    struct OblivionHeldBlockEquipmentSources
    {
        bool mFirstPersonActive = false;
        float mDefaultBlend = .1f;
        std::vector<OblivionMeleeSequenceMetadata> mSequences;
    };

    // NPC/creature activations own only the body. Player activations must
    // supply the first-person mirror; missing or foreign mirrors reject.
    struct OblivionMeleeStrikeViews
    {
        ESM4::RuntimeMeleeStrike mBody;
        std::optional<ESM4::RuntimeFirstPersonMeleeState> mFirstPerson = std::nullopt;
        std::optional<ESM4::RuntimeRetiringMeleeSequence> mBodyOutgoing = std::nullopt;
        std::optional<ESM4::RuntimeRetiringMeleeSequence> mFirstPersonOutgoing = std::nullopt;
    };

    // Borrowed native slot3 history for activation preflight. Stagger slot0 is
    // excluded. A passive strike's former logical phase does not deactivate
    // its resident visual slot or restore pending contact authority.
    struct OblivionMeleeSlot3Source
    {
        std::uint64_t mCause = 0;
        std::string_view mGroup;
        float mAnimationTime = 0;
        const ESM4::MeleeSequenceTiming* mTiming = nullptr;
        const ESM4::RuntimeMeleePoseSnapshot* mPose = nullptr;
        bool mCauseConsumed = false;
        bool mInactive = false;
        std::optional<ESM4::MeleeReactionKind> mReactionKind = std::nullopt;
        explicit operator bool() const { return mCause != 0; }
    };
    OblivionMeleeSlot3Source oblivionMeleeSlot3Source(const ESM4::RuntimeMeleeState* view);
    OblivionMeleeSlot3Source oblivionMeleeSlot3Source(const ESM4::RuntimeFirstPersonMeleeState* view);

    // Keeps first-time lifecycle adoption inside a writer's transaction.
    // Prepare before adoption; commit only after the native writer succeeds.
    class OblivionActorLifeAdoption
    {
        friend class OblivionCombatService;
        struct Impl;
        std::unique_ptr<Impl> mImpl;
        explicit OblivionActorLifeAdoption(std::unique_ptr<Impl> impl);

    public:
        OblivionActorLifeAdoption();
        ~OblivionActorLifeAdoption();
        OblivionActorLifeAdoption(OblivionActorLifeAdoption&&) noexcept;
        OblivionActorLifeAdoption& operator=(OblivionActorLifeAdoption&&) noexcept;
        void commit() noexcept;
    };

    struct OblivionActorProjectionInput
    {
        ESM4::ActorValueOwner mOwner = ESM4::ActorValueOwner::NonPlayer;
        ESM4::ActorValueProcess mProcess = ESM4::ActorValueProcess::Active;
        std::array<ESM4::ActorValueState, ESM4::AV::AttributeCount> mAttributes{};
        std::array<ESM4::ActorValueState, ESM4::AV::SkillCount> mSkills{};
        // Shared AI order: Hello, Fight, Flee, Alarm. Absence preserves
        // the target during staged projections that do not own AI yet.
        std::optional<std::array<ESM4::ActorValueState, ESM4::AV::AiSettingCount>> mAiSettings;
        // Prepared native base, maximum and current, in health/magicka/fatigue
        // order. Their AV-specific formulas belong to the native authority.
        std::array<std::array<float, 3>, 3> mDynamic{};
        // Optional during staged native activation. Absence preserves the
        // target's existing lifecycle view; presence is authoritative.
        std::optional<ESM4::ActorLifePhase> mLife;
        // A supplied view installs/clears ownership. Partial projections leave
        // it untouched; null means a legacy snapshot with no native buckets.
        bool mOwnsBounty = false;
        std::optional<float> mBounty;
        bool mOwnsReputation = false;
        std::optional<int> mReputation;
        // Derived native current-integer predicate, not effect ownership.
        // Partial projections leave the existing view unchanged.
        std::optional<bool> mParalyzed;
    };

    // A synchronous transaction: the target must outlive this object. Prepare
    // all projections before committing authority and views, without callbacks
    // between the commits. This object neither owns nor serializes native AVs.
    class OblivionActorProjection
    {
        CreatureStats& mTarget;
        std::array<AttributeValue, ESM4::AV::AttributeCount> mAttributes;
        std::array<AttributeValue*, 8> mAttributeTargets{};
        std::array<AttributeValue, ESM4::AV::SkillCount> mSkills;
        std::array<AttributeValue*, ESM4::AV::SkillCount> mSkillTargets{};
        std::array<DynamicStat<float>, 3> mDynamic;
        std::optional<std::array<Stat<int>, 4>> mAiSettings;
        std::optional<ESM4::ActorLifePhase> mLife;
        std::optional<bool> mParalyzed;
        NpcStats* mNpcTarget = nullptr;
        bool mOwnsBounty = false;
        std::optional<int> mBounty;
        bool mOwnsReputation = false;
        std::optional<int> mReputation;
        bool mCommitted = false;

        OblivionActorProjection(CreatureStats& target, NpcStats* npc,
            const OblivionActorProjectionInput& input);

    public:
        OblivionActorProjection(CreatureStats& target, const OblivionActorProjectionInput& input);
        OblivionActorProjection(NpcStats& target, const OblivionActorProjectionInput& input);
        OblivionActorProjection(const OblivionActorProjection&) = delete;
        OblivionActorProjection& operator=(const OblivionActorProjection&) = delete;
        // False on a repeated call: never swap the old views back into place.
        bool commit() noexcept;
    };

    struct OblivionFatigueSettings
    {
        ESM4::MovementFatigueSettings mMovement;
        ESM4::FatigueRegenerationSettings mRegeneration;
        ESM4::CombatMasterySettings mMastery;
        ESM4::PlayerDynamicBaseSettings mPlayerBase;
        ESM4::BowFatigueSettings mBow{15, 5};
    };

    struct OblivionFatigueUpdate
    {
        float mDuration;
        std::int32_t mEncumbrance;
        bool mRunning;
        bool mCanSpend;
    };

    struct OblivionActorMovement
    {
        std::int32_t mEncumbrance;
        bool mRunning;
        bool mCanSpend;
    };

    struct OblivionFrameSettings
    {
        OblivionFatigueSettings mFatigue;
        ESM4::MagickaRegenerationSettings mMagicka;
    };

    struct OblivionRestorationSettings
    {
        ESM4::MagickaRegenerationSettings mMagicka;
        ESM4::FatigueRegenerationSettings mFatigue;
        ESM4::PlayerDynamicBaseSettings mPlayerBase;
    };

    struct OblivionRestorationUpdate
    {
        float mDuration; // Elapsed seconds, after caller-owned effect advancement.
        bool mRestoreHealth;
        bool mHasActiveMagicItem;
    };

    struct OblivionActorRestoration
    {
        ESM::FormKey mActor;
        std::vector<OblivionRestorationUpdate> mUpdates;
    };

    struct OblivionActorValueCommandResult
    {
        // False means eligibility suppressed both storage and notifications.
        bool mAccepted;
        // Negative-Health reaction has committed with storage; this is notification metadata.
        std::optional<float> mHealthReactionDelta;
    };

    struct OblivionBreathUpdateResult
    {
        float mRemaining;
        float mMaximum;
        float mDamage;
        bool mDrowning;
    };

    // A transient, precomputed condition publication on an equipped instance.
    // Capture comparison fields before rule evaluation; no Ptr enters a save.
    enum class OblivionWeaponBreakDisposition : std::uint8_t { None, Unequip, Drop };

    struct OblivionPhysicalConditionChange
    {
        MWWorld::Ptr mOwner;
        MWWorld::Ptr mItem;
        std::optional<float> mExpectedNativeCondition;
        int mExpectedCharge = -1;
        float mExpectedRemainder = 0;
        int mExpectedCount = 1;
        float mCondition = 0;
        std::optional<float> mExpectedExtraScale = std::nullopt;
        // Resolved native weapon break policy. World composes Drop with actual scene admission.
        OblivionWeaponBreakDisposition mBreakDisposition = OblivionWeaponBreakDisposition::None;
    };
    OblivionPhysicalConditionChange captureOblivionPhysicalConditionChange(
        const MWWorld::Ptr& owner, const MWWorld::Ptr& item, float condition);

    // Separate from durability: -1 means the instance uses its WEAP maximum.
    // Prepared charge writes share contact consumption and equipment leases.
    struct OblivionPhysicalPoisonUse
    {
        MWWorld::Ptr mOwner;
        MWWorld::Ptr mItem;
        ESM::FormKey mExpectedPoison;
    };

    struct OblivionPhysicalEnchantmentChargeChange
    {
        MWWorld::Ptr mOwner;
        MWWorld::Ptr mItem;
        float mExpectedCharge = -1;
        float mCharge = 0;
    };
    OblivionPhysicalEnchantmentChargeChange captureOblivionPhysicalEnchantmentChargeChange(
        const MWWorld::Ptr& owner, const MWWorld::Ptr& item, float charge);

    // Signed native Damage-channel deltas, already resolved by contact policy.
    // Geometry, mitigation, wear quantities and reactions are caller contracts.
    // Prepared instance conditions publish atomically with resource deltas.
    struct OblivionCombatRandomTransition
    {
        std::uint32_t mExpectedState;
        std::uint32_t mNextState;
        unsigned mDraws;
    };
    inline constexpr unsigned MaxPhysicalContactRandomDraws = 32;

    struct OblivionKnockbackContact
    {
        std::array<float, 3> mDelta;
        std::int32_t mDamage;
        std::int32_t mBaseFatigue;
        ESM4::KnockbackSettings mSettings;
        ESM4::PhysicalCombatSettings mPhysical;
    };

    struct OblivionPhysicalDisarm
    {
        MWWorld::Ptr mOwner;
        MWWorld::Ptr mItem;
    };

    // Ephemeral caller arguments for the common ordinary-hit phases. Keep
    // pre-difficulty damage and raw block-cache flags across wear/removal;
    // post-sink actor values, facing and animation state must be queried later.
    struct OblivionOrdinaryHitArguments
    {
        float mHealth = 0;
        float mFatigue = 0;
        float mPreArmorDamage = 0;
        float mBlockAbsorbedFraction = 0;
        std::uint8_t mUsedSkill = 255;
        bool mDamagePath = false;
        bool mActiveBlock = false;
        bool mBareHandBlock = false;
        bool mAttackerHasWeapon = false;
    };

    struct OblivionMeleeEnchantmentEffects
    {
        ESM::FormKey mEnchantment;
        float mSpeechcraft = 0;
        float mAbsorbDuration = 0;
        float mSilenceDuration = 0;
        float mHealthDamageRate = 0;
        float mHealthDamageDuration = 0;
        float mTurnUndeadDuration = 0;
        float mMagicWeakness = 0;
        float mMagicWeaknessDuration = 0;
    };

    struct OblivionWeaponAbsorb
    {
        std::uint8_t mActorValue;
        float mAmount;
    };

    struct OblivionPhysicalContactDeltas
    {
        float mAttackerFatigue = 0;
        float mVictimHealth = 0;
        float mVictimFatigue = 0;
        // Native block caller writes this before Health/contact Fatigue. Keep
        // the distinct float store rather than adding the two Fatigue deltas.
        float mVictimBlockFatigue = 0;
        std::vector<OblivionPhysicalConditionChange> mConditionChanges{};
        std::optional<OblivionCombatRandomTransition> mRandomTransition{};
        std::optional<OblivionKnockbackContact> mKnockback{};
        std::optional<ESM4::RuntimeMeleeReaction> mAttackerReaction{};
        std::optional<ESM4::RuntimeMeleeReaction> mVictimReaction{};
        std::optional<ESM4::RuntimeRetiringMeleeSequence> mAttackerRetiringSequence{};
        std::optional<ESM4::RuntimeRetiringMeleeSequence> mVictimRetiringSequence{};
        std::optional<ESM4::RuntimeFirstPersonMeleeState> mAttackerFirstPerson{};
        std::optional<ESM4::RuntimeFirstPersonMeleeState> mVictimFirstPerson{};
        std::optional<OblivionMeleeSlot0Source> mAttackerSlot0Source{};
        std::optional<OblivionMeleeSlot0Source> mVictimSlot0Source{};
        std::optional<OblivionMeleeSlot0Source> mAttackerFirstPersonSlot0Source{};
        std::optional<OblivionMeleeSlot0Source> mVictimFirstPersonSlot0Source{};
        // The defensive proc chooses Counter instead of BlockHit/Recoil.
        // A missing resource may leave a requested Counter without views;
        // only a prepared playback packet allocates a new logical action.
        bool mVictimCounterRequested = false;
        std::optional<OblivionMeleeStrikeViews> mVictimCounter{};
        // Selected mastery consequence, independent of condition wear.
        // World owns the matching equipped-item removal/world-body publication.
        std::vector<OblivionPhysicalDisarm> mDisarms{};
        // Recoil/Stagger clear resident slot1 in the same contact publication.
        // Detached NI3 histories keep advancing independently.
        std::vector<OblivionMeleeSequenceMetadata> mAttackerHeldSources{};
        std::vector<OblivionMeleeSequenceMetadata> mVictimHeldSources{};
        std::optional<OblivionHeldBlockEquipmentSources> mAttackerHeldEquipment{};
        std::optional<OblivionHeldBlockEquipmentSources> mVictimHeldEquipment{};
        std::optional<OblivionOrdinaryHitArguments> mOrdinaryHitArguments{};
        // The phased hit caller publishes disarm with damage, then requests
        // its forced Stagger after hit-speech callbacks in the owned tail.
        bool mDeferSidePowerStagger = false;
        // Post-damage compiled default self-PARA request. Caller resolves the
        // spell/profile and current Player caster power; NPC/Creature power is
        // one. Service reads NPC/Creature AV64/AV66; Player's self range bypasses
        // target resistance. A committed contact may request it in its tail
        // or the forward-power pre-speech phase, once per contact. General spell
        // overrides are separate.
        std::optional<float> mVictimDefaultParalysisPower{};
        // Only the committed Backward prefix may originate this saved request.
        std::optional<ESM4::RuntimePhysicalHit> mVictimPhysicalHit{};
        std::vector<OblivionPhysicalEnchantmentChargeChange> mEnchantmentChargeChanges{};
        std::optional<OblivionMeleeEnchantmentEffects> mMeleeEnchantmentEffects{};
        std::optional<OblivionPhysicalPoisonUse> mPoisonUse{};
        // A selected carrier's Disease1 grant joins the same once-only contact.
        // This is constructor input; the receiving actor saves applied ownership.
        std::shared_ptr<const ESM4::PassiveAbilityInput> mVictimDisease{};
        float mVictimMagicka = 0;
        // The debit is included in victim damage. Credit only on publication of that same hit.
        std::optional<OblivionWeaponAbsorb> mWeaponAbsorb{};
    };

    struct OblivionPassiveEffectIdentity
    {
        ESM::FormKey mSpell;
        std::uint32_t mEffectIndex;
    };

    // Profile-owned native action and actor-value authority. Live activation
    // and contact transitions are wired separately; issuing an ID is not a hit.
    class OblivionCombatService
    {
        friend class OblivionActorLifeAdoption;
        class PreparedNonPlayerView;
        // Prepared release handles never survive service replacement. Copies
        // and moves receive their own identity, including placement-new reuse.
        struct PreparedReleaseIdentity
        {
            std::shared_ptr<const char> mValue;
            PreparedReleaseIdentity() = default;
            PreparedReleaseIdentity(const PreparedReleaseIdentity&) noexcept {}
            PreparedReleaseIdentity(PreparedReleaseIdentity&& other) noexcept { other.mValue.reset(); }
            PreparedReleaseIdentity& operator=(const PreparedReleaseIdentity& other) noexcept
            { if (this != &other) mValue.reset(); return *this; }
            PreparedReleaseIdentity& operator=(PreparedReleaseIdentity&& other) noexcept
            { if (this != &other) { mValue.reset(); other.mValue.reset(); } return *this; }
        } mPreparedReleaseIdentity;
        PreparedReleaseIdentity mPreparedRagdollIdentity;
        PreparedReleaseIdentity mPreparedGetUpIdentity;
        PreparedReleaseIdentity mGetUpLoadIdentity;
        ESM4::ActionLedger mActions;
        std::uint32_t mCombatRngState = 1;
        // Process-frame flag B333B8: consumed by the next frame clock, then
        // cleared before global scripts and actor updates. Never saved.
        bool mSceneIsComplex = false;
        bool mAllReachable = false;
        bool mAllVisible = false;
        bool mNoAvoidance = false;
        // Native global B3BB18 is a one-shot arrest-dialogue signal. It
        // survives actor frames, is not saved, and is consumed by its query.
        // The later arrest dialogue producer must explicitly arm it.
        bool mTurnArrest = false;
        std::optional<std::pair<ESM::FormKey, ESM::FormKey>> mScriptDispositionPair;
        std::int32_t mScriptDispositionValue = 0;
        ESM4::CrimeStateContracts mCrimeContracts;
        std::map<std::uint64_t, ESM::FormKey> mActionOwners;
        std::map<ESM::FormKey, ESM4::RuntimeMeleeState> mMeleeStates;
        std::map<ESM::FormKey, float> mAnimationClocks;
        std::optional<float> mPlayerBowTimer;
        std::map<ESM::FormKey, ESM4::RuntimeBowState> mBowStates;
        std::map<ESM::FormKey, ESM4::SpellCastState> mSpellCasts;
        std::map<ESM::FormKey, ESM4::TimedKnockbackState> mActorKnockback;
        std::map<ESM::FormKey, ESM4::RuntimeActorRagdoll> mActorRagdolls;
        std::map<ESM::FormKey, ESM4::RuntimeGetUpIdle> mGetUpIdles;
        std::map<ESM::FormKey, ESM4::RuntimeGetUpPlayback> mGetUpPlayback;
        void consumeContactAction(std::uint64_t id, const ESM::FormKey& actor) noexcept;
        void clearMeleePlaybackAction(const ESM::FormKey& actor) noexcept;
        ESM4::RuntimeMeleeState prepareMeleeStrikeState(const ESM::FormKey& actor, ESM4::MeleeStrikeKind kind,
            std::string_view animationGroup, float playbackSpeed, const ESM::FormKey& weaponBase,
            std::optional<OblivionMeleeStrikeViews> views) const;
        void clearBowPlaybackAction(const ESM::FormKey& actor) noexcept;
        bool advanceBowPlaybackImpl(std::uint64_t id, const ESM::FormKey& actor,
            float duration, bool paused, bool sequenceRunning, bool updatePlayerTimer);
        std::map<ESM::FormKey, ESM4::RuntimeActorValues> mActorValues;
        std::array<float, ESM4::AV::Count> mPlayerApparelModifiers{};
        std::map<ESM::FormKey, ESM4::RuntimeActorBaseOverride> mActorBases;
        std::map<ESM::FormKey, ESM4::RuntimeActorLife> mActorLife;
        std::uint64_t mNextDeathEvent = 1;
        std::deque<ESM4::RuntimeActorDeathEvent> mPendingDeathEvents;
        std::map<ESM::FormKey, std::uint16_t> mDeathCounts;
        std::map<ESM::FormKey, float> mActorBreath;
        PreparedReleaseIdentity mContactFrameIdentity;
        float mActorManagerTime = 0;
        std::map<ESM::FormKey, float> mActorUpdateTimes;
        std::map<ESM::FormKey, std::set<ESM::FormKey>> mCombatOpponents;
        struct PreparedLifeTransition
        {
            std::deque<ESM4::RuntimeActorDeathEvent> mEvents;
            std::map<ESM::FormKey, std::uint16_t> mCounts;
        };
        std::optional<PreparedLifeTransition> prepareLifeTransition(
            const ESM4::RuntimeActorLife& life, bool afterRevival = false) const;
        bool enterNonPlayerDeath(const MWWorld::Ptr& actor, const ESM::FormKey& killer, bool essential,
            const ESM4::EssentialRecoverySettings& settings, bool healthGate);
        bool enterPlayerDeath(MWWorld::Player& player, const ESM::FormKey& killer, bool essential,
            const ESM4::EssentialRecoverySettings& settings, bool healthGate, bool godMode);
        void prepareEssentialWake(ESM4::RuntimeActorValues& values, ESM4::RuntimeActorLife& life,
            bool essential, bool godMode, const ESM4::EssentialRecoverySettings& settings) const;
        void preparePlayerValues(ESM4::RuntimeActorValues& values,
            const ESM4::PlayerDynamicBaseSettings& settings) const;
        void setNonPlayerBaseValue(const ESM4::RuntimeActorValues& target, ESM4::ActorBaseKind kind,
            std::uint8_t value, std::int32_t requested, std::span<const MWWorld::Ptr> residents);
        ESM4::RuntimeActorLife prepareHealthReaction(ESM4::RuntimeActorValues& values,
            bool essential, const ESM4::EssentialRecoverySettings& settings, bool godMode,
            const ESM::FormKey& source) const;
        void publishHealthChange(const MWWorld::Ptr& actor, ESM4::RuntimeActorValues values,
            bool essential, const ESM4::EssentialRecoverySettings& settings, bool godMode,
            const ESM::FormKey& source = {});
        std::optional<OblivionBreathUpdateResult> prepareBreathUpdate(const ESM4::RuntimeActorValues& values,
            float duration, bool needsAir, float potionWaterBreathing, const ESM4::SwimBreathSettings& settings,
            std::uint16_t waterDamagePerSecond) const;
        void publishBreathUpdate(const MWWorld::Ptr& actor, MWWorld::Player* player,
            const ESM::FormKey& key, const OblivionBreathUpdateResult& update, bool essential,
            const ESM4::EssentialRecoverySettings& recovery,
            const ESM4::PlayerDynamicBaseSettings& playerBase);
        ESM4::RuntimeActorValues preparePlayerInitialization(MWWorld::Player& player,
            const MWWorld::ESMStore& store, std::optional<bool> legacyDead);
        void preparePlayerCharacterReplacement(ESM4::RuntimeActorValues& values,
            const ESM4::ActorCharacterBaseStats& stats, std::span<const ESM4::PassiveAbilityInput> abilities,
            std::span<const OblivionPassiveEffectIdentity> removalOrder,
            const ESM4::PlayerDynamicBaseSettings& settings, bool essential,
            const ESM4::EssentialRecoverySettings& recovery, bool godMode);
        void preparePlayerCharacterBase(ESM4::RuntimeActorValues& values,
            const ESM4::ActorCharacterBaseStats& stats, const ESM4::PlayerDynamicBaseSettings& settings);
        bool preparePlayerPassiveGrants(ESM4::RuntimeActorValues& values,
            std::span<const ESM4::PassiveAbilityInput> abilities,
            const ESM4::PlayerDynamicBaseSettings& settings, bool essential,
            const ESM4::EssentialRecoverySettings& recovery, bool godMode);
        bool preparePlayerPassiveRemoval(ESM4::RuntimeActorValues& values,
            const ESM::FormKey& spell, std::uint32_t effectIndex,
            const ESM4::PlayerDynamicBaseSettings& settings, bool godMode);
        void commitPreparedPlayer(MWWorld::Player& player, OblivionCombatService& prepared,
            ESM4::RuntimeActorValues values, const ESM4::PlayerDynamicBaseSettings& settings);
        const ESM4::RuntimeActorValues& playerValues() const;
        const ESM4::RuntimeActorValues& nonPlayerValues(const MWWorld::Ptr& actor) const;
        const ESM4::RuntimeActorValues& nonPlayerValues(const ESM::FormKey& actor) const;

    public:
        OblivionActorLifeAdoption guardLifeAdoption(const MWWorld::Ptr& actor, MWWorld::Player* player = nullptr);
        static bool canSpendFatigue(const MWWorld::Ptr& actor);
        void clear();
        std::optional<ESM4::RuntimeGetUpIdle> getUpIdle(const ESM::FormKey& actor) const;
        std::optional<ESM4::RuntimeGetUpPlayback> getUpPlayback(const ESM::FormKey& actor) const;
        const auto& getUpPlaybacks() const noexcept { return mGetUpPlayback; }
        // Stable across request publications, invalidated by simulation restore/clear.
        std::weak_ptr<const char> getUpLoadIdentity();
        class PreparedGetUpIdle
        {
            struct Impl;
            std::unique_ptr<Impl> mImpl;
            explicit PreparedGetUpIdle(std::unique_ptr<Impl> impl);
            friend class OblivionCombatService;
        public:
            ~PreparedGetUpIdle();
            PreparedGetUpIdle(const PreparedGetUpIdle&) = delete;
            PreparedGetUpIdle& operator=(const PreparedGetUpIdle&) = delete;
            bool isValid() const noexcept;
            bool commit() noexcept;
        };
        // Selected resource is acquired by the caller before preparation.
        // Commit publishes its durable identity, raw3->5 and staged CRT state
        // together; no contact action, sequence start or process action11.
        std::unique_ptr<PreparedGetUpIdle> prepareGetUpIdle(const ESM::FormKey& actor,
            const ESM4::RuntimeGetUpIdle& idle, const OblivionCombatRandomTransition& random);
        bool validateGetUpIdle(const PreparedGetUpIdle& update) const noexcept;
        bool commitGetUpIdle(PreparedGetUpIdle& update) noexcept;
        class PreparedMeleeReactionFrame;
        struct ScriptedPush
        {
            std::array<float, 3> mSourcePosition;
            float mForce;
            float mStartedHour;
        };
        struct GetUpPlaybackUpdate
        {
            ESM4::RuntimeGetUpPlayback mPlayback;
            std::optional<ESM4::RuntimeGetUpIdle> mIdle;
            std::optional<float> mClock;
            std::optional<std::int8_t> mKnockedState = 0;
            std::optional<std::int16_t> mAction;
            OblivionCombatRandomTransition mRandom;
            // Recovery takes the actor's animation slots from combat. Stage
            // cancellation with this publication, including outstanding contact
            // IDs; preparation failure must preserve the interrupted owner.
            bool mResetCombat = false;
            std::optional<ScriptedPush> mScriptedPush;
        };
        class PreparedGetUpPlayback
        {
            struct Data;
            std::unique_ptr<Data> mData;
            explicit PreparedGetUpPlayback(std::unique_ptr<Data> data);
            friend class OblivionCombatService;
        public:
            ~PreparedGetUpPlayback();
            PreparedGetUpPlayback(const PreparedGetUpPlayback&) = delete;
            PreparedGetUpPlayback& operator=(const PreparedGetUpPlayback&) = delete;
            bool isValid() const noexcept;
            bool commit() noexcept;
            const ESM4::RuntimeGetUpPlayback& state() const;
        };
        // Publish a fully resolved ownership candidate. The caller resolves
        // request/cache/NI/physical-slot effects and prepares matching renderer
        // and resource plans before committing. No loading or key traversal.
        // An optional melee frame transfers into this transaction so the actor
        // clock and both ownership domains publish once, without stale guards
        // between separate commits. Cleared graphs retain their ID frontier.
        std::unique_ptr<PreparedGetUpPlayback> prepareGetUpPlayback(const ESM::FormKey& actor,
            GetUpPlaybackUpdate update, std::unique_ptr<PreparedMeleeReactionFrame> melee = {});
        MWPhysics::KnockbackView knockbackView(const MWWorld::Ptr& player);
        std::optional<ESM4::TimedKnockbackState> actorKnockback(const ESM::FormKey& actor) const;
        bool applyTimedKnockback(const ESM::FormKey& actor, const std::array<float, 3>& worldVector, float duration);
        // Physics snapshots state on the main thread. A newer hit prevents an
        // older asynchronous simulation from overwriting its pulse on sync.
        bool syncActorKnockback(const ESM::FormKey& actor, const ESM4::TimedKnockbackState& expected,
            const ESM4::TimedKnockbackState& updated);
        std::optional<ESM4::RuntimeActorRagdoll> actorRagdoll(const ESM::FormKey& actor) const;
        class PreparedActorRagdollUpdate
        {
            struct Impl;
            std::unique_ptr<Impl> mImpl;
            explicit PreparedActorRagdollUpdate(std::unique_ptr<Impl> impl);
            friend class OblivionCombatService;
        public:
            ~PreparedActorRagdollUpdate();
            PreparedActorRagdollUpdate(const PreparedActorRagdollUpdate&) = delete;
            PreparedActorRagdollUpdate& operator=(const PreparedActorRagdollUpdate&) = delete;
            bool isValid() const noexcept;
            bool commit() noexcept;
        };
        // Stage validation, saved DTO storage and map-node allocation before
        // external body/renderer publication. Any cache publication invalidates
        // older preparations, even if an identical value is later restored.
        std::unique_ptr<PreparedActorRagdollUpdate> prepareActorRagdollUpdate(const ESM::FormKey& actor,
            const std::optional<ESM4::RuntimeActorRagdoll>& expected,
            const std::optional<ESM4::RuntimeActorRagdoll>& updated);
        bool validateActorRagdollUpdate(const PreparedActorRagdollUpdate& update) const noexcept;
        bool commitActorRagdollUpdate(PreparedActorRagdollUpdate& update) noexcept;
        // Main-thread physical projection publication. Null represents absence;
        // a stale capture cannot replace a newer pose or recreate released bodies.
        // Asset/body identity changes require release followed by new admission.
        bool syncActorRagdoll(const ESM::FormKey& actor,
            const std::optional<ESM4::RuntimeActorRagdoll>& expected,
            const std::optional<ESM4::RuntimeActorRagdoll>& updated);
        using PhysicalPoseUpdates = std::map<ESM::FormKey,
            std::pair<std::optional<ESM4::RuntimeActorRagdoll>, std::optional<ESM4::RuntimeActorRagdoll>>>;
        // All expected poses are checked before any publication. Unmentioned
        // actors survive; stale input or invalid later updates leave all unchanged.
        bool syncActorRagdolls(const PhysicalPoseUpdates& updates);
        std::uint32_t combatRandomState() const noexcept { return mCombatRngState; }
        bool allReachable() const noexcept { return mAllReachable; }
        const bool& visibilityOverride() const noexcept { return mAllVisible; }
        bool allVisible() const noexcept { return mAllVisible; }
        bool noAvoidance() const noexcept { return mNoAvoidance; }
        void setAllReachable(bool value) noexcept { mAllReachable = value; }
        void setAllVisible(bool value) noexcept { mAllVisible = value; }
        void setNoAvoidance(bool value) noexcept { mNoAvoidance = value; }
        bool sceneIsComplex() const noexcept { return mSceneIsComplex; }
        void setSceneIsComplex(bool value) noexcept { mSceneIsComplex = value; }
        void requestTurnArrest() noexcept { mTurnArrest = true; }
        bool consumeTurnArrest() noexcept
        {
            const bool result = mTurnArrest;
            mTurnArrest = false;
            return result;
        }
        void beginScriptActorFrame() noexcept
        {
            mSceneIsComplex = mAllReachable = mAllVisible = mNoAvoidance = false;
            mScriptDispositionPair.reset();
        }
        std::optional<std::int32_t> cachedScriptDisposition(
            const ESM::FormKey& actor, const ESM::FormKey& target) const
        {
            return mScriptDispositionPair && mScriptDispositionPair->first == actor
                && mScriptDispositionPair->second == target
                ? std::optional(mScriptDispositionValue) : std::nullopt;
        }
        void cacheScriptDisposition(const ESM::FormKey& actor, const ESM::FormKey& target, std::int32_t value)
        {
            auto prepared = std::optional(std::pair{actor, target});
            mScriptDispositionPair.swap(prepared);
            mScriptDispositionValue = value;
        }
        const ESM4::CrimeStateContracts& crimeContracts() const noexcept { return mCrimeContracts; }
        // Legal bounty differs from AV37: realm routing and sub-one minimum,
        // without generic AV modifiers. Absence denotes legacy unowned storage.
        std::optional<float> crimeBounty(const ESM::FormKey& actor) const;
        std::optional<ESM4::PlayerReputationState> playerReputation() const;
        // Native Player byte shared by the portal scripts and bounty routing.
        std::optional<bool> playerInShiveringIsles() const;
        void setPlayerInShiveringIsles(MWWorld::Player& player, bool inShiveringIsles,
            const ESM4::PlayerDynamicBaseSettings& settings);
        void publishPlayerReputation(MWWorld::Player& player, ESM4::PlayerReputationState reputation,
            const ESM4::PlayerDynamicBaseSettings& settings);
        // Integer Lua adapter explicitly replaces the selected raw bucket;
        // it preserves generic AV37 modifiers and publishes its shared view.
        void setPlayerCrimeLevel(MWWorld::Player& player, int amount,
            const ESM4::PlayerDynamicBaseSettings& settings);
        // Preparation does not advance live state. The owned contact publishes
        // the checked transition with all resources/conditions and consumption.
        OblivionCombatRandomTransition prepareCombatRandom(unsigned draws) const;
        // The original scalar stream is also used by immediate dialogue INFO
        // selection. Contact preparation must instead retain a staged draw.
        std::uint16_t drawNativeRandom() noexcept;
        float actorManagerTime() const noexcept { return mActorManagerTime; }
        void advanceFrameClock(float duration);
        float elapsedSinceActorUpdate(const ESM::FormKey& actor, float time) const;
        // Membership authority only: callers own attack/AI/legal eligibility.
        // Endpoints require native values and nonterminal lifecycle. Repeated
        // engagement is idempotent; stop/death removes both sides without events.
        bool engage(const ESM::FormKey& actor, const ESM::FormKey& opponent);
        bool stopCombat(const ESM::FormKey& actor) noexcept;
        bool isInCombat(const ESM::FormKey& actor) const;
        bool isInCombatWith(const ESM::FormKey& actor, const ESM::FormKey& opponent) const;
        std::vector<ESM::FormKey> combatOpponents(const ESM::FormKey& actor) const;
        // Controller state has the same native actor/action authority as hits.
        // These methods do not choose groups, advance animation or resolve damage.
        const ESM4::RuntimeMeleeState* findMeleeState(const ESM::FormKey& actor) const;
        void setMeleeInput(const ESM::FormKey& actor, const ESM4::RuntimeMeleeInput& input);
        // Native NPC/CSTY content and membership bind the AI's selected target.
        // Replacing ownership cancels the previous owned strike without spending.
        void setMeleeAiIntent(const ESM::FormKey& actor, const ESM4::RuntimeMeleeAiIntent& intent,
            const MWWorld::ESMStore& store);
        bool clearMeleeAiIntent(const ESM::FormKey& actor) noexcept;
        // Caller supplies verified bow input/action/phase eligibility. Timer
        // authority survives save/load; this neither debits resources nor releases.
        const ESM4::RuntimeBowState* findBowState(const ESM::FormKey& actor) const;
        std::uint64_t beginBowDraw(const ESM::FormKey& actor, ESM4::RuntimeBowState prepared);
        bool bindBowPlayback(std::uint64_t id, const ESM::FormKey& actor);
        // Owned Player input policy; phase/category/latch come from this draw.
        bool advancePlayerBowPlayback(std::uint64_t id, const ESM::FormKey& actor,
            float duration, bool held, bool pressed, bool ready, bool blocked, bool sequenceRunning);
        bool advanceBowPlayback(std::uint64_t id, const ESM::FormKey& actor,
            float duration, bool paused, bool sequenceRunning);
        ESM4::BowActionEvent pendingBowEvent(const ESM::FormKey& actor,
            bool sequencePresent, bool sequenceRunning) const;
        // Acknowledge only after renderer attachment / prepared release writes.
        // These own logical transitions; they do not create geometry/projectiles.
        bool confirmBowAttachment(std::uint64_t id, const ESM::FormKey& actor);
        bool commitBowRelease(std::uint64_t id, const ESM::FormKey& actor);
        class PreparedBowRelease
        {
            friend class OblivionCombatService;
            struct Impl;
            std::unique_ptr<Impl> mImpl;
            explicit PreparedBowRelease(std::unique_ptr<Impl> impl);
        public:
            ~PreparedBowRelease();
            PreparedBowRelease(PreparedBowRelease&&) noexcept;
            PreparedBowRelease& operator=(PreparedBowRelease&&) noexcept;
            PreparedBowRelease(const PreparedBowRelease&) = delete;
            PreparedBowRelease& operator=(const PreparedBowRelease&) = delete;
            const MWWorld::OblivionArrowLaunch& launch() const;
        };
        // All fallible resource preparation happens before projectile
        // publication. The caller supplies the current inventory at validation,
        // commit and notification so retained handles cannot dereference a
        // destroyed/replaced container. No callbacks between validation and
        // projectile/resource publication.
        std::unique_ptr<PreparedBowRelease> prepareBowRelease(
            MWBase::World& world, const MWWorld::Ptr& actor, std::uint64_t id);
        bool validateBowRelease(const PreparedBowRelease& release,
            const MWWorld::InventoryStore& inventory) const noexcept;
        bool commitBowRelease(PreparedBowRelease& release, MWWorld::InventoryStore& inventory) noexcept;
        bool notifyBowRelease(PreparedBowRelease& release, MWWorld::InventoryStore& inventory);

        bool finishBowPlayback(std::uint64_t id, const ESM::FormKey& actor);
        bool cancelBowDraw(std::uint64_t id, const ESM::FormKey& actor);
        float playerBowTimer() const noexcept { return mPlayerBowTimer.value_or(0); }
        float updatePlayerBowTimer(float duration, std::int32_t processAction, ESM4::BowAnimationPhase phase);
        float animationClock(const ESM::FormKey& actor) const;
        std::optional<float> findAnimationClock(const ESM::FormKey& actor) const;
        float advanceAnimationClock(const ESM::FormKey& actor, float duration);
        bool setMeleeSequenceTiming(std::uint64_t id, const ESM::FormKey& actor,
            const ESM4::MeleeSequenceTiming& timing,
            std::optional<ESM4::RuntimeMeleePoseSnapshot> pose = std::nullopt);
        std::uint64_t beginMeleeStrike(const ESM::FormKey& actor, ESM4::MeleeStrikeKind kind,
            std::string_view animationGroup, float playbackSpeed = 1, const ESM::FormKey& weaponBase = {},
            std::optional<OblivionMeleeStrikeViews> views = std::nullopt);
        bool finishFirstPersonMeleeStrike(const ESM::FormKey& actor);
        bool updateMeleeAnimation(std::uint64_t id, const ESM::FormKey& actor, float time);
        // One original ordinary phase step per caller animation update. No
        // inferred contact or renderer clock mutation occurs here.
        bool advanceOrdinaryMeleePhase(std::uint64_t id, const ESM::FormKey& actor,
            float sequenceOffset, float animationClock, const std::array<float, 4>& keyTimes);
        // Publish clock, ordinary phase and sequence timing together after all
        // validation. Requires initialized timing; no contact/render callbacks.
        bool advanceOrdinaryMeleeSequence(std::uint64_t id, const ESM::FormKey& actor,
            float duration, float frequency, float begin, float end,
            const std::array<float, 4>& keyTimes, bool freezeClock = false);
        bool advancePowerMeleeSequence(std::uint64_t id, const ESM::FormKey& actor,
            float duration, float frequency, float begin, float end,
            const std::array<float, 3>& keyTimes, bool freezeClock = false, float retirementDuration = .1f);
        // Read the prior animation phase before its next frame update.
        bool isOrdinaryMeleeContactPending(std::uint64_t id, const ESM::FormKey& actor) const;
        bool isMeleeContactPending(std::uint64_t id, const ESM::FormKey& actor) const;
        bool finishMeleeStrike(std::uint64_t id, const ESM::FormKey& actor, bool blockIdlePresent = false);
        // Hard interruption clears held/queued input as well as the owned strike.
        // It is distinct from normal animation completion, which retains queues.
        bool cancelMeleeStrike(std::uint64_t id, const ESM::FormKey& actor);
        // Accepted renderer binding publishes attack2, or followthrough3 for
        // an already committed contact. It never imports an animation pointer.
        bool bindMeleePlayback(std::uint64_t id, const ESM::FormKey& actor);
        // Cancels an owned reaction without consuming its causal contact again.
        // A foreign process action is preserved. Renderer release is external.
        bool cancelMeleeReaction(std::uint64_t contact, const ESM::FormKey& actor) noexcept;
        class PreparedMeleeReactionFrame
        {
            struct Data;
            std::unique_ptr<Data> mData;
            explicit PreparedMeleeReactionFrame(std::unique_ptr<Data> data);
            friend class OblivionCombatService;
        public:
            ~PreparedMeleeReactionFrame();
            PreparedMeleeReactionFrame(const PreparedMeleeReactionFrame&) = delete;
            PreparedMeleeReactionFrame& operator=(const PreparedMeleeReactionFrame&) = delete;
            bool isValid() const noexcept;
            float clock() const;
            const ESM4::RuntimeMeleeState& state() const;
        };
        // A complete candidate manager update. The renderer validates/projects
        // the candidate before the service publishes its clock and sequences.
        // duration0 also updates outgoing layers after a strike advanced the
        // shared actor clock; it must not advance that clock a second time.
        std::unique_ptr<PreparedMeleeReactionFrame> prepareMeleeReactionFrame(const ESM::FormKey& actor,
            float duration, std::span<const OblivionMeleeSequenceMetadata> metadata, bool freezeClock = false);
        bool commitMeleeReactionFrame(PreparedMeleeReactionFrame& frame) noexcept;
        // Actor prefix, before this frame's animation manager. No new contact
        // or ledger consumption. BlockHit can keep an actual cached BlockIdle.
        bool recoverInactiveMeleeReaction(const ESM::FormKey& actor, bool blockIdlePresent);
        // Explicit input/equipment cancellation releases resident visual slots
        // as well as outgoing fades; it does not create or consume an action.
        void clearMeleeVisualHistory(const ESM::FormKey& actor) noexcept;
        // No allocation or Alive precondition: safe after death/life cancellation.
        void clearMeleeInput(const ESM::FormKey& actor) noexcept;
        std::uint64_t allocateAction();
        // An owned intent requires initialized Alive authority. Allocation
        // publishes ID and owner together; animation handles are never stored.
        std::uint64_t allocateAction(const ESM::FormKey& actor);
        bool isActionPending(std::uint64_t id, const ESM::FormKey& actor) const;
        bool consumeAction(std::uint64_t id, const ESM::FormKey& actor);
        std::size_t cancelActorActions(const ESM::FormKey& actor) noexcept;
        // False for stale/wrong-owner or terminal contacts. Validate and prepare
        // both actors, projections and death events before changing any live
        // state. Resource publication and consumption precede external callbacks.
        // An empty victim commits a swing/miss with no victim deltas.
        class PreparedPhysicalContact
        {
            struct Impl;
            std::unique_ptr<Impl> mImpl;
            explicit PreparedPhysicalContact(std::unique_ptr<Impl> impl);
            friend class OblivionCombatService;
        public:
            struct VictimHitValues
            {
                std::int32_t mHealth, mFatigue, mAgility, mLuck;
                float mFatigueRatio;
                friend bool operator==(const VictimHitValues&, const VictimHitValues&) = default;
            };
            ~PreparedPhysicalContact();
            PreparedPhysicalContact(PreparedPhysicalContact&&) noexcept;
            PreparedPhysicalContact& operator=(PreparedPhysicalContact&&) noexcept;
            // Safe entry points even after service/participant destruction.
            bool isValid() const noexcept;
            bool commit() noexcept;
            // Inspect the prepared lifecycle, including this contact's damage,
            // without publishing it or creating a second lifecycle authority.
            bool victimRemainsAlive() const noexcept;
            // Native current integer queries and Fatigue ratio after this
            // contact's staged resource changes. Missing/stale/miss/committed
            // plans have no queryable victim. Never publishes the candidate.
            std::optional<VictimHitValues> victimHitValues() const;
            // Enabled participants' post-contact Health/Fatigue float getters,
            // for dialogue conditions. Other AVs and disabled raw-form queries
            // remain unchanged. Stale/committed/missing participants return none.
            std::optional<float> resourceActorValue(const MWWorld::Ptr& actor, std::uint8_t value) const;
            // Read the committed contact's shared continuation capability
            // before resolving World resources. Does not reserve or consume it.
            bool continuationAvailable() const noexcept;
            // Continue this accepted contact after synchronous script callbacks.
            // Requeries the live participants; never reapplies resource damage,
            // wear or an existing knockback, and never reopens the attack action.
            // Alternative preparations share one publication right. Restoring
            // the service or destroying a participant invalidates that right.
            std::unique_ptr<PreparedPhysicalContact> prepareContinuation(
                const OblivionPhysicalContactDeltas& deltas, MWWorld::Player* player,
                const ESM4::PlayerDynamicBaseSettings& playerBase, bool playerGodMode = false);
            // Forward-power resource prefixes alone may publish one default
            // paralysis before speech, leaving their one final reaction tail.
            // Alternatives compete; the final tail closes this right too.
            bool preSpeechParalysisAvailable() const noexcept;
            std::unique_ptr<PreparedPhysicalContact> preparePreSpeechParalysis(float casterPower,
                MWWorld::Player* player, const ESM4::PlayerDynamicBaseSettings& playerBase,
                bool playerGodMode = false);
            bool preSpeechPhysicalHitAvailable() const noexcept;
            std::unique_ptr<PreparedPhysicalContact> preparePreSpeechPhysicalHit(
                const std::array<float, 3>& sourcePosition, float force, float startedHour,
                MWWorld::Player* player, const ESM4::PlayerDynamicBaseSettings& playerBase,
                bool playerGodMode = false);
            // One-shot observers, after the complete World transaction.
            void notifyEquipmentChange(const MWWorld::Ptr& item);
            PreparedPhysicalContact(const PreparedPhysicalContact&) = delete;
        };
        std::unique_ptr<PreparedPhysicalContact> preparePhysicalContact(std::uint64_t id,
            const MWWorld::Ptr& attacker, const MWWorld::Ptr& victim,
            const OblivionPhysicalContactDeltas& deltas, MWWorld::Player* player,
            bool victimEssential, const ESM4::EssentialRecoverySettings& recovery,
            const ESM4::PlayerDynamicBaseSettings& playerBase, bool playerGodMode = false);
    private:
        void replaceActorBaseStats(ESM4::RuntimeActorBaseOverride replacement, const MWWorld::ESMStore& store,
            std::uint16_t playerLevel, std::span<const MWWorld::Ptr> residents);
        std::unique_ptr<PreparedPhysicalContact> preparePhysicalContactImpl(std::uint64_t id,
            const MWWorld::Ptr& attacker, const MWWorld::Ptr& victim,
            const OblivionPhysicalContactDeltas& deltas, MWWorld::Player* player,
            bool victimEssential, const ESM4::EssentialRecoverySettings& recovery,
            const ESM4::PlayerDynamicBaseSettings& playerBase, bool playerGodMode,
            std::shared_ptr<bool> continuation, bool physicalHitPhase = false);
    public:
        // Revalidate after fallible external admission. No allocation/callback
        // in validation or publication; stale participants leave all unchanged.
        bool validatePhysicalContact(const PreparedPhysicalContact& contact) const noexcept;
        bool commitPhysicalContact(PreparedPhysicalContact& contact) noexcept;
        bool commitPhysicalContact(std::uint64_t id, const MWWorld::Ptr& attacker,
            const MWWorld::Ptr& victim, const OblivionPhysicalContactDeltas& deltas,
            MWWorld::Player* player, bool victimEssential,
            const ESM4::EssentialRecoverySettings& recovery,
            const ESM4::PlayerDynamicBaseSettings& playerBase, bool playerGodMode = false);
        bool isActionPending(std::uint64_t id) const;
        bool isActionConsumed(std::uint64_t id) const;
        // Internal completion/cancellation boundary. Call only with the
        // corresponding gameplay transition committed, before event callbacks.
        bool consumeAction(std::uint64_t id);
        // Explicit construction/load publication. TES4 NPCs and creatures
        // are supported here; automatic gameplay activation is wired separately.
        void publishNonPlayerValues(const MWWorld::Ptr& actor, ESM4::RuntimeActorValues values);
        // Prepare first values/life together, or reproject restored authority.
        // Fresh process/level inputs never overwrite an existing snapshot.
        // Scene activation may explicitly change its process while preserving
        // values, modifiers and lifecycle; projection validates before commit.
        // Legacy death adoption generates no historical events or death counts.
        void initializeNonPlayerActor(const MWWorld::Ptr& actor, const MWWorld::ESMStore& store,
            std::optional<std::uint16_t> playerLevel, ESM4::ActorValueProcess process,
            std::optional<bool> legacyDead, bool activate = false,
            const ESM4::RuntimeReferenceState* reference = nullptr);
        // Caller applies eligibility, event and death policy before/after this
        // scalar transition. This method cannot run callbacks between commits.
        void changeNonPlayerValue(const MWWorld::Ptr& actor, std::uint8_t value,
            ESM4::ActorValueModifier modifier, float delta);
        // Lua attribute/skill requests select one native modifier channel;
        // they preserve Base/Script and use the native float delta writer.
        void requestNonPlayerStatModifier(const MWWorld::Ptr& actor, std::uint8_t value,
            ESM4::ActorValueModifier modifier, float requested);
        void requestPlayerStatModifier(MWWorld::Player& player, std::uint8_t value,
            ESM4::ActorValueModifier modifier, float requested,
            const ESM4::PlayerDynamicBaseSettings& settings);
        // Native float Damage-channel writes, including fractional frame costs.
        // Negative deltas commit their lifecycle reaction and source attribution
        // atomically; positive/zero writes preserve life. False means god mode
        // suppressed a Player debit. The caller validates the source actor.
        bool changeNonPlayerHealth(const MWWorld::Ptr& actor, float delta, const ESM::FormKey& source,
            bool essential, const ESM4::EssentialRecoverySettings& settings);
        bool changePlayerHealth(MWWorld::Player& player, float delta, const ESM::FormKey& source,
            bool essential, const ESM4::EssentialRecoverySettings& settings,
            const ESM4::PlayerDynamicBaseSettings& baseSettings, bool godMode = false);
        // Environmental impact: no invented attacking actor or melee action.
        // Prepare the pushback allocation before the atomic Health publication.
        bool applyTrapImpact(const MWWorld::Ptr& actor, MWWorld::Player* player, float damage,
            const std::array<float, 3>& incomingVelocity, float pushback, bool essential,
            const ESM4::EssentialRecoverySettings& recovery,
            const ESM4::PlayerDynamicBaseSettings& playerBase, bool godMode);
        // Resource-current requests (including Lua) debit/restore Damage without
        // replacing Maximum or Script. Native Damage clamps still apply; a
        // request above the recoverable pool need not equal the resulting value.
        // NPC Magicka requests are expressed in the scaled public units.
        bool requestNonPlayerResourceCurrent(const MWWorld::Ptr& actor, std::uint8_t value,
            float requested, const ESM4::ActorValueCommandPolicy& policy, bool essential,
            const ESM4::EssentialRecoverySettings& recovery);
        bool requestPlayerResourceCurrent(MWWorld::Player& player, std::uint8_t value,
            float requested, bool godMode, bool essential,
            const ESM4::EssentialRecoverySettings& recovery, const ESM4::PlayerDynamicBaseSettings& settings);
        // Water/controller eligibility is caller-owned. Timer and resulting
        // Health/lifecycle effects commit together. Dead actors return nullopt.
        std::optional<OblivionBreathUpdateResult> updateNonPlayerBreath(const MWWorld::Ptr& actor,
            float duration, bool needsAir, bool essential, const ESM4::SwimBreathSettings& settings,
            const ESM4::EssentialRecoverySettings& recovery,
            std::uint16_t waterDamagePerSecond = 0);
        std::optional<OblivionBreathUpdateResult> updatePlayerBreath(MWWorld::Player& player,
            float duration, bool needsAir, bool essential, const ESM4::SwimBreathSettings& settings,
            const ESM4::EssentialRecoverySettings& recovery,
            const ESM4::PlayerDynamicBaseSettings& playerBase, bool godMode = false,
            std::uint16_t waterDamagePerSecond = 0);
        // Shared base-record transaction. The caller supplies every resident,
        // published reference of this base, including actor. Unloaded saved
        // actors change too; newly published references inherit the override.
        // No pointers survive the call. Event/cache policy remains caller-owned.
        std::optional<bool> getBaseEssential(const ESM::FormKey& base) const;
        const std::vector<ESM4::RuntimeActorFaction>* getBaseFactions(const ESM::FormKey& base) const;
        void setBaseEssential(const ESM::FormKey& base, ESM4::ActorBaseKind kind, bool essential);
        const ESM4::RuntimeActorBaseOverride* findActorBase(const ESM::FormKey& base) const;
        MWWorld::OblivionCombatPolicy resolveCombatPolicy(
            const MWWorld::ESMStore& store, const ESM::FormKey& base, const ESM::FormKey& actor = {}) const;
        void setBaseCombatStyle(const ESM::FormKey& base, ESM4::ActorBaseKind kind,
            const ESM::FormKey& style, const MWWorld::ESMStore& store);
        void setActorFullName(const ESM::FormKey& base, ESM4::ActorBaseKind kind, std::string name);
        void setActorLevel(const ESM::FormKey& base, ESM4::ActorBaseKind kind, ESM4::RuntimeActorLevel level,
            const MWWorld::ESMStore& store, std::uint16_t playerLevel, std::span<const MWWorld::Ptr> residents);
        void setActorClass(const ESM::FormKey& base, const ESM::FormKey& actorClass,
            const MWWorld::ESMStore& store, std::uint16_t playerLevel, std::span<const MWWorld::Ptr> residents);
        void setBaseFactions(const ESM::FormKey& base, ESM4::ActorBaseKind kind,
            std::vector<ESM4::RuntimeActorFaction> factions);
        void setNonPlayerBaseValue(const MWWorld::Ptr& actor, std::uint8_t value,
            std::int32_t requested, std::span<const MWWorld::Ptr> residents);
        // Batch native attribute/skill form writes. Resource form inputs,
        // modifier containers, other base entries and lifecycle stay owned by
        // their existing authorities; no healing or ability application occurs.
        void publishPlayerCharacterBase(MWWorld::Player& player, const ESM4::ActorCharacterBaseStats& stats,
            const ESM4::PlayerDynamicBaseSettings& settings);
        // Scalar/lifecycle transaction only. The caller resolves winning
        // inputs and supplies the complete native active-list removal order;
        // race/class/birthsign metadata has a separate prepared publication.
        void replacePlayerCharacter(MWWorld::Player& player, const ESM4::ActorCharacterBaseStats& stats,
            std::span<const ESM4::PassiveAbilityInput> abilities,
            std::span<const OblivionPassiveEffectIdentity> removalOrder,
            const ESM4::PlayerDynamicBaseSettings& settings, bool essential = false,
            const ESM4::EssentialRecoverySettings& recovery = {}, bool godMode = false);
        void setPlayerBaseValue(MWWorld::Player& player, std::uint8_t value,
            std::int32_t requested, const ESM4::PlayerDynamicBaseSettings& settings);
        void setPlayerBaseValues(MWWorld::Player& player,
            std::span<const ESM4::ActorBaseValueSet> changes, const ESM4::PlayerDynamicBaseSettings& settings);
        // Typed command writers. Set shares a base transaction; Mod and Force
        // select Script/console Damage storage and preserve native eligibility.
        // Negative Health storage and its lifecycle reaction commit together.
        // Health reactions require initialized lifecycle authority. The caller
        // owns external notifications and process-cache policy.
        OblivionActorValueCommandResult executeNonPlayerValueCommand(const MWWorld::Ptr& actor,
            std::uint8_t value, ESM4::ActorValueCommand command, ESM4::ActorValueCommandSource source,
            std::int32_t requested, const ESM4::ActorValueCommandPolicy& policy,
            std::span<const MWWorld::Ptr> residents, bool essential = false,
            const ESM4::EssentialRecoverySettings& recoverySettings = {});
        // Stable-key command path for an actor without a resident projection.
        // Winning reference/base bindings are validated before mutation. Set
        // still requires every resident sibling sharing the target base.
        OblivionActorValueCommandResult executeUnloadedValueCommand(const ESM::FormKey& actor,
            const MWWorld::ESMStore& store, std::uint8_t value, ESM4::ActorValueCommand command,
            ESM4::ActorValueCommandSource source, std::int32_t requested,
            const ESM4::ActorValueCommandPolicy& policy, std::span<const MWWorld::Ptr> residents,
            bool essential = false, const ESM4::EssentialRecoverySettings& recoverySettings = {});
        OblivionActorValueCommandResult executePlayerValueCommand(MWWorld::Player& player,
            std::uint8_t value, ESM4::ActorValueCommand command, ESM4::ActorValueCommandSource source,
            std::int32_t requested, const ESM4::ActorValueCommandPolicy& policy,
            const ESM4::PlayerDynamicBaseSettings& settings, bool essential = false,
            const ESM4::EssentialRecoverySettings& recoverySettings = {});
        float getNonPlayerValue(const MWWorld::Ptr& actor, std::uint8_t value) const;
        std::int32_t getNonPlayerIntegerValue(const MWWorld::Ptr& actor, std::uint8_t value) const;
        // Read saved actors without constructing/loading their live references.
        // Content references must still name a matching winning ACHR/ACRE.
        float getNonPlayerValue(const ESM::FormKey& actor, std::uint8_t value, const MWWorld::ESMStore& store) const;
        std::int32_t getNonPlayerIntegerValue(
            const ESM::FormKey& actor, std::uint8_t value, const MWWorld::ESMStore& store) const;
        // Native GetBaseAV returns the integer base query. Creature base skill
        // groups differ from runtime aliases; Encumbrance here is capacity.
        std::int32_t getNonPlayerBaseValue(
            const ESM::FormKey& actor, std::uint8_t value, const MWWorld::ESMStore& store) const;
        std::int32_t getPlayerBaseValue(std::uint8_t value) const;
        // Script/condition GetAV differs on a disabled reference: the original
        // queries the raw base form, bypassing process and player derivation.
        // GetBaseAV always uses its separate floored resolved-base query.
        // The caller supplies reference enablement, independently of Health.
        double getScriptActorValue(const ESM::FormKey& actor, std::uint8_t value,
            bool base, bool disabled, const MWWorld::ESMStore& store) const;
        // Raw player form contributions must be present. Settings are winning
        // runtime inputs, not save-owned values. Recompute derived bases before
        // preparing all shared views; never feed resolved bases back as inputs.
        void publishPlayerValues(MWWorld::Player& player, ESM4::RuntimeActorValues values,
            const ESM4::PlayerDynamicBaseSettings& settings);
        // Adopt values and lifecycle together without death events/counts.
        // Restored authority takes precedence over fresh authored inputs.
        // Character generation and abilities are separate operations.
        void initializePlayerActor(MWWorld::Player& player, const MWWorld::ESMStore& store,
            std::optional<bool> legacyDead = {});
        // Bounded legacy-facade conversion is supplied explicitly by World.
        // Stage its values, breath and life together; never overwrite authority
        // or create historical death events. Missing passive history stays unknown.
        void initializePlayerActorFromLegacyView(MWWorld::Player& player, const MWWorld::ESMStore& store,
            ESM4::RuntimeActorValues values, float breathRemaining, std::optional<bool> legacyDead = {});
        // Stage constructor adoption and character replacement together. A
        // rejected choice publishes neither fresh authority nor its facade.
        void initializePlayerCharacter(MWWorld::Player& player, const MWWorld::ESMStore& store,
            const ESM4::ActorCharacterBaseStats& stats, std::span<const ESM4::PassiveAbilityInput> abilities,
            std::span<const OblivionPassiveEffectIdentity> removalOrder,
            const ESM4::PlayerDynamicBaseSettings& settings, bool essential = false,
            const ESM4::EssentialRecoverySettings& recovery = {}, bool godMode = false,
            std::optional<bool> legacyDead = {});
        // Narrow self passive grants. Known saved ownership prevents duplicate
        // application. Resolve winning spell/definition admission beforehand.
        void grantPlayerPassiveAbilities(MWWorld::Player& player,
            std::span<const ESM4::PassiveAbilityInput> abilities,
            const ESM4::PlayerDynamicBaseSettings& settings, bool essential = false,
            const ESM4::EssentialRecoverySettings& recovery = {});
        void applyPlayerBlessing(MWWorld::Player& player, std::span<const ESM4::RuntimeFortifyEffect> effects,
            std::span<const float> restoration, std::span<const OblivionPassiveEffectIdentity> diseaseEffects,
            const ESM4::PlayerDynamicBaseSettings& settings, bool godMode,
            std::optional<ESM4::PowerUseState> powerUse = std::nullopt, bool curePoison = false);
        void advancePlayerFortifyEffects(MWWorld::Player& player, float seconds,
            const ESM4::PlayerDynamicBaseSettings& settings);
        void applyNonPlayerFortify(const MWWorld::Ptr& actor, const ESM4::RuntimeFortifyEffect& effect);
        // Remove one identified applied effect using its saved magnitude. The
        // caller owns native active-list order; application order is not a
        // substitute for the original display-sorted removal traversal.
        void removePlayerPassiveEffect(MWWorld::Player& player, const ESM::FormKey& spell,
            std::uint32_t effectIndex, const ESM4::PlayerDynamicBaseSettings& settings, bool godMode = false);
        void changePlayerValue(MWWorld::Player& player, std::uint8_t value,
            ESM4::ActorValueModifier modifier, float delta, const ESM4::PlayerDynamicBaseSettings& settings);
        void setPlayerApparelModifiers(std::span<const ESM4::RuntimeInventoryItem> inventory,
            const MWWorld::ESMStore& store, MWWorld::Player* livePlayer = nullptr);
        // Regeneration restores the native Damage channel. It must not clamp
        // the result through a TES3 DynamicStat or discard sparse presence.
        void regenerateNonPlayerFatigue(const MWWorld::Ptr& actor, float duration,
            const ESM4::FatigueRegenerationSettings& settings);
        void regeneratePlayerFatigue(MWWorld::Player& player, float duration,
            const ESM4::FatigueRegenerationSettings& settings, const ESM4::PlayerDynamicBaseSettings& baseSettings);
        // Frame Magicka is independent of Health restoration and Fatigue updates.
        // The caller supplies active casting-item state, not selected-spell state.
        void regenerateNonPlayerMagicka(const MWWorld::Ptr& actor, float duration,
            bool hasActiveMagicItem, const ESM4::MagickaRegenerationSettings& settings);
        void regeneratePlayerMagicka(MWWorld::Player& player, float duration,
            bool hasActiveMagicItem, const ESM4::MagickaRegenerationSettings& settings,
            const ESM4::PlayerDynamicBaseSettings& baseSettings);
        // Prepare Health, Magicka, then Fatigue and publish once. Callers own
        // rest/wait/jail eligibility and active-item/effect lifecycle.
        bool restorePotionResources(const MWWorld::Ptr& actor, MWWorld::Player* player,
            const std::array<float, 3>& amounts, const ESM4::PlayerDynamicBaseSettings& settings);
        const ESM4::SpellCastState* findSpellCast(const ESM::FormKey& actor) const;
        bool beginSpellCast(const ESM::FormKey& actor, ESM4::SpellCastState cast, bool usesMagicka = true);
        bool canUsePlayerPower(const ESM::FormKey& spell, double gameHours) const;
        // Commit daily ownership even for a miss. A living target's Fatigue
        // debit and the capped Player restoration publish with that ownership.
        bool releasePlayerAbsorbFatiguePower(MWWorld::Player& player, const MWWorld::Ptr& target,
            const ESM::FormKey& spell, double gameHours, float magnitude,
            const ESM4::PlayerDynamicBaseSettings& settings);
        void cancelSpellCast(const ESM::FormKey& actor) noexcept;
        struct SpellCastUpdate { bool mReleased; bool mApplied; bool mFinished; };
        // The item release callback prepares all work before its no-throw
        // charge/projectile publication. No renderer callback owns this event.
        std::optional<SpellCastUpdate> advanceItemCast(const ESM::FormKey& actor, float duration,
            const std::function<bool()>& release);
        std::optional<SpellCastUpdate> advanceRestorationCast(const MWWorld::Ptr& actor, MWWorld::Player* player,
            float duration, const std::array<float, 3>& amounts, const ESM4::PlayerDynamicBaseSettings& settings);
        void restoreNonPlayerResources(const MWWorld::Ptr& actor, const OblivionRestorationUpdate& input,
            const OblivionRestorationSettings& settings);
        void restorePlayerResources(MWWorld::Player& player, const OblivionRestorationUpdate& input,
            const OblivionRestorationSettings& settings);
        // Atomic ordered resource updates across resident and unloaded actors.
        // Caller supplies every affected resident nonplayer; no pointers survive.
        // All actors require initialized lifecycle. Dead actors remain unchanged.
        // An optional completed clock commits with all resources/timestamps.
        // Caller owns processing eligibility and effect advancement.
        void restoreResourceBatch(MWWorld::Player& player, std::span<const OblivionActorRestoration> updates,
            std::span<const MWWorld::Ptr> residents, const OblivionRestorationSettings& settings,
            std::optional<float> completedManagerTime = {});
        // Running expenditure precedes regeneration; prepare and publish both
        // as one transition so failure cannot leave a partially updated actor.
        void updateNonPlayerFatigue(const MWWorld::Ptr& actor, const OblivionFatigueUpdate& input,
            const OblivionFatigueSettings& settings);
        void updatePlayerFatigue(MWWorld::Player& player, const OblivionFatigueUpdate& input,
            const OblivionFatigueSettings& settings);
        // A frame prepares Magicka and movement/Fatigue before publishing either.
        void updateNonPlayerFrameResources(const MWWorld::Ptr& actor, const OblivionFatigueUpdate& input,
            bool hasActiveMagicItem, const OblivionFrameSettings& settings);
        void updatePlayerFrameResources(MWWorld::Player& player, const OblivionFatigueUpdate& input,
            bool hasActiveMagicItem, const OblivionFrameSettings& settings);
        // Resources, owned PARA state and the completed timestamp publish together.
        // Effects run before life/resource gates; missing presentation suppresses
        // their owner update. First application requires the World preparation sink.
        void updateNonPlayerFrameResourcesFromClock(const MWWorld::Ptr& actor, const OblivionActorMovement& movement,
            bool hasActiveMagicItem, const OblivionFrameSettings& settings,
            const std::function<void()>& prepareParalysis = {}, bool processEffects = true,
            const ESM4::EssentialRecoverySettings& recovery = {}, bool godMode = false);
        void updatePlayerFrameResourcesFromClock(MWWorld::Player& player, const OblivionActorMovement& movement,
            bool hasActiveMagicItem, const OblivionFrameSettings& settings,
            const std::function<void()>& prepareParalysis = {}, bool processEffects = true,
            const ESM4::EssentialRecoverySettings& recovery = {}, bool godMode = false);
        void spendPlayerJumpFatigue(MWWorld::Player& player, std::int32_t encumbrance, bool canSpend,
            const OblivionFatigueSettings& settings);
        float getPlayerValue(std::uint8_t value) const;
        std::int32_t getPlayerIntegerValue(std::uint8_t value) const;
        const ESM4::RuntimeActorValues* findActorValues(const ESM::FormKey& actor) const;
        // Explicit construction/load publication, after content validation.
        // Changes lifecycle authority and shared views without issuing events.
        // Normal health/death/resurrection transitions have separate policy.
        void publishNonPlayerLife(const MWWorld::Ptr& actor, ESM4::RuntimeActorLife life);
        void publishPlayerLife(MWWorld::Player& player, ESM4::RuntimeActorLife life);
        // Caller resolves eligibility, essential policy and source identity.
        // Requires an initialized life entry. A phase change and its death
        // event commit together; same-phase requests preserve the first cause.
        bool transitionNonPlayerLife(const MWWorld::Ptr& actor, ESM4::RuntimeActorLife life);
        bool transitionPlayerLife(MWWorld::Player& player, ESM4::RuntimeActorLife life);
        // Negative-Health callback entry, after the value writer commits.
        // Caller supplies resolved essential eligibility and validated source.
        // Alive Health below one enters death or essential unconsciousness;
        // essential Health restoration and lifecycle views commit together.
        bool reactNonPlayerHealth(const MWWorld::Ptr& actor, const ESM::FormKey& killer, bool essential,
            const ESM4::EssentialRecoverySettings& settings);
        bool reactPlayerHealth(MWWorld::Player& player, const ESM::FormKey& killer, bool essential,
            const ESM4::EssentialRecoverySettings& settings, bool godMode = false);
        // Script Kill calls the same death entry without testing current Health.
        // Source validation and physical/script aftermath remain caller-owned.
        bool killNonPlayer(const MWWorld::Ptr& actor, const ESM::FormKey& killer, bool essential,
            const ESM4::EssentialRecoverySettings& settings);
        bool killPlayer(MWWorld::Player& player, const ESM::FormKey& killer, bool essential,
            const ESM4::EssentialRecoverySettings& settings, bool godMode = false);
        // AV/lifecycle portion of full resurrection, without a Health writer
        // callback or a new death event. Historical events/counts persist.
        // Nonplayer process resets to Low; Player recreates an active process.
        // World inventory/base/controller/3D reset and preserve-state selection
        // remain caller-owned and must complete before exposing script success.
        void resetNonPlayerForResurrection(const MWWorld::Ptr& actor);
        void resetPlayerForResurrection(MWWorld::Player& player);
        // Preserve-state resurrection changes Health through Damage after an
        // intermediate Alive phase. Caller has verified body/cell eligibility
        // and owns the native knocked-state/controller continuation.
        void reviveNonPlayerPreservingState(const MWWorld::Ptr& actor, bool essential,
            const ESM4::EssentialRecoverySettings& settings);
        // Returns true when an eligible expired timer is processed, including
        // immediate reentry/death caused by the recovery Health callback.
        // Caller supplies the native process knocked-state byte and frame delta.
        bool advanceNonPlayerEssentialRecovery(const MWWorld::Ptr& actor, float frameSeconds,
            std::int8_t knockedState, bool essential, const ESM4::EssentialRecoverySettings& settings);
        bool advancePlayerEssentialRecovery(MWWorld::Player& player, float frameSeconds,
            std::int8_t knockedState, bool essential, const ESM4::EssentialRecoverySettings& settings,
            bool godMode = false);
        // Native process byte, independent of shared animation/recoil flags.
        // Low processes return zero and ignore writes. Unknown Active legacy
        // state is diagnosed until a real native process transition supplies it.
        // Raw High action authority. Low getter returns -1; unknown legacy
        // Active state is diagnosed. Selection/render scheduling is separate.
        std::int16_t getProcessAction(const ESM::FormKey& actor) const;
        // Integer AV48 used by the native common paralysis predicate. This
        // does not expose or import an arbitrary warm/stale High cache word.
        std::int32_t getProcessParalysis(const ESM::FormKey& actor) const;
        void setProcessAction(const ESM::FormKey& actor, std::int16_t action);
        // Renderer validates the concrete block group before admission. Held
        // intent is transient; only the accepted native posture is persisted.
        // Jump/ground/interface and resource admission belongs to the controller.
        // This transaction owns the Player action and withdraws held mitigation.
        bool beginBlockingDodge(const ESM::FormKey& actor, ESM4::RuntimeBlockingDodge dodge,
            const ESM4::CombatMasterySettings& mastery,
            std::span<const OblivionMeleeSequenceMetadata> heldSources);
        bool endBlockingDodge(const ESM::FormKey& actor) noexcept;
        bool beginBlocking(const ESM::FormKey& actor);
        bool endBlocking(const ESM::FormKey& actor);
        // Resource-prepared native slot1 activation. No contact is allocated.
        bool activateHeldBlock(const ESM::FormKey& actor, bool firstPersonActive,
            const std::optional<OblivionHeldBlockActivation>& body,
            const std::optional<OblivionHeldBlockActivation>& first);
        bool cancelResidentHeldBlocks(const ESM::FormKey& actor,
            std::span<const OblivionMeleeSequenceMetadata> sources);
        bool releaseHeldBlock(const ESM::FormKey& actor, bool firstPersonActive, float duration,
            std::span<const OblivionMeleeSequenceMetadata> sources);
        // Original5F4AE0(false) after Counter contact. Resource preparation
        // supplies each held view's native retirement; process ownership ends
        // while resident/detached Counter playback keeps its own lifetime.
        bool releaseCounterBlock(const ESM::FormKey& actor, bool firstPersonActive,
            const std::optional<ESM4::RuntimeRetiringMeleeSequence>& bodyHeld,
            const std::optional<ESM4::RuntimeRetiringMeleeSequence>& firstHeld);
        // A real animated actor has constructed an Active process. Apply its
        // native defaults only where an older save has no restored field.
        // Headless restore and same-process activation must not call this.
        void initializeConstructedActorProcess(const ESM::FormKey& actor);
        // No actor-value/process owner means no native process: do not create one.
        bool setProcessAlerted(const ESM::FormKey& actor, bool alerted);
        bool getProcessAlerted(const ESM::FormKey& actor) const;
        std::int8_t getProcessKnockedState(const ESM::FormKey& actor) const;
        void setProcessKnockedState(const ESM::FormKey& actor, std::int8_t state);
        const ESM4::RuntimeActorLife* findActorLife(const ESM::FormKey& actor) const;
        std::optional<float> findActorBreath(const ESM::FormKey& actor) const;
        // Pop before invoking the callback. Callback-triggered saves retain
        // remaining FIFO work and never replay the event being dispatched.
        std::optional<ESM4::RuntimeActorDeathEvent> takeNextDeathEvent();
        std::int32_t getDeadCount(const ESM::FormKey& base) const;
        void capture(ESM4::RuntimeState& state) const;
        void restore(const ESM4::RuntimeState& state);
        // World load preflight: validate winning native actor bindings before
        // replacing either action ownership or actor values.
        void restore(const ESM4::RuntimeState& state, const MWWorld::ESMStore& store);
        // Projection requires the canonical Player aliases and raw form inputs.
        // World checks this on detached authority before changing world data.
        void validateRestoredPlayerBinding() const;
        class PreparedRestoredActorState
        {
            friend class OblivionCombatService;
            struct Impl;
            std::unique_ptr<Impl> mImpl;
            explicit PreparedRestoredActorState(std::unique_ptr<Impl> impl);

        public:
            ~PreparedRestoredActorState();
            PreparedRestoredActorState(PreparedRestoredActorState&&) noexcept;
            PreparedRestoredActorState& operator=(PreparedRestoredActorState&&) noexcept;
            // Synchronous borrowed views: target service and actor custom data
            // must outlive the plan and must not change before commit. Dropping
            // the plan publishes nothing. No allocations/callbacks at commit.
            bool commit() noexcept;
        };
        PreparedRestoredActorState prepareRestoredActorState(OblivionCombatService&& replacement,
            std::span<const MWWorld::Ptr> residents, MWWorld::Player* player = nullptr);
        // Install a validated replacement with Player and resident actor views.
        // Prepare every view before changing authority or committing projections.
        // Actors absent from replacement authority are not initialized here.
        void installRestoredActorState(OblivionCombatService&& replacement,
            std::span<const MWWorld::Ptr> residents, MWWorld::Player* player = nullptr);

    };
}

#endif
