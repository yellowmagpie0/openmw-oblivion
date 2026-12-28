#pragma once

#include <algorithm>
#include <array>
#include <format>
#include <string>
#include <string_view>

namespace Oblivion::Ui
{
    inline std::string serviceRank(const std::array<std::string, 5>& names, int skill)
    {
        const auto& name = names[std::clamp(skill, 0, 100) / 25];
        return name.empty() ? std::to_string(skill) : name;
    }

    inline std::string tradeRate(std::string_view label, int percentage, std::string_view suffix)
    {
        if (suffix.empty())
            return std::format("{} {}%", label, percentage);
        return std::format("{} {} % {}", label, percentage, suffix);
    }

    // The quote already covers the whole stack. Leave the record name
    // unchanged even when the player buys or sells more than one.
    inline std::string tradeQuestion(std::string_view action, std::string_view name, int count,
        std::string_view preposition, std::string_view price)
    {
        if (count > 1)
            return std::format("{} {} {} {} {}?", action, count, name, preposition, price);
        return std::format("{} {} {} {}?", action, name, preposition, price);
    }
}
