#pragma once

#include <components/esm4/loadgmst.hpp>

#include <cmath>
#include <span>
#include <stdexcept>
#include <string_view>

namespace ESM4
{
    inline float projectileSetting(std::span<const GameSetting* const> settings,
        std::string_view name, float fallback)
    {
        bool found = false;
        for (const auto* setting : settings)
            if (setting->mEditorId == name)
            {
                const auto* value = std::get_if<float>(&setting->mData);
                if (found || !value || !std::isfinite(*value) || *value <= 0)
                    throw std::invalid_argument("invalid or ambiguous native projectile setting");
                found = true; fallback = *value;
            }
        return fallback;
    }

    struct MagicProjectileSettings
    {
        float mBaseSpeed;
        float mMaximumDistance;
    };

    // Original compiled defaults. Input contains only winning records.
    inline MagicProjectileSettings magicProjectileSettings(std::span<const GameSetting* const> settings)
    {
        return { projectileSetting(settings, "fMagicProjectileBaseSpeed", 1000.f),
            projectileSetting(settings, "fMagicProjectileMaxDistance", 10000.f) };
    }
}
