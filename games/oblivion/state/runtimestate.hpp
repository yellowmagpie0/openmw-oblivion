#ifndef OPENMW_COMPONENTS_ESM4_RUNTIMESTATE_H
#define OPENMW_COMPONENTS_ESM4_RUNTIMESTATE_H

#include <components/esm4/loadspel.hpp>
#include <games/oblivion/rules/sequencegroup.hpp>
#include <games/oblivion/rules/appearance.hpp>
#include <games/oblivion/rules/timedmagic.hpp>
#include <games/oblivion/rules/processcodes.hpp>
#include <components/esm4/furnituremarkers.hpp>
#include <games/oblivion/rules/inventorylimits.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <components/esm4/bounditemsource.hpp>
#include <games/oblivion/rules/magiccaster.hpp>
#include <games/oblivion/rules/potionattributes.hpp>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <tuple>
#include <utility>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <components/esm/defs.hpp>
#include <components/esm/formkey.hpp>
#include <components/esm/gameprofile.hpp>
#include <components/esm/position.hpp>

#include <games/oblivion/rules/aiphase.hpp>
#include <games/oblivion/rules/weaponpoison.hpp>
#include <games/oblivion/rules/charactergenstate.hpp>
#include <components/esm4/ability.hpp>
#include <components/esm4/actormovementstate.hpp>
#include <components/esm4/posesnapshot.hpp>
#include <games/oblivion/rules/actionledger.hpp>
#include <games/oblivion/rules/crimecontracts.hpp>
#include <games/oblivion/rules/actorvalues.hpp>
#include <games/oblivion/rules/physicalcombat.hpp>
#include <games/oblivion/rules/nativeclampsequence.hpp>
#include <games/oblivion/rules/nativeidlerequest.hpp>
#include <games/oblivion/rules/projectilerules.hpp>
#include <components/esm4/physicalblendsettings.hpp>
#include <components/esm4/droprelations.hpp>
#include <games/oblivion/rules/friendhit.hpp>
#include <games/oblivion/rules/combatcontroller.hpp>
#include <components/esm4/physicalvelocitycontroller.hpp>
#include <components/esm4/physicalsceneworld.hpp>

namespace ESM
{
    class ESMReader;
    class ESMWriter;
}

namespace ESM4
{
    // v45 retains v44's payload layout and requires owned shared bounty views
    // to agree at whole-save admission. Earlier v44 saves may have stale views.
    // v46 adds exact Player reference Fame/Infamy and optional accumulation.
    // v47 carries exact native dropped-item relation extras on references.
    // v49 carries the distinct three-stage power attack phase.
    // v50 retains explicit physical body/constraint World registrations.
    // v60 adds Counter strike tag7, three-stage phase and detached NI retirement.
    // v61 retains slot1 held-block cache history independently of contacts.
    // v62 retains backend living-actor movement across a fresh scene load.
    // v63 preserves the mechanics actor's initial position-adjustment flag.
    // v64 retains global INFO spoken history (native change flag 0x10000000).
    // v67 retains actor-owned ordered friend-hit lists, including allocated
    // empty owners, zero/wrapped counts and exact finite timer values.
    // v68 retains current base combat-controller presence and directed targets.
    // v70 retains melee-owned paralysis timers and once-only modifier lifecycle flags.
    // v71 retains selected GetUp IDLE resource ownership before sequence start.
    // v74 retains pending GetUp request sources and outstanding load ownership.
    // v76 retains the Use release required after Player equipment cancellation.
    // v77 retains blocking-dodge action ownership and both playback samples.
    // v78 distinguishes Disease1 temporary modifiers from Ability4 base writes.
    // v79 retains resolved leveled Creature contact spell sources, including none.
    // v83 retains bound item sources and owned displaced equipment.
    // v82 retains the process-owned alert flag independently of alarm/crime.
    // v81 retains directed faction reaction changes, including zero overrides.
    // v80 retains Player tutorial skill use, tracking and cached recommended CLAS.
    // v84 retains shared NPC/creature essential flag overrides.
    // v85 retains physical body graphs for animated placed references.
    // v87 retains pending native spells and once-only release ownership.
    // v93 retains Player scroll-owned CHML contributions and refreshed lifetimes.
    // v94 retains each consumed potion's resolved timed attribute contributions.
    // v95 retains Player greater-power daily-use history, without inventing
    // uses for older snapshots.
    // v115 records whether an arrow carried a charged bow enchantment at release.
    // v124 retains timed Fortify spell contributions and their remaining durations.
    // v125 retains the scripted poison carried by a released arrow.
    // v126 retains the remaining duration of running scripted self effects.
    // v127 retains scripted cell ownership changes.
    // v128 retains interior resets until the next cell load.
    // v136 distinguishes collection of a prior bounty from a new incident.
    // v137 persists scripted changes to an item's base gold value.
    inline constexpr std::uint32_t CurrentRuntimeStateVersion = 139;

    // v106: one Player-owned forward chair lifecycle. Clip clocks are independent
    // of actor locomotion; cold loading never replays entry or marker selection.
    struct RuntimePlayerFurniture
    {
        ESM::FormKey mReference, mBase, mCell;
        ESM::Position mPlacement{};
        float mScale = 1;
        std::uint8_t mMarker = 0, mPhase = ESM4::FurnitureMarker::Enter;
        float mElapsed = 0, mLookYaw = 0;
        std::string mActorModel, mModelHash;
        std::array<std::string, 3> mClipHashes; // enter, sit, exit
        friend bool operator==(const RuntimePlayerFurniture&, const RuntimePlayerFurniture&) = default;
    };

    struct RuntimeContentIdentity
    {
        std::string mPlugin;
        std::string mFingerprint;

        friend bool operator==(const RuntimeContentIdentity&, const RuntimeContentIdentity&) = default;
    };

    using RuntimeValue = std::variant<bool, std::int64_t, double, std::string>;

    struct RuntimeInventoryItem
    {
        ESM::FormKey mBase;
        std::int32_t mCount = 0;
        // -1 identifies an item category without condition/charge. A value of
        // zero is a valid broken or discharged item.
        double mCondition
            = Oblivion::NoItemCondition; // Envelope: legacy int32 exact; version24 stores native binary32.
        float mCharge = Oblivion::NoItemCharge;
        // TES4 biped bits occupy the low 16 bits. M13 reserves the next three
        // bits for the weapon, ammunition, and portable-light pseudo-slots.
        std::uint32_t mEquippedSlots = 0;
        // Oblivion exposes eight quick keys. -1 means that no key is bound.
        std::int8_t mHotkey = Oblivion::UnassignedHotkey;
        // A non-null owner survives theft/transfer until the item is sold to
        // a legitimate merchant. M15 consumes this identity for crime.
        ESM::FormKey mOwner;
        // Portable lights keep a fractional burn duration independently from
        // durability and enchantment charge. -1 selects the base duration.
        float mRemainingUsageTime = Oblivion::NoUsageTime;
        // v41: native ownership extras of this exact inventory instance.
        std::optional<std::int32_t> mOwnershipRank = std::nullopt;
        ESM::FormKey mOwnershipGlobal = {};

