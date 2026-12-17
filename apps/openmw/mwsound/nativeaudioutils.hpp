#ifndef OPENMW_MWSOUND_NATIVEAUDIOUTILS_H
#define OPENMW_MWSOUND_NATIVEAUDIOUTILS_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace ESM4 { struct Sound; }
namespace MWWorld { class ESMStore; }

namespace MWSound
{
    // Native animation keys name SOUN editor IDs, whereas playback needs the
    // winning record's FormId. Missing keys never resolve through TES3 aliases.
    const ESM4::Sound* resolveNativeAnimationSound(const MWWorld::ESMStore& store, std::string_view editorId);

    struct NativeSoundParams
    {
        float mVolume;
        float mMinDistance;
        float mMaxDistance;
    };

    inline NativeSoundParams makeNativeSoundParams(std::uint16_t staticAttenuation, std::uint8_t minAttenuation,
        std::uint8_t maxAttenuation, float defaultMinDistance, float defaultMaxDistance, float minDistanceMultiplier,
        float maxDistanceMultiplier)
    {
        float minDistance = minAttenuation;
        float maxDistance = maxAttenuation;
        if (minAttenuation == 0 && maxAttenuation == 0)
        {
            minDistance = defaultMinDistance;
            maxDistance = defaultMaxDistance;
        }
        minDistance = std::max(1.f, minDistance * minDistanceMultiplier);
        maxDistance = std::max(minDistance, maxDistance * maxDistanceMultiplier);
        // SOUN stores hundredths of a decibel. A tenfold amplitude change is 20 dB.
        constexpr float attenuationPerDecade = 100.f * 20.f;
        return { std::pow(10.f, -static_cast<float>(staticAttenuation) / attenuationPerDecade), minDistance,
            maxDistance };
    }
}

#endif
