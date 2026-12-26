#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace ESM4
{
    class Reader;
    struct RawRecord;
}

namespace ESM4::MagicLayout
{
    // Preserve FULL in sequence so names of script effects remain separate
    // from the magic item's name, even for partially typed records.
    bool collectEffectSubRecord(Reader& reader, RawRecord& magic);

    // Offsets in MGEF DATA, including optional FormIDs in later TES4 revisions.
    inline constexpr std::size_t AssociatedData = 8;
    inline constexpr std::size_t Light = 24;
    inline constexpr auto ProjectileSpeed = Light + sizeof(std::uint32_t);
    inline constexpr auto EffectShader = ProjectileSpeed + sizeof(float);
    inline constexpr std::size_t EnchantShader = 36;
    inline constexpr std::size_t CastSound = 40;
    inline constexpr std::size_t BoltSound = 44;
    inline constexpr std::size_t HitSound = 48;
    inline constexpr std::size_t AreaSound = 52;
    inline constexpr std::array OptionalForms{ Light, EffectShader, EnchantShader, CastSound, BoltSound,
        HitSound, AreaSound };
    inline constexpr std::size_t FullEffectSize = 68;

    constexpr bool validEffectSize(std::size_t size)
    {
        return size >= Light && size <= FullEffectSize && size % sizeof(std::uint32_t) == 0;
    }

    constexpr bool hasAssociatedForm(std::uint32_t flags)
    {
        constexpr std::uint32_t itemTypes = (1u << 16) | (1u << 17) | (1u << 18);
        return (flags & itemTypes) != 0;
    }

    // SCIT contains a script, optionally followed by school and visual, then padded flags.
    constexpr bool validScriptEffectSize(std::size_t size)
    {
        constexpr auto word = sizeof(std::uint32_t);
        return size == word || size == 3 * word || size == 4 * word;
    }

    inline constexpr std::size_t ShaderMembraneSize = 96;
    inline constexpr std::size_t ShaderWithParticlesSize = 224;
    inline constexpr std::size_t MagicItemHeaderSize = 16; // SPIT and ENIT
    inline constexpr std::size_t EffectItemSize = 24; // EFIT
}