        // v48: inventory ExtraScale, distinct from world-reference mesh scale.
        std::optional<float> mExtraScale = std::nullopt;
        // v83: exact associated-item effect identity, separate from crime owner.
        std::optional<BoundItemSource> mBoundSource = std::nullopt;
        // v97: reference identity of this scripted inventory instance. It is
        // independent of the item base, crime owner and containing actor.
        ESM::FormKey mScriptOwner;
        // v104: single-use coating, separate from enchantment charge and crime owner.
        ESM::FormKey mWeaponPoison;

        // Signed stock uses the same positive physical quantity in menus and transfers.
        bool mNegativeCount = false;
        // Zero keeps the SLGM record's original soul. A captured soul belongs
        // to the individual stack and never changes the base item.
        std::uint8_t mSoulLevel = 0;

        friend bool operator==(const RuntimeInventoryItem&, const RuntimeInventoryItem&) = default;
    };

    // Logical equipment presentation, not native animation-group numbers.
    enum class ActorDrawState : std::uint8_t { Nothing, Weapon, Spell };

    struct RuntimeReferenceState
    {
        ESM::FormKey mKey;
        ESM::FormKey mBase;
        ESM::FormKey mCell;
        bool mEnabled = true;
        bool mDeleted = false;
        ESM::Position mPosition{};
        std::optional<ESM::FormKey> mOwner;
        std::int32_t mLockLevel = 0;
        std::vector<RuntimeInventoryItem> mInventory;
        std::map<std::string, RuntimeValue, std::less<>> mCustomState;
        // v29: absent in old saves, rather than inferred from combat or AI.
        // The native non-Player actor owns this view independently of input.
        std::optional<ActorDrawState> mActorDrawState = std::nullopt;
        // v40: exact extras of a loose native item instance. Absent extras
        // select the winning base defaults; zero remains broken/discharged.
        std::optional<float> mItemCondition;
        std::optional<float> mItemCharge;
        ESM::FormKey mWeaponPoison; // v104: loose weapon coating.
        // v41: absent rank is distinct from every signed explicit rank.
        std::optional<std::int32_t> mOwnershipRank = std::nullopt;
        ESM::FormKey mOwnershipGlobal = {};

        DropRelations mDropRelations; // v47; older saves do not replace live relation extras.
        std::uint8_t mSoulLevel = 0;

        friend bool operator==(const RuntimeReferenceState&, const RuntimeReferenceState&) = default;
    };

    struct RuntimeClockState
    {
        std::int32_t mYear = 1;
        std::int32_t mMonth = 0;
        std::int32_t mDay = 1;
        double mHour = 0;
        double mTimeScale = 30;

        friend bool operator==(const RuntimeClockState&, const RuntimeClockState&) = default;
    };

    struct RuntimePlayerState
    {
        ESM::FormKey mReference;
        ESM::FormKey mCell;
        ESM::Position mPosition{};
        std::map<std::string, double, std::less<>> mActorValues;
        std::vector<RuntimeInventoryItem> mInventory;
        std::string mName;
        ESM::FormKey mRace;
        ESM::FormKey mClass;
        ESM::FormKey mBirthSign;
        bool mFemale = false;
        std::uint8_t mCharacterGenerationFlags = 0;
        // v80: absent older saves begin tracking at adoption, without inferred history.
        std::optional<CharacterGenerationState> mCharacterGeneration;
        std::optional<PlayerAppearance> mAppearance;
        // v102: food Restore Endurance ingredient ownership.
        // v101: only awarded skill books are exhausted, globally by base form.
        // Reading at skill100 leaves the book eligible for a later award.
        std::set<ESM::FormKey> mAwardedSkillBooks;

        friend bool operator==(const RuntimePlayerState&, const RuntimePlayerState&) = default;
    };

    // Script locals use a distinct value type so reference variables remain
    // distinguishable from strings across a save/reload boundary.
    using RuntimeScriptValue = std::variant<std::monostate, std::int64_t, double, std::string, ESM::FormKey>;

    struct RuntimeTimedScriptEffect
    {
        ESM::FormKey mSource;
        double mRemainingSeconds = 0;
        ESM::FormKey mCaster{}; // Null denotes a self cast.

        friend bool operator==(const RuntimeTimedScriptEffect&, const RuntimeTimedScriptEffect&) = default;
    };

    struct RuntimeScriptInstance
    {
        std::string mUnit;
        ESM::FormKey mContext;
        std::vector<RuntimeScriptValue> mLocals;
        bool mOnLoadFired = false;
        std::optional<RuntimeTimedScriptEffect> mTimedEffect{};

        friend bool operator==(const RuntimeScriptInstance&, const RuntimeScriptInstance&) = default;
    };

    struct RuntimeQuestJournalStage
    {
        std::int32_t mStage = 0;
        // Indices within the authored stage, including entries without notes.
        std::vector<std::uint32_t> mEntries;
        bool mUnresolved = false;

        friend bool operator==(const RuntimeQuestJournalStage&, const RuntimeQuestJournalStage&) = default;
    };

    struct RuntimeQuestState
    {
        ESM::FormKey mQuest;
        std::int32_t mStage = 0;
        bool mRunning = false;
        std::vector<std::int32_t> mCompletedStages;
        std::vector<RuntimeQuestJournalStage> mJournal;
        bool mCompleted = false;

        friend bool operator==(const RuntimeQuestState&, const RuntimeQuestState&) = default;
    };

    struct RuntimeActorAiState
    {
        ESM::FormKey mActor;
        ESM::FormKey mBase;
        ESM::FormKey mPackage;
        // Persist the transient script-package slot independently from the
        // currently selected package.
        ESM::FormKey mScriptPackage;
        ESM::FormKey mTarget;
        ESM::FormKey mTargetBase;
        ESM::FormKey mCell;
        ESM::FormKey mPathgrid;
        ESM::FormKey mDoor;
        ESM::FormKey mDestinationCell;
        ESM::Position mDestinationPosition{};
        ESM::FormKey mLastValidCell;
        ESM::Position mLastValidPosition{};
        ESM::FormKey mActionItem;
        ESM::FormKey mLastTransitionDoor;
        ESM::FormKey mCompanionGroup;
        ESM::FormKey mCompanionSideWith;
        ESM::FormKey mMount;
        ESM::FormKey mRider;
        std::optional<ScheduleWindow> mScheduleWindow;
        ConditionResult mConditionResult = ConditionResult::False;
        PackageSource mSource = PackageSource::None;
        AIPackageType mPackageType = AIPackageType::Unknown;
        PackageProcedure mProcedure = PackageProcedure::None;
        PackagePhase mPhase = PackagePhase::Select;
        ProcessTier mTier = ProcessTier::High;
        PhaseBoundary mBoundary = PhaseBoundary::None;
        std::uint32_t mListIndex = 0;
        std::uint32_t mPathNode = 0;
        std::uint32_t mRepathAttempts = 0;
        std::int32_t mFormationIndex = -1;
        std::uint64_t mSelectionGeneration = 0;
        std::uint64_t mRouteGeneration = 0;
        std::uint64_t mTransitionGeneration = 0;
        float mActionTimer = 0.0f;
        float mDurationRemaining = 0.0f;
        float mNoProgressSeconds = 0.0f;
        float mDoorCooldown = 0.0f;
        float mLowProcessTimer = 0.0f;
        // Countdown to the next abstract low-process update.  The route
        // progress timer above and this cadence timer are intentionally
        // separate: one measures simulated travel, the other prevents a
        // loaded actor from being processed once per render frame.
        float mNextLowProcessTick = 0.0f;
        bool mRestrained = false;
        bool mActionReserved = false;
        bool mHasDestination = false;
        bool mDoorAnimationStarted = false;
        std::string mInterruptionReason;

