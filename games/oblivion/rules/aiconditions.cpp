/*
  Copyright (C) 2026 OpenMW contributors

  This file is part of OpenMW.

  OpenMW is free software: you can redistribute it and/or modify it under the
  terms of the GNU General Public License version 3, or (at your option) any
  later version.
*/
#include <components/esm4/aiconditions.hpp>

#include <array>
#include <cmath>

namespace ESM4
{
    namespace
    {
        ConditionSubject subjectFor(const PackageCondition& condition)
        {
            if (condition.mRunOnTarget)
                return ConditionSubject::Target;
            if (!condition.mRunOnReferenceKey.isNull())
                return ConditionSubject::Reference;
            switch (condition.mRunOn)
            {
                case ConditionRunOn::Subject: return ConditionSubject::Self;
                case ConditionRunOn::Target: return ConditionSubject::Target;
                case ConditionRunOn::Reference: return ConditionSubject::Reference;
                case ConditionRunOn::CombatTarget: return ConditionSubject::CombatTarget;
                case ConditionRunOn::LinkedReference: return ConditionSubject::LinkedReference;
                case ConditionRunOn::Unknown: return ConditionSubject::Self;
            }
            return ConditionSubject::Self;
        }

        ConditionResult fromValue(ConditionValue value, const PackageCondition& condition,
            const ConditionEvaluationContext& context)
        {
            if (value.mStatus == ConditionValueStatus::Failed)
                return ConditionResult::False;
            if (value.mStatus != ConditionValueStatus::Value || !std::isfinite(value.mValue))
            {
                return value.mStatus == ConditionValueStatus::Unsupported ? ConditionResult::Unsupported
                                                                           : ConditionResult::MissingContext;
            }

            double comparison = condition.mComparisonValue;
            if (condition.mUseGlobal)
            {
                if (condition.mComparisonGlobalKey.isNull() || !context.mResolveGlobal)
                    return ConditionResult::MissingContext;
                const std::optional<double> global = context.mResolveGlobal(condition.mComparisonGlobalKey);
                if (!global || !std::isfinite(*global))
                    return ConditionResult::MissingContext;
                comparison = *global;
            }
            return conditionIsTrue(value.mValue, comparison, condition.mOperator) ? ConditionResult::True
                                                                                    : ConditionResult::False;
        }

        bool subjectAvailable(ConditionSubject subject, const ConditionEvaluationContext& context)
        {
            switch (subject)
            {
                case ConditionSubject::Self:
                    return true;
                case ConditionSubject::Target:
                    return context.mHasTarget;
                case ConditionSubject::Reference:
                    return context.mHasReference;
                case ConditionSubject::Player:
                    return context.mHasPlayer;
                case ConditionSubject::CombatTarget:
                    return context.mHasCombatTarget;
                case ConditionSubject::LinkedReference:
                    return context.mHasLinkedReference;
            }
            return false;
        }
    }

    ConditionResult evaluateCondition(
        const PackageCondition& condition, const ConditionEvaluationContext& context)
    {
        if (condition.mOperator == ConditionOperator::Unknown)
            return ConditionResult::Unsupported;
        if (condition.mRunOn == ConditionRunOn::Unknown)
            return ConditionResult::Unsupported;
        const ConditionSubject subject = subjectFor(condition);
        const auto native = nativeConditionFunction(condition.mFunction);
        const bool global = native && native->mHasCallback && !native->mRequiresSubject;
        if ((!global && !subjectAvailable(subject, context)) || !context.mResolve)
            return ConditionResult::MissingContext;
        return fromValue(context.mResolve(condition, subject), condition, context);
    }

    ConditionResult evaluateConditions(
        std::span<const PackageCondition> conditions, const ConditionEvaluationContext& context)
    {
        // Original56A510: bit0 on the current row joins the following row.
        // Once an OR group is true, skip its remaining predicates. A failed
        // complete group exits before evaluating any following AND group.
        ConditionResult group = ConditionResult::False;
        for (std::size_t i = 0; i < conditions.size(); ++i)
        {
            if (group != ConditionResult::True)
            {
                const ConditionResult current = evaluateCondition(conditions[i], context);
                if (current == ConditionResult::True)
                    group = ConditionResult::True;
                else if (current == ConditionResult::Unsupported || group == ConditionResult::Unsupported)
                    group = ConditionResult::Unsupported;
                else if (current == ConditionResult::MissingContext || group == ConditionResult::MissingContext)
                    group = ConditionResult::MissingContext;
            }
            if (!conditions[i].mOr || i + 1 == conditions.size())
            {
                if (group != ConditionResult::True)
                    return group;
                group = ConditionResult::False;
            }
        }
        return ConditionResult::True;
    }

