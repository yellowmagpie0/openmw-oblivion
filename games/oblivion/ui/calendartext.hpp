#pragma once

#include <components/misc/strings/lower.hpp>

#include <format>
#include <string>
#include <string_view>

namespace ESM
{
    struct EpochTimeStamp;
}

namespace MWWorld
{
    class ESMStore;
}

namespace Oblivion::Ui
{
    std::string journalDate(const MWWorld::ESMStore& store, const ESM::EpochTimeStamp& date);
    std::string calendarDate(const MWWorld::ESMStore& store, const ESM::EpochTimeStamp& date);
    std::string gameTime(const MWWorld::ESMStore& store, const ESM::EpochTimeStamp& date);

    // A day in the journal has the same ordinal as the last digit,
    // except for days 11 to 13. The dated books supply the four forms.
    inline int ordinalExample(int day)
    {
        if (day >= 11 && day <= 13)
            return 8;
        switch (day % 10)
        {
            case 1: return 1;
            case 2: return 2;
            case 3: return 23;
            default: return 8;
        }
    }

    inline std::string_view dayEnding(std::string_view text, int example)
    {
        // Keep the suffix and connecting word together. If a translation
        // does not follow this date pattern, use the calendar's short form.
        const auto number = std::to_string(example);
        constexpr auto isLower = [](char c) { return c >= 'a' && c <= 'z'; };
        for (auto pos = text.find(number); pos != text.npos; pos = text.find(number, pos + 1))
        {
            if (pos && text[pos - 1] >= '0' && text[pos - 1] <= '9')
                continue;
            const auto following = text.substr(pos + number.size());
            if (following.size() > 6 && isLower(following[0]) && isLower(following[1]) && following[2] == ' '
                && isLower(following[3]) && isLower(following[4]) && following[5] == ' '
                && following[6] >= 'A' && following[6] <= 'Z')
                return following.substr(0, 6);
        }
        return {};
    }

    // The sleep/wait XML has only a Rest label. The gameplay options
    // provide both actions in matching "save on ..." strings.
    inline std::string waitLabel(std::string rest, std::string_view onRest, std::string_view onWait)
    {
        const auto start = onRest.find(rest);
        if (rest.empty() || start == onRest.npos)
            return rest;
        const auto end = onRest.substr(start + rest.size());
        if (!onWait.starts_with(onRest.substr(0, start)) || !onWait.ends_with(end)
            || onWait.size() <= start + end.size())
            return rest;
        return std::string(onWait.substr(start, onWait.size() - start - end.size()));
    }

    inline std::string clockTime(int minutes, std::string_view schedule)
    {
        const int hour = minutes / 60;
        // The orders contain an evening time followed by a morning
        // time. Read the actual two-letter period markers when present.
        const auto period = [&schedule]() -> std::string_view {
            const auto colon = schedule.find(':');
            if (colon == schedule.npos || schedule.size() - colon < 6 || schedule[colon + 3] != ' '
                || schedule.substr(colon + 1, 2).find_first_not_of("0123456789") != schedule.npos)
                return {};
            const auto token = schedule.substr(colon + 4, 2);
            schedule.remove_prefix(colon + 6);
            if (token.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ") != token.npos)
                return {};
            return token;
        };
        const auto evening = period();
        if (!evening.empty())
        {
            const auto morning = period();
            if (!morning.empty() && morning != evening)
                return std::format("{}:{:02} {}", (hour + 11) % 12 + 1, minutes % 60,
                    Misc::StringUtils::lowerCase(hour < 12 ? morning : evening));
        }
        return std::format("{:02}:{:02}", hour, minutes % 60);
    }

    inline std::string_view eraPrefix(std::string_view journal)
    {
        // The first journal heading dates its entry using a one-digit
        // era and a three-digit year. Omit the prefix for other formats.
        constexpr std::string_view digits = "0123456789";
        const auto start = journal.find_first_of(digits, journal.find('>'));
        if (start == journal.npos)
            return {};
        const auto era = journal.find_first_of(digits, journal.find(' ', start));
        if (era == journal.npos || journal.size() - era < 5 || journal[era + 1] < 'A' || journal[era + 1] > 'Z'
            || journal.substr(era + 2, 3).find_first_not_of(digits) != journal.npos)
            return {};
        return journal.substr(era, 2);
    }
}