        friend bool operator==(const RuntimeActorAiState&, const RuntimeActorAiState&) = default;
    };

    struct RuntimePathPointState
    {
        ESM::FormKey mPathgrid;
        std::uint32_t mNode = 0;
        bool mEnabled = true;

        friend bool operator==(const RuntimePathPointState&, const RuntimePathPointState&) = default;
    };

    struct RuntimeCompanionRelation
    {
        ESM::FormKey mLeader;
        ESM::FormKey mMember;
        ESM::FormKey mGroup;
        ESM::FormKey mSideWith;
        std::int32_t mFormationIndex = -1;

        friend bool operator==(const RuntimeCompanionRelation&, const RuntimeCompanionRelation&) = default;
    };

    struct RuntimeMountRelation
    {
        ESM::FormKey mHorse;
        ESM::FormKey mRider;
        ESM::FormKey mOwner;
        ESM::FormKey mLastRidden;
        bool mMounted = false;

        friend bool operator==(const RuntimeMountRelation&, const RuntimeMountRelation&) = default;
    };

    struct RuntimeDetectionVector
    {
        ESM::FormKey mObserver;
        ESM::FormKey mTarget;
        double mScore = 0.0;
        bool mDetected = false;
        bool mLineOfSight = false;

        friend bool operator==(const RuntimeDetectionVector&, const RuntimeDetectionVector&) = default;
    };

    // v112 records the callback kind alongside its actor and package. Earlier saves held only completions.
    enum class PackageEventKind : std::uint8_t { Done, Change, Start };

    struct RuntimePackageDoneEvent
    {
        ESM::FormKey mActor;
        ESM::FormKey mPackage;
        PackageEventKind mKind = PackageEventKind::Done;

        friend bool operator==(const RuntimePackageDoneEvent&, const RuntimePackageDoneEvent&) = default;
    };

    struct RuntimeBoundAbility
    {
        ESM::FormKey mSpell;
        // Equipment displaced on application; restore existing instances,
        // never generate these ordinary items again during removal/reload.
        std::vector<RuntimeInventoryItem> mDisplacedEquipment;
        // v111: remaining lifetime of a scripted bound spell on the player.
        double mRemainingSeconds = 0;
        friend bool operator==(const RuntimeBoundAbility&, const RuntimeBoundAbility&) = default;
    };

    struct RuntimePassiveValueModifier
    {
        std::uint32_t mEffectIndex = 0;
        std::uint32_t mCode = 0;
        std::uint32_t mActorValue = 0;
        // Post-sign/clamp magnitude actually dispatched during application.
        // Removal uses this saved value, never a re-resolved winning EFIT.
        float mStoredMagnitude = 0;
        // v19: quantity before detrimental sign/clamp and base application.
        // Native list insertion compares this to older applied quantities.
        // Absence on older snapshots is unknown, never an inferred magnitude.
        std::optional<float> mInitialMagnitude = std::nullopt;
        friend bool operator==(const RuntimePassiveValueModifier&, const RuntimePassiveValueModifier&) = default;
    };

    struct RuntimePassiveAbility
    {
        ESM::FormKey mSpell;
        // Preserve application order; do not sort effects for serialization.
        std::vector<RuntimePassiveValueModifier> mEffects;
        // Older owners were exclusively Ability4. Never infer this from an
        // effect code or changed content when restoring an applied effect.
        std::uint32_t mSpellType = ESM4::SpellData::Ability;
        void validate() const;
        friend bool operator==(const RuntimePassiveAbility&, const RuntimePassiveAbility&) = default;
    };

    struct RuntimeMeleeParalysis
    {
        // Committed melee contact which admitted the default self-cast PARA.
        // Caster is the receiving actor, magnitude is one and AV is48. These
        // are resolved owned effects, not a general spell or effect format.
        std::uint64_t mCauseAction = 0;
        CombatParalysisState mState;
        friend bool operator==(const RuntimeMeleeParalysis&, const RuntimeMeleeParalysis&) = default;
    };

    struct RuntimeIngredientRestoration
    {
        // Historical collection name; schema98 also owns bounded DGFA.
        // Resolved potency belongs to this use, independently of later skills.
        ESM::FormKey mIngredient;
        float mElapsed = 0;
        float mMagnitude = 5.f;
        float mDuration = 1.f;
        // v100: Health is a recoverable drain; Fatigue keeps its timed damage/restoration.
        std::uint8_t mActorValue = ESM4::AV::Fatigue;
        friend bool operator==(const RuntimeIngredientRestoration&, const RuntimeIngredientRestoration&) = default;
    };

    struct RuntimeTimedSpellMagnitude
    {
        ESM::FormKey mSpell;
        float mMagnitude = 0;
        float mRemaining = 0;

        friend bool operator==(const RuntimeTimedSpellMagnitude&, const RuntimeTimedSpellMagnitude&) = default;
    };

    struct RuntimeFortifyEffect
    {
        ESM::FormKey mSpell;
        std::uint8_t mActorValue = 0;
        float mMagnitude = 0;
        float mRemaining = 0;

        friend bool operator==(const RuntimeFortifyEffect&, const RuntimeFortifyEffect&) = default;
    };

    struct RuntimePotionLight
    {
        ESM::FormKey mPotion;
        ESM::FormKey mLight;
        float mMagnitude = 0;
        float mDuration = 0;
        float mElapsed = 0;
        friend bool operator==(const RuntimePotionLight&, const RuntimePotionLight&) = default;
    };

    struct RuntimeMeleeEnchantmentModifier
    {
        // Entry without an actor-value modifier. It carries the caster and
        // remaining time for a turned undead actor.
        static constexpr std::uint8_t TurnUndead = 255;

        ESM::FormKey mEnchantment;
        ESM::FormKey mOtherActor;
        std::uint8_t mActorValue = 0;
        float mDelta = 0;
        float mRemaining = 0;

        bool isDamageOverTime() const { return mActorValue == ESM4::AV::Health; }
        void validate() const;
        friend bool operator==(const RuntimeMeleeEnchantmentModifier&, const RuntimeMeleeEnchantmentModifier&) = default;
    };

    struct RuntimeActorValues
    {
        ESM::FormKey mActor;
        ESM::FormKey mBase;
        ActorValueOwner mOwner = ActorValueOwner::NonPlayer;
        ActorValueProcess mProcess = ActorValueProcess::Active;
        // TES4 AV0..71. Preserve each modifier's presence independently from
        // its value. Bases are resolved native values, never shared UI views.
        std::array<ActorValueState, ESM4::AV::Count> mValues{};
        // v44: reference-owned crime gold; AV37 has no base-form field.
        // Absence preserves legacy scalar storage; readers never infer a realm.
        std::optional<CrimeBountyState> mBounty;
        bool mPlayerInShiveringIsles = false;
        // v46: raw Player reference counters, separate from AV38/39 modifiers.
        std::optional<PlayerReputationState> mReputation;
        // v10: raw integer base-form contributions for player AV8..11.
        // Never infer these from the resolved dynamic bases above. Absence
        // denotes legacy/uninitialized player authority, not four zeroes.
        std::optional<std::array<std::int32_t, 4>> mPlayerFormValues;
        // v17: resolved signed Health form input before the first float store.
        // Older snapshots retain their float-only interpretation; do not infer
        // a lost integer from a rounded legacy base or current shared record.
        std::optional<std::int32_t> mNonPlayerFormHealth;
        // v18: narrow self ability ownership, including applied magnitudes.
        // Null means unknown legacy ownership. An empty vector means known
        // no applied abilities; neither state permits guessing from AV bases.
        std::optional<std::vector<RuntimePassiveAbility>> mPassiveAbilities;

