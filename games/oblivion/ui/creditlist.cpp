#include "creditlist.hpp"

#include <components/toutf8/toutf8.hpp>

#include <algorithm>
#include <charconv>
#include <optional>

namespace Oblivion::Ui
{
    namespace
    {
        std::string_view take(std::string_view& source, char separator)
        {
            const auto end = source.find(separator);
            const auto part = source.substr(0, end);
            source.remove_prefix(end == source.npos ? source.size() : end + 1);
            return part;
        }

        std::optional<int> integer(std::string_view value)
        {
            if (value.starts_with('+'))
                value.remove_prefix(1);
            if (value.empty())
                return {};
            int n;
            const auto [ptr, ec] = std::from_chars(value.data(), value.data() + value.size(), n);
            if (ec != std::errc{} || ptr != value.data() + value.size() || n < -65535 || n > 65535)
                return {};
            return n;
        }

        void position(std::string_view value, int& dest)
        {
            if (const auto n = integer(value))
            {
                const bool shift = value.starts_with('+') || value.starts_with('-');
                dest = std::clamp((shift ? dest : 0) + *n, -1000000, 1000000);
            }
        }

        void colour(std::string_view args, CreditLine& style)
        {
            std::array<int, 4> rgba;
            for (auto& c : rgba)
            {
                const auto n = integer(take(args, ','));
                if (!n || *n < 0 || *n > 255)
                    return;
                c = *n;
            }
            if (args.empty())
                style.mColour = rgba;
        }

        void image(std::string_view args, CreditLine& style, std::vector<CreditLine>& lines)
        {
            const auto w = integer(take(args, ','));
            const auto h = integer(take(args, ','));
            const auto a = integer(take(args, ','));
            if (!w || *w <= 0 || *w > 8192 || !h || *h <= 0 || *h > 8192 || !a || *a < 0 || *a > 255
                || args.empty() || args.find_first_of("/\\:") != args.npos || args == "..")
                return;
            auto& row = lines.emplace_back(style);
            row.mImage = "textures/menus/credits/" + std::string(args);
            row.mWidth = *w;
            row.mHeight = *h;
            row.mColour = { 255, 255, 255, *a };
            style.mY += *h;
        }
    }

    std::vector<CreditLine> readCredits(std::string_view bytes, const std::array<int, 5>& fontHeights)
    {
        ToUTF8::Utf8Encoder encoder(ToUTF8::WINDOWS_1252);
        if (bytes.starts_with("\xef\xbb\xbf"))
            bytes.remove_prefix(3);
        else
            bytes = encoder.getUtf8(bytes);
        std::vector<CreditLine> lines;
        CreditLine style;
        while (!bytes.empty() && lines.size() < 20000)
        {
            auto input = take(bytes, '\n');
            if (input.ends_with('\r'))
                input.remove_suffix(1);
            if (input.starts_with('*'))
                continue;
            const bool blank = input.empty();
            std::optional<CreditLine> text;
            while (!input.empty())
            {
                if (input.size() >= 4 && input[0] == '<' && input[2] == ':' && input.find('>') != input.npos)
                {
                    const char command = input[1];
                    const auto args = take(input, '>').substr(3);
                    switch (command)
                    {
                        case 'X': position(args, style.mX); break;
                        case 'Y': position(args, style.mY); break;
                        case 'C': colour(args, style); break;
                        case 'I': image(args, style, lines); break;
                        case 'F':
                            if (const auto n = integer(args); n && *n >= 1 && *n <= 5)
                                style.mFont = *n;
                            break;
                        case 'J':
                            if (args == "L")
                                style.mAlignment = CreditLine::Alignment::Left;
                            else if (args == "R")
                                style.mAlignment = CreditLine::Alignment::Right;
                            else if (args == "C")
                                style.mAlignment = CreditLine::Alignment::Centre;
                            break;
                    }
                    continue;
                }
                if (!text)
                    text = style;
                const auto length = input.find('<', 1);
                text->mText += input.substr(0, length);
                input.remove_prefix(std::min(length, input.size()));
            }
            if (text || blank)
            {
                const int font = text ? text->mFont : style.mFont;
                const auto height = std::clamp(fontHeights[font - 1], 1, 1024);
                if (text)
                {
                    text->mHeight = height;
                    lines.push_back(std::move(*text));
                }
                style.mY = std::min(style.mY + height, 1000000);
            }
        }
        return lines;
    }
}
