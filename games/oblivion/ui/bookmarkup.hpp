#pragma once

#include <components/misc/strings/algorithm.hpp>

#include <string>
#include <string_view>

namespace Oblivion::Ui
{
    // Some shipped BOOK records have a repeated '<', a missing '>' before
    // the next tag, or a single unmatched quote in an attribute. Keep the
    // repair local to TES4 and leave the body text and normal tags intact.
    inline std::string normalizeBookMarkup(std::string_view text, bool scroll = false)
    {
        std::string result;
        result.reserve(text.size());
        while (!text.empty())
        {
            const auto begin = text.find('<');
            const auto body = text.substr(0, begin);
            result.append(body);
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
            const bool lineBreak = Misc::StringUtils::ciEqual(tag, "br");
            const bool closingDiv = Misc::StringUtils::ciEqual(tag, "/div");
            const std::size_t newline = text.starts_with("\r\n") ? 2 : text.starts_with('\n') ? 1 : 0;
            const bool paragraphFollows = Misc::StringUtils::ciEqual(text.substr(newline, 3), "<p>");
            const bool continueParagraph = closingDiv && paragraphFollows
                && !Misc::StringUtils::ciEndsWith(result, "</font>");
            if (Misc::StringUtils::ciEqual(tag, "p") || (lineBreak && scroll) || continueParagraph)
            {
                // A source newline at the end of the preceding sentence
                // is part of the explicit break. Leave blank lines and
                // indentation at the start of the next sentence alone.
                const std::size_t endLine = body.ends_with("\r\n") ? 2 : body.ends_with('\n') ? 1 : 0;
                if (endLine && body.size() > endLine && body[body.size() - endLine - 1] > ' ')
                    result.resize(result.size() - endLine);
            }
            // A DIV placed between two breaks starts the paragraph
            // itself. Its source line ending isn't a third printed row.
            if (paragraphFollows && (Misc::StringUtils::ciEqual(tag, "div")
                    || Misc::StringUtils::ciStartsWith(tag, "div ")))
                text.remove_prefix(newline);
            if (lineBreak)
            {
                // Trailing blanks between a BR and the source newline do
                // not start an extra row in the printed text.
                const auto blanks = text.find_first_not_of(" \t");
                if (blanks != std::string_view::npos && (text[blanks] == '\n' || text[blanks] == '\r'))
                    text.remove_prefix(blanks);
            }
            // A paragraph immediately following a centered title continues
            // its alignment (as in the school captions in spell tomes).
            // Let the paragraph provide both breaks. A standalone closing
            // DIV still ends its row before any subsequent BR tags.
            if (continueParagraph)
            {
                text.remove_prefix(newline);
                continue;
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