        // v79: selected leveled contact sources. Absence means unconstructed or
        // unknown legacy history; an empty vector is an owned chance-none result.
        // These are carrier inputs, not effects applied to this Creature.
        std::optional<std::vector<ESM::FormKey>> mLeveledContactSpells;

        // v70: application order and lifecycle of owned melee paralysis.
        // Earlier fork schemas never produced these effects: empty ownership
        // does not reinterpret an existing Script/Temporary AV48 modifier.
        std::vector<RuntimeMeleeParalysis> mMeleeParalysis;

        // v92: Player-owned first-effect REFA from a consumed ingredient.
        // Older saves have no pending food, never inferred from carried stock.
        std::vector<RuntimeIngredientRestoration> mIngredientRestoration;

        // v93: explicit recoverable Maximum AV46 contributions. Legacy values
        // never imply a scroll source or a remaining duration.
        std::vector<ScrollChameleonState> mScrollChameleon;
        std::vector<RuntimeTimedSpellMagnitude> mFireWeakness;
        std::vector<RuntimeTimedSpellMagnitude> mSpellChameleon;
        // Buoyancy owns one Water Breathing point and the applied Feather magnitude.
        std::optional<RuntimeTimedSpellMagnitude> mBuoyancy;
        // Frost Shell owns equal recoverable Defense and Resist Frost bonuses.
        std::optional<RuntimeTimedSpellMagnitude> mFrostShell;
        std::vector<RuntimeFortifyEffect> mFortifyEffects;

        // v94: applications own their contributions independently of inventory.
        // A legacy attribute modifier never implies a potion or an expiry time.
        std::vector<PotionAttributeState> mPotionAttributeEffects;
        // v105: recipient-owned landed crafted poison, independent of inventory.
        std::vector<WeaponPoisonState> mWeaponPoisonEffects;
        std::vector<TimedMagic> mTimedMagic;
        std::vector<PowerUseState> mUsedPowers;
        std::vector<RuntimeMeleeEnchantmentModifier> mMeleeEnchantmentModifiers;

        // v99: the consumed potion owns the light until its simulation lifetime ends.
        std::vector<RuntimePotionLight> mPotionLightEffects;

        // v25: signed native High/MiddleHigh process knocked byte. Absence
        // retains unknown legacy Active-process state; Low queries return zero.
        std::optional<std::int8_t> mProcessKnockedState;
        // v26: signed High-process action code. Unknown legacy state remains
        // absent. Low queries return -1; action6 is the native blocking posture.
        std::optional<std::int16_t> mProcessAction;
        // v82: explicit BaseProcess alert state; Low and Active both own it.
        // Absence uses the native zero default, never the TES3 alarm flag.
        std::optional<bool> mProcessAlerted;

        void validate() const;
        friend bool operator==(const RuntimeActorValues&, const RuntimeActorValues&) = default;
    };

    struct RuntimeActorFaction
    {
        ESM::FormKey mFaction;
        std::int8_t mRank = -1;
        friend bool operator==(const RuntimeActorFaction&, const RuntimeActorFaction&) = default;
    };

    struct RuntimeActorLevel
    {
        std::int16_t mLevelOrOffset = 1;
        bool mScaled = false;
        std::uint16_t mMinimum = 0;
        std::uint16_t mMaximum = 0;
        friend bool operator==(const RuntimeActorLevel&, const RuntimeActorLevel&) = default;
    };

    struct RuntimeActorBaseOverride
    {
        ESM::FormKey mBase;
        ActorBaseKind mKind = ActorBaseKind::Npc;
        std::vector<ActorBaseValueSet> mValues;
        // v84: shared base flag, independent of cached reference statistics.
        std::optional<bool> mEssential;
        // v90: ordered shared-base membership replacement. Empty differs from
        // absent (use authored content). Stable identities survive load order.
        std::optional<std::vector<RuntimeActorFaction>> mFactions = std::nullopt;
        std::optional<std::string> mFullName;
        std::optional<RuntimeActorLevel> mLevel;
        // An explicit null style selects the default combat policy.
        std::optional<ESM::FormKey> mCombatStyle;
        std::optional<ESM::FormKey> mClass = std::nullopt;

        void validate() const;
        friend bool operator==(const RuntimeActorBaseOverride&, const RuntimeActorBaseOverride&) = default;
    };

    // Versioned, load-order-independent state owned by the Oblivion profile.
    // Logical lifecycle phases, not the original executable's animation-state
    // numbers. A terminal actor is dead while its death animation may continue.
    enum class ActorLifePhase : std::uint8_t { Alive, Dead, EssentialUnconscious };

    // Shape-world transforms and velocities in game world units. Record IDs
    // belong to the identified NIF asset, not the content load order.
    // Logical owned-body mode, not a raw Havok motion class/getter type.
    enum class RuntimeRagdollMotion : std::uint8_t { Dynamic = 1, Keyframed = 6, Fixed = 7 };

    struct RuntimeRagdollBody
    {
        std::uint32_t mRecord = 0;
        std::uint32_t mNodeRecord = 0;
        std::array<float, 9> mRotation{1, 0, 0, 0, 1, 0, 0, 0, 1};
        std::array<float, 3> mPosition{};
        std::array<float, 3> mLinearVelocity{};
        std::array<float, 3> mAngularVelocity{};
        // v32: exact native binary32 velocity lanes, separate from the world
        // spatial projection. Legacy snapshots leave this absent.
        std::optional<PhysicalWorldSceneVelocities> mNativePackedVelocity;
        // v33: legacy snapshots do not invent an original motion mode.
        std::optional<RuntimeRagdollMotion> mNativeMotion = std::nullopt;
        friend bool operator==(const RuntimeRagdollBody&, const RuntimeRagdollBody&) = default;
    };

    // v51: owned state of the mapped blend collision object. A missing
    // value is legacy data, not an inferred continuation counter.
    struct RuntimeRagdollBlendRegistration
    {
        std::int32_t mCounter = 0;
        bool mHasRememberedWorldOwner = false;
        friend bool operator==(const RuntimeRagdollBlendRegistration&, const RuntimeRagdollBlendRegistration&) = default;
    };

    // v34: stored requests are independent of the current logical body mode.
    struct RuntimeRagdollBlendState
    {
        std::uint32_t mBodyRecord = 0;
        std::uint16_t mCollisionFlags = 0;
        std::uint32_t mRequestedMotion = 0;
        float mHierarchyGain = 0;
        float mVelocityGain = 0;
        std::optional<RuntimeRagdollBlendRegistration> mRegistration = std::nullopt;
        friend bool operator==(const RuntimeRagdollBlendState&, const RuntimeRagdollBlendState&) = default;
    };

