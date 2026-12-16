#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace ESM4
{
    struct RuntimeMeleePoseTrack
    {
        std::string mBone;
        std::array<float, 3> mTranslation{};
        std::array<float, 4> mRotation{1, 0, 0, 0}; // w,x,y,z
        float mScale = 1;
        std::uint8_t mPriority = 0;
        void validate() const;
        friend bool operator==(const RuntimeMeleePoseTrack&, const RuntimeMeleePoseTrack&) = default;
    };
    struct RuntimeMeleePoseSnapshot
    {
        // Original destination sequence +54: requested sample / frequency.
        float mDestinationFrame = 0;
        std::vector<RuntimeMeleePoseTrack> mTracks;
        void validate() const;
        friend bool operator==(const RuntimeMeleePoseSnapshot&, const RuntimeMeleePoseSnapshot&) = default;
    };
}
