#ifndef GAME_SOUND_REGIONSOUNDSELECTOR_H
#define GAME_SOUND_REGIONSOUNDSELECTOR_H

#include <components/esm/refid.hpp>

namespace MWWorld
{
    class Cell;
}

namespace MWSound
{
    class RegionSoundSelector
    {
    public:
        using Select = ESM::RefId (*)(const MWWorld::Cell&);
        static ESM::RefId select(const MWWorld::Cell& cell);
        ESM::RefId getNextRandom(float duration, const MWWorld::Cell& cell, Select rule = &select);

        RegionSoundSelector();

    private:
        float mTimeToNextEnvSound = 0.0f;
        float mTimePassed = 0.0;
        float mMinTimeBetweenSounds;
        float mMaxTimeBetweenSounds;
    };
}

#endif
