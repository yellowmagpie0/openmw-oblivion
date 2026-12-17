#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <span>
#include <stdexcept>
#include <type_traits>

#include <components/misc/endianness.hpp>

namespace ESM4
{
    // A checked cursor over one TES4 subrecord. No native alignment or struct padding.
    class OblivionFields
    {
        std::span<const std::uint8_t> mBytes;

        std::size_t mOffset = 0;

    public:
        explicit OblivionFields(std::span<const std::uint8_t> bytes)
            : mBytes(bytes)
        {
        }

        std::size_t offset() const { return mOffset; }
        bool empty() const { return mBytes.empty(); }

        template <typename T>
        T read()
        {
            static_assert(std::is_arithmetic_v<T>);
            if (mBytes.size() < sizeof(T))
                throw std::runtime_error("Truncated TES4 subrecord field");
            mOffset += sizeof(T);
            T value;
            std::memcpy(&value, mBytes.data(), sizeof(T));
            mBytes = mBytes.subspan(sizeof(T));
            return Misc::fromLittleEndian(value);
        }

        std::uint32_t integer() { return read<std::uint32_t>(); }
        std::uint8_t byte() { return read<std::uint8_t>(); }

        template <std::size_t Size>
        std::array<std::uint8_t, Size> bytes()
        {
            std::array<std::uint8_t, Size> result;
            for (auto& b : result)
                b = byte();
            return result;
        }

        template <std::size_t Size>
        void skipPadding()
        {
            bytes<Size>();
        }

        void requireEnd() const
        {
            if (!empty())
                throw std::runtime_error("Unexpected trailing TES4 subrecord fields");
        }
    };
}
