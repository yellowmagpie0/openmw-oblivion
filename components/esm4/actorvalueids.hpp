#pragma once

#include <cstdint>
#include <stdexcept>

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

    inline constexpr auto SkillsPerSpecialization = HeavyArmor - Armorer + 1;
    inline constexpr auto AiSettingCount = Responsibility - Aggression + 1;
    inline constexpr int SkillCap = 100;

    inline constexpr auto RestorableCount = Fatigue - Strength + 1;
    inline constexpr auto AttributeCount = Luck - Strength + 1;
    inline constexpr auto SkillCount = Speechcraft - Armorer + 1;

    static_assert(Restoration - Alchemy + 1 == SkillsPerSpecialization);
    static_assert(Speechcraft - Acrobatics + 1 == SkillsPerSpecialization);

    constexpr bool isSkill(std::uint32_t id) { return id >= Armorer && id <= Speechcraft; }
    constexpr unsigned skillIndex(unsigned id)
    {
        if (!isSkill(id))
            throw std::out_of_range("Invalid Oblivion skill actor value");
        return id - Armorer;
    }

    constexpr Id skillId(unsigned index)
    {
        if (index >= SkillCount)
            throw std::out_of_range("Invalid Oblivion skill index");
        return static_cast<Id>(Armorer + index);
    }

    constexpr bool isAttribute(std::uint32_t id) { return id < AttributeCount; }
}
