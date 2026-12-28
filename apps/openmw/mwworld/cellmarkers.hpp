#pragma once

#include "cellstore.hpp"

#include <components/esm4/loadstat.hpp>
#include <components/misc/strings/algorithm.hpp>

#include <cmath>
#include <optional>
#include <string_view>

namespace MWWorld
{
    inline std::optional<ESM::Position> searchMarkerPosition(const CellStore& cellStore, std::string_view editorId)
    {
        for (const auto& marker : cellStore.getReadOnlyEsm4Statics().mList)
            if (Misc::StringUtils::ciEqual(marker.mBase->mEditorId, editorId))
                return marker.mRef.getPosition();
        return std::nullopt;
    }

    // Clockwise from the cell's positive Y axis, in radians.
    inline float esm4NorthAngle(const CellStore& cell)
    {
        if (!cell.isExterior())
            if (const auto north = searchMarkerPosition(cell, "NorthMarker"); north && std::isfinite(north->rot[2]))
                return north->rot[2];
        return 0.f;
    }
}
