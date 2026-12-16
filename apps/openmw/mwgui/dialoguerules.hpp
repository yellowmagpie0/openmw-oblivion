#pragma once

namespace MWWorld { class Ptr; }

namespace MWGui
{
    // Bound once per window. Speaker state is read from the active world,
    // including after a runtime replacement.
    struct DialogueRules
    {
        void (*mBegin)(const MWWorld::Ptr&) = nullptr;
        void (*mEnd)(const MWWorld::Ptr&) = nullptr;
        void (*mUpdate)(const MWWorld::Ptr&, float) = nullptr;
        bool (*mDirectTopics)(const MWWorld::Ptr&) = nullptr;
        bool (*mUseBarterLabel)(const MWWorld::Ptr&) = nullptr;
        bool mNumberReplies = false;
        bool mRestock = true;
        bool mShowDisposition = true;
        bool mCheckCompanionLocal = true;
    };
}
