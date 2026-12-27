#pragma once

#include <string_view>

namespace Oblivion::Ui
{
    // The XML subtracts one column width from the row. On Active Effects
    // the magnitude and time are centered further left than the cost.
    // Keep the template's 16-unit gap before the first occupied column.
    inline float magicNameWidth(const auto& read, bool magnitude, bool duration, bool cost)
    {
        if (!magnitude && !duration && !cost)
            return 0;
        const std::string_view column = magnitude ? "magic_item_magnitude"
            : duration ? "magic_item_duration" : "magic_item_cost";
        return read(column, "x") - read(column, "wrapwidth") / 2 - read("magic_item_name", "x") - 16;
    }
}
