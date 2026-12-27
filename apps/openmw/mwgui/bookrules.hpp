#pragma once

#include "../mwclass/itemrules.hpp"

#include <components/vfs/pathutil.hpp>

namespace MWGui
{
    struct BookRules
    {
        VFS::Path::NormalizedView mImageRoot;
        bool mFitImages;
        bool mTrimImageWhitespace;
        bool mHorizontalPageBreak;
        void (*mRead)(const MWWorld::Ptr& player, const MWWorld::Ptr& book);
        void (*mTake)(const MWWorld::Ptr& player, const MWWorld::Ptr& book);
        void (*mPage)(const MWWorld::Ptr& book, size_t first, size_t count);
        bool (*mTakeOnActivate)(const MWWorld::Ptr& book) = nullptr;
    };
}
