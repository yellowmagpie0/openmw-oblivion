#ifndef OPENMW_ESM4_CRIMERULES_H
#define OPENMW_ESM4_CRIMERULES_H

#include <components/esm/formkey.hpp>

#include <array>
#include <cstdint>
#include <cstddef>
#include <span>
#include <optional>

namespace ESM4
{
    struct ActorFactionCrimePolicy
    {
        bool mEvil = false;
        bool mSpecialCombat = false;
    };
    // Resolved faction entries, not disposition relationships. Native queries
    // inspect flags regardless of signed membership rank. Empty is neither.
    ActorFactionCrimePolicy actorFactionCrimePolicy(std::span<const std::uint8_t> factionFlags);

    enum class OwnershipReferenceKind { Other, Actor, Furniture, Door, Activator };
    // Return the first present owner layer under the same native inheritance
    // rule used by resolveOwnership; identity adapters can retain native IDs.
    std::optional<std::size_t> ownershipOwnerLayer(
        OwnershipReferenceKind kind, const std::array<bool, 3>& present);
    struct OwnershipLayer
    {
        ESM::FormKey mOwner;
        std::int32_t mRank = -1; // Native missing/inherit sentinel, including authored -1.
        ESM::FormKey mGlobal;
    };
    struct ResolvedOwnership
    {
        ESM::FormKey mOwner;
        std::int32_t mRank = 0;
        ESM::FormKey mGlobal;
    };
    // Layers are reference, teleport destination reference, and current cell.
    // Each field inherits independently. A missing layer is an empty value;
    // caller resolves winning records/teleport identity before this pure rule.
    ResolvedOwnership resolveOwnership(OwnershipReferenceKind kind, const std::array<OwnershipLayer, 3>& layers);

    enum class CrimeOwnerKind { None, Actor, Faction };
    enum class ReferenceAccessKind { Object, Npc, Creature, Horse, Door };
    struct DestinationCellAccess
    {
        bool mHasOwner = false;
        bool mOwnerEvil = false;
        bool mPlayerHasClaim = false;
        std::uint8_t mFlags = 0;
    };
    struct ReferenceAccessInput
    {
        ReferenceAccessKind mKind = ReferenceAccessKind::Object;
        bool mHasOwner = false;
        bool mOwnerEvil = false;
        bool mPlayerHasClaim = false;
        bool mPlayerSneaking = false;
        bool mDead = false;
        bool mDoorLocked = false;
        bool mDoorPermission = false; // Resolved native door permission, including exit exemption.
        DestinationCellAccess mDestination;
    };
    // Native player-facing off-limits query, not reported crime or permission
    // to bypass other interaction constraints. Inputs require resolved records.
    bool playerReferenceIsOffLimits(const ReferenceAccessInput& input);

    struct DoorTrespassExitInput
    {
        bool mPlayerTrespassing;
        bool mHasTeleport;
        bool mHasLockData;
        std::uint8_t mLockLevel;
        bool mHasDestinationCell;
        std::uint8_t mDestinationFlags;
    };
    // Player-only exit exemption within native door permission policy. Ownership,
    // guard/follower rights and actually opening/unlocking a door are separate.
    bool playerHasTrespassExitExemption(const DoorTrespassExitInput& input);

    struct CellTrespassInput
    {
        CrimeOwnerKind mOwnerKind;
        std::uint8_t mCellFlags;
        bool mHasPermissionGlobal;
        bool mActorIsNpc;
        bool mActorIsGuard;
        bool mMatchesActorBase;
        std::int32_t mActorFactionRank;
        std::int32_t mRequiredRank; // Raw cell -1 sentinel resolves to zero.
    };
    // Native cell trespass query only; does not report an incident or decide
    // theft/door access. A permission-global identity suffices here, regardless
    // of its value. Guard classification comes from the NPC's class flag.
    bool cellTreatsActorAsTrespasser(const CellTrespassInput& input);

    struct OwnershipClaimInput
    {
        CrimeOwnerKind mOwnerKind;
        bool mMatchesActorBase;
        std::optional<float> mGlobalValue;
        std::int32_t mActorFactionRank;
        std::int32_t mRequiredFactionRank;
        bool mUseFactionOwnership;
    };
    // Requires a resolved, valid actor base. This answers an ownership claim,
    // not crime legality: unowned property has no claim, but may be taken.
    // Evil-faction exemptions, access/public-cell policy and witnesses are
    // evaluated by the crime caller, not folded into this predicate.
    bool hasOwnershipClaim(const OwnershipClaimInput& input);

