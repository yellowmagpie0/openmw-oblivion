#include <games/oblivion/world/pathgrids.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
/*
  Copyright (C) 2026 OpenMW contributors

  This file is part of OpenMW.

  OpenMW is free software: you can redistribute it and/or modify it under the
  terms of the GNU General Public License version 3, or (at your option) any
  later version.
*/
#include <games/oblivion/mechanics/actors.hpp>
#include <gtest/gtest.h>
#include <components/esm4/actorvalueids.hpp>

#include <array>

#include "oblivionworldfixture.hpp"
#include "apps/openmw/mwclass/npc.hpp"
#include "games/oblivion/classes/oblivionnpc.hpp"
#include "apps/openmw/mwmechanics/movement.hpp"
#include "apps/openmw/mwmechanics/mechanicsmanagerimp.hpp"
#include "apps/openmw/mwworld/worldmodel.hpp"
#include "apps/openmw/mwworld/player.hpp"
#include <components/esm4/script.hpp>
#include "apps/openmw/mwworld/cellstore.hpp"
#include "games/oblivion/classes/esm4interactive.hpp"
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadrace.hpp>
#include <components/esm4/loadcell.hpp>
#include <components/esm4/loadachr.hpp>
#include <components/esm4/loadpack.hpp>
#include <components/esm4/loadrefr.hpp>
#include <components/esm4/loadstat.hpp>
#include <components/esm4/loadwrld.hpp>
#include "games/oblivion/mechanics/oblivionai.hpp"
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <components/esm4/loadpgrd.hpp>
#include <components/esm4/loadmgef.hpp>
#include <components/esm4/loadspel.hpp>

#include <components/esm4/aipackagedata.hpp>
#include <games/oblivion/rules/aiphase.hpp>
#include <games/oblivion/rules/aiselection.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>

#include <games/oblivion/mechanics/oblivionaidestination.hpp>
#include <games/oblivion/mechanics/oblivionaigait.hpp>
#include <games/oblivion/mechanics/obliviondoorstate.hpp>
#include <games/oblivion/mechanics/oblivionidle.hpp>
#include "games/oblivion/mechanics/oblivionpackageevents.hpp"

namespace
{
    using namespace ESM4;

    TEST(OblivionAiTest, AmbushGreetingWaitsForTargetInsideAuthoredLocation)
    {
        // Harrow's watch area inside Lake Arrius Caverns, package 01f16b.
        const osg::Vec3f location(2052.4993f, 544.7276f, -1.05f);
        const osg::Vec3f beforeGate(1178.f, 1026.f, -34.f);
        const osg::Vec3f beyondGate(1436.24f, 1023.91f, -34.f);
        EXPECT_FALSE(MWMechanics::oblivionAmbushGreetingInRange(beforeGate, location, 800));
        EXPECT_TRUE(MWMechanics::oblivionAmbushGreetingInRange(beyondGate, location, 800));
        EXPECT_TRUE(MWMechanics::oblivionAmbushGreetingInRange(beforeGate, std::nullopt, 800));
        EXPECT_TRUE(MWMechanics::oblivionAmbushGreetingInRange(beforeGate, location, 0));
    }

    TEST(OblivionAiTest, OptimisticDoorSearchRespectsDirectedWalksAndLandings)
    {
        using MWMechanics::oblivionRegionReachable;
        std::array<MWMechanics::OblivionDoorRegion, 5> regions;
        regions[0].mOutgoingWalk = { 1 };
        regions[1].mDoorLandings = { 0, 2 };
        regions[2].mOutgoingWalk = { 3 };
        regions[4].mDoorLandings = { 3 };
        EXPECT_TRUE(oblivionRegionReachable(regions, 0, 0));
        EXPECT_TRUE(oblivionRegionReachable(regions, 0, 3));
        EXPECT_FALSE(oblivionRegionReachable(regions, 3, 0));
        EXPECT_FALSE(oblivionRegionReachable(regions, 0, 4));
        regions[1].mDoorLandings.clear();
        EXPECT_FALSE(oblivionRegionReachable(regions, 0, 3));
    }

    TEST(OblivionAiTest, AlternateInteriorDoorApproachStaysNearArrivalAndOnItsSide)
    {
        const osg::Vec3f door(0.f, 0.f, 80.f);
        const osg::Vec3f arrival(0.f, 48.f, 0.f);
        using MWMechanics::oblivionLocalDoorApproach;
        EXPECT_TRUE(oblivionLocalDoorApproach({ -45.f, 150.f, 0.f }, door, arrival, 128.f));
        EXPECT_FALSE(oblivionLocalDoorApproach({ 0.f, -10.f, 0.f }, door, arrival, 128.f));
        EXPECT_FALSE(oblivionLocalDoorApproach({ 0.f, 48.f, 40.f }, door, arrival, 128.f));
        EXPECT_FALSE(oblivionLocalDoorApproach({ 0.f, 180.f, 0.f }, door, arrival, 128.f));
    }

    TEST(OblivionAiTest, TravelDoorCanApproachNearbyDropOnlyWithFallPermission)
    {
        ESM4::AIPackage travel;
        travel.mPackageType = ESM4::AIPackageType::Travel;
        const osg::Vec3f platform(-373.f, 3156.f, -640.f);
        const osg::Vec3f floor(-246.f, 3129.f, -832.f);
        using MWMechanics::oblivionTravelDropApproach;
        EXPECT_FALSE(oblivionTravelDropApproach(travel, platform, floor, 256.f));
        travel.mPackageFlags = ESM4::decodePackageFlags(0x483004);
        EXPECT_TRUE(oblivionTravelDropApproach(travel, platform, floor, 256.f));
        EXPECT_FALSE(oblivionTravelDropApproach(travel, floor, platform, 256.f));
        EXPECT_FALSE(oblivionTravelDropApproach(travel, platform, platform, 256.f));
        EXPECT_FALSE(oblivionTravelDropApproach(travel, platform, floor, 128.f));
        const osg::Vec3f farMarker(-14.f, 3213.f, -832.f);
        EXPECT_FALSE(oblivionTravelDropApproach(travel, platform, farMarker, 256.f));
        travel.mLocationData.mRadius = 150;
        EXPECT_TRUE(oblivionTravelDropApproach(travel, platform, farMarker, 256.f));
        EXPECT_FALSE(oblivionTravelDropApproach(travel, platform, farMarker, 128.f));
        EXPECT_FALSE(oblivionTravelDropApproach(travel, platform, { 100.f, 3156.f, -832.f }, 256.f));
        travel.mPackageType = ESM4::AIPackageType::Follow;
        EXPECT_FALSE(oblivionTravelDropApproach(travel, platform, floor, 256.f));
    }

    TEST(OblivionAiTest, AllowFallsPursuesBelowAnIsolatedPlatformWithoutNavigationPoints)
    {
        // Actual sanitized sewer standoff: assassin01774a on a disconnected
        // upper platform, Glenroy below; original package017d81 allows falls.
        const osg::Vec3f platform(3050.500f, 6786.964f, -991.999f);
        const osg::Vec3f target(3045.055f, 6766.681f, -1176.099f);
        const auto falls = ESM4::decodePackageFlags(0x81004);
        const auto step = [&](std::span<const osg::Vec3f> route, std::size_t cursor,
                              osg::Vec3f destination, ESM4::PackageFlags flags, bool visible) {
            return MWMechanics::oblivionResidentTargetStep(route, cursor, platform, destination, flags, visible);
        };
        EXPECT_EQ(step({}, 0, target, falls, true), target);
        const std::array route{platform};
        EXPECT_EQ(step(route, 1, target, falls, true), target);
        EXPECT_EQ(step(route, 0, target, {}, false), platform);
        EXPECT_FALSE(step({}, 0, target, {}, true));
        EXPECT_FALSE(step({}, 0, target, falls, false));
        EXPECT_FALSE(step({}, 0, platform, falls, true));
        EXPECT_FALSE(step({}, 0, platform + osg::Vec3f(0, 0, 100), falls, true));
        EXPECT_FALSE(step({}, 0, platform - osg::Vec3f(0, 0, 64), falls, true));
        EXPECT_TRUE(step({}, 0, platform - osg::Vec3f(0, 0, 65), falls, true));
    }

    ESM::FormKey key(std::uint32_t id)
    {
        return ESM::FormKey::content("m14-test.esm", id);
    }

    TEST(OblivionAiTest, AllowedDescentPreservesCompletedPartialRouteAcrossRepathTimer)
    {
        // Live instrumented navigation: the consumed prefix is projected back
        // onto the upper platform. Rebuilding it pulls the assassin away from
        // Glenroy every quarter second before the physical descent can finish.
        const osg::Vec3f position(3048.5f, 6807.65f, -990.97f);
        const osg::Vec3f destination(3046.709f, 6766.538f, -1176.361f);
        const std::array route{osg::Vec3f(3048.179f, 6834.f, -986.924f),
            osg::Vec3f(3046.709f, 6834.f, -986.924f)};
        const auto flags = ESM4::decodePackageFlags(0x81004);
        ASSERT_TRUE(MWMechanics::oblivionResidentTargetStep(
            route, route.size(), position, destination, flags, true));
        const auto target = key(0x32a16), cell = key(0x22288);
        const auto repath = [&](bool descending, osg::Vec3f nextDestination,
                                ESM::FormKey nextTarget, ESM::FormKey nextCell, float timer) {
            return MWMechanics::oblivionResidentTargetNeedsRepath(target, nextTarget,
                cell, nextCell, destination, nextDestination, timer, descending);
        };
        EXPECT_FALSE(repath(true, destination, target, cell, 0.f));
        EXPECT_FALSE(repath(true, destination + osg::Vec3f(.7f, 0, 0), target, cell, 0.f));
        EXPECT_TRUE(repath(false, destination, target, cell, 0.f));
        EXPECT_FALSE(repath(false, destination, target, cell, .1f));
        EXPECT_TRUE(repath(true, destination + osg::Vec3f(65, 0, 0), target, cell, .1f));
        EXPECT_TRUE(repath(true, destination, key(0x32a17), cell, .1f));
        EXPECT_TRUE(repath(true, destination, target, key(0x22282), .1f));
    }

    TEST(OblivionAiTest, CompletedPartialApproachCanFinishAnOccludedAllowedDrop)
    {
        // Original-new-game06: assassin0178c3 consumes this projected prefix
        // and remains still above Glenroy. The original grid has no connected
        // route from node274 to64; package0178e2 permits physical falls.
        const osg::Vec3f position(-372.854248f, 3159.95801f, -638.980469f);
        const osg::Vec3f destination(22.0826473f, 2557.44336f, -703.f);
        const std::array route{osg::Vec3f(-372.854279f, 3159.95801f, -634.998169f),
            osg::Vec3f(-373.f, 3156.f, -634.998169f)};
        const auto flags = ESM4::decodePackageFlags(0x483004);
        const auto step = MWMechanics::oblivionResidentTargetStep(
            route, route.size(), position, destination, flags, false);
        ASSERT_TRUE(step);
        EXPECT_EQ(*step, destination);
        // Actual recovery01 repeatedly reaches this lower position, then
        // rebuilds the upper prefix: only59units remain, so the waypoint's
        // 64-unit height tolerance must not terminate the physical descent.
        const osg::Vec3f descending(-314.632263f, 3096.581543f, -643.925293f);
        const auto descendingStep = MWMechanics::oblivionResidentTargetStep(
            route, route.size(), descending, destination, flags, false);
        ASSERT_TRUE(descendingStep);
        EXPECT_EQ(*descendingStep, destination);
        EXPECT_FALSE(MWMechanics::oblivionResidentTargetNeedsRepath(
            key(0x32a16), key(0x32a16), key(0x1fbb9), key(0x1fbb9),
            destination, destination, 0.f, descendingStep.has_value()));
        // A reload may rebuild the same prefix. Consume real route points
        // before the final approach; no saved visibility history is required.
        EXPECT_EQ(MWMechanics::oblivionResidentTargetStep(
            route, 0, position, destination, flags, false), route.front());
        EXPECT_FALSE(MWMechanics::oblivionResidentTargetStep(
            {}, 0, position, destination, flags, false));
        EXPECT_FALSE(MWMechanics::oblivionResidentTargetStep(
            route, route.size(), position, destination, {}, false));
        EXPECT_FALSE(MWMechanics::oblivionResidentTargetStep(
            route, route.size(), position, position, flags, false));
        EXPECT_FALSE(MWMechanics::oblivionResidentTargetStep(
            route, route.size(), position, position - osg::Vec3f(0, 0, 16), flags, false));
    }

    PackageCandidate candidate(std::uint32_t id, AIPackageType type, std::size_t listIndex)
    {
        PackageCandidate result;
        result.mKey = key(id);
        result.mType = type;
        result.mListIndex = listIndex;
        result.mSchedule.mStartHour = -1;
        result.mSchedule.mDuration = 0;
        return result;
    }

    TEST(OblivionAiTest, LastPathgridNodeDoesNotReplaceTheActualDestination)
    {
        // The failing Telepe save had consumed the last node but remained
        // about 178 units from its follow destination. Repeated waiting and
        // reload cannot repair an arrival that was declared prematurely.
        const osg::Vec3f lastNodePosition(-673.5923f, 236.0759f, -158.1195f);
        const osg::Vec3f destination(-496.0045f, 241.5149f, -147.3725f);
        EXPECT_FALSE(MWMechanics::oblivionDestinationReached(key(1), lastNodePosition, key(1), destination, 64.f));
        EXPECT_TRUE(MWMechanics::oblivionRouteTailWithinDirectApproach(lastNodePosition, destination, 256.f));
        EXPECT_TRUE(MWMechanics::oblivionRouteTailWithinDirectApproach(
            osg::Vec3f(454.466f, -40.6367f, -60.102f),
            osg::Vec3f(539.108f, -14.8854f, -102.f), 256.f));
        EXPECT_FALSE(MWMechanics::oblivionRouteTailWithinDirectApproach(
            destination + osg::Vec3f(257.f, 0.f, 0.f), destination, 256.f));
        EXPECT_TRUE(MWMechanics::oblivionDestinationReached(
            key(1), destination + osg::Vec3f(64.f, 0.f, 0.f), key(1), destination, 64.f));
        EXPECT_FALSE(MWMechanics::oblivionDestinationReached(
            key(1), destination + osg::Vec3f(65.f, 0.f, 0.f), key(1), destination, 64.f));
        EXPECT_FALSE(MWMechanics::oblivionDestinationReached(key(1), destination, key(2), destination, 64.f));
        EXPECT_FALSE(MWMechanics::oblivionDestinationReached({}, destination, {}, destination, 64.f));
        EXPECT_FALSE(MWMechanics::oblivionDestinationReached(key(1), destination, key(1), destination, -1.f));
    }

    TEST(OblivionAiTest, ReadingChairCanBeReachedFromTheFloorBesideItsRaisedOrigin)
    {
        const osg::Vec3f chair(-322.53f, -144.99f, -176.80f);
        const osg::Vec3f floor(-270.46f, -156.51f, -219.93f);
        const auto use = ESM4::AIPackageType::UseItemAt;
        EXPECT_TRUE(MWMechanics::oblivionDestinationReached(key(1), floor, key(1), chair, 64.f, use, 64.f));
        EXPECT_FALSE(MWMechanics::oblivionDestinationReached(key(2), floor, key(1), chair, 64.f, use, 64.f));
        EXPECT_FALSE(MWMechanics::oblivionDestinationReached(key(1), floor, key(1), chair, 64.f, use));
        EXPECT_FALSE(MWMechanics::oblivionDestinationReached(
            key(1), chair + osg::Vec3f(0, 0, 80), key(1), chair, 64.f, use, 64.f));
    }

