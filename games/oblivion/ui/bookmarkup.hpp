#pragma once

#include <components/misc/strings/algorithm.hpp>

#include <string>
#include <string_view>

namespace Oblivion::Ui
{
    // Some shipped BOOK records have a repeated '<', a missing '>' before
    // the next tag, or a single unmatched quote in an attribute. Keep the
    // repair local to TES4 and leave the body text and normal tags intact.
    inline std::string normalizeBookMarkup(std::string_view text)
    {
        std::string result;
        result.reserve(text.size());
        while (!text.empty())
        {
            const auto begin = text.find('<');
            result.append(text.substr(0, begin));
            if (begin == std::string_view::npos)
                break;
            text.remove_prefix(begin + 1);
            const auto end = text.find_first_of("<>");
            auto tag = std::string(text.substr(0, end));
            text.remove_prefix(tag.size());
            if (!text.empty() && text.front() == '>')
                text.remove_prefix(1);
            if (tag.empty())
                continue;
            // A paragraph immediately following a centered title continues
            // its alignment (as in the school captions in spell tomes).
            // Let the paragraph provide both breaks. A standalone closing
            // DIV still ends its row before any subsequent BR tags.
            if (Misc::StringUtils::ciEqual(tag, "/div"))
            {
                const std::size_t newline = text.starts_with("\r\n") ? 2 : text.starts_with('\n') ? 1 : 0;
                if (Misc::StringUtils::ciEqual(text.substr(newline, 3), "<p>"))
                {
                    text.remove_prefix(newline);
                    continue;
                }
            }
            Misc::StringUtils::replaceAll(tag, "“", "\"");
            Misc::StringUtils::replaceAll(tag, "”", "\"");
            char quote = 0;
            for (std::size_t i = 0; i < tag.size(); ++i)
            {
                if (quote)
                {
                    if (tag[i] == quote)
                        quote = 0;
                }
                else if (tag[i] == '\'' || tag[i] == '"')
                {
                    if (i && tag[i - 1] == '=')
                        quote = tag[i];
                }
            }
            result += '<';
            result += tag;
            if (quote)
                result += quote;
            result += '>';
        }
        return result;
    }
}
