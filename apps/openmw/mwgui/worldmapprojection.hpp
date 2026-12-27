#ifndef OPENMW_MWGUI_WORLD_MAP_PROJECTION_H
#define OPENMW_MWGUI_WORLD_MAP_PROJECTION_H

#include <components/misc/constants.hpp>
#include <components/esm4/loadwrld.hpp>

#include <MyGUI_Types.h>
#include <osg/Vec2f>

#include <algorithm>
#include <optional>

namespace MWGui
{
    // All three flags occupy the upper portion of a 32 x 64 texture. The
    // tip is around (14, 38), well above the bottom of the transparent area.
    // Anchor that tip, not the texture's center, on the projected location.
    inline MyGUI::IntCoord mapFlagBounds(MyGUI::IntPoint point)
    {
        return { point.left - 9, point.top - 24, 20, 40 };
    }

    inline MyGUI::IntPoint mapFlagTip(const MyGUI::IntCoord& bounds)
    {
        const auto origin = mapFlagBounds({});
        return { bounds.left - origin.left, bounds.top - origin.top };
    }

    inline bool hasWorldMapBounds(const ESM4::World::Map& map)
    {
        return map.width > 0 && map.height > 0 && map.NWcellX < map.SEcellX && map.NWcellY > map.SEcellY;
    }

    inline float worldMapTextureBottom(const ESM4::World::Map& map, int textureWidth, int textureHeight)
    {
        if (textureHeight <= 0 || textureWidth <= 0)
            return 1.f;
        return std::min(1.f, (float(map.height) / map.width) * (float(textureWidth) / textureHeight));
    }

    // WRLD describes a north-up image in TES4 exterior cell coordinates.
    inline osg::Vec2f projectWorldMap(const ESM4::World::Map& map, float x, float y)
    {
        constexpr float cellSize = Constants::ESM4CellSizeInUnits;
        return { (x / cellSize - map.NWcellX) / (map.SEcellX - map.NWcellX) * map.width,
            (map.NWcellY - y / cellSize) / (map.NWcellY - map.SEcellY) * map.height };
    }

    inline std::optional<osg::Vec2f> unprojectWorldMap(const ESM4::World::Map& map, float x, float y)
    {
        if (!hasWorldMapBounds(map) || !(x >= 0 && x < map.width && y >= 0 && y < map.height))
            return std::nullopt;
        constexpr float cellSize = Constants::ESM4CellSizeInUnits;
        return osg::Vec2f((map.NWcellX + x / map.width * (map.SEcellX - map.NWcellX)) * cellSize,
            (map.NWcellY - y / map.height * (map.NWcellY - map.SEcellY)) * cellSize);
    }
}
#endif