    std::optional<NativeConditionFunction> nativeConditionFunction(std::int32_t function)
    {
        static constexpr std::array<NativeConditionFunction, 369> functions{{
#include "native_condition_functions.inc"
        }};
        if (function < 0 || static_cast<std::size_t>(function) >= functions.size()) return std::nullopt;
        return functions[function];
    }

    bool nativeConditionComparison(double actual, float expected, std::uint8_t operation)
    {
        const float stored = static_cast<float>(actual);
        if (operation > 5) return true;
        if (std::isnan(stored) || std::isnan(expected)) return operation != 0;
        switch (operation)
        {
            case 0: return stored == expected;
            case 1: return stored != expected;
            case 2: return stored > expected;
            case 3: return stored >= expected;
            case 4: return stored < expected;
            case 5: return stored <= expected;
        }
        return false;
    }

    namespace
    {
        ConditionResult evaluateNativeConditionImpl(const PackageCondition& condition,
            const NativeConditionEvaluationContext& context, bool& deferred)
        {
            deferred = false;
            if ((condition.mRunOn != ConditionRunOn::Subject && condition.mRunOn != ConditionRunOn::Target)
                || !condition.mRunOnReferenceKey.isNull()) return ConditionResult::Unsupported;
            const auto function = nativeConditionFunction(condition.mFunction);
            if (!function) return ConditionResult::Unsupported;
            if (!function->mHasCallback) return ConditionResult::False;
            const bool target = condition.mRunOnTarget || condition.mRunOn == ConditionRunOn::Target;
            if (function->mRequiresSubject && !(target ? context.mHasTarget : context.mHasActor))
                return ConditionResult::False;
            if (!context.mResolve) return ConditionResult::MissingContext;
            const auto value = context.mResolve(condition, target ? ConditionSubject::Target : ConditionSubject::Self,
                function->mDefaultOppositeReference);
            if (value.mStatus == ConditionValueStatus::Failed) return ConditionResult::False;
            if (value.mStatus != ConditionValueStatus::Value)
                return value.mStatus == ConditionValueStatus::Unsupported
                    ? ConditionResult::Unsupported : ConditionResult::MissingContext;
            float comparison = condition.mComparisonValue;
            if (condition.mUseGlobal)
            {
                comparison = 0; // Actual null global pointer falls back to float0.
                if (!condition.mComparisonGlobalKey.isNull())
                {
                    if (!context.mResolveGlobal) return ConditionResult::MissingContext;
                    if (const auto global = context.mResolveGlobal(condition.mComparisonGlobalKey))
                        comparison = static_cast<float>(*global);
                }
            }
            const auto operation = condition.mOperator == ConditionOperator::Unknown
                ? static_cast<std::uint8_t>(condition.mFlags >> 5) : static_cast<std::uint8_t>(condition.mOperator);
            if (condition.mOperator == ConditionOperator::Unknown && operation < 6)
                return ConditionResult::Unsupported;
            const bool matches = nativeConditionComparison(value.mValue, comparison, operation);
            deferred = !matches && condition.mFunction == 76 && (operation == 2 || operation == 3);
            return matches ? ConditionResult::True : ConditionResult::False;
        }
    }

    ConditionResult evaluateNativeCondition(
        const PackageCondition& condition, const NativeConditionEvaluationContext& context)
    {
        bool deferred;
        return evaluateNativeConditionImpl(condition, context, deferred);
    }

