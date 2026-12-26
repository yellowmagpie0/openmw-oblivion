#pragma once

#include <components/esm/formkey.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>

namespace ESM4
{
    // Player overrides in the same bases as the NPC_ FGGS, FGGA and FGTS
    // subrecords. The selected race's coefficients are added only at render time.
    struct PlayerAppearance
    {
        ESM::FormKey mHair;
        ESM::FormKey mEyes;
        std::array<std::uint8_t, 3> mHairColour{};
        float mHairLength = 0.5f;
        std::array<float, 50> mShape{};
        std::array<float, 30> mAsymmetry{};
        std::array<float, 50> mTexture{};

        friend bool operator==(const PlayerAppearance&, const PlayerAppearance&) = default;

        void validate() const
        {
            for (const auto* key : { &mHair, &mEyes })
                if (!key->isNull() && (!key->isContent() || ESM::FormKey::deserialize(key->serialize()) != *key))
                    throw std::runtime_error("Invalid TES4 hair or eye identity");
            const auto valid = [](float v) { return std::isfinite(v) && std::abs(v) <= 32.f; };
            if (!(mHairLength >= 0.f && mHairLength <= 1.f) || !std::ranges::all_of(mShape, valid)
                || !std::ranges::all_of(mAsymmetry, valid) || !std::ranges::all_of(mTexture, valid))
                throw std::runtime_error("Invalid TES4 player appearance coefficients");
        }
    };
}