    TEST(OblivionAiTest, CourierCanDeliverFromBesideTheBarrelOnTheSameFloor)
    {
        const auto escort = ESM4::AIPackageType::Escort;
        const osg::Vec3f barrel(-185839.92f, -27627.81f, 295.42f);
        const osg::Vec3f feet(-185883.13f, -27664.47f, 256.17f);
        EXPECT_TRUE(MWMechanics::oblivionDestinationReached(key(1), feet, key(1), barrel, 64.f, escort, 64.f));
        EXPECT_FALSE(MWMechanics::oblivionDestinationReached(key(1), feet, key(1), barrel, 64.f, escort));
        EXPECT_FALSE(MWMechanics::oblivionDestinationReached(key(2), feet, key(1), barrel, 64.f, escort, 64.f));
        EXPECT_FALSE(MWMechanics::oblivionDestinationReached(
            key(1), barrel + osg::Vec3f(0, 0, 65), key(1), barrel, 64.f, escort, 64.f));
    }

    TEST(OblivionAiTest, SleeperCanUseTheBedFromItsEdgeOnTheSameFloor)
    {
        const auto sleep = ESM4::AIPackageType::Sleep;
        const osg::Vec3f bed(232, 959, -543);
        const osg::Vec3f beside(233, 1029, -574);
        EXPECT_TRUE(MWMechanics::oblivionDestinationReached(key(1), beside, key(1), bed, 64.f, sleep));
        EXPECT_FALSE(MWMechanics::oblivionDestinationReached(key(1), beside, key(2), bed, 64.f, sleep));
        EXPECT_FALSE(MWMechanics::oblivionDestinationReached(key(1), bed + osg::Vec3f(0, 0, 110),
            key(1), bed, 64.f, sleep));
    }

    TEST(OblivionAiTest, PathgridCornerRequiresHorizontalArrivalDespiteAuthoredHeightOffset)
    {
        // Original tutorial PGRD entry0; the saved Emperor had already
        // skipped it and was steering into the right doorway edge toward4.
        const osg::Vec3f corner(658.1373f, 1274.1932f, -466.f);
        EXPECT_FALSE(MWMechanics::oblivionPathgridWaypointReached(
            osg::Vec3f(710.921f, 1238.907f, -441.686f), corner));
        EXPECT_TRUE(MWMechanics::oblivionPathgridWaypointReached(
            osg::Vec3f(658.f, 1274.f, -448.f), corner));
        EXPECT_TRUE(MWMechanics::oblivionPathgridWaypointReached(corner + osg::Vec3f(16.f, 0.f, 64.f), corner));
        EXPECT_FALSE(MWMechanics::oblivionPathgridWaypointReached(corner + osg::Vec3f(17.f, 0.f, 0.f), corner));
        EXPECT_FALSE(MWMechanics::oblivionPathgridWaypointReached(corner + osg::Vec3f(0.f, 0.f, 65.f), corner));
    }

    TEST(OblivionAiTest, SwimmingCanPassAboveASubmergedPathgridNode)
    {
        const osg::Vec3f surface(28197, 89310, -110);
        const osg::Vec3f bottom(28160, 89344, -280);
        EXPECT_TRUE(MWMechanics::oblivionPathgridWaypointReached(surface, bottom, true));
        EXPECT_FALSE(MWMechanics::oblivionPathgridWaypointReached(surface, bottom));
        EXPECT_FALSE(MWMechanics::oblivionPathgridWaypointReached(bottom, surface, true));
        EXPECT_FALSE(MWMechanics::oblivionPathgridWaypointReached(surface, bottom - osg::Vec3f(64, 0, 0), true));
    }

    TEST(OblivionAiTest, NativePlayerReferenceAliasesRuntimePlayerButNotNpcBase)
    {
        const auto player = ESM::FormKey::dynamic("player", 1);
        EXPECT_EQ(ESM4::runtimeReferenceKey(ESM::FormKey::content("Oblivion.esm", 0x14)), player);
        EXPECT_EQ(ESM4::runtimeReferenceKey(player), player);
        for (const auto& other : { ESM::FormKey{}, ESM::FormKey::content("Oblivion.esm", 7),
                 ESM::FormKey::content("another.esp", 0x14), ESM::FormKey::dynamic("npc", 0x14) })
        {
            EXPECT_EQ(ESM4::runtimeReferenceKey(other), other);
            EXPECT_NE(ESM4::runtimeReferenceKey(other), player);
        }
    }

    TEST(OblivionAiTest, TravelHonorsAuthoredRadiusWithoutChangingOtherPackageArrival)
    {
        const osg::Vec3f destination(800.f, -100.f, -100.f);
        for (const float radius : { 120.f, 512.f })
        {
            EXPECT_TRUE(MWMechanics::oblivionDestinationReached(key(1),
                destination + osg::Vec3f(radius, 0.f, 0.f), key(1), destination, 64.f,
                AIPackageType::Travel, radius));
            EXPECT_FALSE(MWMechanics::oblivionDestinationReached(key(1),
                destination + osg::Vec3f(radius + 1.f, 0.f, 0.f), key(1), destination, 64.f,
                AIPackageType::Travel, radius));
            EXPECT_FALSE(MWMechanics::oblivionDestinationReached(key(1),
                destination + osg::Vec3f(radius, 0.f, 0.f), key(1), destination, 64.f,
                AIPackageType::Follow, radius));
        }
        EXPECT_FALSE(MWMechanics::oblivionDestinationReached(
            key(1), destination, key(2), destination, 64.f, AIPackageType::Travel, 120.f));
        EXPECT_FALSE(MWMechanics::oblivionDestinationReached(
            key(1), destination, key(1), destination, 64.f, AIPackageType::Travel, -1.f));
    }

    TEST(OblivionAiTest, TravelRadiusCanStraddleExteriorCellsInTheSameWorldspace)
    {
        const osg::Vec3f destination(28633, 62589, 51296);
        const osg::Vec3f actor(28674, 62632, 51296);
        EXPECT_TRUE(MWMechanics::oblivionDestinationReached(
            key(2), actor, key(1), destination, 64.f, AIPackageType::Travel, 120.f, true));
        EXPECT_FALSE(MWMechanics::oblivionDestinationReached(
            key(2), actor, key(1), destination, 64.f, AIPackageType::Travel, 120.f));
        EXPECT_FALSE(MWMechanics::oblivionDestinationReached(
            key(2), actor, key(1), destination, 64.f, AIPackageType::Travel, 0.f, true));
        EXPECT_FALSE(MWMechanics::oblivionDestinationReached(
            key(2), actor + osg::Vec3f(120, 0, 0), key(1), destination, 64.f, AIPackageType::Travel, 120.f, true));
        EXPECT_FALSE(MWMechanics::oblivionDestinationReached(
            key(2), actor + osg::Vec3f(0, 0, 65), key(1), destination, 64.f, AIPackageType::Travel, 120.f, true));
    }

    TEST(OblivionAiTest, DinersCanStopWithinTheirSharedRoomOnTheSameFloor)
    {
        const osg::Vec3f marker(121, 187, -175);
        const auto reached = [&](const ESM::FormKey& cell, const osg::Vec3f& offset, float radius) {
            return MWMechanics::oblivionDestinationReached(cell, marker + offset, key(1), marker,
                64.f, AIPackageType::Eat, radius);
        };
        EXPECT_TRUE(reached(key(1), { 300, 400, 5 }, 500));
        EXPECT_FALSE(reached(key(1), { 301, 400, 5 }, 500));
        EXPECT_FALSE(reached(key(1), { 0, 0, 128 }, 500));
        EXPECT_FALSE(reached(key(2), {}, 500));
        EXPECT_FALSE(reached(key(1), { 150, 0, 0 }, 0));
    }

    TEST(OblivionAiTest, TravelArrivalSeparatesStandingSlotFromVerticalMarkerOffset)
    {
        const osg::Vec3f destination(230.50577f, -91.31252f, -32.12009f);
        const osg::Vec3f premature(198.19360f, -41.13493f, -31.f);
        EXPECT_TRUE(MWMechanics::oblivionDestinationReached(key(1), premature, key(1), destination, 64.f));
        EXPECT_FALSE(MWMechanics::oblivionDestinationReached(
            key(1), premature, key(1), destination, 64.f, AIPackageType::Travel));
        for (const float vertical : { -64.f, 0.f, 64.f })
            EXPECT_TRUE(MWMechanics::oblivionDestinationReached(key(1),
                destination + osg::Vec3f(16.f, 0.f, vertical), key(1), destination, 64.f, AIPackageType::Travel));
        for (const auto offset : { osg::Vec3f(17.f, 0.f, 0.f), osg::Vec3f(0.f, 17.f, 0.f),
                 osg::Vec3f(0.f, 0.f, 65.f), osg::Vec3f(16.f, 16.f, 0.f) })
            EXPECT_FALSE(MWMechanics::oblivionDestinationReached(
                key(1), destination + offset, key(1), destination, 64.f, AIPackageType::Travel));
        EXPECT_FALSE(MWMechanics::oblivionDestinationReached(
            key(1), destination, key(2), destination, 64.f, AIPackageType::Travel));
        EXPECT_FALSE(MWMechanics::oblivionDestinationReached(
            {}, destination, {}, destination, 64.f, AIPackageType::Travel));
        EXPECT_FALSE(MWMechanics::oblivionDestinationReached(
            key(1), destination, key(1), destination, -1.f, AIPackageType::Travel));
    }

    TEST(OblivionAiTest, FollowCompletesWhenItsTargetReachesTheAuthoredDestination)
    {
        const osg::Vec3f destination(686.59314f, 80.28291f, -111.98434f);
        const osg::Vec3f targetAtDestination(755.79565f, 80.77766f, -100.87106f);
        EXPECT_TRUE(MWMechanics::oblivionFollowDestinationReached(
            key(1), targetAtDestination, key(1), destination, 70));
        EXPECT_FALSE(MWMechanics::oblivionFollowDestinationReached(
            key(1), targetAtDestination + osg::Vec3f(1.f, 0.f, 0.f), key(1), destination, 70));
        EXPECT_FALSE(MWMechanics::oblivionFollowDestinationReached(
            key(1), targetAtDestination, key(2), destination, 70));
        EXPECT_FALSE(MWMechanics::oblivionFollowDestinationReached(
            key(1), targetAtDestination, key(1), destination, -1));

        PackageSelection selection;
        selection.mSource = PackageSource::Base;
        selection.mPackage = key(10);
        selection.mType = AIPackageType::Follow;
        PackagePhaseState state = beginPackagePhase(selection, key(100), key(101));
        state.mPhase = PackagePhase::Wait;
        state.mDurationRemaining = 1.f;
        PackagePhaseInput input;
        input.mActionCompleted = MWMechanics::oblivionFollowDestinationReached(
            key(1), targetAtDestination, key(1), destination, 70);
        EXPECT_EQ(advancePackagePhase(state, input).mTo, PackagePhase::Complete);
    }

    TEST(OblivionAiTest, DoorRecoveryRequiresAnIdentifiedDoorInterruption)
    {
        RuntimeActorAiState state;
        state.mPhase = PackagePhase::Interrupted;
        state.mDoor = key(1);
        for (const auto* reason : { "door-unavailable", "door-locked" })
        {
            state.mInterruptionReason = reason;
            EXPECT_TRUE(MWMechanics::isOblivionDoorInterruption(state));
        }
        state.mDoor = {};
        EXPECT_FALSE(MWMechanics::isOblivionDoorInterruption(state));
        state.mDoor = key(1);
        state.mInterruptionReason = "target-unresolved";
        EXPECT_FALSE(MWMechanics::isOblivionDoorInterruption(state));
        state.mInterruptionReason = "door-unavailable";
        for (const auto phase : { PackagePhase::Path, PackagePhase::Door, PackagePhase::Stalled, PackagePhase::Complete })
        {
            state.mPhase = phase;
            EXPECT_FALSE(MWMechanics::isOblivionDoorInterruption(state));
        }
    }

    TEST(OblivionAiTest, DoorAvailabilityUsesResidentThenSavedThenAuthoredState)
    {
        using MWMechanics::OblivionDoorState;
        using MWMechanics::resolveOblivionDoorState;
        const OblivionDoorState authored{ false, true, ESM::RefId(ESM::FormId{ 10, 0 }), key(20) };
        EXPECT_FALSE(resolveOblivionDoorState(authored, nullptr, std::nullopt).mAvailable);
        EXPECT_TRUE(resolveOblivionDoorState(authored, nullptr, std::nullopt).mLocked);

        RuntimeReferenceState saved;
        saved.mEnabled = true;
        saved.mLockLevel = 0;
        const auto enabled = resolveOblivionDoorState(authored, &saved, std::nullopt);
        EXPECT_TRUE(enabled.mAvailable);
        EXPECT_FALSE(enabled.mLocked);
        EXPECT_EQ(enabled.mKey, authored.mKey);
        EXPECT_TRUE(enabled.mOwner.isNull());
        saved.mDeleted = true;
        EXPECT_FALSE(resolveOblivionDoorState(authored, &saved, std::nullopt).mAvailable);
        saved.mDeleted = false;
        saved.mEnabled = false;
        saved.mLockLevel = 50;
        saved.mOwner = key(30);
        const auto disabled = resolveOblivionDoorState(authored, &saved, std::nullopt);
        EXPECT_FALSE(disabled.mAvailable);
        EXPECT_TRUE(disabled.mLocked);
        EXPECT_EQ(disabled.mOwner, key(30));

        OblivionDoorState resident{ true, false, {}, {} };
        const auto live = resolveOblivionDoorState(authored, &saved, resident);
        EXPECT_TRUE(live.mAvailable);
        EXPECT_FALSE(live.mLocked);
        EXPECT_TRUE(live.mKey.empty());
        EXPECT_TRUE(live.mOwner.isNull());
        saved.mEnabled = true;
        resident.mAvailable = false;
        EXPECT_FALSE(resolveOblivionDoorState(authored, &saved, resident).mAvailable);
        saved.mCustomState["locked"] = false;
        EXPECT_FALSE(resolveOblivionDoorState(authored, &saved, std::nullopt).mLocked);
        saved.mLockLevel = 0;
        saved.mCustomState["locked"] = true;
        EXPECT_TRUE(resolveOblivionDoorState(authored, &saved, std::nullopt).mLocked);
        saved.mCustomState["locked"] = std::int64_t(1);
        EXPECT_THROW(resolveOblivionDoorState(authored, &saved, std::nullopt), std::runtime_error);
        // A stale snapshot cannot override or invalidate resident state.
        EXPECT_FALSE(resolveOblivionDoorState(authored, &saved, resident).mAvailable);
    }

    TEST(OblivionAiTest, NativeDoorOpenStateUsesDistinctQueryAndCommandValues)
    {
        using MWWorld::DoorState;
        EXPECT_EQ(MWMechanics::oblivionDoorOpenState(DoorState::Idle, 0.f, 0.f), 3);
        EXPECT_EQ(MWMechanics::oblivionDoorOpenState(DoorState::Idle, 1.f, 0.f), 1);
        EXPECT_EQ(MWMechanics::oblivionDoorOpenState(DoorState::Opening, 0.f, 0.f), 2);
        EXPECT_EQ(MWMechanics::oblivionDoorOpenState(DoorState::Closing, 1.f, 0.f), 4);
        for (const auto request : { -1, 0, 1, 2 })
        {
            EXPECT_EQ(MWMechanics::ScriptDoor::needsTransition(request, 1), request == 0);
            EXPECT_EQ(MWMechanics::ScriptDoor::needsTransition(request, 2), request == 0);
            EXPECT_EQ(MWMechanics::ScriptDoor::needsTransition(request, 3), request != 0);
            EXPECT_EQ(MWMechanics::ScriptDoor::needsTransition(request, 4), request != 0);
        }
        EXPECT_EQ(MWMechanics::oblivionDoorTransition(0), DoorState::Closing);
        EXPECT_EQ(MWMechanics::oblivionDoorTransition(1), DoorState::Opening);
        EXPECT_EQ(MWMechanics::oblivionDoorTransition(-1), DoorState::Opening);
        EXPECT_EQ(MWMechanics::oblivionDoorTransition(2), DoorState::Opening);
        EXPECT_EQ(MWMechanics::oblivionDoorTransition(3), DoorState::Opening);
    }

