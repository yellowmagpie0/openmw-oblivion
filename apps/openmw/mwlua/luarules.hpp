#pragma once

#include <components/esm/formkey.hpp>
#include <components/esm/luascripts.hpp>

namespace MWWorld { class Ptr; struct BindingRules; }

namespace MWLua
{
    using LocalScriptMap = std::map<ESM::FormKey, ESM::LuaScripts>;
    using ReadLocalScripts = LocalScriptMap (*)(ESM::ESMReader&);

    struct LuaRules
    {
        void (*mSkillUse)(const MWWorld::Ptr&, ESM::RefId, int, float) = nullptr;
        ReadLocalScripts mRead = nullptr;
        void (*mWrite)(ESM::ESMWriter&, const LocalScriptMap&) = nullptr;
        bool mTraceInput = false;
        // Conversion for cached reads does not require a live world.
        const MWWorld::BindingRules* mBindings = nullptr;
    };
}
