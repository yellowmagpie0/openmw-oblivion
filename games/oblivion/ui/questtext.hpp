#pragma once

#include <components/esm4/loadqust.hpp>

#include <algorithm>
#include <cstdint>
#include <span>
#include <string>

namespace Oblivion::Ui
{
    // Indices are local to the stage and count script-only entries too.
    // Keep the selection made before result scripts changed the world.
    inline std::string questNotificationText(std::span<const ESM4::Quest::JournalEntry> entries, int stage,
        std::span<const std::uint32_t> selected)
    {
        std::string body;
        std::uint32_t ordinal = 0;
        for (const auto& entry : entries)
        {
            if (entry.mStage != stage)
                continue;
            if (!std::ranges::binary_search(selected, ordinal++)
                || entry.mText.find_first_not_of(" \t\r\n") == std::string::npos)
                continue;
            if (!body.empty())
                body += '\n';
            body += entry.mText;
        }
        return body;
    }
}