    TEST(OblivionAiTest, ResidentPackageActorsObserveSharedPhysicalDoorTransitions)
    {
        RuntimeActorAiState observer;
        observer.mActor = key(1);
        observer.mCell = key(10);
        observer.mPackage = key(20);
        observer.mTier = ProcessTier::High;
        EXPECT_TRUE(MWMechanics::observesOblivionPhysicalDoorTransition(
            observer, key(2), key(10)));

        observer.mActor = key(2);
        EXPECT_FALSE(MWMechanics::observesOblivionPhysicalDoorTransition(
            observer, key(2), key(10)));
        observer.mActor = key(1);
        observer.mTier = ProcessTier::Low;
        EXPECT_FALSE(MWMechanics::observesOblivionPhysicalDoorTransition(
            observer, key(2), key(10)));
        observer.mTier = ProcessTier::High;
        observer.mPackage = {};
        EXPECT_FALSE(MWMechanics::observesOblivionPhysicalDoorTransition(
            observer, key(2), key(10)));
        observer.mPackage = key(20);
        EXPECT_FALSE(MWMechanics::observesOblivionPhysicalDoorTransition(
            observer, key(2), key(11)));
    }

    TEST(OblivionAiTest, NativeIdleAnimationMustBelongToTheActorsSkeletonFamily)
    {
        IdleAnimation idle;
        idle.mModel = "Characters\\_Male\\IdleAnims\\FollowMe.kf";
        idle.mAnimationGroup = 4;
        EXPECT_EQ(MWMechanics::oblivionIdleAnimationGroup(idle, "meshes/characters/_male/skeleton.nif"),
            std::optional<std::string>("followme"));
        EXPECT_EQ(MWMechanics::oblivionPickIdleAnimationGroup(
                      idle, "meshes/characters/_male/skeleton.nif"),
            std::optional<std::string>("followme"));
        EXPECT_FALSE(MWMechanics::oblivionIdleAnimationGroup(
            idle, "meshes/creatures/horse/skeleton.nif"));

        idle.mAnimationGroup = 5;
        EXPECT_FALSE(MWMechanics::oblivionPickIdleAnimationGroup(
            idle, "meshes/characters/_male/skeleton.nif"));
        idle.mModel = "Characters\\_Male\\IdleAnims";
        EXPECT_FALSE(MWMechanics::oblivionIdleAnimationGroup(
            idle, "meshes/characters/_male/skeleton.nif"));
    }

    TEST(OblivionAiTest, PackageDoneRecordsOnlyNewCompletionsAndPreservesCallbackSave)
    {
        MWMechanics::OblivionPackageDoneQueue queue;
        queue.record(PackagePhase::Act, PackagePhase::Complete, key(1), key(10));
        queue.record(PackagePhase::Wait, PackagePhase::Complete, key(2), key(20));
        queue.record(PackagePhase::Complete, PackagePhase::Complete, key(2), key(20));
        queue.record(PackagePhase::Path, PackagePhase::Interrupted, key(3), key(30));
        queue.record(PackagePhase::Path, PackagePhase::Stalled, key(3), key(30));
        queue.record(PackagePhase::Act, PackagePhase::Complete, key(3), {});
        std::vector<RuntimePackageDoneEvent> saved;
        std::vector<RuntimePackageDoneEvent> delivered;
        queue.dispatch([&](const auto& event) {
            delivered.push_back(event);
            if (event.mActor == key(1))
                saved = queue.capture();
            queue.dispatch([&](const auto&) { FAIL() << "Reentrant dispatch"; });
        });
        ASSERT_EQ(delivered.size(), 2u);
        EXPECT_EQ(delivered[0].mPackage, key(10));
        ASSERT_EQ(saved.size(), 1u);
        EXPECT_EQ(saved.front().mActor, key(2));
        EXPECT_TRUE(queue.capture().empty());
        queue.restore(saved);
        queue.dispatch([&](const auto& event) { EXPECT_EQ(event, delivered[1]); });
        queue.dispatch([&](const auto&) { FAIL() << "Completion repeated"; });
    }

    TEST(OblivionAiTest, CompletedPackageRemainsTerminalWhenEvaluationSelectsTheSameWinner)
    {
        RuntimeActorAiState state;
        state.mSource = PackageSource::Base;
        state.mPackage = key(10);
        state.mPackageType = AIPackageType::Travel;
        state.mPhase = PackagePhase::Complete;

        PackageSelection selection;
        selection.mSource = PackageSource::Base;
        selection.mPackage = key(10);
        selection.mType = AIPackageType::Travel;
        EXPECT_TRUE(MWMechanics::oblivionPackageSelectionMatches(state, std::nullopt, selection, {}));

        selection.mPackage = key(11);
        EXPECT_FALSE(MWMechanics::oblivionPackageSelectionMatches(state, std::nullopt, selection, {}));
    }

    TEST(OblivionAiTest, PackageDoneDefersCallbackGeneratedEventsAndStopsAtReload)
    {
        MWMechanics::OblivionPackageDoneQueue queue;
        queue.record(PackagePhase::Act, PackagePhase::Complete, key(1), key(10));
        queue.dispatch([&](const auto&) {
            queue.record(PackagePhase::Act, PackagePhase::Complete, key(2), key(20));
        });
        ASSERT_EQ(queue.capture().size(), 1u);
        EXPECT_EQ(queue.capture().front().mActor, key(2));
        queue.record(PackagePhase::Act, PackagePhase::Complete, key(3), key(30));
        const std::vector<RuntimePackageDoneEvent> restored{ { key(4), key(40) } };
        unsigned count = 0;
        queue.dispatch([&](const auto&) { ++count; queue.restore(restored); });
        EXPECT_EQ(count, 1u);
        EXPECT_EQ(queue.capture(), restored);
        EXPECT_THROW(queue.dispatch([](const auto&) { throw std::runtime_error("callback"); }), std::runtime_error);
        queue.record(PackagePhase::Act, PackagePhase::Complete, key(5), key(50));
        queue.dispatch([&](const auto& event) { EXPECT_EQ(event.mActor, key(5)); });
        EXPECT_TRUE(queue.capture().empty());
    }

    TEST(OblivionAiTest, OverlayInvalidatesOnlyAffectedActiveRoutesIncludingForeignGraphs)
    {
        const std::array<PathgridNodeKey, 2> route{ PathgridNodeKey{ key(100), 0 }, { key(101), 1 } };
        EXPECT_TRUE(MWMechanics::oblivionRouteAffectedByOverlay(PackagePhase::Path, key(100), route, { key(100) }));
        EXPECT_TRUE(MWMechanics::oblivionRouteAffectedByOverlay(PackagePhase::Path, key(100), route, { key(101) }));
        EXPECT_FALSE(MWMechanics::oblivionRouteAffectedByOverlay(PackagePhase::Path, key(100), route, { key(102) }));
        EXPECT_TRUE(MWMechanics::oblivionRouteAffectedByOverlay(PackagePhase::Path, key(100), {}, { key(100) }));
        for (const auto phase : { PackagePhase::Wait, PackagePhase::Act, PackagePhase::Door,
                 PackagePhase::Complete, PackagePhase::Interrupted, PackagePhase::Stalled })
            EXPECT_FALSE(MWMechanics::oblivionRouteAffectedByOverlay(phase, key(100), route, { key(100), key(101) }));
    }

    TEST(OblivionAiTest, MovingDestinationAccumulatesSubThresholdMotion)
    {
        RuntimeActorAiState state;
        ASSERT_TRUE(MWMechanics::updateOblivionMovingDestination(state, key(100), { 0.f, 0.f, 0.f }));
        for (int step = 1; step <= 96; ++step)
        {
            EXPECT_FALSE(MWMechanics::updateOblivionMovingDestination(
                state, key(100), { static_cast<float>(step), 0.f, 0.f }));
            EXPECT_FLOAT_EQ(state.mDestinationPosition.pos[0], 0.f);
        }
        EXPECT_TRUE(MWMechanics::updateOblivionMovingDestination(state, key(100), { 97.f, 0.f, 0.f }));
        EXPECT_FLOAT_EQ(state.mDestinationPosition.pos[0], 97.f);
        EXPECT_FALSE(MWMechanics::updateOblivionMovingDestination(state, key(100), { 98.f, 0.f, 0.f }));
    }

    TEST(OblivionAiTest, AbstractPositionSurvivesUnchangedResidentPositionButNotExternalMoves)
    {
        const osg::Vec3f origin(0.f, 0.f, 0.f);
        // The logical cell is deliberately not an input: crossing a PGRI edge
        // must not be undone merely because the resident Ptr is still behind.
        EXPECT_TRUE(MWMechanics::preserveOblivionAbstractPosition(true, true, key(1), key(1), origin, origin));
        EXPECT_TRUE(MWMechanics::preserveOblivionAbstractPosition(true, false, key(1), {}, origin, origin));
        EXPECT_FALSE(MWMechanics::preserveOblivionAbstractPosition(false, false, key(1), {}, origin, origin));
        EXPECT_FALSE(MWMechanics::preserveOblivionAbstractPosition(true, true, key(2), key(1), origin, origin));
        EXPECT_FALSE(MWMechanics::preserveOblivionAbstractPosition(
            true, true, key(1), key(1), { 65.f, 0.f, 0.f }, origin));
    }

    TEST(OblivionAiTest, MovingDestinationUsesPersistedIntentAcrossTiersAndReload)
    {
        RuntimeActorAiState state;
        state.mActor = key(10);
        state.mBase = key(11);
        state.mCell = key(100);
        ASSERT_TRUE(MWMechanics::updateOblivionMovingDestination(state, key(100), { 0.f, 0.f, 0.f }));
        EXPECT_FALSE(MWMechanics::updateOblivionMovingDestination(state, key(100), { 60.f, 0.f, 0.f }));
        RuntimeState save;
        save.mPlayer.mReference = key(1);
        save.mPlayer.mCell = key(100);
        save.mPlayer.mRace = key(2);
        save.mPlayer.mClass = key(3);
        save.mActorAi.push_back(state);
        RuntimeState loaded = RuntimeState::deserializeBinary(save.serializeBinary());
        ASSERT_EQ(loaded.mActorAi.size(), 1u);
        RuntimeActorAiState& restored = loaded.mActorAi.front();
        restored.mTier = ProcessTier::Low;
        EXPECT_TRUE(MWMechanics::updateOblivionMovingDestination(restored, key(100), { 100.f, 0.f, 0.f }));
        EXPECT_TRUE(MWMechanics::updateOblivionMovingDestination(restored, key(101), { 100.f, 0.f, 0.f }));
        EXPECT_EQ(restored.mDestinationCell, key(101));
    }

    TEST(OblivionAiTest, FollowersRunToRecoverPackageSpacing)
    {
        for (const auto type : { AIPackageType::Follow, AIPackageType::Accompany })
        {
            EXPECT_FALSE(MWMechanics::oblivionPackageShouldRun(type, {}, 300.f, 300.f * 300.f, false));
            EXPECT_FALSE(MWMechanics::oblivionPackageShouldRun(type, {}, 300.f, 396.f * 396.f, false));
            EXPECT_TRUE(MWMechanics::oblivionPackageShouldRun(type, {}, 300.f, 397.f * 397.f, false));
            EXPECT_TRUE(MWMechanics::oblivionPackageShouldRun(type, {}, 300.f, 0.f, true));
            EXPECT_FALSE(MWMechanics::oblivionPackageShouldRun(type, {}, 300.f, std::nullopt, false));
            EXPECT_FALSE(MWMechanics::oblivionPackageShouldRun(type, {}, 0.f, 224.f * 224.f, false));
            EXPECT_TRUE(MWMechanics::oblivionPackageShouldRun(type, {}, 0.f, 225.f * 225.f, false));
        }
    }

    TEST(OblivionAiTest, CatchUpAndTravelHonorAuthoredGaitFlags)
    {
        const auto run = decodePackageFlags(static_cast<std::uint32_t>(PackageFlag::AlwaysRun));
        const auto sneak = decodePackageFlags(run.mRaw | static_cast<std::uint32_t>(PackageFlag::AlwaysSneak));
        for (const auto type : { AIPackageType::Follow, AIPackageType::Accompany, AIPackageType::Travel,
                 AIPackageType::Wander, AIPackageType::Escort, AIPackageType::FleeNotCombat, AIPackageType::Pursue })
        {
            EXPECT_FALSE(MWMechanics::oblivionPackageShouldRun(type, sneak, 0.f, 1000000.f, true));
            EXPECT_TRUE(MWMechanics::oblivionPackageShouldRun(type, run, 0.f, 0.f, false));
        }
        EXPECT_FALSE(MWMechanics::oblivionPackageShouldRun(AIPackageType::Escort, {}, 0.f, 1000000.f, true));
        EXPECT_FALSE(MWMechanics::oblivionPackageShouldRun(AIPackageType::Wander, {}, 0.f, 1000000.f, true));
        EXPECT_FALSE(MWMechanics::oblivionPackageShouldRun(AIPackageType::Travel, {}, 0.f, std::nullopt, false));
        EXPECT_TRUE(MWMechanics::oblivionPackageShouldRun(AIPackageType::Pursue, {}, 0.f, std::nullopt, false));
        EXPECT_TRUE(MWMechanics::oblivionPackageShouldRun(AIPackageType::FleeNotCombat, {}, 0.f, std::nullopt, false));
    }

    TEST(OblivionAiTest, WaitingNativeFollowersCanYieldWithoutAbandoningTheirPackage)
    {
        RuntimeActorAiState state;
        state.mPackage = key(1);
        state.mTarget = key(2);
        state.mHasDestination = true;
        for (const auto type : {AIPackageType::Follow, AIPackageType::Accompany})
        {
            state.mPackageType = type;
            state.mPhase = PackagePhase::Wait;
            EXPECT_TRUE(MWMechanics::oblivionActorCanProactivelyYield(state));
            EXPECT_FALSE(MWMechanics::oblivionActorHasMovingIntent(state));
            state.mRestrained = true;
            EXPECT_FALSE(MWMechanics::oblivionActorCanProactivelyYield(state));
            state.mRestrained = false;
            state.mActionReserved = true;
            EXPECT_FALSE(MWMechanics::oblivionActorCanProactivelyYield(state));
            state.mActionReserved = false;
            state.mPhase = PackagePhase::Path;
            EXPECT_FALSE(MWMechanics::oblivionActorCanProactivelyYield(state));
        }
        state.mPackageType = AIPackageType::Travel;
        state.mPhase = PackagePhase::Wait;
        EXPECT_FALSE(MWMechanics::oblivionActorCanProactivelyYield(state));
    }