    ConditionResult evaluateNativeConditions(
        std::span<const PackageCondition> conditions, const NativeConditionEvaluationContext& context)
    {
        bool passed = true, inOr = false, group = false;
        bool deferredFailure = false, groupDeferred = false, groupOrdinaryFailure = false;
        for (const auto& condition : conditions)
        {
            if (!inOr || !group)
            {
                bool deferred;
                const auto current = evaluateNativeConditionImpl(condition, context, deferred);
                // Missing fork implementations/inputs are not native callback
                // failure. A later OR cannot hide an unproved read.
                if (current == ConditionResult::MissingContext || current == ConditionResult::Unsupported)
                    return current;
                const bool value = current == ConditionResult::True;
                if (!inOr)
                {
                    if (condition.mOr)
                    {
                        inOr = true;
                        group = value;
                        groupDeferred = deferred;
                        groupOrdinaryFailure = !value && !deferred;
                        continue;
                    }
                    passed = passed && value;
                    deferredFailure = deferredFailure || deferred;
                    if (!passed && !deferredFailure) return ConditionResult::False;
                    continue;
                }
                group = value;
                groupDeferred = groupDeferred || deferred;
                groupOrdinaryFailure = groupOrdinaryFailure || (!value && !deferred);
            }
            if (!condition.mOr)
            {
                inOr = false;
                passed = passed && group;
                if (!passed)
                {
                    deferredFailure = deferredFailure || (groupDeferred && !groupOrdinaryFailure);
                    if (!deferredFailure) return ConditionResult::False;
                }
            }
        }
        // Failed disposition >/>= comparisons mark a deferred failure in
        // 56A510. Even an already false AND list then continues executing,
        // preserving subsequent callback/RNG effects. Ordinary failures before
        // that marker still exit immediately. The wrapper discards the marker.
        return passed && (!inOr || group) ? ConditionResult::True : ConditionResult::False;
    }

    namespace
    {
        struct NativeProcedureArray
        {
            std::array<std::uint8_t, 5> mCodes;
            std::uint8_t mCount;
        };

#include "native_package_queries.inc"

        std::optional<std::span<const std::uint8_t>> nativeProcedures(const NativePackageQueryView& package)
        {
            if (!package.mProcedureArrayIndex || *package.mProcedureArrayIndex < 0
                || static_cast<std::size_t>(*package.mProcedureArrayIndex) >= nativeProcedureArrays.size())
                return std::nullopt;
            const auto& array = nativeProcedureArrays[*package.mProcedureArrayIndex];
            return std::span(array.mCodes.data(), array.mCount);
        }
    }

    ConditionValue nativeCurrentAiPackage(const std::optional<NativePackageQueryView>& package)
    {
        if (!package) return ConditionValue::value(0);
        return ConditionValue::value(package->mType < nativePackageTypes.size()
            ? nativePackageTypes[package->mType] : -1);
    }

    std::int32_t nativeRuntimeCurrentAiPackage(AIPackageType type, bool hasCombatPackage)
    {
        if (hasCombatPackage)
            return static_cast<std::int32_t>(nativeCurrentAiPackage(nativeCombatControllerPackageView()).mValue);
        // The engine's Pursue intent shares the raw number of native Combat.
        if (type == AIPackageType::Pursue)
            return 12;
        const NativePackageQueryView package{static_cast<std::uint8_t>(type), 0, {}, {}};
        return static_cast<std::int32_t>(nativeCurrentAiPackage(package).mValue);
    }

    ConditionValue nativePackageIsWaiting(const std::optional<NativePackageQueryView>& package)
    {
        if (!package || package->mProcedureArrayIndex == -1) return ConditionValue::value(0);
        const auto procedures = nativeProcedures(*package);
        if (!procedures) return ConditionValue::unsupported();
        if (package->mFlags & 0x10000) return ConditionValue::value(1);
        if (package->mProcedureCursor)
        {
            if (*package->mProcedureCursor >= procedures->size()) return ConditionValue::unsupported();
            return ConditionValue::value((*procedures)[*package->mProcedureCursor] == 13);
        }
        // An unknown cursor still proves false if no position can be WAIT.
        // In particular, the combat controller's [COMBAT, terminal] array
        // never waits; its existence does not prove which cursor is current.
        for (const auto code : *procedures)
            if (code == 13) return ConditionValue::unsupported();
        return ConditionValue::value(0);
    }

    ConditionValue nativeCurrentAiProcedure(const std::optional<NativePackageQueryView>& package)
    {
        if (!package) return ConditionValue::value(0);
        const auto procedures = nativeProcedures(*package);
        if (!procedures) return ConditionValue::unsupported();
        if (package->mProcedureCursor)
        {
            if (*package->mProcedureCursor >= procedures->size()) return ConditionValue::unsupported();
            return ConditionValue::value(nativePublicProcedures[(*procedures)[*package->mProcedureCursor]]);
        }
        const auto result = nativePublicProcedures[procedures->front()];
        for (const auto code : *procedures)
            if (nativePublicProcedures[code] != result) return ConditionValue::unsupported();
        return ConditionValue::value(result);
    }

