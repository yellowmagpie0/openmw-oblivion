#pragma once

#include <components/settings/settings.hpp>

#include <algorithm>
#include <cmath>
#include <string_view>

namespace Oblivion::Gamepad
{
    inline bool swapped()
    {
        return Settings::Manager::getOrDefault<bool>("swap sticks", "Oblivion", false);
    }

    inline void swapSticks(bool value)
    {
        Settings::Manager::setBool("swap sticks", "Oblivion", value);
    }

    inline std::string_view sensitivityKey(bool vertical)
    {
        return vertical ? "vertical stick sensitivity" : "horizontal stick sensitivity";
    }

    inline float sensitivity(bool vertical, float fallback)
    {
        const float value = Settings::Manager::getOrDefault<float>(sensitivityKey(vertical), "Oblivion", fallback);
        return std::isfinite(value) && value > 0 ? std::min(value, 5.f) : fallback;
    }

    inline bool inverted(bool fallback)
    {
        return Settings::Manager::getOrDefault<bool>("invert stick y", "Oblivion", fallback);
    }

    inline bool vibration()
    {
        return Settings::Manager::getOrDefault<bool>("vibration", "Oblivion", true);
    }

    enum class Feedback { Preview, Strike, Hit };
    void vibrate(Feedback event);
}
