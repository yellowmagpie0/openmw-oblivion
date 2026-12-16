#include <gtest/gtest.h>

#include <games/oblivion/rules/aiphase.hpp>

namespace
{
    ESM4::PackageSelection selection(ESM4::AIPackageType type)
    {
        ESM4::PackageSelection result;
        result.mSource = ESM4::PackageSource::Base;
        result.mPackage = ESM::FormKey::content("Oblivion.esm", 1);
        result.mType = type;
        result.mListIndex = 2;
        result.mEvaluationGeneration = 4;
        return result;
    }
}

TEST(ESM4AIPhase, MapsAllNativePackageProcedures)
{
    EXPECT_EQ(ESM4::packageProcedure(ESM4::AIPackageType::Wander), ESM4::PackageProcedure::Wander);
    EXPECT_EQ(ESM4::packageProcedure(ESM4::AIPackageType::UseItemAt), ESM4::PackageProcedure::UseItemAt);
    EXPECT_EQ(ESM4::packageProcedure(ESM4::AIPackageType::CastMagic), ESM4::PackageProcedure::CastMagic);
    EXPECT_EQ(ESM4::packageProcedure(ESM4::AIPackageType::Unknown), ESM4::PackageProcedure::None);
}

TEST(ESM4AIPhase, ResolvesRouteDoorAndActionInOrder)
{
    auto state = ESM4::beginPackagePhase(selection(ESM4::AIPackageType::Travel), {}, {});
    EXPECT_EQ(state.mPhase, ESM4::PackagePhase::Select);
    EXPECT_EQ(ESM4::advancePackagePhase(state, {}).mTo, ESM4::PackagePhase::Resolve);
    EXPECT_EQ(ESM4::advancePackagePhase(state, { 0, true }).mTo, ESM4::PackagePhase::Path);
    EXPECT_EQ(ESM4::advancePackagePhase(state, { 0, true, true, true, false, true }).mTo,
        ESM4::PackagePhase::Arrive);
    EXPECT_EQ(ESM4::advancePackagePhase(state, { 0, true, true, true, true, true, false, false, false }).mTo,
        ESM4::PackagePhase::Act);
    EXPECT_EQ(ESM4::advancePackagePhase(state, { 0, true, true, true, false, false, false, false, true }).mTo,
        ESM4::PackagePhase::Complete);
}

TEST(ESM4AIPhase, BoundsRepathAndKeepsM16BoundaryExplicit)
{
    auto state = ESM4::beginPackagePhase(selection(ESM4::AIPackageType::CastMagic), {}, {});
    state.mPhase = ESM4::PackagePhase::Act;
    const auto transition
        = ESM4::advancePackagePhase(state, { 0, true, true, true, false, false, false, false, false, true, false, true });
    EXPECT_EQ(transition.mTo, ESM4::PackagePhase::WaitingForM16Action);
    EXPECT_EQ(transition.mBoundary, ESM4::PhaseBoundary::WaitingForM16Action);

    state = ESM4::beginPackagePhase(selection(ESM4::AIPackageType::Travel), {}, {});
    state.mPhase = ESM4::PackagePhase::Path;
    state.mRepathAttempts = 8;
    EXPECT_EQ(ESM4::advancePackagePhase(state, { 0, true, false, false, false, false, false, false, false, false, false }).mTo,
        ESM4::PackagePhase::Stalled);
}

TEST(ESM4AIPhase, ServiceTravelWaitsAtTheDestinationForClosingTime)
{
    auto state = ESM4::beginPackagePhase(selection(ESM4::AIPackageType::Travel), {}, {});
    state.mPhase = ESM4::PackagePhase::Arrive;
    state.mDurationRemaining = 12.f;
    state.mWaitAtServiceLocation = true;

    EXPECT_EQ(ESM4::advancePackagePhase(state, {}).mTo, ESM4::PackagePhase::Wait);
    EXPECT_FALSE(state.mActionReserved);
    EXPECT_EQ(ESM4::advancePackagePhase(state, { .mElapsedSeconds = 3600.f }).mTo, ESM4::PackagePhase::Wait);
    EXPECT_EQ(ESM4::advancePackagePhase(state, { .mElapsedSeconds = 39600.f }).mTo, ESM4::PackagePhase::Complete);
}

TEST(ESM4AIPhase, PlayerGreetingCompletesFindWhenDialogueCloses)
{
    auto state = ESM4::beginPackagePhase(selection(ESM4::AIPackageType::Find), {}, {});
    state.mPhase = ESM4::PackagePhase::ReadyForDialogue;
    state.mBoundary = ESM4::PhaseBoundary::ReadyForDialogue;

    EXPECT_EQ(ESM4::advancePackagePhase(state, {}).mTo, ESM4::PackagePhase::ReadyForDialogue);
    const auto completed = ESM4::advancePackagePhase(state, { .mActionCompleted = true });
    EXPECT_EQ(completed.mTo, ESM4::PackagePhase::Complete);
    EXPECT_EQ(state.mBoundary, ESM4::PhaseBoundary::None);
}