    struct RuntimeRagdollBlendController
    {
        std::uint32_t mRecord = 0;
        std::uint32_t mAttachedNode = 0;
        std::optional<std::uint32_t> mTargetNode;
        PhysicalBlendControllerState mState;
        friend bool operator==(const RuntimeRagdollBlendController&, const RuntimeRagdollBlendController&) = default;
    };

    struct RuntimeRagdollVelocityController
    {
        std::uint32_t mAttachedNode = 0;
        std::optional<std::uint32_t> mTargetNode;
        bool mPrecedesBlend = true;
        PhysicalVelocityControllerState mState;
        friend bool operator==(const RuntimeRagdollVelocityController&, const RuntimeRagdollVelocityController&) = default;
    };

    struct RuntimeRagdollControllers
    {
        // Canonical increasing authored-record and generated-attachment order.
        std::vector<RuntimeRagdollBlendController> mBlends;
        std::vector<RuntimeRagdollVelocityController> mVelocities;
        friend bool operator==(const RuntimeRagdollControllers&, const RuntimeRagdollControllers&) = default;
    };

    struct RuntimeRagdollWorldRegistration
    {
        std::vector<std::uint32_t> mBodies;
        std::vector<std::uint32_t> mConstraints;
        friend bool operator==(const RuntimeRagdollWorldRegistration&, const RuntimeRagdollWorldRegistration&) = default;
    };

    struct RuntimeRagdollInternalFilter
    {
        std::uint32_t mBodyRecord = 0, mPackedFilter = 0;
        friend bool operator==(const RuntimeRagdollInternalFilter&, const RuntimeRagdollInternalFilter&) = default;
    };

    struct RuntimeActorRagdoll
    {
        ESM::FormKey mBase;
        std::string mModel;
        // Lowercase hexadecimal encoding of Nif::FileView's 16 opaque hash
        // bytes. This is the renderer's asset identity, not a SHA-256 digest.
        std::string mAssetHash;
        // Canonical increasing body-record order, independent of hierarchy.
        std::vector<RuntimeRagdollBody> mBodies;
        // Absent means a legacy snapshot; present empty means no blend targets.
        // Present entries are the complete target set in increasing body order.
        std::optional<std::vector<RuntimeRagdollBlendState>> mNativeBlends = std::nullopt;
        // v35: absent legacy data differs from current complete empty lists.
        // Shared clocks are runtime-authority state, not per-actor fields.
        std::optional<RuntimeRagdollControllers> mNativeControllers = std::nullopt;
        // Absent legacy state preserves the live selection. Present empty
        // retains the graph with no World bodies or constraints. IDs increase
        // canonically; the bound asset validates constraint endpoints.
        std::optional<RuntimeRagdollWorldRegistration> mWorldRegistration = std::nullopt;
        // v52: complete body-record-ordered internal packed words, including
        // absent World bodies. Missing data preserves the configured policy.
        // This does not snapshot external World routing or allocate groups.
        std::optional<std::vector<RuntimeRagdollInternalFilter>> mInternalFilters = std::nullopt;
        void validate() const;
        friend bool operator==(const RuntimeActorRagdoll&, const RuntimeActorRagdoll&) = default;
    };
    // v53: one native loose WEAP body, independent of actor life/AV authority.
    // Model/hash/record identity is checked against the winning asset on admission.
    struct RuntimeLooseWeaponRoot
    {
        std::array<float, 9> mRotation{1, 0, 0, 0, 1, 0, 0, 0, 1};
        std::array<float, 3> mPosition{};
        float mScale = 1;
        friend bool operator==(const RuntimeLooseWeaponRoot&, const RuntimeLooseWeaponRoot&) = default;
    };

    struct RuntimeLooseWeapon
    {
        ESM::FormKey mBase;
        std::string mModel;
        std::string mAssetHash; // Same opaque NIF hash encoding as RuntimeActorRagdoll.
        RuntimeRagdollBody mBody;
        // v103: additional authored loose-item bodies; constraints reload from the identified asset.
        std::vector<RuntimeRagdollBody> mAdditionalBodies;
        // Shape/mass admission scale can differ from the current visible scale.
        float mPhysicalScale = 1;
        std::uint16_t mSceneCollisionFlags = 0;
        // Absent until the first scene root publication; preserve that distinction.
        std::optional<RuntimeLooseWeaponRoot> mRootLocal;
        void validate() const;
        friend bool operator==(const RuntimeLooseWeapon&, const RuntimeLooseWeapon&) = default;
    };
    struct RuntimeActorLife
    {
        ESM::FormKey mActor;
        ESM::FormKey mBase;
        ActorLifePhase mPhase = ActorLifePhase::Alive;
        float mRecoveryRemaining = 0;
        ESM::FormKey mKiller;

        void validate() const;
        friend bool operator==(const RuntimeActorLife&, const RuntimeActorLife&) = default;
    };

    // Selected logical-slot5/policy1 resource, before sequence attachment.
    // This is resource ownership, not a sequence clock or a knocked-state enum.
    // Raw authored C-string prefixes preserve case and separators; the hash is
    // the loaded KF's opaque16 bytes encoded as lowercase hexadecimal.
    struct RuntimeGetUpIdle
    {
        ESM::FormKey mBase;
        ESM::FormKey mIdle;
        std::string mActorModel;
        std::string mModel;
        std::string mAssetHash;
        void validate() const;
        friend bool operator==(const RuntimeGetUpIdle&, const RuntimeGetUpIdle&) = default;
    };

    // No loaded resource/fingerprint exists yet. A native status0 request may
    // also survive a loader completion without info; that is not a queued job
    // and must not acquire an invented retry on restore.
    struct RuntimeGetUpPendingRequest
    {
        ESM::FormKey mBase;
        ESM::FormKey mIdle;
        std::string mActorModel;
        std::string mModel;
        bool mLoadPending = true;
        void validate() const;
        friend bool operator==(const RuntimeGetUpPendingRequest&, const RuntimeGetUpPendingRequest&) = default;
    };

    // Logical strike kinds, with stock native group selection owned by the
    // controller adapter. These values are save enums, not raw TES4 group IDs.
    enum class MeleeStrikeKind : std::uint8_t
    { Left, Right, StandingPower, ForwardPower, BackwardPower, LeftPower, RightPower, Counter };
    enum class MeleeQueuedStrike : std::uint8_t { None, Ordinary, Power };
    // Owned draw/attachment/release protocol. No renderer handles or projectile
    // pointers are serialized; release acknowledgment is distinct from spawning.
    struct RuntimeBowState
    {
        std::uint64_t mActionId = 0;
        ESM::FormKey mBowBase, mAmmoBase;
        std::string mAnimationGroup;
        float mPlaybackRate = 1;
        BowAnimationProgress mProgress;
        std::array<float, 5> mKeyTimes{};
        std::int16_t mAction = ESM4::ProcessAction::DrawBow;
        bool mReleaseCommitted = false;
        // v39: accepted Player input latch, retained through held playback.
        bool mPlayerHoldLatched = false;
        void validate() const;
        friend bool operator==(const RuntimeBowState&, const RuntimeBowState&) = default;
    };

