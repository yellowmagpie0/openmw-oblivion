#pragma once

#include <format>
#include <string>
#include <string_view>

namespace Oblivion::Ui
{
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
