#pragma once

#include <components/misc/endianness.hpp>

#include <osg/Vec3f>

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <istream>
#include <optional>
#include <string_view>

namespace Oblivion::Ui
{
    // Read the tint from the stock PS 1.3 Night-Eye shader. All the
    // installed hardware variants supply it in the same DEF register.
    inline std::optional<osg::Vec3f> readNightEyeColor(std::istream& stream)
    {
        const auto word = [&] {
            std::uint32_t value = 0;
            stream.read(reinterpret_cast<char*>(&value), sizeof(value));
            return Misc::fromLittleEndian(value);
        };
        if (word() != 100)
            return {};
        const auto count = word();
        auto remaining = word();
        for (std::uint32_t i = 0; i < count && stream; ++i)
        {
            std::array<char, 256> name;
            constexpr std::uint32_t header = name.size() + sizeof(std::uint32_t);
            if (remaining < header)
                return {};
            stream.read(name.data(), name.size());
            const auto bytes = word();
            remaining -= header;
            if (!stream || bytes > remaining)
                return {};
            remaining -= bytes;
            const std::string_view field(name.data(), name.size());
            if (field.substr(0, field.find('\0')) != "NIGHTEYE000.pso")
            {
                stream.seekg(bytes, std::ios::cur);
                continue;
            }
            if (bytes < 4 || bytes % 4 || word() != 0xffff0103)
                return {};
            // Skip the compiler's comment records. Only read declarations,
            // never search comment data or instructions for a byte pattern.
            auto words = bytes / 4 - 1;
            while (words && stream)
            {
                const auto op = word();
                --words;
                if ((op & 0xffff) == 0xfffe)
                {
                    const auto length = (op >> 16) & 0x7fff;
                    if (length > words)
                        return {};
                    stream.seekg(length * 4, std::ios::cur);
                    words -= length;
                    continue;
                }
                constexpr unsigned def = 81, colorRegister = 0xa00f0003;
                if (op != def || words < 5)
                    return {};
                const auto target = word();
                if (target == colorRegister)
                {
                    osg::Vec3f tint;
                    for (unsigned channel = 0; channel < 3; ++channel)
                    {
                        const float value = std::bit_cast<float>(word());
                        if (!std::isfinite(value) || value < 0 || value > 1)
                            return {};
                        tint[channel] = value;
                    }
                    word(); // alpha
                    if (stream && tint != osg::Vec3f())
                        return tint;
                    return {};
                }
                stream.seekg(16, std::ios::cur);
                words -= 5;
            }
            return {};
        }
        return {};
    }
}
