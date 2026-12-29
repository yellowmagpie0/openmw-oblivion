#include "oblivionworldfixture.hpp"

#include <components/esm/util.hpp>
#include <components/esm4/loadcell.hpp>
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

TEST(OblivionMapTravel, OnlyCityDestinationsUseNearbyEnabledHorseMarkersOnTheSameAtlas)
{
    const auto bytes = [](const auto& x) { return std::string(reinterpret_cast<const char*>(&x), sizeof(x)); };
    const std::string id("HorseMarker\0", 12);
    const auto edid = "EDID" + bytes(static_cast<std::uint16_t>(id.size())) + id;
    const auto record = "STAT" + bytes(static_cast<std::uint32_t>(edid.size())) + bytes(0u) + bytes(0xb01u)
        + bytes(0u) + edid;
    TestingOpenMW::NativeWorldFixture fixture(false, false, false, {}, {}, record, 1);
    auto& world = fixture.mWorld;
    auto& store = world.getStore();
    const auto key = [](unsigned n) { return ESM::FormKey::content("headless.esm", n); };
    ASSERT_EQ(store.findEsm4FormKey("HorseMarker"), key(0xb01));
    const ESM::RefId province(ESM::FormId{ 0xb02, 0 });
    const ESM::RefId island(ESM::FormId{ 0xb03, 0 });
    const auto room = [&](unsigned n, ESM::RefId atlas, bool inside = false) {
        ESM4::Cell cell{};
        cell.mId = ESM::RefId(ESM::FormId{ n, 0 });
        cell.mFormKey = key(n);
        cell.mParent = atlas;
        if (inside)
            cell.mCellFlags = ESM4::CELL_Interior;
        store.getWritable<ESM4::Cell>().insertStatic(cell, cell.mFormKey);
        return cell.mId;
    };
    const auto add = [&](unsigned n, ESM::RefId parent, float distance, unsigned flags = 0) {
        ESM4::Reference ref{};
        ref.mId = { n, 0 };
        ref.mFormKey = key(n);
        ref.mParent = parent;
        ref.mBaseObj = { 0xb01, 0 };
        ref.mBaseKey = key(0xb01);
        ref.mPos.pos[0] = distance * ESM::getCellSize(province);
        ref.mFlags = flags;
        store.getWritable<ESM4::Reference>().insertStatic(ref, ref.mFormKey);
    };
    const auto land = room(0xb04, province);
    add(0xb10, land, 11.f);
    add(0xb11, land, 1.f, ESM4::Rec_Disabled);
    add(0xb12, land, 1.f, ESM4::Rec_Deleted);
    add(0xb13, room(0xb05, island), 1.f);
    add(0xb14, room(0xb06, province, true), 1.f);
    ESM4::Reference marker{};
    marker.mMapMarker = ESM4::Map_City;
    EXPECT_EQ(MWWorld::findOblivionHorseMarker(world, marker, province), nullptr);
    add(0xb15, land, -6.1f);
    add(0xb16, land, 3.f);
    const auto* selected = MWWorld::findOblivionHorseMarker(world, marker, province);
    ASSERT_NE(selected, nullptr);
    EXPECT_EQ(selected->mFormKey, key(0xb16));
    marker.mMapMarker = ESM4::Map_Settlement;
    EXPECT_EQ(MWWorld::findOblivionHorseMarker(world, marker, province), nullptr);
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