    struct RuntimeMeleeInput
    {
        float mHeldSeconds = 0;
        bool mInputHeld = false;
        bool mPreferLeft = true;
        MeleeQueuedStrike mQueued = MeleeQueuedStrike::None;
        bool mRequireRelease = false;
        void validate() const;
        friend bool operator==(const RuntimeMeleeInput&, const RuntimeMeleeInput&) = default;
    };
    // v72: shared, actor-local noncontact ownership. IDs are portable references,
    // independent of the combat contact ledger. The allocation frontier survives
    // removal so a later request cannot reuse an old identity after restore.
    struct RuntimeGetUpSequence
    {
        std::uint64_t mResource = 0;
        NativeClampSequenceState mState;
        std::optional<float> mTransitionFrame;
        std::optional<RuntimeMeleePoseSnapshot> mPoseSnapshot;
        bool mManaged = true;
        friend bool operator==(const RuntimeGetUpSequence&, const RuntimeGetUpSequence&) = default;
    };
    struct RuntimePhysicalHit
    {
        std::uint64_t mCauseAction = 0;
        std::array<float, 3> mSourcePosition{}; // Native reference/world units.
        float mForce = 0;
        float mStartedHour = 0; // Keep the start time across reloads.
        bool mApplied = false; // Body force has published; never replay on load.
        void validate() const;
        friend bool operator==(const RuntimePhysicalHit&, const RuntimePhysicalHit&) = default;
    };

    struct RuntimeGetUpPlayback
    {
#ifdef _MSC_VER
        friend void swap(RuntimeGetUpPlayback& left, RuntimeGetUpPlayback& right) noexcept
        {
            using std::swap;
            swap(left.mNextIdentity, right.mNextIdentity);
            swap(left.mRequests, right.mRequests);
            left.mResources.swap(right.mResources);
            left.mSequences.swap(right.mSequences);
            swap(left.mCachedSequence, right.mCachedSequence);
            swap(left.mResidentSequence, right.mResidentSequence);
            swap(left.mActionSequence, right.mActionSequence);
            left.mRequestSelections.swap(right.mRequestSelections);
            left.mPendingRequests.swap(right.mPendingRequests);
            left.mPhysicalHit.swap(right.mPhysicalHit);
        }
#endif
        std::uint64_t mNextIdentity = 1;
        NativeIdleRequestSlots mRequests;
        std::map<std::uint64_t, RuntimeGetUpIdle> mResources;
        std::map<std::uint64_t, RuntimeGetUpSequence> mSequences;
        std::uint64_t mCachedSequence = 0; // verified SpecialIdle group2 only
        std::uint64_t mResidentSequence = 0; // resident physical slot0
        std::uint64_t mActionSequence = 0; // process reference owned by this graph
        // v73: selected IDLE bindings that differ from loaded-resource
        // provenance. Absence retains the v72 resource DTO interpretation.
        // Different requests can select different records yet share one info/NI.
        std::map<std::uint64_t, RuntimeGetUpIdle> mRequestSelections;
        // v74: exactly the source/loader ownership of status0 requests.
        std::map<std::uint64_t, RuntimeGetUpPendingRequest> mPendingRequests;
        // v75: contact may precede physical admission by a frame. Keep the
        // force request and recovery timestamp under the same saved owner.
        std::optional<RuntimePhysicalHit> mPhysicalHit;
        const RuntimeGetUpIdle& requestSelection(std::uint64_t request) const;
        void validate(std::optional<float> clock) const;
        friend bool operator==(const RuntimeGetUpPlayback&, const RuntimeGetUpPlayback&) = default;
    };

    using RuntimeReactionRetirement = MeleeSequenceRetirement;
    struct RuntimeMeleeStrike
    {
        std::uint64_t mActionId = 0;
        MeleeStrikeKind mKind = MeleeStrikeKind::Left;
        ESM::FormKey mWeaponBase; // Null for hand-to-hand or a natural attack.
        std::string mAnimationGroup; // The selected variant, not just its strike kind.
        float mPlaybackSpeed = 1;
        float mAnimationTime = 0;
        bool mContactCommitted = false;
        // v22: authoritative ordinary phase; v21 migrates to Start without
        // inferring it from a renderer time or changing contact consumption.
        OrdinaryMeleePhase mOrdinaryPhase = OrdinaryMeleePhase::Start;
        std::optional<MeleeSequenceTiming> mSequenceTiming = std::nullopt;
        // Three-key protocol: powers (subtype5) and Counter (subtype6).
        // Absent on old saves until power playback adopts native timing.
        std::optional<PowerMeleePhase> mPowerPhase = std::nullopt;
        // v58: owned Player activation can capture a pose in either view.
        std::optional<RuntimeMeleePoseSnapshot> mPoseSnapshot = std::nullopt;
        // v60 Counter: detached state3 keeps native action2/6 until state0.
        std::optional<RuntimeReactionRetirement> mRetirement = std::nullopt;
        bool mInactive = false;
        std::int16_t processAction() const;
        void validate() const;
        friend bool operator==(const RuntimeMeleeStrike&, const RuntimeMeleeStrike&) = default;
    };
    struct RuntimeMeleeAiIntent
    {
        ESM::FormKey mTarget;
        ESM::FormKey mStyle; // Null selects the native default CSTY policy.
        void validate() const;
        friend bool operator==(const RuntimeMeleeAiIntent&, const RuntimeMeleeAiIntent&) = default;
    };
    // Clamp subtype0/1 reactions. BlockAttack is an attack protocol, not one
    // of these non-damaging sequences. Enum values are private save tags.
    enum class MeleeReactionKind : std::uint8_t { BlockHit, Recoil, Stagger };
    struct RuntimeMeleeReaction
    {
        // The already consumed contact, shared by both participants if needed.
        // Starting a reaction does not allocate a new damage/strike action.
        std::uint64_t mContactId = 0;
        MeleeReactionKind mKind = MeleeReactionKind::BlockHit;
        std::string mAnimationGroup;
        float mAnimationTime = 0;
        bool mStarted = false;
        MeleeSequenceTiming mSequenceTiming{};
        std::optional<RuntimeReactionRetirement> mRetirement = std::nullopt;
        // v55: manager deactivation precedes the following actor-prefix
        // action recovery. Preserve that interval across a save.
        bool mInactive = false;
        // v56: state4 source pose paired with this state5 destination. The
        // destination holds its requested sample until the transition ends.
        std::optional<RuntimeMeleePoseSnapshot> mPoseSnapshot = std::nullopt;
        std::int16_t processAction() const;
        void validate() const;
        friend bool operator==(const RuntimeMeleeReaction&, const RuntimeMeleeReaction&) = default;
    };
    struct RuntimeRetiringMeleeSequence
    {
        // Already consumed causal action. A strike and its resulting reaction
        // can share a cause while remaining separate ordered sequence layers.
        std::uint64_t mContactId = 0;
        std::string mAnimationGroup;
        float mAnimationTime = 0;
        MeleeSequenceTiming mSequenceTiming{};
        RuntimeReactionRetirement mRetirement{};
        void validate() const;
        friend bool operator==(const RuntimeRetiringMeleeSequence&, const RuntimeRetiringMeleeSequence&) = default;
    };
    // A resident native slot3 can outlive its process/contact ownership when
    // Stagger takes slot0. Retain its protocol, not an invented ease-out.
    struct RuntimePassiveMeleeSequence
    {
        std::variant<RuntimeMeleeStrike, RuntimeMeleeReaction> mSequence;
        std::uint64_t cause() const;
        std::string_view group() const;
        void validate() const;
        friend bool operator==(const RuntimePassiveMeleeSequence&, const RuntimePassiveMeleeSequence&) = default;
    };
    struct RuntimeHeldBlockSequence
    {
        // No causal contact: slot1 can be active before any strike exists.
        // Resident NI1/5, detached NI3 and cached NI0 share one resource entry.
        std::string mAnimationGroup;
        float mAnimationTime = 0;
        MeleeSequenceTiming mSequenceTiming{};
        std::optional<RuntimeReactionRetirement> mRetirement = std::nullopt;
        bool mInactive = false;
        std::optional<RuntimeMeleePoseSnapshot> mPoseSnapshot = std::nullopt;
        bool resident() const { return !mInactive && !mRetirement; }
        void validate() const;
        friend bool operator==(const RuntimeHeldBlockSequence&, const RuntimeHeldBlockSequence&) = default;
    };
    struct RuntimeFirstPersonMeleeState
    {
        // The Player mirror owns its clock even between reactions. Its direct
        // activation need not share the body's fade or sequence timing.
        float mClock = 0;
        std::optional<RuntimeMeleeReaction> mReaction = std::nullopt;
        // v58: independent animation history for the same logical Player
        // strike. Contact authority and process action remain on the body.
        std::optional<RuntimeMeleeStrike> mStrike = std::nullopt;
        std::vector<RuntimeRetiringMeleeSequence> mRetiringSequences = {};
        std::optional<RuntimePassiveMeleeSequence> mPassiveSequence = std::nullopt;
        std::vector<RuntimeHeldBlockSequence> mHeldBlocks = {};
        void validate() const;
        friend bool operator==(const RuntimeFirstPersonMeleeState&, const RuntimeFirstPersonMeleeState&) = default;
    };
    // Native action9 owns locomotion without a damage/contact window. Times
    // are renderer-track seconds; both views resume from their saved sample.
    struct RuntimeDodgeView
    {
        std::string mGroup;
        float mTime = 0, mBegin = 0, mEnd = 0, mRate = 1;
        void validate(std::uint16_t group) const;
        friend bool operator==(const RuntimeDodgeView&, const RuntimeDodgeView&) = default;
    };

