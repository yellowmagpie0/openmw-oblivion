#pragma once

#include <components/esm4/loadqust.hpp>

#include <algorithm>
#include <cstdint>
#include <span>
#include <string>

namespace Oblivion::Ui
{
    // MQ01's map tutorial names the action. The menu XML only supplies
    // the fallback for placing a marker, which is a different operation.
    inline std::string questTrackingLabel(std::span<const ESM4::Quest::JournalEntry> entries)
    {
        for (const auto& entry : entries)
        {
            if (entry.mStage != 96)
                continue;
            const auto start = entry.mText.find(". Select ");
            if (start == std::string::npos)
                continue;
            const auto end = entry.mText.find(" and press ", start + 2);
            if (end == std::string::npos)
                continue;
            const auto label = entry.mText.substr(start + 2, end - start - 2);
            if (label.ends_with(" quest") && label.find_first_of("<>\n\r.") == std::string::npos)
                return label;
        }
        return {};
    }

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