    TEST(OblivionAiTest, ProactiveYieldingIsLimitedToGenuinelyIdleNativeActors)
    {
        RuntimeActorAiState state;
        state.mPhase = PackagePhase::Complete;
        EXPECT_TRUE(MWMechanics::oblivionActorCanProactivelyYield(state));

        state.mRestrained = true;
        EXPECT_FALSE(MWMechanics::oblivionActorCanProactivelyYield(state));
        state.mRestrained = false;
        state.mActionReserved = true;
        EXPECT_FALSE(MWMechanics::oblivionActorCanProactivelyYield(state));
        state.mActionReserved = false;

        state.mPhase = PackagePhase::Wait;
        state.mPackage = {};
        EXPECT_TRUE(MWMechanics::oblivionActorCanProactivelyYield(state));
        state.mPackage = key(1);
        EXPECT_FALSE(MWMechanics::oblivionActorCanProactivelyYield(state));
        state.mPhase = PackagePhase::Path;
        state.mPackage = {};
        EXPECT_FALSE(MWMechanics::oblivionActorCanProactivelyYield(state));

        state.mHasDestination = true;
        EXPECT_TRUE(MWMechanics::oblivionActorHasMovingIntent(state));
        state.mRestrained = true;
        EXPECT_FALSE(MWMechanics::oblivionActorHasMovingIntent(state));
        state.mRestrained = false;
        state.mPhase = PackagePhase::Wait;
        EXPECT_FALSE(MWMechanics::oblivionActorHasMovingIntent(state));

        const auto direction = MWMechanics::oblivionProactiveYieldDirection(
            osg::Vec3f(653.f, -21.f, -109.f), osg::Vec3f(594.f, 29.f, -104.f),
            osg::Vec3f(755.f, 80.f, -104.f), osg::Vec3f(762.f, -6.f, -106.f));
        ASSERT_TRUE(direction);
        EXPECT_GT(direction->x(), 0.f);
        EXPECT_LT(direction->y(), -0.6f);
        EXPECT_FALSE(MWMechanics::oblivionProactiveYieldDirection(
            osg::Vec3f(1.f, 2.f, 3.f), osg::Vec3f(1.f, 2.f, 4.f), std::nullopt, std::nullopt));
    }

    TEST(OblivionAiTest, StationaryFindActorsCanYieldWhileAwaitingThePlayer)
    {
        RuntimeActorAiState state;
        state.mPackage = key(1);
        state.mPackageType = AIPackageType::Find;
        state.mPhase = PackagePhase::Act;
        state.mTarget = ESM::FormKey::dynamic("player", 1);
        EXPECT_TRUE(MWMechanics::oblivionActorCanProactivelyYield(state));

        state.mActionReserved = true;
        EXPECT_FALSE(MWMechanics::oblivionActorCanProactivelyYield(state));
        state.mActionReserved = false;
        state.mRestrained = true;
        EXPECT_FALSE(MWMechanics::oblivionActorCanProactivelyYield(state));
        state.mRestrained = false;
        state.mPhase = PackagePhase::Path;
        EXPECT_FALSE(MWMechanics::oblivionActorCanProactivelyYield(state));
        state.mPhase = PackagePhase::Act;
        state.mTarget = key(2);
        EXPECT_FALSE(MWMechanics::oblivionActorCanProactivelyYield(state));
    }

    TEST(OblivionAiTest, UnflaggedTravelLeaderWalksWhileSeparatedCompanionRuns)
    {
        // Released MS92RoxyAricTelepe and MS92AlonzoFollowRoxyAric flags.
        const auto leader = decodePackageFlags(0x00000002);
        const auto follower = decodePackageFlags(0x00400000);
        EXPECT_FALSE(MWMechanics::oblivionPackageShouldRun(
            AIPackageType::Travel, leader, 0.f, std::nullopt, false));
        EXPECT_TRUE(MWMechanics::oblivionPackageShouldRun(
            AIPackageType::Accompany, follower, 300.f, 800.f * 800.f, false));
        EXPECT_FALSE(MWMechanics::oblivionPackageShouldRun(
            AIPackageType::Accompany, follower, 300.f, 300.f * 300.f, false));
    }

    TEST(OblivionAiTest, MapsEveryNativePackageTypeToItsProcedure)
    {
        constexpr std::array types{
            AIPackageType::Find, AIPackageType::Follow, AIPackageType::Escort, AIPackageType::Eat,
            AIPackageType::Sleep, AIPackageType::Wander, AIPackageType::Travel, AIPackageType::Accompany,
            AIPackageType::UseItemAt, AIPackageType::Ambush, AIPackageType::FleeNotCombat,
            AIPackageType::CastMagic, AIPackageType::Pursue,
        };
        for (const AIPackageType type : types)
            EXPECT_NE(packageProcedure(type), PackageProcedure::None);
        EXPECT_EQ(packageProcedure(AIPackageType::Unknown), PackageProcedure::None);
    }

    TEST(OblivionAiTest, ScriptPackagePrecedesBaseListAndBaseOrderIsStable)
    {
        PackageSelectionRequest request;
        request.mNow = { 433, 6, 26, 12.0 };
        request.mEvaluationGeneration = 17;
        request.mBasePackages = { candidate(1, AIPackageType::Wander, 4),
            candidate(2, AIPackageType::Eat, 9) };
        request.mScriptPackage = candidate(3, AIPackageType::Travel, 0);

        PackageSelection selected = selectPackage(request);
        ASSERT_TRUE(selected.hasPackage());
        EXPECT_EQ(selected.mSource, PackageSource::Script);
        EXPECT_EQ(selected.mPackage, key(3));
        EXPECT_EQ(selected.mType, AIPackageType::Travel);
        EXPECT_EQ(selected.mEvaluationGeneration, 17u);

        request.mScriptPackage.reset();
        selected = selectPackage(request);
        ASSERT_TRUE(selected.hasPackage());
        EXPECT_EQ(selected.mSource, PackageSource::Base);
        EXPECT_EQ(selected.mPackage, key(1));
        EXPECT_EQ(selected.mListIndex, 4u);
    }

    TEST(OblivionAiTest, ScheduleWindowHandlesMidnightAndZeroDuration)
    {
        PackageSchedule schedule;
        schedule.mStartHour = 22;
        schedule.mDuration = 4;

        const auto active = schedule.activeWindow({ 433, 6, 27, 1.5 });
        ASSERT_TRUE(active.has_value());
        EXPECT_EQ(active->mStart, (CalendarInstant{ 433, 6, 26, 22.0 }));
        EXPECT_EQ(active->mEnd, (CalendarInstant{ 433, 6, 27, 2.0 }));

        EXPECT_FALSE(schedule.activeWindow({ 433, 6, 27, 2.0 }).has_value());

        schedule.mStartHour = -1;
        schedule.mDuration = 0;
        const auto allDay = schedule.activeWindow({ 433, 6, 27, 23.5 });
        ASSERT_TRUE(allDay.has_value());
        EXPECT_DOUBLE_EQ(allDay->mDurationHours, 24.0);
        EXPECT_EQ(allDay->mStart, (CalendarInstant{ 433, 6, 27, 23.5 }));
    }

    TEST(OblivionAiTest, DoorTransitionPreservesRouteAndIncrementsGeneration)
    {
        PackageSelection selection;
        selection.mSource = PackageSource::Base;
        selection.mPackage = key(10);
        selection.mType = AIPackageType::Travel;
        selection.mListIndex = 2;
        selection.mEvaluationGeneration = 4;
        selection.mWindow = ScheduleWindow{ { 433, 6, 26, 0.0 }, { 433, 6, 27, 0.0 }, 24.0 };

        PackagePhaseState state = beginPackagePhase(selection, key(100), key(101));
        EXPECT_EQ(state.mPhase, PackagePhase::Select);
        EXPECT_EQ(advancePackagePhase(state, { 0.f, true, true, false, false, true, false, false, false, false,
                              false, true })
                      .mTo,
            PackagePhase::Resolve);
        EXPECT_EQ(advancePackagePhase(state, { 0.f, true, true, false, false, true, false, false, false, false,
                              false, true })
                      .mTo,
            PackagePhase::Path);

        const PackagePhaseTransition reachedDoor
            = advancePackagePhase(state, { 0.f, true, true, true, true, false, false, false, false, false, false,
                true });
        EXPECT_EQ(reachedDoor.mTo, PackagePhase::Door);

        const PackagePhaseTransition crossed
            = advancePackagePhase(state, { 0.f, true, true, true, true, true, false, false, false, false, false,
                true, true });
        EXPECT_EQ(crossed.mTo, PackagePhase::Path);
        EXPECT_EQ(state.mTransitionGeneration, 1u);

        const PackagePhaseTransition arrived
            = advancePackagePhase(state, { 0.f, true, true, true, false, true, false, false, false, false, false,
                true });
        EXPECT_EQ(arrived.mTo, PackagePhase::Arrive);
        PackagePhaseInput actionFinished;
        actionFinished.mResolved = true;
        actionFinished.mRouteAvailable = true;
        actionFinished.mActionCompleted = true;
        EXPECT_EQ(advancePackagePhase(state, actionFinished).mTo, PackagePhase::Act);
        EXPECT_EQ(advancePackagePhase(state, actionFinished).mTo, PackagePhase::Complete);
    }

    TEST(OblivionAiTest, RepathBudgetEndsInTypedStalledBoundary)
    {
        PackageSelection selection;
        selection.mSource = PackageSource::Base;
        selection.mPackage = key(20);
        selection.mType = AIPackageType::Travel;
        PackagePhaseState state = beginPackagePhase(selection, key(200), key(201));
        static_cast<void>(advancePackagePhase(state, { 0.f, true, true, false, false, true, false, false, false,
            false, false, true }));
        static_cast<void>(advancePackagePhase(state, { 0.f, true, true, false, false, true, false, false, false,
            false, false, true }));
        ASSERT_EQ(state.mPhase, PackagePhase::Path);

        for (int attempt = 0; attempt < 8; ++attempt)
            EXPECT_EQ(advancePackagePhase(state, { 0.25f, true, false, false, false, false, false, false, false,
                                  false, false, false })
                          .mTo,
                PackagePhase::Path);
        const PackagePhaseTransition stalled
            = advancePackagePhase(state, { 0.25f, true, false, false, false, false, false, false, false, false,
                false, false });
        EXPECT_EQ(stalled.mTo, PackagePhase::Stalled);
        EXPECT_EQ(stalled.mBoundary, PhaseBoundary::None);
        EXPECT_EQ(state.mInterruptionReason, "bounded-repath-exhausted");
    }

    TEST(OblivionAiTest, AvailableRouteResetsTheConsecutiveRepathBudget)
    {
        PackageSelection selection;
        selection.mSource = PackageSource::Base;
        selection.mPackage = key(20);
        selection.mType = AIPackageType::Follow;
        PackagePhaseState state = beginPackagePhase(selection, key(200), key(201));
        state.mPhase = PackagePhase::Path;

        for (int attempt = 0; attempt < 8; ++attempt)
            EXPECT_EQ(advancePackagePhase(state, { 0.25f, true, false }).mTo,
                PackagePhase::Path);
        ASSERT_EQ(state.mRepathAttempts, 8u);
        EXPECT_EQ(advancePackagePhase(state, { 0.25f, true, true }).mTo,
            PackagePhase::Path);
        EXPECT_EQ(state.mRepathAttempts, 0u);
        EXPECT_TRUE(state.mInterruptionReason.empty());
    }

    TEST(OblivionAiTest, PermanentLowProcessRouteFailureDoesNotRetry)
    {
        PackageSelection selection;
        selection.mSource = PackageSource::Base;
        selection.mPackage = key(20);
        selection.mType = AIPackageType::Travel;
        PackagePhaseState state = beginPackagePhase(selection, key(200), key(201));
        state.mPhase = PackagePhase::Path;

        PackagePhaseInput input;
        input.mResolved = true;
        input.mPermanentRouteFailure = true;
        const PackagePhaseTransition transition = advancePackagePhase(state, input);
        EXPECT_EQ(transition.mTo, PackagePhase::Stalled);
        EXPECT_EQ(transition.mReason, "route-unavailable");
        EXPECT_EQ(state.mInterruptionReason, "route-unavailable");
        EXPECT_EQ(state.mRepathAttempts, 0u);
    }
}

TEST(OblivionAiTest, PreparedPackageQueueReplacementInvalidatesCallbackBatchAndKeepsDispatchGuard)
{
    MWMechanics::OblivionPackageDoneQueue queue;
    queue.record(ESM4::PackagePhase::Act, ESM4::PackagePhase::Complete, key(1), key(10));
    queue.record(ESM4::PackagePhase::Act, ESM4::PackagePhase::Complete, key(2), key(20));
    std::deque<ESM4::RuntimePackageDoneEvent> prepared{{key(3), key(30)}, {key(4), key(40)}};
    int calls = 0;
    queue.dispatch([&](const auto& event) {
        ++calls;
        EXPECT_EQ(event.mActor, key(1));
        queue.installPrepared(prepared);
        queue.dispatch([](const auto&) { ADD_FAILURE() << "recursive dispatch crossed restored queue epoch"; });
    });
    EXPECT_EQ(calls, 1);
    EXPECT_EQ(queue.capture(), (std::vector<ESM4::RuntimePackageDoneEvent>{{key(3), key(30)}, {key(4), key(40)}}));
    std::vector<ESM4::RuntimePackageDoneEvent> delivered;
    queue.dispatch([&](const auto& event) { delivered.push_back(event); });
    EXPECT_EQ(delivered, (std::vector<ESM4::RuntimePackageDoneEvent>{{key(3), key(30)}, {key(4), key(40)}}));
    EXPECT_TRUE(queue.capture().empty());
}

TEST(OblivionAiTest, EmptyPackageQueueRestoreRetiresCallbackBatchAndAllowsFreshEvents)
{
    MWMechanics::OblivionPackageDoneQueue queue;
    queue.record(ESM4::PackagePhase::Act, ESM4::PackagePhase::Complete, key(1), key(10));
    queue.record(ESM4::PackagePhase::Act, ESM4::PackagePhase::Complete, key(2), key(20));
    int calls = 0;
    queue.dispatch([&](const auto& event) {
        ++calls;
        EXPECT_EQ(event.mActor, key(1));
        queue.restore({});
        queue.record(ESM4::PackagePhase::Act, ESM4::PackagePhase::Complete, key(3), key(30));
        queue.dispatch([](const auto&) { ADD_FAILURE() << "recursive dispatch crossed cleared queue epoch"; });
    });
    EXPECT_EQ(calls, 1);
    EXPECT_EQ(queue.capture(), (std::vector<ESM4::RuntimePackageDoneEvent>{{key(3), key(30)}}));
    queue.dispatch([&](const auto& event) {
        ++calls;
        EXPECT_EQ(event.mActor, key(3));
    });
    EXPECT_EQ(calls, 2);
    EXPECT_TRUE(queue.capture().empty());
}

TEST(OblivionAiTest, UnmountedPlayerAttachmentDoesNotCreateAiOrAdvancePackages)
{
    TestingOpenMW::NativeWorldFixture fixture;
    auto& world = fixture.mWorld;
    auto& ai = *MWMechanics::packageService(world);
    ESM4::RuntimeState before, after;
    ai.capture(before);
    EXPECT_FALSE(ai.updatePlayerMountedAttachment());
    ai.capture(after);
    EXPECT_EQ(after.mActorAi, before.mActorAi);
    EXPECT_EQ(after.mMounts, before.mMounts);
    EXPECT_EQ(after.mAiRngState, before.mAiRngState);

    MWClass::Npc::registerSelf();
    world.setupPlayer();
    ASSERT_FALSE(world.getPlayerPtr().isEmpty());
    ai.capture(before);
    const auto position = world.getPlayerPtr().getRefData().getPosition().asVec3();
    EXPECT_FALSE(ai.updatePlayerMountedAttachment());
    ai.capture(after);
    EXPECT_EQ(after.mActorAi, before.mActorAi);
    EXPECT_EQ(after.mMounts, before.mMounts);
    EXPECT_EQ(after.mPendingPackageDone, before.mPendingPackageDone);
    EXPECT_EQ(after.mAiRngState, before.mAiRngState);
    EXPECT_EQ(world.getPlayerPtr().getRefData().getPosition().asVec3(), position);
}

