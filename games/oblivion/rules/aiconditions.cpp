#include <initializer_list>
#include <algorithm>
/*
  Copyright (C) 2026 OpenMW contributors

  This file is part of OpenMW.

  OpenMW is free software: you can redistribute it and/or modify it under the
  terms of the GNU General Public License version 3, or (at your option) any
  later version.
*/
#include <components/esm4/aiconditions.hpp>
#include <components/esm4/oblivioncondition.hpp>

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
        static constexpr auto functions = std::to_array<NativeConditionFunction>({
#include "native_condition_functions.inc"
        });
        if (function < 0 || static_cast<std::size_t>(function) >= functions.size()) return std::nullopt;
        return functions[function];
    }

    bool nativeConditionComparison(double actual, float expected, std::uint8_t operation)
    {
        const float stored = static_cast<float>(actual);
        if (operation >= static_cast<std::uint8_t>(ConditionOperator::Unknown)) return true;
        if (std::isnan(stored) || std::isnan(expected)) return operation != 0;
        switch (static_cast<ConditionOperator>(operation))
        {
            case ConditionOperator::Equal: return stored == expected;
            case ConditionOperator::NotEqual: return stored != expected;
            case ConditionOperator::Greater: return stored > expected;
            case ConditionOperator::GreaterOrEqual: return stored >= expected;
            case ConditionOperator::Less: return stored < expected;
            case ConditionOperator::LessOrEqual: return stored <= expected;
            case ConditionOperator::Unknown: break;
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
                ? rawConditionOperator(condition.mFlags) : static_cast<std::uint8_t>(condition.mOperator);
            if (condition.mOperator == ConditionOperator::Unknown && operation < static_cast<std::uint8_t>(ConditionOperator::Unknown))
                return ConditionResult::Unsupported;
            const bool matches = nativeConditionComparison(value.mValue, comparison, operation);
            deferred = !matches && condition.mFunction == FUN_GetDisposition
                && (operation == static_cast<std::uint8_t>(ConditionOperator::Greater)
                    || operation == static_cast<std::uint8_t>(ConditionOperator::GreaterOrEqual));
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
        // Indices in native_package_queries.inc, independent of the public package enum.
        enum ProcedureList { TravelList = 0, WanderList = 1, SleepList = 4, FollowReferenceList = 7,
            CombatList = 12, AmbushList = 32 };
        constexpr std::uint8_t WaitProcedure = 13;
        constexpr std::uint8_t CombatPackage = 12;
        constexpr std::int32_t PublicPursue = 12;

        struct NativeProcedureArray
        {
            // Five slots in the pinned native table, including the terminal procedure.
            static constexpr std::size_t Capacity = 5;
            std::array<std::uint8_t, Capacity> mCodes{};
            std::size_t mCount;

            consteval NativeProcedureArray(std::initializer_list<std::uint8_t> codes, std::size_t recordedCount)
                : mCount(codes.size())
            {
                if (mCount != recordedCount || mCount == 0 || mCount > mCodes.size())
                    throw "inconsistent native procedure table";
                std::copy(codes.begin(), codes.end(), mCodes.begin());
            }
        };

#include "native_package_queries.inc"

        // Keep the oracle table byte-identical. Check both dimensions before any runtime lookup.
        static_assert([] {
            for (const auto& list : nativeProcedureArrays)
            {
                if (list.mCodes[list.mCount - 1] != nativePublicProcedures.size() - 1)
                    return false;
                for (std::size_t i = 0; i < list.mCount; ++i)
                    if (list.mCodes[i] >= nativePublicProcedures.size())
                        return false;
            }
            return true;
        }());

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
            return PublicPursue;
        const NativePackageQueryView package{static_cast<std::uint8_t>(type), 0, {}, {}};
        return static_cast<std::int32_t>(nativeCurrentAiPackage(package).mValue);
    }

    ConditionValue nativePackageIsWaiting(const std::optional<NativePackageQueryView>& package)
    {
        if (!package || package->mProcedureArrayIndex == -1) return ConditionValue::value(0);
        const auto procedures = nativeProcedures(*package);
        if (!procedures) return ConditionValue::unsupported();
        if (package->mFlags & static_cast<std::uint32_t>(PackageFlag::Waiting)) return ConditionValue::value(1);
        if (package->mProcedureCursor)
        {
            if (*package->mProcedureCursor >= procedures->size()) return ConditionValue::unsupported();
            return ConditionValue::value((*procedures)[*package->mProcedureCursor] == WaitProcedure);
        }
        // An unknown cursor still proves false if no position can be WAIT.
        // In particular, the combat controller's [COMBAT, terminal] array
        // never waits; its existence does not prove which cursor is current.
        for (const auto code : *procedures)
            if (code == WaitProcedure) return ConditionValue::unsupported();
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
            result.mProcedureArrayIndex = TravelList;
        else if (type == static_cast<std::uint8_t>(AIPackageType::Wander)) // Original 5672CF.
            result.mProcedureArrayIndex = WanderList;
        else if (type == static_cast<std::uint8_t>(AIPackageType::Sleep)) // Original 567418.
            result.mProcedureArrayIndex = SleepList;
        else if (type == static_cast<std::uint8_t>(AIPackageType::Follow) && hasFollowReference)
            result.mProcedureArrayIndex = FollowReferenceList; // Original 567424 with a non-null reference target.
        else if (type == static_cast<std::uint8_t>(AIPackageType::Ambush)) // Original 5675B2.
            result.mProcedureArrayIndex = AmbushList;
        return result;
    }

    NativePackageQueryView nativeCombatControllerPackageView()
    {
        constexpr auto flags = static_cast<std::uint32_t>(PackageFlag::MustReachLocation)
            | static_cast<std::uint32_t>(PackageFlag::MustComplete);
        return {CombatPackage, flags, CombatList, std::nullopt};
    }

    std::string_view conditionFunctionName(std::int32_t function)
    {
        const auto* entry = OblivionCondition::lookup(function);
        return entry ? entry->mName : std::string_view{};
    }
}