    enum class CrimeOffense
    {
        Theft, Pickpocket, Trespass, Assault, Murder, HorseTheft, JailBreak,
        // A guard can collect an existing balance set by a script or carried
        // over from a save with no incident history. Never assess it again.
        OutstandingBounty
    };
    struct AttackCrimeAlarmInput
    {
        CrimeOffense mOffense = CrimeOffense::Assault;
        bool mVictimPlayableRace = true;
        bool mVictimGuard = false;
        bool mVictimTrespassing = false;
        bool mVictimSpecialCombat = false;
        bool mOffenderNpc = true;
        bool mOffenderPlayableRace = true;
        bool mOffenderGuard = false;
        bool mOffenderTrespassing = false;
        bool mOffenderSpecialCombat = false;
        bool mOffenderPlayer = false;
        bool mOffenderSneaking = false; // Native sneak posture excludes swimming.
        std::int32_t mOffenderSneak = 0; // Current integer AV, not mastery/base skill.
        std::int32_t mPlayerJailDays = 0;
        bool mPlayerHasCombatOrPursuit = false; // Resolved native active-pursuer query.
    };
    // NPC-victim assault/murder alarm-entry gates only. Callers still own
    // self-defense/hostility selection, witnesses and incident reporting.
    bool attackCrimeAlarmEligible(const AttackCrimeAlarmInput& input);

    struct TrespassWarningSettings
    {
        float mTimerLimit;
    };
    enum class TrespassWarningAction { Leave, Warn, Wait, Escalate };
    struct TrespassWarningInput
    {
        bool mTargetTrespassing;
        bool mCellOffLimits; // CELL record-header bit 0x20000, not DATA flags.
        std::int32_t mWarningCount;
        float mTimer;
        float mFrameDuration;
    };
    struct TrespassWarningResult
    {
        TrespassWarningAction mAction;
        float mTimer;
    };
    // Update for an existing native trespass package with a resolved actor
    // target. Admission, speech/count changes and guard/non-guard escalation
    // dispatch are caller-owned. Expiry takes effect on the following update.
    TrespassWarningResult advanceTrespassWarning(
        const TrespassWarningInput& input, const TrespassWarningSettings& settings);
    void validateTrespassWarningSettings(const TrespassWarningSettings& settings);

    struct CrimeWitnessCandidateInput
    {
        bool mOffenderPresent = true;
        std::uint32_t mOffenderFlags = 0;
        std::int32_t mOffenderLifeState = 0; // Life state and knock state are independent.
        bool mCandidateActor = true;
        bool mCandidateIsOffender = false;
        std::uint32_t mCandidateFlags = 0;
        std::int32_t mCandidateLifeState = 0;
        bool mCandidateParalyzed = false;
        std::int32_t mDetection = 0; // Existing detector, candidate observing offender.
    };
    // Candidate filter within native crime witness enumeration. Does not decide
    // willingness, event delivery, incident ordering or bounty reporting.
    bool crimeWitnessCandidate(const CrimeWitnessCandidateInput& input);

    struct CrimeAlarmSettings
    {
        std::int32_t mRecipientDistance;
    };
    struct CrimeAlarmLocation
    {
        ESM::FormKey mCell;
        ESM::FormKey mWorldspace;
        bool mInterior = false;
    };
    struct CrimeAlarmDoorDestination
    {
        CrimeAlarmLocation mLocation;
        float mRecipientDistance;
    };
    // Spatial recipient gate after actor/package eligibility. Door destinations
    // come from the caller's native nearby-door query, not all world doors.
    // Direct-space candidates outside the radius do not retry through doors.
    bool crimeAlarmReachesLocation(const CrimeAlarmLocation& offender, const CrimeAlarmLocation& recipient,
        float distanceToOffender, std::span<const CrimeAlarmDoorDestination> doors, const CrimeAlarmSettings& settings);
    void validateCrimeAlarmSettings(const CrimeAlarmSettings& settings);

    struct CrimeAlarmRecipientInput
    {
        bool mActor = true;
        bool mHasAlarmPackage = false; // Current process package type 0x0f.
        std::uint8_t mSitSleepState = 0; // Native state 9 is sleeping; transitions differ.
        bool mInCombat = false; // Native IsInCombat(true) query.
        bool mGuard = false;
        bool mIncidentSuppressesGuards = false; // An incident can suppress guards independently of reporting.
        bool mEmitterEvil = false; // Alarm emitter base, not necessarily the victim.
        std::int32_t mFightScore = 0; // Non-guards only; native fightScore with friend enabled.
    };
    // Delivery gate after collection/spatial eligibility, before process dispatch
    // or immediate reporting. The emitter is the actor propagating the alarm.
    bool crimeAlarmRecipientResponds(const CrimeAlarmRecipientInput& input);

    struct CrimeReportInput
    {
        bool mIncidentPresent;
        bool mOffenderNpc; // Includes player; native base record type 0x23.
        bool mAlreadyReported;
        std::int32_t mReporterResponsibility;
        bool mReporterGuard;
    };
    // Common report gate inside an admitted alarm handler. Other handler gates
    // (process/package/incident context) and the atomic reported flag commit
    // remain caller-owned. Creature offenders do not take this branch.
    bool crimeReportEligible(const CrimeReportInput& input);

    struct CrimeInfamySettings
    {
        float mBountyThreshold;
    };
    struct CrimeInfamyState
    {
        std::int32_t mInfamy;
        std::int32_t mAccumulatedBounty;
    };
    // Normal player bounty-increment path only; alternate identity routing is
    // resolved before this rule. A single increment can add at most one infamy.
    CrimeInfamyState advanceCrimeInfamy(
        const CrimeInfamyState& state, float bountyIncrement, const CrimeInfamySettings& settings);
    void validateCrimeInfamySettings(const CrimeInfamySettings& settings);

