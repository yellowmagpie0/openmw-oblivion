#include "../mwclass/actorrules.hpp"
#include "actioneat.hpp"

#include <components/esm3/loadskil.hpp>

#include "../mwmechanics/actorutil.hpp"

#include "class.hpp"
#include "../mwbase/environment.hpp"
#include "../mwbase/world.hpp"

namespace MWWorld
{
    void ActionEat::executeImp(const Ptr& actor)
    {
        const auto* world = MWBase::Environment::get().getWorldOrNull();
        const auto* rules = world ? world->classRules() : nullptr;
        if (actor.getClass().consume(getTarget(), actor) && actor == MWMechanics::getPlayer()
            && (!rules || !rules->mConsume))
            actor.getClass().skillUsageSucceeded(actor, ESM::Skill::Alchemy, ESM::Skill::Alchemy_UseIngredient);
    }

    ActionEat::ActionEat(const MWWorld::Ptr& object)
        : Action(false, object)
    {
    }
}
