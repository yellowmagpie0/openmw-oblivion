#pragma once

#include <apps/openmw/mwlua/luarules.hpp>

namespace ESM4 { struct RuntimeState; }

namespace Oblivion
{
    MWLua::LuaRules luaRules();
    void validateScriptOwners(const ESM4::RuntimeState& state);
}
