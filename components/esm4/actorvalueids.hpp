#pragma once

#include <cstdint>

namespace ESM4::AV
{
    // Also used as array indices. Unknown raw IDs must be checked before indexing.
    enum Id : std::uint8_t
    {
#define ESM4_ACTOR_VALUE(name, id) name = id,
#include "actorvalueids.inc"
#undef ESM4_ACTOR_VALUE
        Count
    };

    inline constexpr auto AttributeCount = Luck - Strength + 1;
    inline constexpr auto SkillCount = Speechcraft - Armorer + 1;

    constexpr bool isSkill(std::uint32_t id) { return id >= Armorer && id <= Speechcraft; }
    constexpr bool isAttribute(std::uint32_t id) { return id < AttributeCount; }
}
