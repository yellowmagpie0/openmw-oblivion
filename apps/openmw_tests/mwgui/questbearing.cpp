#include "apps/openmw/mwgui/questbearing.hpp"

#include <numbers>

#include <gtest/gtest.h>

TEST(QuestBearing, SeparatesLocalLeadsAfterTheyDivergeAtASharedDoor)
{
    using MWGui::collectQuestMarkers;
    using MWGui::QuestMap;
    const auto room = ESM::RefId::stringRefId("room");
    const auto outside = ESM::RefId::stringRefId("outside");
    const MWWorld::QuestMarker door{ room, { 0, 50, 20 }, true };
    const MWWorld::QuestMarker here{ room, { 100, 0, 30 } };
    const MWWorld::QuestMarker east{ outside, { 100, 0, 30 } };
    const MWWorld::QuestMarker west{ outside, { -100, 0, 30 }, true };
    MWWorld::QuestObjective objective;
    objective.mDestinations = { { "East", door, east }, { "West", door, west },
        { "Inside", here, std::nullopt, true }, { "No route", std::nullopt, std::nullopt } };

    std::vector<MWWorld::QuestMarker> markers;
    collectQuestMarkers(markers, &objective, QuestMap::Local);
    ASSERT_EQ(markers.size(), 2u);
    EXPECT_EQ(markers[0].mPosition, here.mPosition);
    EXPECT_FALSE(markers[0].mThroughDoor);
    EXPECT_EQ(markers[1].mPosition, door.mPosition);
    EXPECT_TRUE(markers[1].mThroughDoor);

    collectQuestMarkers(markers, &objective, QuestMap::World);
    ASSERT_EQ(markers.size(), 2u);
    EXPECT_EQ(markers[0].mPosition, east.mPosition);
    EXPECT_EQ(markers[1].mPosition, west.mPosition);
    objective.mDestinations = { { "East", east, east }, { "West", west, west } };
    collectQuestMarkers(markers, &objective, QuestMap::Local);
    ASSERT_EQ(markers.size(), 2u);
    EXPECT_EQ(markers[0].mSpace, outside);
    EXPECT_EQ(markers[1].mSpace, outside);
    collectQuestMarkers(markers, nullptr, QuestMap::Local);
    EXPECT_TRUE(markers.empty());
}

TEST(QuestBearing, PrefersDirectGoalsAtTheSameLocationButSeparatesWorldspaces)
{
    MWWorld::QuestMarker exit{ ESM::RefId::stringRefId("exit"), { 1, 10, 0 }, true };
    auto target = exit;
    target.mThroughDoor = false;
    auto other = exit;
    other.mSpace = ESM::RefId::stringRefId("other");
    MWWorld::QuestObjective objective;
    objective.mDestinations = { { "Door", exit, exit }, { "Target", target, target }, { "Other", other, other } };
    std::vector<MWWorld::QuestMarker> markers;
    MWGui::collectQuestMarkers(markers, &objective, MWGui::QuestMap::World);
    ASSERT_EQ(markers.size(), 2u);
    EXPECT_FALSE(markers[0].mThroughDoor);
    EXPECT_TRUE(markers[1].mThroughDoor);
    objective.mDestinations.clear();
    MWGui::collectQuestMarkers(markers, &objective, MWGui::QuestMap::World);
    EXPECT_TRUE(markers.empty());
}

TEST(QuestBearing, TurnsClockwiseFromTheCurrentView)
{
    using MWGui::questBearing;
    constexpr float halfTurn = std::numbers::pi_v<float>;
    EXPECT_FLOAT_EQ(questBearing({ 0, 10 }, { 0, 1 }).value(), 0.f);
    EXPECT_FLOAT_EQ(questBearing({ 10, 0 }, { 0, 1 }).value(), halfTurn / 2);
    EXPECT_FLOAT_EQ(questBearing({ -10, 0 }, { 0, 1 }).value(), -halfTurn / 2);
    EXPECT_FLOAT_EQ(std::abs(questBearing({ 0, -10 }, { 0, 1 }).value()), halfTurn);
    EXPECT_FLOAT_EQ(questBearing({ -10, 0 }, { -1, 0 }).value(), 0.f);
    EXPECT_FLOAT_EQ(questBearing({ 0, 10 }, { -1, 0 }).value(), halfTurn / 2);
    EXPECT_FALSE(questBearing({ 0, 0 }, { 0, 1 }));
    EXPECT_FALSE(questBearing({ 0, 10 }, { 0, 0 }));
}

TEST(QuestBearing, FormatsHorizontalDistanceInMetresAndKilometres)
{
    const float metre = Constants::UnitsPerMeter;
    EXPECT_EQ(MWGui::questDistance({ 0, 0 }), "0 m");
    EXPECT_EQ(MWGui::questDistance({ 3 * metre, -4 * metre }), "5 m");
    EXPECT_EQ(MWGui::questDistance({ 999 * metre, 0 }), "999 m");
    EXPECT_EQ(MWGui::questDistance({ 1000 * metre, 0 }), "1.00 km");
    EXPECT_EQ(MWGui::questDistance({ -1500 * metre, 0 }), "1.50 km");
}