namespace
{
    TEST(OblivionAiTest, SavedReferenceIndexMatchesLinearLookupWithoutReorderingTheSnapshot)
    {
        std::vector<ESM4::RuntimeReferenceState> references(257);
        std::vector<ESM::FormKey> order;
        for (std::size_t i = 0; i < references.size(); ++i)
        {
            references[i].mKey = key((i * 37) % references.size() + 1);
            order.push_back(references[i].mKey);
        }
        const MWMechanics::OblivionSavedReferenceIndex index(references);
        EXPECT_TRUE(index.matches(references));
        for (std::uint32_t id = 1; id <= 259; ++id)
        {
            const auto wanted = key(id);
            const auto original = std::find_if(references.begin(), references.end(),
                [&](const auto& reference) { return reference.mKey == wanted; });
            EXPECT_EQ(index.find(wanted), original == references.end() ? nullptr : &*original);
        }
        EXPECT_EQ(index.find(ESM::FormKey::dynamic("player", 1)), nullptr);
        for (std::size_t i = 0; i < references.size(); ++i)
            EXPECT_EQ(references[i].mKey, order[i]);
    }

    TEST(OblivionAiTest, PackageDoorAppendsPreserveOrderedAndUnorderedSavedReferences)
    {
        std::vector<ESM4::RuntimeReferenceState> references;
        references.reserve(5);
        MWMechanics::OblivionSavedReferenceIndex index(references);
        index.cacheLookups();
        for (unsigned id : { 4, 7, 3, 6, 1, 8, 2, 5, 9 })
        {
            const auto appended = key(id);
            ASSERT_TRUE(index.matches(references));
            ASSERT_EQ(index.find(appended), nullptr);
            references.emplace_back().mKey = appended;
            ASSERT_FALSE(index.matches(references));
            index.afterAppend(references);
            EXPECT_EQ(index.find(appended), &references.back());
            for (auto& door : references)
            {
                door.mLockLevel += 1;
                EXPECT_EQ(index.find(door.mKey), &door);
            }
        }
        // The read pass must agree with the existing first-match lookup,
        // even if save validation later rejects a duplicate identity.
        references.emplace_back().mKey = key(3);
        index.afterAppend(references);
        EXPECT_EQ(index.find(key(3)), &references[2]);
        references.pop_back();
        EXPECT_FALSE(index.matches(references));
    }

    TEST(OblivionAiTest, SavedReferenceIndexVisitsDynamicReferencesInSnapshotOrder)
    {
        const auto dynamic = [](unsigned serial) { return ESM::FormKey::dynamic("native-reference", serial); };
        const std::array order{ key(2), key(3), dynamic(2), dynamic(4), key(1), dynamic(3), dynamic(1) };
        std::vector<ESM4::RuntimeReferenceState> references;
        references.reserve(order.size() + 1);
        for (const auto& identity : order)
            references.emplace_back().mKey = identity;
        MWMechanics::OblivionSavedReferenceIndex index(references);
        references.emplace_back().mKey = dynamic(5);
        index.afterAppend(references);
        std::vector<ESM::FormKey> visited;
        index.forEachDynamic([&](const auto& reference) { visited.push_back(reference.mKey); });
        EXPECT_EQ(visited, (std::vector{ dynamic(2), dynamic(4), dynamic(3), dynamic(1), dynamic(5) }));
    }

    TEST(OblivionAiTest, SavedReferenceLookupRevalidatesOffsetsAfterEveryStructuralChange)
    {
        MWMechanics::OblivionSavedReferenceLookup lookup;
        std::vector<ESM4::RuntimeReferenceState> references(4);
        for (unsigned i = 0; i < references.size(); ++i) references[i].mKey = key(i + 1);
        const auto check = [&] {
            for (unsigned id = 1; id <= 9; ++id)
            {
                const auto wanted = key(id);
                const auto linear = std::find_if(references.begin(), references.end(),
                    [&](const auto& ref) { return ref.mKey == wanted; });
                EXPECT_EQ(lookup.find(references, wanted), linear == references.end() ? nullptr : &*linear);
            }
        };
        check(); // Warm locations and miss keys that will be inserted later.
        references[1].mEnabled = false;
        references[1].mCustomState["locked"] = true;
        EXPECT_FALSE(lookup.find(references, key(2))->mEnabled);
        EXPECT_TRUE(std::get<bool>(lookup.find(references, key(2))->mCustomState.at("locked")));
        references.emplace_back().mKey = key(5);
        references.reserve(references.capacity() + 100);
        check();
        std::reverse(references.begin(), references.end());
        check();
        references.erase(references.begin() + 1);
        check();
        references[0].mKey = key(6); // In-place identity edit, unchanged storage/size.
        check();
        auto replacement = references;
        for (auto& ref : replacement) ref.mEnabled = false;
        references.swap(replacement);
        check();
        for (const auto& ref : references) EXPECT_FALSE(lookup.find(references, ref.mKey)->mEnabled);
        references.clear();
        check();
        references.emplace_back().mKey = key(9);
        check();
    }

    TEST(OblivionAiTest, SavedReferenceIndexReadsCurrentValuesAndRejectsChangedStorage)
    {
        std::vector<ESM4::RuntimeReferenceState> references(2);
        references[0].mKey = key(2);
        references[1].mKey = key(1);
        references[1].mEnabled = false;
        references[1].mInventory.emplace_back();
        references[1].mInventory.back().mBase = key(9);
        references[1].mInventory.back().mCount = 1;
        MWMechanics::OblivionSavedReferenceIndex index(references);
        const auto* saved = index.find(key(1));
        ASSERT_EQ(saved, &references[1]);
        const MWMechanics::OblivionDoorState authored{true, true, {}, key(10)};
        EXPECT_FALSE(MWMechanics::resolveOblivionDoorState(authored, saved, std::nullopt).mAvailable);
        references[1].mEnabled = true;
        references[1].mCustomState["locked"] = false;
        references[1].mInventory.clear();
        EXPECT_TRUE(MWMechanics::resolveOblivionDoorState(authored, saved, std::nullopt).mAvailable);
        EXPECT_FALSE(MWMechanics::resolveOblivionDoorState(authored, saved, std::nullopt).mLocked);
        EXPECT_TRUE(index.find(key(1))->mInventory.empty());
        // Resident state still wins over the indexed saved reference.
        const MWMechanics::OblivionDoorState resident{false, true, {}, key(11)};
        EXPECT_FALSE(MWMechanics::resolveOblivionDoorState(authored, saved, resident).mAvailable);
        auto replacement = references;
        EXPECT_FALSE(index.matches(replacement));
        references.emplace_back().mKey = key(3);
        EXPECT_FALSE(index.matches(references));
        // A fresh pass sees insertion/reordering from scripts or restoration;
        // no saved-value or identity cache survives the old pass.
        std::reverse(references.begin(), references.end());
        MWMechanics::OblivionSavedReferenceIndex nextPass(references);
        ASSERT_NE(nextPass.find(key(3)), nullptr);
        EXPECT_EQ(nextPass.find(key(3))->mKey, key(3));
        EXPECT_TRUE(nextPass.find(key(1))->mInventory.empty());
    }
}

TEST(OblivionAiTest, EscortArrivalCompletesBeforeScheduleExpiryAndDispatchesOnce)
{
    ESM4::PackageSelection selection;
    selection.mSource = ESM4::PackageSource::Base;
    selection.mPackage = key(10);
    selection.mType = ESM4::AIPackageType::Escort;
    auto state = ESM4::beginPackagePhase(selection, key(100), key(101));
    state.mPhase = ESM4::PackagePhase::Wait;
    state.mDurationRemaining = 24.f;
    ESM4::PackagePhaseInput input;
    input.mActionCompleted = false;
    EXPECT_EQ(ESM4::advancePackagePhase(state, input).mTo, ESM4::PackagePhase::Wait);
    input.mActionCompleted = MWMechanics::oblivionDestinationReached(
        key(1), osg::Vec3f(40, 0, 0), key(1), osg::Vec3f{}, 64.f, selection.mType);
    ASSERT_TRUE(input.mActionCompleted);
    MWMechanics::OblivionPackageDoneQueue queue;
    for (int tick = 0; tick < 3; ++tick)
    {
        const auto transition = ESM4::advancePackagePhase(state, input);
        queue.record(transition.mFrom, transition.mTo, key(100), key(10));
    }
    EXPECT_EQ(state.mPhase, ESM4::PackagePhase::Complete);
    int calls = 0;
    queue.dispatch([&](const auto& event) {
        ++calls;
        EXPECT_EQ(event.mActor, key(100));
        EXPECT_EQ(event.mPackage, key(10));
    });
    EXPECT_EQ(calls, 1);
    queue.dispatch([&](const auto&) { ADD_FAILURE() << "arrival callback replayed"; });
}

TEST(OblivionAiTest, SavedClosedDoorOverridesDefaultOpenWithoutChangingLock)
{
    MWMechanics::OblivionDoorState authored{true, true, {}, {}, true};
    ESM4::RuntimeReferenceState saved;
    saved.mLockLevel = 100;
    auto resolve = [&] { return MWMechanics::resolveOblivionDoorState(authored, &saved, std::nullopt); };
    EXPECT_TRUE(resolve().mOpen); // Legacy snapshot with no explicit animation.
    saved.mCustomState["obscript.animation_group"] = std::string("close");
    saved.mCustomState["obscript.animation_progress"] = 1.0;
    EXPECT_FALSE(resolve().mOpen);
    EXPECT_TRUE(resolve().mLocked);
    saved.mCustomState["obscript.animation_group"] = std::string("open");
    EXPECT_TRUE(resolve().mOpen);
    saved.mCustomState["obscript.animation_progress"] = .5;
    EXPECT_FALSE(resolve().mOpen);
    saved.mCustomState["obscript.animation_progress"] = 1.0;
    saved.mCustomState["obscript.animation_absolute"] = true;
    EXPECT_FALSE(resolve().mOpen); // Requires the model's time interval.
    const MWMechanics::OblivionDoorState resident{true, true, {}, {}, false};
    EXPECT_FALSE(MWMechanics::resolveOblivionDoorState(authored, &saved, resident).mOpen);
}


TEST(OblivionAiTest, TargetUsesCompleteAuthoredPassageOverContinuousDetour)
{
    ESM4::Pathgrid grid{};
    grid.mFormKey = key(100);
    grid.mData = 4;
    grid.mNodes = {{300,0,50,1,0,0}, {172,0,50,1,0,0},
        {100,0,0,1,0,0}, {25,-100,0,0,0,0}};
    grid.mLinks = {{0,1}, {1,2}, {2,3}};
    ESM4::PathgridService service;
    service.registerPathgrid(grid, key(1));
    const osg::Vec3f start(304,0,52), destination(0,-132,1);
    const std::array<osg::Vec3f,4> detour{
        osg::Vec3f(550,0,0), osg::Vec3f(550,-900,0), osg::Vec3f(0,-900,0), destination};
    const auto choose = [&] {
        return MWMechanics::shorterOblivionPathgridApproach(
            service,key(1),start,destination,detour);
    };
    const auto preferred = choose();
    ASSERT_TRUE(preferred);
    ASSERT_EQ(preferred->size(),5u);
    EXPECT_EQ((*preferred)[0],osg::Vec3f(300,0,50));
    EXPECT_EQ((*preferred)[1],osg::Vec3f(172,0,50));
    EXPECT_EQ((*preferred)[2],osg::Vec3f(100,0,0));
    EXPECT_EQ(preferred->back(),destination);
    // Route planning does not require seeing the target around the corner.
    service.setNodeEnabled({grid.mFormKey,1},false);
    EXPECT_FALSE(choose()); // Disconnected/disabled native nodes are authoritative.
    service.setNodeEnabled({grid.mFormKey,1},true);
    const std::array<osg::Vec3f,1> direct{destination};
    EXPECT_FALSE(MWMechanics::shorterOblivionPathgridApproach(
        service,key(1),start,destination,direct));
    EXPECT_FALSE(MWMechanics::shorterOblivionPathgridApproach(
        service,key(2),start,destination,detour));
    EXPECT_FALSE(MWMechanics::shorterOblivionPathgridApproach(
        service,key(1),osg::Vec3f(3000,0,0),destination,detour));
    EXPECT_TRUE(MWMechanics::shorterOblivionPathgridApproach(
        service,key(1),start,destination,{}));
}

TEST(OblivionAiTest, ExteriorReplanKeepsTheNextWaypointAcrossACellEdge)
{
    const osg::Vec3f behind(-36946, -4364, 818);
    const osg::Vec3f ahead(-36387, -4462, 986);
    const osg::Vec3f goal(-35964, -4208, 1152);
    const std::vector<osg::Vec3f> previous{ behind, ahead, goal };
    const std::vector<osg::Vec3f> changed{ behind, goal };
    using MWMechanics::oblivionTargetRouteCursor;
    EXPECT_EQ(oblivionTargetRouteCursor(previous, 1, previous, false, true), 1u);
    EXPECT_EQ(oblivionTargetRouteCursor(previous, 1, changed, false, true), 0u);
    EXPECT_EQ(oblivionTargetRouteCursor(previous, 1, previous, false, false), 0u);
    EXPECT_EQ(oblivionTargetRouteCursor(previous, 1, previous, true, false), 1u);
    EXPECT_EQ(oblivionTargetRouteCursor(previous, previous.size(), previous, true, true), 0u);
}

TEST(OblivionAiTest, ExteriorTargetApproachCanFollowLinkedCellsInTheSameWorld)
{
    ESM4::Pathgrid first{};
    first.mFormKey = key(100);
    first.mData = 2;
    first.mNodes = { { 0, 0, 0, 1, 0, 0 }, { 200, 0, 0, 0, 0, 0 } };
    first.mLinks = { { 0, 1 } };
    first.mForeign = { { 1, 0, 500, 0, 0 } };

    ESM4::Pathgrid second{};
    second.mFormKey = key(101);
    second.mData = 2;
    second.mNodes = { { 500, 0, 0, 1, 0, 0 }, { 650, 0, 0, 0, 0, 0 } };
    second.mLinks = { { 0, 1 } };

    ESM4::PathgridService service;
    service.registerPathgrid(first, key(1));
    service.registerPathgrid(second, key(2));
    ESM4::Pathgrid foreignGrid{};
    foreignGrid.mFormKey = key(102);
    foreignGrid.mData = 1;
    foreignGrid.mNodes = { { -300, 0, 0, 0, 0, 0 } };
    service.registerPathgrid(foreignGrid, key(3));
    ASSERT_TRUE(service.resolveForeignLinks(.01f));

    const osg::Vec3f start(-300, 0, 0);
    const osg::Vec3f target(950, 0, 0);
    const auto exterior = [](const ESM::FormKey& cell) { return cell == key(1) || cell == key(2); };
    const auto foreign = [](const ESM::FormKey& cell) { return cell == key(1); };
    const auto route = MWMechanics::shorterOblivionPathgridApproach(service, key(1), start, target, {}, key(2), exterior);
    ASSERT_TRUE(route);
    EXPECT_EQ(*route, (std::vector<osg::Vec3f>{ { 0, 0, 0 }, { 200, 0, 0 }, { 500, 0, 0 }, { 650, 0, 0 }, target }));
    EXPECT_FALSE(MWMechanics::shorterOblivionPathgridApproach(service, key(1), start, target, {}, key(2), foreign));

    // The actor stands in a cell with no nearby anchor. The overlapping
    // worldspace has a closer node, but the linked neighboring cells are valid.
    const auto nearby = [](const osg::Vec3f& point, float) {
        return point.x() < 0 ? std::vector{key(3), key(1)} : std::vector{key(2)};
    };
    EXPECT_FALSE(MWMechanics::shorterOblivionPathgridApproach(service, key(4), start, target, {}, key(5), exterior));
    EXPECT_EQ(MWMechanics::shorterOblivionPathgridApproach(service, key(4), start, target, {}, key(5), exterior, nearby),
        route);

    // The nearest enabled road point is about 507 units from the
    // stranded pursuer, across the boundary. Only the start can recover.
    const osg::Vec3f offRoad(-170, -469, 89);
    EXPECT_EQ(MWMechanics::shorterOblivionPathgridApproach(
        service, key(4), offRoad, target, {}, key(5), exterior, nearby), route);
    EXPECT_FALSE(MWMechanics::shorterOblivionPathgridApproach(
        service, key(4), {-520, 0, 0}, target, {}, key(5), exterior, nearby));
    EXPECT_FALSE(MWMechanics::shorterOblivionPathgridApproach(
        service, key(4), start, {1100, 0, 0}, {}, key(5), exterior, nearby));

    ASSERT_TRUE(service.setNodeEnabled({ first.mFormKey, 1 }, false));
    EXPECT_FALSE(MWMechanics::shorterOblivionPathgridApproach(service, key(1), start, target, {}, key(2), exterior));
}

