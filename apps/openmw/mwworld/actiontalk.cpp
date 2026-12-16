#include "../mwclass/actorrules.hpp"
#include "actiontalk.hpp"

#include "../mwbase/environment.hpp"
#include "../mwbase/windowmanager.hpp"
#include "../mwbase/world.hpp"

#include "../mwmechanics/actorutil.hpp"

namespace MWWorld
{
    ActionTalk::ActionTalk(const Ptr& actor)
        : Action(false, actor)
    {
    }

    void ActionTalk::executeImp(const Ptr& actor)
    {
        if (actor != MWMechanics::getPlayer())
            return;

        const auto& environment = MWBase::Environment::get();
        const auto windows = environment.getWindowManager();
        // A force-greeting can open while the player's activation is queued.
        // Keep the conversation and its choices when the action reaches the UI.
        if (const auto* rules = environment.getWorld()->classRules(); rules && rules->mKeepOpenDialogue
            && windows->containsMode(MWGui::GM_Dialogue))
            return;

        windows->pushGuiMode(MWGui::GM_Dialogue, getTarget());
    }
}
