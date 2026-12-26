#include <games/oblivion/world/playerstate.hpp>
#include "controls.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/inputmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <components/debug/debuglog.hpp>

namespace Oblivion
{
    namespace
    {
        bool enabled(const char* control)
        {
            const auto input = MWBase::Environment::get().getInputManager();
            return !MWBase::Environment::get().getWindowManager()->isGuiMode()
                && input->getControlSwitch("playercontrols") && input->getControlSwitch(control);
        }
    }

    MWInput::InputRules controls()
    {
        MWInput::InputRules rules;
        rules.mBindingsFile = "input_oblivion_v3.xml";
        rules.mPreviousBindingsFile = {};
        rules.mSpell = SDL_SCANCODE_C;
        rules.mView = SDL_SCANCODE_R;
        rules.mInventory = SDL_SCANCODE_TAB;
        rules.mRightButton = MWInput::A_Block;
        rules.mLeftTrigger = MWInput::A_Block;
        rules.mJumpButton = SDL_CONTROLLER_BUTTON_Y;
        rules.mSpellButton = SDL_CONTROLLER_BUTTON_RIGHTSHOULDER;
        rules.mRestButton = SDL_CONTROLLER_BUTTON_BACK;
        rules.mBoundTriggers = true;
        rules.mPlayerMenuShortcuts = true;
        rules.mControllerMenus = true;
        rules.mBlockLabel = "#{OMWControls:Block_name}";
        rules.mImmediate[MWInput::A_Jump] = [] {
            if (enabled("playerjumping"))
                Oblivion::playerState(MWBase::Environment::get().getWorld()->getPlayer()).requestJump();
        };
        rules.mImmediate[MWInput::A_ToggleSpell] = [] {
            if (enabled("playermagic"))
                Oblivion::playerState(MWBase::Environment::get().getWorld()->getPlayer()).requestCast();
        };
        rules.mTrace[MWInput::A_Jump] = [](float previous, float current) {
            const auto input = MWBase::Environment::get().getInputManager();
            Log(Debug::Info) << "M12 input action: jump value=" << previous << "->" << current
                             << " source=" << (input->joystickLastUsed() ? "gamepad" : "keyboard-mouse");
        };
        rules.mTrace[MWInput::A_Use] = [](float previous, float current) {
            Log(Debug::Verbose) << "M15 input action: use value=" << previous << "->" << current;
        };
        return rules;
    }
}