TEST(OblivionActorBreathTest, ActivatingAnExistingNpcAppliesRacialWaterBreathingOnce)
{
    TestingOpenMW::NativeWorldFixture fixture;
    auto& world = fixture.mWorld;
    auto& store = world.getStore();
    auto& combat = *MWMechanics::combatService(world);
    MWClass::Npc::registerSelf();
    MWClass::OblivionNpc::registerSelf();
    world.setupPlayer();

    const auto stable = [](unsigned id) { return ESM::FormKey::content("headless.esm", id); };
    constexpr auto code = ESM::fourCC("WABR");
    constexpr auto av = ESM4::AV::WaterBreathing;
    ESM4::EffectSetting effect{};
    effect.mId = {0x910, 0};
    effect.mEffectCode = code;
    effect.mData.emplace();
    effect.preparePassiveValueModifierDefinition();
    store.getWritable<ESM4::EffectSetting>().insertStatic(effect, stable(0x910));

    ESM4::Spell breath{};
    breath.mId = {0x912, 0};
    breath.mFormKey = stable(0x912);
    breath.mData = ESM4::SpellData{4, 0, 0, 0, {}};
    breath.mEffects = {{code, 0, 0, 0, ESM4::SpellEffect::Self, av, {}}};
    store.getWritable<ESM4::Spell>().insertStatic(breath, breath.mFormKey);
    auto mixed = breath;
    mixed.mId = {0x916, 0};
    mixed.mFormKey = stable(0x916);
    mixed.mEffects.push_back({ESM::fourCC("FOAT"), 15, 0, 0, 0, 0, {}});
    store.getWritable<ESM4::Spell>().insertStatic(mixed, mixed.mFormKey);

    ESM4::Race race{};
    race.mId = {0x915, 0};
    race.mBonusSpells = {mixed.mId, breath.mId, breath.mId};
    race.mAttribMale = race.mAttribFemale = {40, 40, 40, 40, 40, 40, 40, 40};
    store.getWritable<ESM4::Race>().insertStatic(race, stable(0x915));
    auto npc = *store.search<ESM4::Npc>(stable(0x800));
    npc.mId = {0x913, 0};
    npc.mFormKey = stable(0x913);
    npc.mRace = race.mId;
    npc.mData.attribs.strength = 45;
    npc.mInventory.clear();
    npc.mSpell.clear();
    store.getWritable<ESM4::Npc>().insertStatic(npc, npc.mFormKey);
    ESM4::ActorCharacter reference{};
    reference.mId = {0x914, 0};
    reference.mFormKey = stable(0x914);
    reference.mBaseObj = npc.mId;
    reference.mBaseKey = npc.mFormKey;
    store.getWritable<ESM4::ActorCharacter>().insertStatic(reference, reference.mFormKey);
    MWWorld::LiveCellRef<ESM4::Npc> live(reference, store.search<ESM4::Npc>(npc.mFormKey));
    const MWWorld::Ptr actor(&live);
    combat.initializeNonPlayerActor(actor, store, {}, ESM4::ActorValueProcess::Low, {});
    ASSERT_FALSE(combat.findActorValues(reference.mFormKey)->mPassiveAbilities);

    const auto activate = [&] {
        combat.initializeNonPlayerActor(actor, store, {}, ESM4::ActorValueProcess::Active, {}, true);
    };
    activate();
    const auto applied = *combat.findActorValues(reference.mFormKey);
    ASSERT_TRUE(applied.mPassiveAbilities);
    ASSERT_EQ(applied.mPassiveAbilities->size(), 1u);
    EXPECT_EQ(applied.mPassiveAbilities->front().mSpell, breath.mFormKey);
    EXPECT_EQ(combat.getNonPlayerValue(actor, av), 1.f);
    activate();
    EXPECT_EQ(*combat.findActorValues(reference.mFormKey), applied);

    const auto submerged = combat.updateNonPlayerBreath(actor, 60.f, true, false, {4, .3f, .2f}, {});
    ASSERT_TRUE(submerged);
    EXPECT_FALSE(submerged->mDrowning);
    EXPECT_EQ(submerged->mRemaining, submerged->mMaximum);
    EXPECT_EQ(submerged->mDamage, 0.f);
}

TEST(OblivionActorCarryAbilityTest, AppliesAuthoredStrengthOnceWhenAnExistingNpcBecomesActive)
{
    TestingOpenMW::NativeWorldFixture fixture;
    auto& world = fixture.mWorld;
    auto& store = world.getStore();
    auto& combat = *MWMechanics::combatService(world);
    MWClass::Npc::registerSelf();
    MWClass::OblivionNpc::registerSelf();
    world.setupPlayer();

    const auto stable = [](unsigned id) { return ESM::FormKey::content("headless.esm", id); };
    for (const auto& [id, code] : {std::pair{0x910u, ESM::fourCC("FTHR")}, std::pair{0x911u, ESM::fourCC("FOAT")}})
    {
        ESM4::EffectSetting effect{};
        effect.mId = {id, 0};
        effect.mEffectCode = code;
        effect.mData.emplace();
        effect.preparePassiveValueModifierDefinition();
        store.getWritable<ESM4::EffectSetting>().insertStatic(effect, stable(id));
    }
    ESM4::Spell carry{};
    carry.mId = {0x912, 0};
    carry.mFormKey = stable(0x912);
    carry.mData = ESM4::SpellData{4, 0, 0, 0, {}};
    carry.mEffects = {{ESM::fourCC("FTHR"), 100, 0, 0, 0, 11, {}},
        {ESM::fourCC("FOAT"), 200, 0, 0, 0, 0, {}}};
    store.getWritable<ESM4::Spell>().insertStatic(carry, carry.mFormKey);

    ESM4::Race race{};
    race.mId = {0x915, 0};
    race.mAttribMale = race.mAttribFemale = {40, 40, 40, 40, 40, 40, 40, 40};
    store.getWritable<ESM4::Race>().insertStatic(race, stable(0x915));
    auto npc = *store.search<ESM4::Npc>(stable(0x800));
    npc.mId = {0x913, 0};
    npc.mFormKey = stable(0x913);
    npc.mRace = race.mId;
    npc.mData.attribs.strength = 45;
    npc.mInventory.clear();
    npc.mSpell = {carry.mId};
    store.getWritable<ESM4::Npc>().insertStatic(npc, npc.mFormKey);
    ESM4::ActorCharacter reference{};
    reference.mId = {0x914, 0};
    reference.mFormKey = stable(0x914);
    reference.mBaseObj = npc.mId;
    reference.mBaseKey = npc.mFormKey;
    store.getWritable<ESM4::ActorCharacter>().insertStatic(reference, reference.mFormKey);
    MWWorld::LiveCellRef<ESM4::Npc> live(reference, store.search<ESM4::Npc>(npc.mFormKey));
    const MWWorld::Ptr actor(&live);
    combat.initializeNonPlayerActor(actor, store, {}, ESM4::ActorValueProcess::Low, {});
    EXPECT_EQ(actor.getClass().getCapacity(actor), 225.f);
    ASSERT_FALSE(combat.findActorValues(reference.mFormKey)->mPassiveAbilities);

    const auto activate = [&] {
        combat.initializeNonPlayerActor(actor, store, {}, ESM4::ActorValueProcess::Active, {}, true);
    };
    activate();
    EXPECT_EQ(combat.getNonPlayerBaseValue(reference.mFormKey, 0, store), 45);
    EXPECT_EQ(combat.getNonPlayerValue(actor, 0), 245.f);
    EXPECT_EQ(actor.getClass().getCapacity(actor), 1225.f);
    const auto applied = *combat.findActorValues(reference.mFormKey);
    ASSERT_TRUE(applied.mPassiveAbilities);
    ASSERT_EQ(applied.mPassiveAbilities->size(), 1u);
    EXPECT_EQ(applied.mPassiveAbilities->front().mSpell, carry.mFormKey);
    ASSERT_EQ(applied.mPassiveAbilities->front().mEffects.size(), 2u);
    EXPECT_EQ(applied.mPassiveAbilities->front().mEffects.front().mStoredMagnitude, 0.f);
    activate();
    EXPECT_EQ(*combat.findActorValues(reference.mFormKey), applied);
}

TEST(OblivionAiTest, CompletedScriptFindOrTravelReleasesTheActorToItsAuthoredPackage)
{
    TestingOpenMW::NativeWorldFixture fixture;
    auto& world = fixture.mWorld;
    auto& store = world.getStore();
    MWMechanics::MechanicsManager mechanics{ Oblivion::actorRules() };
    fixture.mEnvironment.setMechanicsManager(mechanics);
    world.initializePhysics(new osg::Group);
    MWClass::Npc::registerSelf();
    MWClass::OblivionNpc::registerSelf();
    world.setupPlayer();

    const auto stable = [](unsigned id) { return ESM::FormKey::content("headless.esm", id); };
    ESM4::Cell cell{};
    cell.mId = ESM::RefId(ESM::FormId{1, 0});
    cell.mFormKey = stable(1);
    cell.mCellFlags = ESM4::CELL_Interior;
    store.getWritable<ESM4::Cell>().insertStatic(cell, cell.mFormKey);
    auto& resident = world.getWorldModel().getCell(cell.mId);
    ESM4::Race race{};
    race.mId = {0x810, 0};
    race.mAttribMale = race.mAttribFemale = {40,40,40,40,40,40,40,40};
    store.getWritable<ESM4::Race>().insertStatic(race, stable(0x810));

    ESM4::AIPackage authored{};
    authored.mId = {0xa00, 0};
    authored.mFormKey = stable(0xa00);
    authored.mPackageType = ESM4::AIPackageType::Travel;
    authored.mLocationData.mKind = ESM4::PackageLocationKind::CurrentLocation;
    store.getWritable<ESM4::AIPackage>().insertStatic(authored, authored.mFormKey);
    ESM4::AIPackage scripted{};
    scripted.mId = {0xa01, 0};
    scripted.mFormKey = stable(0xa01);
    scripted.mPackageType = ESM4::AIPackageType::Find;
    store.getWritable<ESM4::AIPackage>().insertStatic(scripted, scripted.mFormKey);
    auto scriptedTravel = authored;
    scriptedTravel.mId = {0xa02, 0};
    scriptedTravel.mFormKey = stable(0xa02);
    scriptedTravel.mPackageFlags = ESM4::decodePackageFlags(0x3006); // TG01GoToTempleDistrict
    store.getWritable<ESM4::AIPackage>().insertStatic(scriptedTravel, scriptedTravel.mFormKey);

    auto npc = *store.search<ESM4::Npc>(stable(0x800));
    npc.mId = {0x900, 0};
    npc.mFormKey = stable(0x900);
    npc.mRace = race.mId;
    npc.mAIPackageKeys = {authored.mFormKey};
    store.getWritable<ESM4::Npc>().insertStatic(npc, npc.mFormKey);
    ESM4::ActorCharacter reference{};
    reference.mId = {0x901, 0};
    reference.mFormKey = stable(0x901);
    reference.mBaseObj = npc.mId;
    reference.mBaseKey = npc.mFormKey;
    store.getWritable<ESM4::ActorCharacter>().insertStatic(reference, reference.mFormKey);
    MWWorld::LiveCellRef<ESM4::Npc> live(reference, store.search<ESM4::Npc>(npc.mFormKey));
    MWWorld::Ptr actor(resident.insert(&live), &resident);
    world.getWorldModel().registerPtr(actor);
    ASSERT_TRUE(MWWorld::Game::initializeNonPlayerActor(world, actor, ESM4::ActorValueProcess::Active));

    ESM4::RuntimeState saved;
    saved.mPlayer.mReference = ESM::FormKey::dynamic("player", 1);
    saved.mPlayer.mCell = cell.mFormKey;
    saved.mPlayer.mRace = stable(0x810);
    saved.mPlayer.mClass = ESM::FormKey::dynamic("fixture-class", 1);
    ESM4::RuntimeReferenceState savedRef;
    savedRef.mKey = reference.mFormKey;
    savedRef.mBase = npc.mFormKey;
    savedRef.mCell = cell.mFormKey;
    saved.mReferences.push_back(savedRef);
    ESM4::RuntimeActorAiState completed;
    completed.mActor = reference.mFormKey;
    completed.mBase = npc.mFormKey;
    completed.mCell = completed.mLastValidCell = cell.mFormKey;
    completed.mSource = ESM4::PackageSource::Script;
    completed.mPhase = ESM4::PackagePhase::Complete;

    auto& ai = *MWMechanics::packageService(world);
    for (const auto* package : { &scripted, &scriptedTravel })
    {
        SCOPED_TRACE(package->mFormKey.serialize());
        completed.mPackage = completed.mScriptPackage = package->mFormKey;
        completed.mPackageType = package->mPackageType;
        completed.mProcedure = ESM4::packageProcedure(completed.mPackageType);
        for (const bool highProcess : { true, false })
        {
            SCOPED_TRACE(highProcess);
            completed.mTier = highProcess ? ESM4::ProcessTier::High : ESM4::ProcessTier::Low;
            saved.mActorAi = { completed };
            ASSERT_NO_THROW(ai.restore(ESM4::RuntimeState::deserializeBinary(saved.serializeBinary())));
            for (int frame = 0; frame < 5; ++frame)
                ai.update(actor, 0.25f, highProcess);
            const auto* current = ai.state(actor);
            ASSERT_NE(current, nullptr);
            EXPECT_EQ(current->mPackage, authored.mFormKey);
            EXPECT_EQ(current->mSource, ESM4::PackageSource::Base);
            EXPECT_TRUE(current->mScriptPackage.isNull());
            ESM4::RuntimeState captured;
            ai.capture(captured);
            for (const auto& event : captured.mPendingPackageDone)
                EXPECT_NE(event.mPackage, package->mFormKey);
        }
    }
}