    struct RuntimeBlockingDodge
    {
        std::uint64_t mActionId = 0;
        std::uint16_t mNativeGroup = SequenceGroup::DodgeForward;
        RuntimeDodgeView mBody;
        std::optional<RuntimeDodgeView> mFirstPerson;
        void validate() const;
        friend bool operator==(const RuntimeBlockingDodge&, const RuntimeBlockingDodge&) = default;
    };

    struct RuntimeMeleeState
    {
        RuntimeMeleeInput mInput;
        std::optional<RuntimeMeleeStrike> mStrike;
        // v28: combat service owns the NPC input and its selected target.
        std::optional<RuntimeMeleeAiIntent> mAiIntent = std::nullopt;
        // v54: owns the selected sequence and its clock through blend retirement.
        std::optional<RuntimeMeleeReaction> mReaction = std::nullopt;
        // v55: detached slots still contribute poses through manager retirement.
        std::vector<RuntimeRetiringMeleeSequence> mRetiringSequences = {};
        // v57: separate Player first-person ownership; legacy saves have no
        // invented mirror or clock. The body alone owns the process action.
        std::optional<RuntimeFirstPersonMeleeState> mFirstPerson = std::nullopt;
        std::optional<RuntimePassiveMeleeSequence> mPassiveSequence = std::nullopt;
        std::vector<RuntimeHeldBlockSequence> mHeldBlocks = {};
        // v77: input-selected blocking dodge, separate from a damage strike.
        std::optional<RuntimeBlockingDodge> mDodge;
        void validate() const;
        friend bool operator==(const RuntimeMeleeState&, const RuntimeMeleeState&) = default;
    };

    struct RuntimeActorDeathEvent
    {
        std::uint64_t mId = 0;
        ESM::FormKey mActor;
        ESM::FormKey mKiller;
        // The effect can expire before the script phase consumes this death.
        bool mSoulTrapped = false;

        friend bool operator==(const RuntimeActorDeathEvent&, const RuntimeActorDeathEvent&) = default;
    };

    // The binary representation is private to OpenMW saves and deliberately
    // does not reuse raw load-order indices from Bethesda plugins.
    struct RuntimeTrapContact
    {
        ESM::FormKey mReference;
        std::uint32_t mBodyRecord = 0;
        ESM::FormKey mActor;
        friend bool operator==(const RuntimeTrapContact&, const RuntimeTrapContact&) = default;
        friend bool operator<(const RuntimeTrapContact& a, const RuntimeTrapContact& b)
        {
            return std::tie(a.mReference, a.mBodyRecord, a.mActor)
                < std::tie(b.mReference, b.mBodyRecord, b.mActor);
        }
    };

    struct RuntimeState
    {
        static constexpr ESM::RecNameInts sRecordId = ESM::REC_T4ST;

