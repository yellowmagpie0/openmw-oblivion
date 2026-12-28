#include <games/oblivion/world/playerstate.hpp>
#include "controls.hpp"
#include "gamepad.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/inputmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <components/debug/debuglog.hpp>

#include <SDL.h>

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

    void Gamepad::vibrate(Feedback event)
    {
        if (!SDL_WasInit(SDL_INIT_GAMECONTROLLER) || !vibration())
            return;
        if (event != Feedback::Preview && !MWBase::Environment::get().getInputManager()->joystickLastUsed())
            return;
        // Reuse the attached controller. Do not open or retain a device
        // from the UI, since it can be unplugged while a menu is open.
        const int devices = SDL_NumJoysticks();
        for (int i = 0; i < devices; ++i)
        {
            auto* controller = SDL_GameControllerFromInstanceID(SDL_JoystickGetDeviceInstanceID(i));
            if (!controller || !SDL_GameControllerHasRumble(controller))
                continue;
            if (event == Feedback::Hit)
                SDL_GameControllerRumble(controller, 0x9000, 0x5000, 170);
            else
                SDL_GameControllerRumble(controller, 0x2600, 0x5400, event == Feedback::Preview ? 155 : 85);
            break;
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
        rules.mBlock = SDL_SCANCODE_LALT;
        rules.mLeftTrigger = MWInput::A_Block;
        rules.mJumpButton = SDL_CONTROLLER_BUTTON_Y;
        rules.mSpellButton = SDL_CONTROLLER_BUTTON_RIGHTSHOULDER;
        rules.mRestButton = SDL_CONTROLLER_BUTTON_BACK;
        rules.mBoundTriggers = true;
        rules.mPlayerMenuShortcuts = true;
        rules.mControllerMenus = true;
        rules.mToggleSneak = true;
        rules.mSwapSticks = [] {
            const auto* windows = MWBase::Environment::get().getWindowManagerOrNull();
            return windows && !windows->isGuiMode() && MWBase::Environment::get().getInputManager()->joystickLastUsed()
                && Gamepad::swapped();
        };
        rules.mAdjustStickLook = [](float& horizontal, float& vertical, bool& invertY) {
            horizontal = Gamepad::sensitivity(false, horizontal);
            vertical = Gamepad::sensitivity(true, vertical);
            invertY = Gamepad::inverted(invertY);
        };
        rules.mBlockLabel = "#{OMWControls:Block_name}";
        rules.mImmediate[MWInput::A_Grab] = [] {
            if (enabled("playercontrols"))
                Oblivion::playerState(MWBase::Environment::get().getWorld()->getPlayer()).requestGrab();
        };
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
