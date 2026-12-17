#include <components/esm4/actorvalueids.hpp>
#include <games/oblivion/world/game.hpp>
#include "luarules.hpp"
#include "bindings.hpp"
#include "localluascripts.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwlua/luamanagerimp.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <games/oblivion/mechanics/oblivioncharactergen.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>

#include <algorithm>

namespace Oblivion
{
    namespace
    {
        void skillUse(const MWWorld::Ptr& actor, ESM::RefId skillId, int useType, float scale)
        {
            MWWorld::recordOblivionCharacterGenerationSkillUse(actor, skillId, useType, scale);
            MWBase::World* activeWorld = MWBase::Environment::get().getWorld();
            auto* world = dynamic_cast<MWWorld::World*>(activeWorld);
            if (!world || actor != world->getPlayerPtr())
                return;
            const auto& ids = MWWorld::oblivionSkillIds();
            const auto found = std::find(ids.begin(), ids.end(), skillId);
            if (found != ids.end())
                MWWorld::Game::usePlayerSkill(
                    *world, ESM4::AV::skillId(static_cast<unsigned>(found - ids.begin())), useType, scale);
        }

        MWLua::LocalScriptMap readScripts(ESM::ESMReader& reader)
        {
            auto scripts = ESM4::loadLocalLuaScripts(reader);
            ESM4::validateLocalLuaScriptContent(
                scripts, MWBase::Environment::get().getWorld()->getStore().getFormKeyIndex());
            return scripts;
        }
    }

    MWLua::LuaRules luaRules()
    {
        // Skill progression has one writer. Never enqueue a second Lua event.
        return { &skillUse, &readScripts, &ESM4::saveLocalLuaScripts, true, &bindingRules() };
    }

    void validateScriptOwners(const ESM4::RuntimeState& state)
    {
        MWBase::LuaManager* base = MWBase::Environment::get().getLuaManager();
        if (const auto* manager = dynamic_cast<const MWLua::LuaManager*>(base))
            ESM4::validateLocalLuaScriptOwners(manager->pendingLocalScripts(), state);
    }
}
