#pragma once

#include <iosfwd>
#include <string_view>

namespace MWWorld { class Ptr; }

namespace MWGui
{
    struct ConsoleRules
    {
        std::string_view mSelectCommand;
        MWWorld::Ptr (*mResolve)(std::istream&);
        void (*mReport)(const MWWorld::Ptr&);
    };
}