TEST(OblivionAiTest, FindWithoutFixedLocationRoutesToReferenceCell)
{
    TestingOpenMW::NativeWorldFixture fixture;
    auto& world = fixture.mWorld;
    auto& store = world.getStore();
    MWMechanics::MechanicsManager mechanics{ Oblivion::actorRules() };
    fixture.mEnvironment.setMechanicsManager(mechanics);
    world.initializePhysics(new osg::Group);
    MWClass::Npc::registerSelf();
    MWClass::OblivionNpc::registerSelf();
    world.setupPlayer();
    const auto stable = [](unsigned id) { return ESM::FormKey::content("headless.esm", id); };
    for (const unsigned id : {1, 2})
    {
        ESM4::Cell cell{};
        cell.mId = ESM::RefId(ESM::FormId{ id, 0 });
        cell.mFormKey = stable(id);
        cell.mCellFlags = ESM4::CELL_Interior;
        store.getWritable<ESM4::Cell>().insertStatic(cell, cell.mFormKey);
    }
    ESM4::Race race{};
    race.mId = { 0x810, 0 };
    race.mAttribMale = race.mAttribFemale = { 40, 40, 40, 40, 40, 40, 40, 40 };
    store.getWritable<ESM4::Race>().insertStatic(race, stable(0x810));
    auto npc = *store.search<ESM4::Npc>(stable(0x800));
    npc.mId = { 0x900, 0 };
    npc.mFormKey = stable(0x900);
    npc.mRace = race.mId;
    store.getWritable<ESM4::Npc>().insertStatic(npc, npc.mFormKey);
    const auto place = [&](unsigned id, unsigned cellId, float x) {
        ESM4::ActorCharacter reference{};
        reference.mId = { id, 0 };
        reference.mFormKey = stable(id);
        reference.mBaseObj = npc.mId;
        reference.mBaseKey = npc.mFormKey;
        reference.mParent = ESM::RefId(ESM::FormId{ cellId, 0 });
        reference.mPos.pos[0] = x;
        store.getWritable<ESM4::ActorCharacter>().insertStatic(reference, reference.mFormKey);
        auto& cell = world.getWorldModel().getCell(reference.mParent);
        MWWorld::LiveCellRef<ESM4::Npc> live(reference, store.search<ESM4::Npc>(npc.mFormKey));
        MWWorld::Ptr actor(cell.insert(&live), &cell);
        world.getWorldModel().registerPtr(actor);
        EXPECT_TRUE(MWWorld::Game::initializeNonPlayerActor(world, actor, ESM4::ActorValueProcess::Active));
        return actor;
    };
    const auto seeker = place(0x901, 1, 16);
    const auto target = place(0x902, 2, 512);
    auto& ai = *MWMechanics::packageService(world);
    unsigned id = 0xa00;
    for (const auto location : { PackageLocationKind::EditorLocation, PackageLocationKind::None })
    {
        ESM4::AIPackage package{};
        package.mId = { id, 0 };
        package.mFormKey = stable(id++);
        package.mPackageType = AIPackageType::Find;
        package.mLocationData.mKind = location;
        package.mTargetData.mKind = PackageTargetKind::SpecificReference;
        package.mTargetData.mReferenceKey = target.getCellRef().getFormKey();
        store.getWritable<ESM4::AIPackage>().insertStatic(package, package.mFormKey);
        ASSERT_TRUE(ai.addScriptPackage(seeker, package.mFormKey));
        for (int frame = 0; frame < 3; ++frame)
            ai.update(seeker, 0.05f, true);
        const auto* state = ai.state(seeker);
        ASSERT_NE(state, nullptr);
        EXPECT_EQ(state->mTarget, target.getCellRef().getFormKey());
        EXPECT_EQ(state->mDestinationCell, stable(2));
        EXPECT_FLOAT_EQ(state->mDestinationPosition.pos[0], 512);
    }
}

namespace
{
    struct ExteriorGridActor
    {
        TestingOpenMW::NativeWorldFixture fixture;
        MWWorld::World& world = fixture.mWorld;
        MWWorld::ESMStore& store = world.getStore();
        MWMechanics::MechanicsManager mechanics{ Oblivion::actorRules() };
        ESM4::Cell interior{};
        ESM4::Cell exterior{};
        MWWorld::Ptr actor;

        static ESM::FormKey stable(unsigned id) { return ESM::FormKey::content("headless.esm", id); }

        explicit ExteriorGridActor(bool startOutside)
        {
            fixture.mEnvironment.setMechanicsManager(mechanics);
            world.initializePhysics(new osg::Group);
            MWClass::Npc::registerSelf();
            MWClass::OblivionNpc::registerSelf();
            world.setupPlayer();

            interior.mId = ESM::RefId(ESM::FormId{ 0x901, 0 });
            interior.mFormKey = stable(0x901);
            interior.mCellFlags = ESM4::CELL_Interior;
            store.getWritable<ESM4::Cell>().insertStatic(interior, interior.mFormKey);
            ESM4::World space{};
            space.mId = { 0x90a, 0 };
            store.getWritable<ESM4::World>().insertStatic(space, stable(0x90a));
            exterior.mId = ESM::RefId(ESM::FormId{ 0x902, 0 });
            exterior.mFormKey = stable(0x902);
            exterior.mParent = ESM::RefId(space.mId);
            exterior.mParentKey = stable(0x90a);
            store.getWritable<ESM4::Cell>().insertStatic(exterior, exterior.mFormKey);

            ESM4::Pathgrid grid{};
            grid.mFormKey = stable(0x903);
            grid.mData = 2;
            grid.mNodes = { { 300, 0, 0, 1, 0, 0 }, { 700, 0, 0, 1, 0, 0 } };
            grid.mLinks = { { 0, 1 }, { 1, 0 } };
            MWWorld::gamePathgrids(store).registerPathgrid(grid, exterior.mFormKey);

            ESM4::Race race{};
            race.mId = { 0x908, 0 };
            race.mAttribMale = race.mAttribFemale = { 40, 40, 40, 40, 40, 40, 40, 40 };
            store.getWritable<ESM4::Race>().insertStatic(race, stable(0x908));
            auto npc = *store.search<ESM4::Npc>(stable(0x800));
            npc.mId = { 0x909, 0 };
            npc.mFormKey = stable(0x909);
            npc.mRace = race.mId;
            store.getWritable<ESM4::Npc>().insertStatic(npc, npc.mFormKey);
            ESM4::ActorCharacter placed{};
            placed.mId = { 0x907, 0 };
            placed.mFormKey = stable(0x907);
            placed.mBaseObj = npc.mId;
            placed.mBaseKey = npc.mFormKey;
            placed.mParent = startOutside ? exterior.mId : interior.mId;
            store.getWritable<ESM4::ActorCharacter>().insertStatic(placed, placed.mFormKey);
            auto& cell = world.getWorldModel().getCell(placed.mParent);
            MWWorld::LiveCellRef<ESM4::Npc> live(placed, store.search<ESM4::Npc>(npc.mFormKey));
            actor = MWWorld::Ptr(cell.insert(&live), &cell);
            world.getWorldModel().registerPtr(actor);
            EXPECT_TRUE(MWWorld::Game::initializeNonPlayerActor(world, actor, ESM4::ActorValueProcess::Active));
        }

        void checkWander(bool holdEditorPosition);
    };
}

TEST(OblivionAiTest, OutdoorFindStopsWhenThePlayerEntersAnInterior)
{
    ExteriorGridActor grid(true);
    auto& world = grid.world;
    auto& store = grid.store;
    const auto& actor = grid.actor;
    world.getPlayer().setCell(&world.getWorldModel().getCell(grid.exterior.mId));
    ESM::Position position{};
    position.pos[0] = 700.f;
    world.getPlayerPtr().getRefData().setPosition(position);
    ESM4::AIPackage find{};
    find.mId = { 0x906, 0 };
    find.mFormKey = ExteriorGridActor::stable(0x906);
    find.mPackageType = AIPackageType::Find;
    find.mLocationData.mKind = PackageLocationKind::None;
    find.mTargetData.mKind = PackageTargetKind::SpecificReference;
    find.mTargetData.mReferenceKey = ESM::FormKey::dynamic("player", 1);
    ESM4::PackageCondition outside{};
    outside.mFunction = ESM4::FUN_IsInInterior;
    outside.mOperator = ESM4::ConditionOperator::Equal;
    outside.mRunOnTarget = true;
    find.mCanonicalConditions.push_back(outside);
    store.getWritable<ESM4::AIPackage>().insertStatic(find, find.mFormKey);
    MWMechanics::OblivionAiService ai(world);
    ASSERT_TRUE(ai.addScriptPackage(actor, find.mFormKey));
    ai.update(actor, .05f, true);
    ASSERT_EQ(ai.state(actor)->mPackage, find.mFormKey);
    ASSERT_EQ(ai.state(actor)->mPhase, PackagePhase::Path);
    for (int i = 0; i < 16; ++i)
        ai.update(actor, .05f, true);
    ASSERT_EQ(ai.state(actor)->mPhase, PackagePhase::Path);
    world.getPlayer().setCell(&world.getWorldModel().getCell(grid.interior.mId));
    for (int i = 0; i < 6; ++i)
        ai.update(actor, .05f, true);
    EXPECT_NE(ai.state(actor)->mPackage, find.mFormKey);
}

TEST(OblivionAiTest, MandatoryFindVisitReleasesItsDeadTargetAfterRestore)
{
    ExteriorGridActor grid(false);
    const auto stable = ExteriorGridActor::stable;
    const auto seeker = grid.actor.getCellRef().getFormKey();
    const auto base = stable(0x909);
    ESM4::ActorCharacter target{};
    target.mId = { 0x910, 0 };
    target.mFormKey = stable(0x910);
    target.mBaseKey = base;
    target.mBaseObj = ESM::FormId{ 0x909, 0 };
    target.mParent = grid.interior.mId;
    grid.store.getWritable<ESM4::ActorCharacter>().insertStatic(target, target.mFormKey);

    ESM4::AIPackage find{};
    find.mId = { 0x911, 0 };
    find.mFormKey = stable(0x911);
    find.mPackageType = AIPackageType::Find;
    find.mPackageFlags = ESM4::decodePackageFlags(0x6);
    find.mTargetData.mKind = PackageTargetKind::SpecificReference;
    find.mTargetData.mReferenceKey = target.mFormKey;
    grid.store.getWritable<ESM4::AIPackage>().insertStatic(find, find.mFormKey);

    ESM4::RuntimeState saved;
    saved.mPlayer.mReference = ESM::FormKey::dynamic("player", 1);
    saved.mPlayer.mCell = grid.interior.mFormKey;
    saved.mPlayer.mRace = stable(0x908);
    saved.mPlayer.mClass = ESM::FormKey::dynamic("fixture-class", 1);
    for (const auto& key : { seeker, target.mFormKey })
    {
        ESM4::RuntimeReferenceState reference;
        reference.mKey = key;
        reference.mBase = base;
        reference.mCell = grid.interior.mFormKey;
        saved.mReferences.push_back(reference);
    }
    ESM4::RuntimeActorAiState visiting;
    visiting.mActor = seeker;
    visiting.mBase = base;
    visiting.mCell = visiting.mLastValidCell = grid.interior.mFormKey;
    visiting.mPackage = find.mFormKey;
    visiting.mSource = ESM4::PackageSource::Base;
    visiting.mPackageType = find.mPackageType;
    visiting.mProcedure = ESM4::packageProcedure(find.mPackageType);
    visiting.mPhase = PackagePhase::Act;
    visiting.mTarget = target.mFormKey;

    auto& ai = *MWMechanics::packageService(grid.world);
    auto& combat = *MWMechanics::combatService(grid.world);
    combat.capture(saved);
    saved.mNativeActorLife.push_back({ target.mFormKey, base, ESM4::ActorLifePhase::Dead, 0.f, seeker });
    for (const bool highProcess : { true, false })
    {
        SCOPED_TRACE(highProcess);
        visiting.mTier = highProcess ? ESM4::ProcessTier::High : ESM4::ProcessTier::Low;
        saved.mActorAi = { visiting };
        combat.restore(saved, grid.store);
        ai.restore(saved);
        ai.update(grid.actor, highProcess ? .05f : .3f, highProcess);
        const auto* state = ai.state(grid.actor);
        ASSERT_NE(state, nullptr);
        EXPECT_EQ(state->mPhase, PackagePhase::Interrupted);
        EXPECT_EQ(state->mInterruptionReason, "find-target-dead");
        ESM4::RuntimeState captured;
        ai.capture(captured);
        EXPECT_TRUE(captured.mPendingPackageDone.empty());
    }
}

void ExteriorGridActor::checkWander(bool holdEditorPosition)
{
    ESM4::Static marker{};
    marker.mId = ESM::FormId{ 0x904, 0 };
    marker.mEditorId = "XMarker";
    store.getWritable<ESM4::Static>().insertStatic(marker, stable(0x904));
    ESM4::Reference anchor{};
    anchor.mId = ESM::FormId{ 0x905, 0 };
    anchor.mFormKey = stable(0x905);
    anchor.mBaseObj = marker.mId;
    anchor.mParent = exterior.mId;
    store.getWritable<ESM4::Reference>().insertStatic(anchor, anchor.mFormKey);

    ESM4::AIPackage wander{};
    wander.mId = { 0x906, 0 };
    wander.mFormKey = stable(0x906);
    wander.mPackageType = AIPackageType::Wander;
    wander.mLocationData.mKind = PackageLocationKind::NearReference;
    wander.mLocationData.mReferenceKey = anchor.mFormKey;
    wander.mLocationData.mRadius = 128;
    if (holdEditorPosition)
    {
        wander.mLocationData.mKind = PackageLocationKind::EditorLocation;
        wander.mLocationData.mReferenceKey = {};
        wander.mLocationData.mRadius = 0;
    }
    store.getWritable<ESM4::AIPackage>().insertStatic(wander, wander.mFormKey);

    MWMechanics::OblivionAiService ai(world);
    ASSERT_TRUE(ai.addScriptPackage(actor, wander.mFormKey));
    ai.update(actor, .05f, true);
    const auto* fresh = ai.state(actor);
    ASSERT_NE(fresh, nullptr);
    EXPECT_EQ(fresh->mDestinationCell, exterior.mFormKey);
    EXPECT_FLOAT_EQ(fresh->mDestinationPosition.pos[0], holdEditorPosition ? 0.f : 300.f);

    ESM4::RuntimeState saved;
    saved.mPlayer.mReference = ESM::FormKey::dynamic("player", 1);
    saved.mPlayer.mCell = interior.mFormKey;
    saved.mPlayer.mRace = stable(0x908);
    saved.mPlayer.mClass = ESM::FormKey::dynamic("fixture-class", 1);
    ESM4::RuntimeReferenceState reference;
    reference.mKey = actor.getCellRef().getFormKey();
    reference.mBase = stable(0x909);
    reference.mCell = holdEditorPosition ? exterior.mFormKey : interior.mFormKey;
    saved.mReferences.push_back(reference);
    ai.capture(saved);
    const auto actorState = std::ranges::find(saved.mActorAi, actor.getCellRef().getFormKey(), &ESM4::RuntimeActorAiState::mActor);
    ASSERT_NE(actorState, saved.mActorAi.end());
    if (holdEditorPosition)
    {
        actorState->mPhase = ESM4::PackagePhase::Wait;
        actorState->mHasDestination = true;
        actorState->mDestinationPosition.pos[0] = 700.f;
    }
    else
    {
        actorState->mPhase = ESM4::PackagePhase::Interrupted;
        actorState->mInterruptionReason = "target-unresolved";
        actorState->mHasDestination = false;
        actorState->mDestinationCell = {};
    }
    ai.restore(saved);
    ai.update(actor, .05f, true);
    const auto* current = ai.state(actor);
    ASSERT_NE(current, nullptr);
    EXPECT_EQ(current->mDestinationCell, exterior.mFormKey);
    EXPECT_FLOAT_EQ(current->mDestinationPosition.pos[0], holdEditorPosition ? 700.f : 300.f);
    EXPECT_TRUE(current->mInterruptionReason.empty());
}

TEST(OblivionAiTest, ExteriorWanderFindsNearestPathgridPointWhenMarkerRadiusIsEmpty)
{
    ExteriorGridActor(false).checkWander(false);
}

TEST(OblivionAiTest, ZeroRadiusEditorWanderPreservesSavedWaitDestination)
{
    ExteriorGridActor(true).checkWander(true);
}