    NativePackageQueryView nativeAuthoredPackageQueryView(
        std::uint8_t type, std::uint32_t flags, bool hasFollowReference)
    {
        NativePackageQueryView result{type, flags, std::nullopt, std::nullopt};
        if (type == static_cast<std::uint8_t>(AIPackageType::Travel)) // Original 5672DB.
            result.mProcedureArrayIndex = 0;
        else if (type == static_cast<std::uint8_t>(AIPackageType::Wander)) // Original 5672CF.
            result.mProcedureArrayIndex = 1;
        else if (type == static_cast<std::uint8_t>(AIPackageType::Sleep)) // Original 567418.
            result.mProcedureArrayIndex = 4;
        else if (type == static_cast<std::uint8_t>(AIPackageType::Follow) && hasFollowReference)
            result.mProcedureArrayIndex = 7; // Original 567424 with a non-null reference target.
        else if (type == static_cast<std::uint8_t>(AIPackageType::Ambush)) // Original 5675B2.
            result.mProcedureArrayIndex = 32;
        return result;
    }

    NativePackageQueryView nativeCombatControllerPackageView()
    {
        return {12, 6, 12, std::nullopt};
    }

    std::string_view conditionFunctionName(std::int32_t function)
    {
        // TES4 functions used by the stock package corpus. Unknown entries are
        // intentionally reported as unknown and cannot accidentally evaluate.
        switch (function)
        {
            case 1: return "GetDistance";
            case 5: return "GetLocked";
            case 6: return "GetPos";
            case 8: return "GetAngle";
            case 10: return "GetStartingPos";
            case 11: return "GetStartingAngle";
            case 12: return "GetSecondsPassed";
            case 14: return "GetActorValue";
            case 18: return "GetCurrentTime";
            case 24: return "GetScale";
            case 25: return "IsMoving";
            case 26: return "IsTurning";
            case 27: return "GetLineOfSight";
            case 32: return "GetIsInSameCell";
            case 35: return "GetDisabled";
            case 36: return "GetMenuMode";
            case 39: return "GetDisease";
            case 40: return "GetVampire";
            case 41: return "GetClothingValue";
            case 42: return "SameFaction";
            case 43: return "SameRace";
            case 44: return "SameSex";
            case 45: return "GetDetected";
            case 46: return "GetDead";
            case 47: return "GetItemCount";
            case 48: return "GetGold";
            case 49: return "GetSleeping";
            case 50: return "GetTalkedToPC";
            case 53: return "GetScriptVariable";
            case 56: return "GetQuestRunning";
            case 58: return "GetStage";
            case 59: return "GetStageDone";
            case 60: return "GetFactionRankDifference";
            case 61: return "GetAlarmed";
            case 62: return "IsRaining";
            case 63: return "GetAttacked";
            case 64: return "GetIsCreature";
            case 65: return "GetLockLevel";
            case 66: return "GetShouldAttack";
            case 67: return "GetInCell";
            case 68: return "GetIsClass";
            case 69: return "GetIsRace";
            case 70: return "GetIsSex";
            case 71: return "GetInFaction";
            case 72: return "GetIsID";
            case 73: return "GetFactionRank";
            case 74: return "GetGlobalValue";
            case 75: return "IsSnowing";
            case 76: return "GetDisposition";
            case 77: return "GetRandomPercent";
            case 79: return "GetQuestVariable";
            case 80: return "GetLevel";
            case 81: return "GetArmorRating";
            case 84: return "GetDeadCount";
            case 91: return "GetIsAlerted";
            case 98: return "GetPlayerControlsDisabled";
            case 99: return "GetHeadingAngle";
            case 101: return "IsWeaponOut";
            case 102: return "IsTorchOut";
            case 103: return "IsShieldOut";
            case 106: return "IsFacingUp";
            case 107: return "GetKnockedState";
            case 108: return "GetWeaponAnimType";
            case 109: return "IsWeaponSkillType";
            case 110: return "GetCurrentAIPackage";
            case 111: return "IsWaiting";
            case 112: return "IsIdlePlaying";
            case 116: return "GetCrimeGold";
            case 117: return "GetMajorCrimeCount";
            case 118: return "GetActorAggroRadiusViolated";
            case 122: return "GetCrime";
            case 123: return "IsGreetingPlayer";
            case 125: return "IsGuard";
            case 127: return "CanPayCrimeGold";
            case 128: return "GetFatiguePercentage";
            case 129: return "GetPCIsClass";
            case 130: return "GetPCIsRace";
            case 131: return "GetPCIsSex";
            case 132: return "GetPCInFaction";
            case 133: return "SameFactionAsPC";
            case 134: return "SameRaceAsPC";
            case 135: return "SameSexAsPC";
            case 136: return "GetIsReference";
            case 141: return "IsTalking";
            case 142: return "GetWalkSpeed";
            case 143: return "GetCurrentAIProcedure";
            case 144: return "GetTrespassWarningLevel";
            case 145: return "IsTrespassing";
            case 146: return "IsInMyOwnedCell";
            case 147: return "GetWindSpeed";
            case 148: return "GetCurrentWeatherPercent";
            case 149: return "GetIsCurrentWeather";
            case 150: return "IsContinuingPackagePCNear";
            case 153: return "CanHaveFlames";
            case 154: return "HasFlames";
            case 157: return "GetOpenState";
            case 159: return "GetSitting";
            case 160: return "GetFurnitureMarkerID";
            case 161: return "GetIsCurrentPackage";
            case 162: return "IsCurrentFurnitureRef";
            case 163: return "IsCurrentFurnitureObj";
            case 170: return "GetDayofWeek";
            case 171: return "IsPlayerInJail";
            case 172: return "GetTalkedToPCParam";
            case 175: return "IsPCSleeping";
            case 176: return "IsPCAMurderer";
            case 180: return "GetDetectionLevel";
            case 182: return "GetEquipped";
            case 185: return "IsSwimming";
            case 190: return "GetAmountSoldStolen";
            case 192: return "GetIgnoreCrime";
            case 193: return "GetPCExpelled";
            case 195: return "GetPCFactionMurder";
            case 197: return "GetPCEnemyofFaction";
            case 199: return "GetPCFactionAttack";
            case 203: return "GetDestroyed";
            case 214: return "HasMagicEffect";
            case 215: return "GetDefaultOpen";
            case 219: return "GetAnimAction";
            case 223: return "IsSpellTarget";
            case 224: return "GetVATSMode";
            case 225: return "GetPersuasionNumber";
            case 226: return "GetSandman";
            case 227: return "GetCannibal";
            case 228: return "GetIsClassDefault";
            case 229: return "GetClassDefaultMatch";
            case 230: return "GetInCellParam";
            case 235: return "GetVatsTargetHeight";
            case 237: return "GetIsGhost";
            case 242: return "GetUnconscious";
            case 244: return "GetRestrained";
            case 246: return "GetIsUsedItem";
            case 247: return "GetIsUsedItemType";
            case 249: return "GetPCFame";
            case 251: return "GetPCInfamy";
            case 254: return "GetIsPlayableRace";
            case 255: return "GetOffersServicesNow";
            case 258: return "GetUsedItemLevel";
            case 259: return "GetUsedItemActivate";
            case 264: return "GetBarterGold";
            case 265: return "IsTimePassing";
            case 266: return "IsPleasant";
            case 267: return "IsCloudy";
            case 274: return "GetArmorRatingUpperBody";
            case 277: return "GetBaseActorValue";
            case 278: return "IsOwner";
            case 280: return "IsCellOwner";
            case 282: return "IsHorseStolen";
            case 285: return "IsLeftUp";
            case 286: return "IsSneaking";
            case 287: return "IsRunning";
            case 288: return "GetFriendHit";
            case 289: return "IsInCombat";
            case 300: return "IsInInterior";
            case 304: return "IsWaterObject";
            case 306: return "IsActorUsingATorch";
            case 310: return "GetInWorldspace";
            case 312: return "GetPCMiscStat";
            case 320: return "GetNoRumors";
            case 327: return "IsRidingHorse";
            case 329: return "IsTurnArrest";
            case 332: return "IsInDangerousWater";
            case 338: return "GetIgnoreFriendlyHits";
            case 339: return "IsPlayersLastRiddenHorse";
            case 353: return "IsActor";
            case 354: return "IsEssential";
            case 358: return "IsPlayerMovingIntoNewSpace";
            case 365: return "GetPlayerInSEWorld";
            default: return {};
        }
        return {};
    }
}
