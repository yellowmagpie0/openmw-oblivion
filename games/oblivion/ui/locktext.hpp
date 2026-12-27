#pragma once

#include <algorithm>
#include <array>
#include <string>
#include <string_view>

namespace MWWorld
{
    class ESMStore;
}

namespace Oblivion::Ui
{
    using OpenScrollNames = std::array<std::string_view, 5>;

    // The stock English master supplies the names through five Open
    // scrolls. Only use the common framing words if all records agree.
    inline std::string_view scrollDifficulty(const OpenScrollNames& names, int category, bool includeNoun)
    {
        if (category < 0 || category >= static_cast<int>(names.size()))
            return {};
        const auto name = names[category];
        const auto begin = name.find(' ');
        const auto end = name.rfind(' ');
        if (begin >= end || !std::ranges::all_of(names, [&](auto other) {
                return other.starts_with(name.substr(0, begin + 1)) && other.ends_with(name.substr(end));
            }))
            return {};
        return name.substr(begin + 1, includeNoun ? name.npos : end - begin - 1);
    }

    std::string lockLabel(const MWWorld::ESMStore& store, int level, bool effect = false);
}
