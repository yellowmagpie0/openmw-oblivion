#include "oblivionworldfixture.hpp"

#include <components/esm4/loadrefr.hpp>

#include "games/oblivion/world/oblivionmaptravel.hpp"
#include "apps/openmw/mwgui/mapwindow.hpp"
#include "apps/openmw/mwgui/worldmapprojection.hpp"

#include <gtest/gtest.h>
#include <limits>

TEST(OblivionMapTravel, QuestAndWaypointFlagsKeepTheirTipOnTheProjectedPoint)
{
    for (const auto point : { MyGUI::IntPoint{ 0, 0 }, MyGUI::IntPoint{ 101, 237 }, MyGUI::IntPoint{ 2054, 1829 } })
    {
        const auto bounds = MWGui::mapFlagBounds(point);
        EXPECT_EQ(bounds.height, 2 * bounds.width);
        EXPECT_EQ(bounds.left + 9, point.left);
        EXPECT_EQ(bounds.top + 24, point.top);
        EXPECT_EQ(MWGui::mapFlagTip(bounds), point);
    }
}

TEST(OblivionMapTravel, HiddenUndiscoveredAndDeletedMarkersRejectTravelBeforeMoving)
{
    TestingOpenMW::NativeWorldFixture fixture;
    ESM4::Reference marker{};
    marker.mFormKey = ESM::FormKey::content("headless.esm", 0xab0);
    marker.mIsMapMarker = true;
    for (const auto flags : { 0, 1, 2 })
    {
        marker.mMapMarkerFlags = flags;
        EXPECT_FALSE(MWWorld::travelToOblivionMapMarker(fixture.mWorld, marker).empty());
    }
    marker.mMapMarkerFlags = 3;
    marker.mFlags = ESM4::Rec_Deleted;
    EXPECT_FALSE(MWWorld::travelToOblivionMapMarker(fixture.mWorld, marker).empty());
    marker.mFlags = 0;
    marker.mIsMapMarker = false;
    EXPECT_FALSE(MWWorld::travelToOblivionMapMarker(fixture.mWorld, marker).empty());
}

TEST(OblivionMapTravel, OneWaypointMovesAcrossWorldspacesWithoutReplacingCellNotes)
{
    MWGui::CustomMarkerCollection markers;
    const ESM::CustomMarker note{ 100, 200, ESM::RefId::esm3ExteriorCell(0, 0), {} };
    const ESM::CustomMarker interior{ -100, 24, ESM::RefId(ESM::FormId{ 0x1fbb9, 1 }), {} };
    const ESM::CustomMarker world{ 2400, 300, ESM::RefId(ESM::FormId{ 0x3c, 1 }), {} };
    markers.addMarker(note);
    EXPECT_FALSE(markers.waypoint());
    auto invalid = interior;
    invalid.mWorldX = std::numeric_limits<float>::quiet_NaN();
    markers.addMarker(invalid);
    EXPECT_FALSE(markers.waypoint());
    markers.setWaypoint(interior);
    ASSERT_NE(markers.waypoint(), nullptr);
    EXPECT_EQ(*markers.waypoint(), interior);
    markers.setWaypoint(world);
    markers.setWaypoint(invalid);
    ASSERT_NE(markers.waypoint(), nullptr);
    EXPECT_EQ(*markers.waypoint(), world);
    EXPECT_EQ(markers.size(), 2);
    markers.setWaypoint(note);
    ASSERT_NE(markers.waypoint(), nullptr);
    EXPECT_EQ(*markers.waypoint(), world);
    markers.setWaypoint(std::nullopt);
    EXPECT_FALSE(markers.waypoint());
    ASSERT_EQ(markers.size(), 1);
    EXPECT_EQ(markers.begin()->second, note);
}

TEST(OblivionMapTravel, WaypointUsesAtlasCoordinatesAndRejectsClicksOutsideTheImage)
{
    ESM4::World::Map map{ 2055, 1830, -59, 47, 59, -58, 0, 0, 0 };
    for (osg::Vec2f pos : { osg::Vec2f(-59 * 4096, 48 * 4096), osg::Vec2f(-87.5f, 62.25f),
             osg::Vec2f(58 * 4096, -57 * 4096), osg::Vec2f(59.75f * 4096, -57.75f * 4096) })
    {
        const auto click = MWGui::projectWorldMap(map, pos.x(), pos.y());
        const auto resolved = MWGui::unprojectWorldMap(map, click.x(), click.y());
        ASSERT_TRUE(resolved);
        // Sub-unit tolerance for a float round trip across a 119-cell world.
        EXPECT_NEAR(resolved->x(), pos.x(), 0.1f);
        EXPECT_NEAR(resolved->y(), pos.y(), 0.1f);
    }
    EXPECT_FALSE(MWGui::unprojectWorldMap(map, -1, 0));
    EXPECT_FALSE(MWGui::unprojectWorldMap(map, 0, -1));
    EXPECT_FALSE(MWGui::unprojectWorldMap(map, 2055, 10));
    EXPECT_FALSE(MWGui::unprojectWorldMap(map, 0, 1830));
    EXPECT_FALSE(MWGui::unprojectWorldMap({}, 0, 0));
}

