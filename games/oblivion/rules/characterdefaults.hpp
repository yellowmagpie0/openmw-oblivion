#pragma once

#include <cstdint>

namespace ESM4
{
    inline constexpr unsigned char InitialPlayerSkill = 5;

    inline constexpr int AttributeCap = 100;

    // Runtime FormID fallback before the player selects a class. Resolve through the loaded store.
    inline constexpr char TemporaryClassSetting[] = "iClassCharactergenClass";
    inline constexpr std::int32_t DefaultTemporaryClass = 143590;
}