// A CurrentLocation Travel package is a holding intent while an Escort
// supplies the recipient's actual movement. Losing that overlay must not send
// the recipient back to the location saved before the encounter.
TEST(OblivionAiTest, PausedEscortKeepsRecipientAtCurrentPositionWithoutAdvancingHoldingPackage)
{
    for (const auto paused : {ESM4::PackagePhase::Stalled, ESM4::PackagePhase::Interrupted})
    {
        SCOPED_TRACE(static_cast<int>(paused));
        TestingOpenMW::NativeWorldFixture fixture;
        auto& world = fixture.mWorld;
        auto& store = world.getStore();
        MWMechanics::MechanicsManager mechanics{ Oblivion::actorRules() };
        fixture.mEnvironment.setMechanicsManager(mechanics);
        world.initializePhysics(new osg::Group);
        MWClass::Npc::registerSelf(); MWClass::OblivionNpc::registerSelf();
        world.setupPlayer();
        const auto stable = [](unsigned id) { return ESM::FormKey::content("headless.esm", id); };
        ESM4::Cell cell{}; cell.mId = ESM::RefId(ESM::FormId{1, 0});
        cell.mFormKey = stable(1); cell.mCellFlags = ESM4::CELL_Interior;
        store.getWritable<ESM4::Cell>().insertStatic(cell, cell.mFormKey);
        auto& resident = world.getWorldModel().getCell(cell.mId);
        ESM4::Race race{}; race.mId = {0x810, 0};
        race.mAttribMale = race.mAttribFemale = {40,40,40,40,40,40,40,40};
        store.getWritable<ESM4::Race>().insertStatic(race, stable(0x810));
        const auto makePackage = [&](unsigned id, ESM4::AIPackageType type) {
            ESM4::AIPackage package{}; package.mId = {id,0}; package.mFormKey = stable(id);
            package.mPackageType = type;
            package.mLocationData.mKind = ESM4::PackageLocationKind::CurrentLocation;
            package.mTargetData.mDistance = 150;
            store.getWritable<ESM4::AIPackage>().insertStatic(package, package.mFormKey);
        };
        makePackage(0xa00, ESM4::AIPackageType::Escort);
        makePackage(0xa01, ESM4::AIPackageType::Travel);
        const auto makeActor = [&](unsigned id, unsigned package, float x) {
            auto npc = *store.search<ESM4::Npc>(stable(0x800));
            npc.mId = {id+0x200,0}; npc.mFormKey = stable(id+0x200); npc.mRace = race.mId;
            npc.mAIPackageKeys = {stable(package)};
            store.getWritable<ESM4::Npc>().insertStatic(npc, npc.mFormKey);
            ESM4::ActorCharacter reference{}; reference.mId = {id,0}; reference.mFormKey = stable(id);
            reference.mBaseObj = npc.mId; reference.mBaseKey = npc.mFormKey;
            store.getWritable<ESM4::ActorCharacter>().insertStatic(reference, reference.mFormKey);
            MWWorld::LiveCellRef<ESM4::Npc> live(reference, store.search<ESM4::Npc>(npc.mFormKey));
            MWWorld::Ptr ptr(resident.insert(&live), &resident);
            auto position = ptr.getRefData().getPosition(); position.pos[0] = x;
            ptr.getRefData().setPosition(position);
            world.getWorldModel().registerPtr(ptr);
            EXPECT_TRUE(MWWorld::Game::initializeNonPlayerActor(world, ptr, ESM4::ActorValueProcess::Active));
            return ptr;
        };
        const auto leader = makeActor(0x900, 0xa00, 500);
        const auto recipient = makeActor(0x901, 0xa01, 300);
        ESM4::RuntimeState saved;
        saved.mPlayer.mReference = ESM::FormKey::dynamic("player",1);
        saved.mPlayer.mCell = cell.mFormKey;
        saved.mPlayer.mRace = stable(0x810);
        saved.mPlayer.mClass = ESM::FormKey::dynamic("fixture-class",1);
        const auto remember = [&](const MWWorld::Ptr& actor, unsigned package,
                                  ESM4::AIPackageType type, ESM4::PackagePhase phase) {
            ESM4::RuntimeReferenceState reference;
            reference.mKey = actor.getCellRef().getFormKey();
            reference.mBase = actor.get<ESM4::Npc>()->mBase->mFormKey;
            reference.mCell = cell.mFormKey; saved.mReferences.push_back(reference);
            ESM4::RuntimeActorAiState state;
            state.mActor = reference.mKey; state.mBase = reference.mBase; state.mCell = cell.mFormKey;
            state.mPackage = stable(package); state.mPackageType = type;
            state.mProcedure = ESM4::packageProcedure(type);
            state.mDurationRemaining = 24; state.mConditionResult = ESM4::ConditionResult::True;
            state.mSource = ESM4::PackageSource::Base; state.mSelectionGeneration = 1;
            state.mPhase = phase; state.mTier = ESM4::ProcessTier::High;
            state.mLastValidCell = cell.mFormKey; state.mLastValidPosition = actor.getRefData().getPosition();
            state.mDestinationCell = cell.mFormKey; state.mHasDestination = true;
            state.mDestinationPosition.pos[0] = -1000; // Old holding position.
            if (type == ESM4::AIPackageType::Escort) state.mTarget = stable(0x901);
            saved.mActorAi.push_back(state);
        };
        remember(leader, 0xa00, ESM4::AIPackageType::Escort, paused);
        remember(recipient, 0xa01, ESM4::AIPackageType::Travel, ESM4::PackagePhase::Path);
        auto& ai = *MWMechanics::packageService(world);
        ai.restore(saved);
        ASSERT_TRUE(ai.isEscortRecipient(recipient));
        EXPECT_FALSE(ai.isEscortRecipient(leader));
        const auto before = *ai.state(recipient);
        auto& movement = recipient.getClass().getMovementSettings(recipient);
        movement.mPosition[1] = 1; // A prior controller must be stopped.
        for (unsigned frame = 0; frame < 5; ++frame) ai.update(recipient, 1.f/60, true);
        const auto* after = ai.state(recipient);
        ASSERT_NE(after, nullptr);
        EXPECT_EQ(after->mPackage, before.mPackage);
        EXPECT_EQ(after->mPhase, before.mPhase);
        EXPECT_EQ(after->mRouteGeneration, before.mRouteGeneration);
        EXPECT_EQ(after->mNoProgressSeconds, before.mNoProgressSeconds);
        EXPECT_EQ(after->mDestinationPosition, before.mDestinationPosition);
        EXPECT_EQ(movement.mPosition[0], 0);
        EXPECT_EQ(movement.mPosition[1], 0);
        EXPECT_EQ(recipient.getRefData().getPosition().pos[0], 300);
        ESM4::RuntimeState captured; ai.capture(captured);
        EXPECT_TRUE(captured.mPendingPackageDone.empty());
    }
}

TEST(OblivionAiTest, CompletedAuthoredTravelCatchesUpToEscortWithoutReplayingCompletion)
{
    for (const auto paused : {ESM4::PackagePhase::Path, ESM4::PackagePhase::Stalled})
    {
        SCOPED_TRACE(static_cast<int>(paused));
        TestingOpenMW::NativeWorldFixture fixture;
        auto& world = fixture.mWorld;
        auto& store = world.getStore();
        MWMechanics::MechanicsManager mechanics{ Oblivion::actorRules() };
        fixture.mEnvironment.setMechanicsManager(mechanics);
        world.initializePhysics(new osg::Group);
        MWClass::Npc::registerSelf(); MWClass::OblivionNpc::registerSelf();
        world.setupPlayer();
        const auto stable = [](unsigned id) { return ESM::FormKey::content("headless.esm", id); };
        ESM4::Cell cell{}; cell.mId = ESM::RefId(ESM::FormId{1, 0});
        cell.mFormKey = stable(1); cell.mCellFlags = ESM4::CELL_Interior;
        store.getWritable<ESM4::Cell>().insertStatic(cell, cell.mFormKey);
        auto& resident = world.getWorldModel().getCell(cell.mId);
        ESM4::Race race{}; race.mId = {0x810, 0};
        race.mAttribMale = race.mAttribFemale = {40,40,40,40,40,40,40,40};
        store.getWritable<ESM4::Race>().insertStatic(race, stable(0x810));
        const auto makePackage = [&](unsigned id, ESM4::AIPackageType type) {
            ESM4::AIPackage package{}; package.mId = {id,0}; package.mFormKey = stable(id);
            package.mPackageType = type;
            package.mLocationData.mKind = ESM4::PackageLocationKind::NearReference;
            package.mTargetData.mDistance = 150;
            store.getWritable<ESM4::AIPackage>().insertStatic(package, package.mFormKey);
        };
        makePackage(0xa00, ESM4::AIPackageType::Escort);
        makePackage(0xa01, ESM4::AIPackageType::Travel);
        const auto makeActor = [&](unsigned id, unsigned package, float x) {
            auto npc = *store.search<ESM4::Npc>(stable(0x800));
            npc.mId = {id+0x200,0}; npc.mFormKey = stable(id+0x200); npc.mRace = race.mId;
            npc.mAIPackageKeys = {stable(package)};
            store.getWritable<ESM4::Npc>().insertStatic(npc, npc.mFormKey);
            ESM4::ActorCharacter reference{}; reference.mId = {id,0}; reference.mFormKey = stable(id);
            reference.mBaseObj = npc.mId; reference.mBaseKey = npc.mFormKey;
            store.getWritable<ESM4::ActorCharacter>().insertStatic(reference, reference.mFormKey);
            MWWorld::LiveCellRef<ESM4::Npc> live(reference, store.search<ESM4::Npc>(npc.mFormKey));
            MWWorld::Ptr ptr(resident.insert(&live), &resident);
            auto position = ptr.getRefData().getPosition(); position.pos[0] = x;
            ptr.getRefData().setPosition(position);
            world.getWorldModel().registerPtr(ptr);
            EXPECT_TRUE(MWWorld::Game::initializeNonPlayerActor(world, ptr, ESM4::ActorValueProcess::Active));
            return ptr;
        };
        const auto leader = makeActor(0x900, 0xa00, 500);
        const auto recipient = makeActor(0x901, 0xa01, 300);
        ESM4::RuntimeState saved;
        saved.mPlayer.mReference = ESM::FormKey::dynamic("player",1);
        saved.mPlayer.mCell = cell.mFormKey;
        saved.mPlayer.mRace = stable(0x810);
        saved.mPlayer.mClass = ESM::FormKey::dynamic("fixture-class",1);
        const auto remember = [&](const MWWorld::Ptr& actor, unsigned package,
                                  ESM4::AIPackageType type, ESM4::PackagePhase phase) {
            ESM4::RuntimeReferenceState reference;
            reference.mKey = actor.getCellRef().getFormKey();
            reference.mBase = actor.get<ESM4::Npc>()->mBase->mFormKey;
            reference.mCell = cell.mFormKey; saved.mReferences.push_back(reference);
            ESM4::RuntimeActorAiState state;
            state.mActor = reference.mKey; state.mBase = reference.mBase; state.mCell = cell.mFormKey;
            state.mPackage = stable(package); state.mPackageType = type;
            state.mProcedure = ESM4::packageProcedure(type);
            state.mDurationRemaining = 24; state.mConditionResult = ESM4::ConditionResult::True;
            state.mSource = ESM4::PackageSource::Base; state.mSelectionGeneration = 1;
            state.mPhase = phase; state.mTier = ESM4::ProcessTier::High;
            state.mLastValidCell = cell.mFormKey; state.mLastValidPosition = actor.getRefData().getPosition();
            state.mDestinationCell = cell.mFormKey; state.mHasDestination = true;
            state.mDestinationPosition = actor.getRefData().getPosition();
            state.mDestinationPosition.pos[0] += 100;
            if (type == ESM4::AIPackageType::Escort) state.mTarget = stable(0x901);
            saved.mActorAi.push_back(state);
        };
        remember(leader, 0xa00, ESM4::AIPackageType::Escort, paused);
        remember(recipient, 0xa01, ESM4::AIPackageType::Travel, ESM4::PackagePhase::Complete);
        auto& ai = *MWMechanics::packageService(world);
        ai.restore(saved);
        ASSERT_TRUE(ai.isEscortRecipient(recipient));
        EXPECT_FALSE(ai.isEscortRecipient(leader));
        const auto before = *ai.state(recipient);
        auto& movement = recipient.getClass().getMovementSettings(recipient);
        movement.mPosition[1] = 1; // A prior controller must be stopped.
        for (unsigned frame = 0; frame < 5; ++frame) ai.update(recipient, 1.f/60, true);
        const auto* after = ai.state(recipient);
        ASSERT_NE(after, nullptr);
        EXPECT_EQ(after->mPackage, before.mPackage);
        EXPECT_EQ(after->mPhase, before.mPhase);
        EXPECT_EQ(after->mRouteGeneration, before.mRouteGeneration);
        EXPECT_EQ(after->mNoProgressSeconds, before.mNoProgressSeconds);
        EXPECT_EQ(after->mDestinationPosition, before.mDestinationPosition);
        // This headless fixture has no navigation tiles. Runtime continuation
        // tests movement; here the completed package must survive the overlay.
        EXPECT_EQ(movement.mPosition[0], 0);
        EXPECT_EQ(movement.mPosition[1], 0);
        EXPECT_EQ(recipient.getRefData().getPosition().pos[0], 300);
        ESM4::RuntimeState captured; ai.capture(captured);
        EXPECT_TRUE(captured.mPendingPackageDone.empty());
        saved.mActorAi = captured.mActorAi;
        for (auto& state : saved.mActorAi)
            if (state.mActor == stable(0x900)) state.mPhase = ESM4::PackagePhase::Complete;
        ai.restore(saved);
        EXPECT_FALSE(ai.isEscortRecipient(recipient));
    }
}

TEST(OblivionAiTest, StationaryEscortRecipientCanYieldWithoutChangingItsTravelPhase)
{
    ESM4::RuntimeActorAiState recipient;
    recipient.mPackageType = ESM4::AIPackageType::Travel;
    recipient.mPhase = ESM4::PackagePhase::Path;
    recipient.mHasDestination = true;
    EXPECT_FALSE(MWMechanics::oblivionActorCanProactivelyYield(recipient));
    EXPECT_TRUE(MWMechanics::oblivionActorCanProactivelyYield(recipient, true));
    recipient.mRestrained = true;
    EXPECT_FALSE(MWMechanics::oblivionActorCanProactivelyYield(recipient, true));
    recipient.mRestrained = false; recipient.mActionReserved = true;
    EXPECT_FALSE(MWMechanics::oblivionActorCanProactivelyYield(recipient, true));
    recipient.mActionReserved = false;
    // Actual blocked third-ambush geometry. A step must increase clearance
    // from the leader; it must not require replacing either package's goal.
    const osg::Vec3f receiver(2852.0923f,6473.165f,-1171.1573f);
    const osg::Vec3f leader(2886.1506f,6425.1045f,-1180.572f);
    const auto direction = MWMechanics::oblivionProactiveYieldDirection(receiver, leader,
        osg::Vec3f(901.9102f,6977.626f,-1248.f), osg::Vec3f(1496.0852f,5398.7046f,-967.9122f));
    ASSERT_TRUE(direction);
    EXPECT_GT((receiver + *direction * 32 - leader).length(), (receiver-leader).length());
    EXPECT_EQ(recipient.mPhase, ESM4::PackagePhase::Path);
}

TEST(OblivionAiTest, HorseClassificationUsesCreatureTypeRegardlessOfNames)
{
    TestingOpenMW::NativeWorldFixture fixture;
    MWMechanics::OblivionAiService ai(fixture.mWorld);
    MWClass::ESM4Creature::registerSelf();
    ESM4::Creature base{};
    base.mId = { 0x821, 0 };
    base.mFormKey = ESM::FormKey::content("headless.esm", 0x821);
    ESM4::ActorCreature placed{};
    placed.mId = { 0x921, 0 };
    placed.mFormKey = ESM::FormKey::content("headless.esm", 0x921);
    placed.mBaseObj = base.mId;
    placed.mBaseKey = base.mFormKey;
    MWWorld::LiveCellRef<ESM4::Creature> live(placed, &base);
    const MWWorld::Ptr actor(&live, nullptr);
    base.mData.creatureType = 4;
    base.mEditorId = "DAHircineUnicorn";
    base.mFullName = "Unicorn";
    EXPECT_TRUE(ai.isHorse(actor));
    base.mData.creatureType = 0;
    base.mEditorId = "ShadowmereFollower";
    base.mFullName = "Horse Trainer";
    EXPECT_FALSE(ai.isHorse(actor));
}