TEST(OblivionMapTravel, PaddedAtlasTrimsOnlyTheTrailingEmptyRowsAndKeepsMarkerScale)
{
    const ESM4::World::Map map{ 64, 56, -32, 28, 32, -28 };
    osg::ref_ptr<osg::Image> texture = new osg::Image;
    texture->allocateImage(32, 32, 1, GL_RGBA, GL_UNSIGNED_BYTE);
    for (int y = 0; y < texture->t(); ++y)
        for (int x = 0; x < texture->s(); ++x)
            texture->setColor({ 0, 0, 0, 1 }, x, y);
    EXPECT_EQ(MWGui::worldMapExtent(map, *texture).mHeight, 56);
    texture->setColor({ 1, 1, 1, 1 }, 31, 20);
    const auto cropped = MWGui::worldMapExtent(map, *texture);
    EXPECT_EQ(cropped.mHeight, 42);
    EXPECT_FLOAT_EQ(cropped.mTextureBottom, 21.f / 32);
    EXPECT_FLOAT_EQ(cropped.mHeight / cropped.mTextureBottom, 64.f);

    // A replacement using the entire authored region keeps its own extent.
    texture->setColor({ 1, 0, 0, 1 }, 0, 27);
    const auto full = MWGui::worldMapExtent(map, *texture);
    EXPECT_EQ(full.mHeight, 56);
    EXPECT_FLOAT_EQ(full.mTextureBottom, 28.f / 32);
}

TEST(OblivionMapTravel, ProvinceMapProjectsNorthUpAcrossTheAuthoredBounds)
{
    ESM4::World::Map map{};
    EXPECT_FALSE(MWGui::hasWorldMapBounds(map));
    map = { 2055, 1830, -59, 47, 59, -58 };
    ASSERT_TRUE(MWGui::hasWorldMapBounds(map));
    EXPECT_EQ(MWGui::projectWorldMap(map, -59 * 4096.f, 48 * 4096.f), osg::Vec2f(0, 0));
    EXPECT_EQ(MWGui::projectWorldMap(map, 60 * 4096.f, -58 * 4096.f), osg::Vec2f(2055, 1830));
    EXPECT_EQ(MWGui::projectWorldMap(map, 0.5f * 4096, -5 * 4096), osg::Vec2f(1027.5f, 915));
    EXPECT_GT(MWGui::projectWorldMap(map, -59 * 4096.f, 47 * 4096.f).y(), 0);
    EXPECT_LT(MWGui::projectWorldMap(map, 59 * 4096.f, -58 * 4096.f).x(), map.width);
    EXPECT_LT(MWGui::projectWorldMap(map, -60 * 4096.f, 0).x(), 0);
    EXPECT_NEAR(MWGui::worldMapTextureBottom(map, 2048, 2048), 1830.f / 2055, 0.0001f);
    EXPECT_EQ(MWGui::worldMapTextureBottom(map, 2048, 1024), 1.f);
    map.SEcellY = map.NWcellY;
    EXPECT_FALSE(MWGui::hasWorldMapBounds(map));
}

TEST(OblivionMapTravel, ProvinceMapTracksTheOriginalScrollAcrossCyrodiil)
{
    const ESM4::World::Map map{ 2055, 1830, -59, 47, 59, -58 };
    const auto exit = MWGui::projectWorldMap(map, 47073, 82958);
    // Artwork displacement from the sewer exit in 720p captures at XML zoom 200.
    // Allow two pixels for texture sampling and integer viewport positioning.
    const auto check = [&](float x, float y, float dx, float dy) {
        const auto delta = (MWGui::projectWorldMap(map, x, y) - exit) * 1.5f;
        EXPECT_NEAR(delta.x(), dx, 2.f);
        EXPECT_NEAR(delta.y(), dy, 2.f);
    };
    check(66239, -31943, 121, 727); // Bravil
    check(116218, 96940, 437, -88); // Cheydinhal
    check(-146938, -27082, -1228, 696); // Kvatch
}
