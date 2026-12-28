#ifndef OPENMW_MWGUI_WORLD_MAP_PROJECTION_H
#define OPENMW_MWGUI_WORLD_MAP_PROJECTION_H

#include <components/misc/constants.hpp>
#include <components/esm4/loadwrld.hpp>

#include <MyGUI_Types.h>
#include <osg/Image>
#include <osg/Vec2f>

#include <algorithm>
#include <cmath>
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

    struct WorldMapExtent
    {
        int mHeight;
        float mTextureBottom;
    };

    inline WorldMapExtent worldMapExtent(const ESM4::World::Map& map, const osg::Image& image)
    {
        const float bottom = worldMapTextureBottom(map, image.s(), image.t());
        const WorldMapExtent full{ static_cast<int>(map.height), bottom };
        if (!image.data() || image.s() <= 0 || image.t() <= 0 || bottom <= 0)
            return full;

        // Cyrodiil has black padding even inside the WRLD rectangle. Check
        // the actual image once per atlas so replacements can use all rows.
        // Crop both the UV and the canvas, preserving the WRLD projection.
        const auto blank = [&](int row) {
            for (int x = 0; x < image.s(); ++x)
            {
                const auto pixel = image.getColor(x, row);
                if (pixel.a() > 0 && (pixel.r() > 0 || pixel.g() > 0 || pixel.b() > 0))
                    return false;
            }
            return true;
        };
        const int rows = std::min(image.t(), static_cast<int>(std::ceil(image.t() * bottom)));
        int visible = rows;
        while (visible && blank(visible - 1))
            --visible;
        if (!visible || rows - visible < 4)
            return full;
        const float cropped = float(visible) / image.t();
        return { std::max(1, static_cast<int>(std::lround(map.height * cropped / bottom))), cropped };
    }

    // WRLD names the corner cells of a north-up image, including both
    // endpoints. The north and east edges lie beyond the last cell origin.
    inline osg::Vec2f projectWorldMap(const ESM4::World::Map& map, float x, float y)
    {
        constexpr float cellSize = Constants::ESM4CellSizeInUnits;
        return { (x / cellSize - map.NWcellX) / (map.SEcellX + 1 - map.NWcellX) * map.width,
            (map.NWcellY + 1 - y / cellSize) / (map.NWcellY + 1 - map.SEcellY) * map.height };
    }

    inline std::optional<osg::Vec2f> unprojectWorldMap(const ESM4::World::Map& map, float x, float y)
    {
        if (!hasWorldMapBounds(map) || !(x >= 0 && x < map.width && y >= 0 && y < map.height))
            return std::nullopt;
        constexpr float cellSize = Constants::ESM4CellSizeInUnits;
        return osg::Vec2f((map.NWcellX + x / map.width * (map.SEcellX + 1 - map.NWcellX)) * cellSize,
            (map.NWcellY + 1 - y / map.height * (map.NWcellY + 1 - map.SEcellY)) * cellSize);
    }
}
#endif
