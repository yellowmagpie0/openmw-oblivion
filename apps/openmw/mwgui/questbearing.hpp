#ifndef OPENMW_MWGUI_QUESTBEARING_H
#define OPENMW_MWGUI_QUESTBEARING_H

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
#include <string>
#include <vector>

#include <osg/Vec2f>

#include <apps/openmw/mwworld/questobjective.hpp>
#include <components/misc/constants.hpp>

namespace MWGui
{
    enum class QuestMap
    {
        Local,
        World
    };

    inline void collectQuestMarkers(std::vector<MWWorld::QuestMarker>& markers,
        const MWWorld::QuestObjective* objective, QuestMap map)
    {
        markers.clear();
        if (!objective)
            return;

        // Several targets can lead through the same door. Keep one flag there
        // and split the flags again once the routes diverge on the other side.
        const auto add = [&](const MWWorld::QuestMarker& marker) {
            const auto same = std::ranges::find_if(markers, [&](const auto& other) {
                return marker.mSpace == other.mSpace && marker.mPosition == other.mPosition;
            });
            if (same == markers.end())
                markers.push_back(marker);
            else if (!marker.mThroughDoor)
                same->mThroughDoor = false;
        };
        // Map It centers the first visible flag. Prefer targets in the room
        // over exits, then follow the quest's order.
        if (map == QuestMap::Local)
            for (const auto& destination : objective->mDestinations)
                if (destination.mInCurrentInterior && destination.mNearby)
                    add(*destination.mNearby);
        for (const auto& destination : objective->mDestinations)
        {
            if (map == QuestMap::World && destination.mWorldMap)
                add(*destination.mWorldMap);
            if (map == QuestMap::Local && !destination.mInCurrentInterior && destination.mNearby)
                add(*destination.mNearby);
        }
    }

    inline std::optional<float> questBearing(const osg::Vec2f& offset, const osg::Vec2f& forward)
    {
        if (offset.length2() <= 1.f || forward.length2() <= 1e-6f)
            return std::nullopt;

        // MyGUI rotates clockwise from the texture's upward-pointing tip.
        return std::atan2(forward.y() * offset.x() - forward.x() * offset.y(), forward * offset);
    }

    inline std::string questDistance(const osg::Vec2f& offset)
    {
        const float metres = offset.length() / Constants::UnitsPerMeter;
        if (metres < 999.5f)
            return std::format("{:.0f} m", metres);
        return std::format("{:.2f} km", metres / 1000.f);
    }
}

#endif
