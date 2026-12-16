#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <variant>

namespace Debug
{
    struct EventRecorder
    {
        using Deltas = std::map<std::string, double>;
        using Value = std::variant<std::string, std::uint64_t, double, bool, Deltas>;
        using Fields = std::map<std::string, Value>;

        virtual ~EventRecorder() = default;
        virtual void record(std::string_view event, const Fields& fields = {}) = 0;
    };
}