    struct CrimeBountyState
    {
        float mNormal = 0;
        float mShiveringIsles = 0; // Player-only alternate storage; native permits negative values here.
        friend bool operator==(const CrimeBountyState&, const CrimeBountyState&) = default;
    };
    struct CrimeBountyChange
    {
        CrimeBountyState mState;
        bool mUpdatePlayerStatistics; // Normal player path and increment > 1, for infamy/largest bounty.
    };
    // The realm flag is the explicit player flag, not inferred from cell names.
    // Non-player actors always use normal storage. A positive fraction below
    // one is exposed as one without changing the underlying stored amount.
    float queryCrimeBounty(const CrimeBountyState& state, bool player, bool playerInShiveringIsles);
    CrimeBountyChange modifyCrimeBounty(
        const CrimeBountyState& state, float increment, bool player, bool playerInShiveringIsles);

    struct CrimeFineSettings
    {
        float mTheftMultiplier;
        std::int32_t mPickpocket;
        std::int32_t mTrespass;
        std::int32_t mAssault;
        std::int32_t mMurder;
        std::int32_t mHorseTheft;
        std::int32_t mJailBreak;
    };
    struct CrimeReportingSettings
    {
        float mResponsibilityMultiplier;
    };
    // A willingness check only; caller owns witness eligibility and reporting.
    bool responsibilityAllowsAlarm(std::int32_t disposition, std::int32_t responsibility,
        const CrimeReportingSettings& settings);
    void validateCrimeReportingSettings(const CrimeReportingSettings& settings);
    struct JailSettings
    {
        std::int32_t mGoldPerDay;
    };
    struct JailSentence
    {
        std::int32_t mDays;
        std::int32_t mHours;
        std::uint32_t mSkillChecks; // Attempts, not guaranteed changes or unique skills.
    };
    // Base per-incident fine, not legality, witness reporting or committed bounty.
    // Theft value comes from the incident item or its supplied value fallback.
    float baseCrimeFine(CrimeOffense offense, std::int32_t itemValue, const CrimeFineSettings& settings);
    float factionCrimeFine(float baseFine, std::span<const float> factionMultipliers);
    JailSentence jailSentence(float bounty, const JailSettings& settings);
    // One original 15-bit draw per call. Null starts an attempt; candidates
    // below 12 require another draw. Results 12..20 are actor values, not
    // zero-based skill indices. Completed selections must not consume a draw.
    std::uint8_t advanceJailSkillSelection(std::optional<std::uint8_t> candidate, std::uint32_t draw);
    // Only the reachable penalty branch (selected actor values 12..20).
    // Null means the attempt consumes a check but does not change the skill.
    std::optional<std::uint8_t> jailSkillBaseAfterPenalty(std::uint8_t base, float current);
    void validateCrimeFineSettings(const CrimeFineSettings& settings);
    void validateJailSettings(const JailSettings& settings);

    struct FineConfiscationInput
    {
        std::int32_t mEntryCount;
        bool mQuestItem;
        bool mHasExtraData;
        ESM::FormKey mOwner;
        ESM::FormKey mSourceReference;
        ESM::FormKey mRequiredOwner; // Empty disables the optional owner filter.
    };
    // Direct instance selection from PayFine's stolen-property transfer.
    // Owner identity is raw ExtraOwnership, not the general permission policy.
    bool fineConfiscatesInstance(const FineConfiscationInput& input);

    struct ServedPropertyInput
    {
        std::int32_t mEntryCount;
        bool mHasExtraData;
        ESM::FormKey mOwner;
        ESM::FormKey mDestinationBase;
    };
    // Direct instance selection on served release. Unowned portions of mixed
    // stacks are handled separately by the native remainder request below.
    bool servedReleaseReturnsInstance(const ServedPropertyInput& input);

    // The original mixed-stack branch requests entry count minus the sum of
    // its simple-instance scan and post-normalization complex-instance scan.
    // Null means no transfer call. Zero/negative requests are preserved here;
    // actual inventory removal/clamping and metadata normalization are external.
    std::optional<std::int32_t> servedReleaseRemainderRequest(std::int32_t entryCount,
        std::int32_t simpleInstances, std::int32_t complexInstances);

    struct JailDoorInput
    {
        bool mActivatorPlayer;
        std::int32_t mSentenceDays;
        bool mHasTeleportDestination;
        bool mPlayerInShiveringIsles;
    };
    struct JailDoorDecision
    {
        bool mClearSentence = false;
        std::optional<bool> mSetEscaped;
        bool mClearJailedFlag = false;
        std::optional<float> mBountyIncrement;
    };
    // Executed after the earlier native door admission guards. A local door
    // escape leaves sentence/property context intact; teleport clears sentence
    // and jailed state before later teleport success is known.
    JailDoorDecision jailDoorDecision(const JailDoorInput& input, const CrimeFineSettings& settings);
}

#endif