        std::uint32_t mVersion = CurrentRuntimeStateVersion;
        ESM::GameProfile mProfile = ESM::GameProfile::Oblivion;
        std::uint64_t mNextDynamicSerial = 1;
        std::vector<RuntimeContentIdentity> mContent;
        RuntimeClockState mClock;
        RuntimePlayerState mPlayer;
        std::map<ESM::FormKey, RuntimeValue> mGlobals;
        std::vector<RuntimeReferenceState> mReferences;
        std::uint64_t mScriptEventSequence = 0;
        std::vector<RuntimeScriptInstance> mScriptInstances;
        std::vector<RuntimeQuestState> mQuests;
        std::set<ESM::FormKey> mSpokenDialogueInfos;
        // v110: SetQuestObject applies to every copy of a book, including unloaded inventories.
        std::map<ESM::FormKey, bool> mQuestBookFlags;
        // SetItemValue changes the base form, including copies in unloaded inventories.
        std::map<ESM::FormKey, std::int32_t> mItemValues;
        bool mHidePlayerQuestItems = false;
        // Explicit changes to the public bit of a winning CELL record.
        std::map<ESM::FormKey, bool> mCellPublicFlags;
        std::map<ESM::FormKey, ESM::FormKey> mCellOwners;
        std::map<ESM::FormKey, std::string> mCellDisplayNames;
        std::set<ESM::FormKey> mPendingInteriorResets;
        // Player abilities whose self-targeted script effects have no executable blocks.
        std::set<ESM::FormKey> mPlayerScriptedAbilities;
        // Explicit spellbook changes, including removal of an authored spell.
        std::map<ESM::FormKey, bool> mPlayerSpellOverrides;
        // v65: explicit per-reference flag overrides, including false. Absence
        // uses the authored flag; legacy script-manager globals are not state.
        std::map<ESM::FormKey, bool> mIgnoreFriendlyHits;
        // v66: reference-owned signed per-target disposition modifiers. Zero
        // entries survive; absence is an absent native list entry. Older fork
        // schemas never implemented ModDisposition and have no stored history.
        std::map<std::pair<ESM::FormKey, ESM::FormKey>, std::int32_t> mDispositionModifiers;
        // v81: changes to winning FACT relationships. An explicit zero shadows
        // an authored entry removed by SetFactionReaction; absence uses content.
        std::map<std::pair<ESM::FormKey, ESM::FormKey>, std::int32_t> mFactionReactions;
        // v123: explicit Player offense and expulsion bits on winning FACT records.
        std::map<ESM::FormKey, std::uint8_t> mPlayerFactionFlags;
        // Presence is the allocated native extra0x4E; an empty vector is not
        // equivalent to an absent owner. Entry order and duplicates survive.
        std::map<ESM::FormKey, std::vector<FriendHitEntry>> mFriendHitCounters;
        // v68: current base package0C target projection, distinct from the
        // symmetric engagement graph and generic AI package intent. Presence
        // includes a controller whose target list has become empty.
        // v69 also permits Player's hidden process base package. Only generic
        // package queries can see that package.
        std::map<ESM::FormKey, std::vector<CombatControllerTarget>> mCombatControllers;
        // v91: shared PACK waiting flag overrides; false shadows authored true.
        std::map<ESM::FormKey, bool> mPackageWaiting;
        std::uint64_t mAiRngState = 1;
        // v27: profile-owned combat stream, independent of AI/world scheduling.
        // Zero is a valid CRT seed. Older saves initialize this stream at one.
        std::uint32_t mCombatRngState = 1;
        std::vector<RuntimeActorAiState> mActorAi;
        // v89: last completion day for each actor/OncePerDay package pair.
        std::map<std::pair<ESM::FormKey, ESM::FormKey>, CalendarInstant> mDailyPackageCompletions;
        std::vector<RuntimePathPointState> mPathPoints;
        std::vector<RuntimeCompanionRelation> mCompanions;
        std::vector<RuntimeMountRelation> mMounts;
        std::vector<RuntimeDetectionVector> mDetectionVectors;
        // FIFO, not sorted: callbacks can affect subsequent callbacks. A save
        // inside one callback must retain the rest without replaying that one.
        std::vector<RuntimePackageDoneEvent> mPendingPackageDone;
        // v8: M15 action identity ownership. Older versions start a new ledger;
        // script/AI event IDs belong to separate namespaces and are not reused.
        ActionLedgerState mPhysicalActions;
        // v20: pending physical intents bind to stable attacker identity. Older
        // anonymous IDs remain anonymous; no actor or contact is inferred.
        std::map<std::uint64_t, ESM::FormKey> mPhysicalActionOwners;
        // v21: input queue and animation/contact continuation, including the
        // follow-through of an already consumed strike. Older IDs do not imply
        // an animation; old snapshots deliberately start with no melee state.
        std::map<ESM::FormKey, RuntimeMeleeState> mNativeMeleeStates;
        // v23: AnimData clock survives strike cancellation/incapacitation.
        std::map<ESM::FormKey, float> mNativeAnimationClocks;
        // v30: timed native Havok pulse, independent of attack continuation.
        // Older saves start without inferred physical forces.
        std::map<ESM::FormKey, TimedKnockbackState> mNativeActorKnockback;
        // No legacy selection is inferred; a restore must reacquire this exact
        // KF identity without running conditions or replaying selection RNG.
        std::map<ESM::FormKey, RuntimeGetUpIdle> mNativeGetUpIdles;
        std::map<ESM::FormKey, RuntimeGetUpPlayback> mNativeGetUpPlayback;
        // v31: persistent physical snapshots; old saves have no invented pose.
        std::map<ESM::FormKey, RuntimeActorRagdoll> mNativeActorRagdolls;
        // v85: independent placed-reference body graphs; never actor or item owners.
        std::map<ESM::FormKey, RuntimeActorRagdoll> mNativeAnimatedReferences;
        // v86: current trap overlaps, including contacts below the speed
        // threshold. Restoring an existing overlap must not invent an entry.
        std::set<RuntimeTrapContact> mNativeTrapContacts;
        // Absent in older saves: never infer solver history or skip flags.
        std::optional<RuntimeMovementState> mNativeMovement = std::nullopt;
        // v53: retained loose weapons, including currently unloaded cells.
        std::map<ESM::FormKey, RuntimeLooseWeapon> mNativeLooseWeapons;
        // v36: scheduler-wide physical clock cache, independent of actor ownership.
        // Renderer-global Ni controller caching belongs to a different authority.
        std::optional<PhysicalBlendTimeCache> mNativePhysicalBlendTimeCache = std::nullopt;
        // v37: original Player bow timer, independent of the animation clock.
        // Absence in an older snapshot starts at zero, without inferring a draw.
        std::optional<float> mNativePlayerBowTimer = std::nullopt;
        // v38: owned bow playback, retained independently of loaded renderers.
        std::map<ESM::FormKey, RuntimeBowState> mNativeBowStates;
        std::map<ESM::FormKey, SpellCastState> mNativeSpellCasts;
        // v88: persistent flight, distinct from once-only cast release ownership.
        std::uint64_t mNextMagicProjectile = 1;
        std::map<std::uint64_t, MagicProjectileState> mNativeMagicProjectiles;
        // v96: physical arrow flight; never a magic effect or a legacy TES3 shot.
        std::uint64_t mNextArrowProjectile = 1;
        std::map<std::uint64_t, ArrowProjectileState> mNativeArrowProjectiles;
        // v9: native actor-value authority, including retained unloaded actors.
        std::vector<RuntimeActorValues> mNativeActorValues;
        // v11: shared base-record overrides, including bases with no loaded actors.
        std::vector<RuntimeActorBaseOverride> mNativeActorBases;

        // v12: native life authority and FIFO death callbacks. Remove a callback
        // before dispatch; a save in that callback retains only remaining work.
        std::vector<RuntimeActorLife> mNativeActorLife;
        std::uint64_t mNextDeathEvent = 1;
        std::vector<RuntimeActorDeathEvent> mPendingDeathEvents;
        // Original storage is a wrapping 16-bit per-base counter, queried as signed.
        std::map<ESM::FormKey, std::uint16_t> mNativeDeathCounts;

        // v14: native process breath timer, retained for unloaded actors too.
        // Missing older-save entries remain absent until native process adoption.
        std::map<ESM::FormKey, float> mNativeActorBreath;
        // v15: symmetric opponent membership, stored once per canonical pair.
        // Attack targets, phases and legal hit context are separate contracts.
        // Both endpoints require native values/life and may not be terminal.
        std::set<std::pair<ESM::FormKey, ESM::FormKey>> mNativeCombatEngagements;

        // v16: manager seconds and the last completed common update per actor.
        // An absent actor timestamp denotes an uninitialized clock, not time0.
        float mNativeActorManagerTime = 0;
        std::map<ESM::FormKey, float> mNativeActorUpdateTimes;
        // v42: validated crime/custody contracts; older saves invent no incidents.
        CrimeStateContracts mNativeCrime;

        // v83: reference-owned associated-item Ability effects. Inventory
        // instances carry their exact spell/effect source independently.
        std::map<ESM::FormKey, std::vector<RuntimeBoundAbility>> mNativeBoundAbilities;

        std::optional<RuntimePlayerFurniture> mNativePlayerFurniture;

        void validate() const;
        std::vector<std::uint8_t> serializeBinary() const;
        static RuntimeState deserializeBinary(const std::vector<std::uint8_t>& data);

        void save(ESM::ESMWriter& writer) const;
        void load(ESM::ESMReader& reader);

        std::vector<std::string> getMissingContentFiles(const std::vector<std::string>& currentContent) const;
        void validateContent(const std::vector<RuntimeContentIdentity>& currentContent) const;
        std::string canonicalJson() const;

        friend bool operator==(const RuntimeState&, const RuntimeState&) = default;
    };
}

#endif
