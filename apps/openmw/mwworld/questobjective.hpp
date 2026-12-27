#ifndef OPENMW_MWWORLD_QUESTOBJECTIVE_H
#define OPENMW_MWWORLD_QUESTOBJECTIVE_H

#include <optional>
#include <string>
#include <vector>
#include <osg/Vec3f>
#include <components/esm/formkey.hpp>
#include <components/esm/refid.hpp>

namespace MWWorld
{
    struct QuestMarker
    {
        ESM::RefId mSpace;
        osg::Vec3f mPosition;
        bool mThroughDoor = false;
    };

    struct QuestDestination
    {
        std::string mLabel;
        std::optional<QuestMarker> mNearby;
        std::optional<QuestMarker> mWorldMap;
        bool mInCurrentInterior = false;
    };

    struct QuestObjective
    {
        ESM::FormKey mQuest;
        std::string mTitle;
        std::string mText;
        std::vector<QuestDestination> mDestinations;
    };
}

#endif
