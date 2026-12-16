#include <gtest/gtest.h>

#include <games/oblivion/rules/aiselection.hpp>

#include <cstdint>

namespace
{
    ESM::FormKey key(std::uint32_t id)
    {
        return ESM::FormKey::content("Oblivion.esm", id);
    }

    ESM4::PackageCandidate package(std::uint32_t id, std::size_t index)
    {
        ESM4::PackageCandidate result;
        result.mKey = key(id);
        result.mType = ESM4::AIPackageType::Travel;
        result.mListIndex = index;
        return result;
    }
}

TEST(ESM4AISelection, KeepsDeclaredPriorityAndHasTypedIdleState)
{
    ESM4::PackageSelectionRequest request;
    request.mBasePackages = { package(2, 0), package(1, 1) };
    request.mEvaluationGeneration = 7;
    request.mConditionContext.mResolve = [](const ESM4::PackageCondition&, ESM4::ConditionSubject) {
        return ESM4::ConditionValue::value(1.0);
    };
    const auto selected = ESM4::selectPackage(request);
    EXPECT_EQ(selected.mPackage, key(2));
    EXPECT_EQ(selected.mListIndex, 0u);
    EXPECT_EQ(selected.mEvaluationGeneration, 7u);

    request.mBasePackages.clear();
    const auto idle = ESM4::selectPackage(request);
    EXPECT_FALSE(idle.hasPackage());
    EXPECT_EQ(idle.mType, ESM4::AIPackageType::Unknown);
}

TEST(ESM4AISelection, ScriptPackageWinsOnlyWhenValid)
{
    ESM4::PackageSelectionRequest request;
    request.mBasePackages = { package(2, 3) };
    request.mScriptPackage = package(3, 99);
    ESM4::PackageCondition condition;
    condition.mOperator = ESM4::ConditionOperator::Equal;
    condition.mComparisonValue = 1.0f;
    request.mScriptPackage->mConditions.push_back(condition);
    request.mConditionContext.mResolve = [](const ESM4::PackageCondition&, ESM4::ConditionSubject) {
        return ESM4::ConditionValue::value(1.0);
    };
    EXPECT_EQ(ESM4::selectPackage(request).mSource, ESM4::PackageSource::Script);

    request.mConditionContext.mResolve = [](const ESM4::PackageCondition&, ESM4::ConditionSubject) {
        return ESM4::ConditionValue::value(0.0);
    };
    EXPECT_EQ(ESM4::selectPackage(request).mPackage, key(2));
}

TEST(ESM4AISelection, ScriptPackageEvaluatesItsOwnTargetWithoutChangingBaseFallback)
{
    ESM4::PackageSelectionRequest request;
    ESM4::PackageCondition condition;
    condition.mOperator = ESM4::ConditionOperator::Equal;
    condition.mComparisonValue = 1.0f;
    condition.mRunOnTarget = true;

    request.mBasePackages = { package(2, 0) };
    request.mBasePackages.front().mConditions.push_back(condition);
    request.mScriptPackage = package(3, 0);
    request.mScriptPackage->mConditions.push_back(condition);

    request.mConditionContext.mHasTarget = false;
    request.mConditionContext.mResolve = [](const ESM4::PackageCondition&, ESM4::ConditionSubject) {
        return ESM4::ConditionValue::value(1.0);
    };
    request.mScriptPackage->mConditionTarget = key(4);
    ESM::FormKey presentTarget = key(4);
    request.mBindConditionTarget = [&](const ESM::FormKey& target) {
        auto context = request.mConditionContext;
        context.mHasTarget = target == presentTarget;
        return context;
    };
    EXPECT_EQ(ESM4::selectPackage(request).mPackage, key(3));

    // A base package with its own target can win while the actor has no current target.
    presentTarget = key(5);
    request.mBasePackages.front().mConditionTarget = presentTarget;
    EXPECT_EQ(ESM4::selectPackage(request).mPackage, key(2));

    // A candidate with no authored target still uses the actor's current context.
    request.mBasePackages.front().mConditionTarget = {};
    EXPECT_FALSE(ESM4::selectPackage(request).hasPackage());
    request.mConditionContext.mHasTarget = true;
    EXPECT_EQ(ESM4::selectPackage(request).mPackage, key(2));
}

TEST(ESM4AISelection, CompletedDailyPackageYieldsToNextPriorityAndReturnsNextDay)
{
    ESM4::PackageSelectionRequest request;
    request.mNow = {433, 11, 31, 23.9};
    request.mBasePackages = {package(1, 44), package(2, 45)};
    request.mDailyPackageCompletions[key(1)] = {433, 11, 31, 0};
    EXPECT_EQ(ESM4::selectPackage(request).mPackage, key(2));
    EXPECT_EQ(ESM4::selectPackage(request).mListIndex, 45u);
    request.mScriptPackage = package(1, 0);
    EXPECT_EQ(ESM4::selectPackage(request).mSource, ESM4::PackageSource::Base);
    request.mNow = {434, 0, 1, 0};
    EXPECT_EQ(ESM4::selectPackage(request).mPackage, key(1));
    EXPECT_EQ(ESM4::selectPackage(request).mSource, ESM4::PackageSource::Script);
    request.mScriptPackage.reset();
    EXPECT_EQ(ESM4::selectPackage(request).mListIndex, 44u);
    request.mNow = {433, 11, 31, 1};
    EXPECT_EQ(ESM4::selectPackage(request).mPackage, key(2));
}
