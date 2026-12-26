// Test-only SDL input replay for offscreen or an explicitly bound private Xvfb display.
// Compile: c++ -std=c++17 -shared -fPIC scripts/sdl_offscreen_input.cpp
//          $(pkg-config --cflags --libs sdl2) -ldl -o replay.so
// Opt in with LD_PRELOAD and OPENMW_SDL_INPUT pointing to an append-only file.
// Lines: <sequence starting at 1> <down|up> <SDL scancode>, or <sequence> quit.
// Also: <sequence> focus, or <sequence> text <hex-encoded printable ASCII>.
// Relative mouse input: <sequence> motion <signed x delta> <signed y delta>.
// Buttons: <sequence> button-down|button-up <SDL button 1..5>.
// Read-only uinput barriers: controller-axis|controller-button <SDL enum> <value>.
// With OPENMW_SDL_VIRTUAL_GAMEPAD=1, pad-axis|pad-button actuate this process's
// own SDL virtual joystick. The same state and queue checks apply to both.
// These acknowledge actual SDL state only after its native event queue drains.
// Complete lines are consumed only after SDL's existing event queue is empty.
// The helper supplies input events; it has no engine or game-state interface.

#include <SDL.h>
#include <dlfcn.h>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>

namespace
{
    bool isolatedDisplay()
    {
        const char* driver = SDL_GetCurrentVideoDriver();
        const char* declared = std::getenv("OPENMW_SDL_REPLAY_VIDEO_DRIVER");
        const char* display = std::getenv("DISPLAY");
        const char* privateDisplay = std::getenv("OPENMW_SDL_REPLAY_XVFB_DISPLAY");
        const bool offscreen = driver && std::string(driver) == "offscreen"
            && (!declared || std::string(declared) == "offscreen");
        const bool xvfb = driver && std::string(driver) == "x11" && declared
            && std::string(declared) == "x11" && display && privateDisplay
            && std::string(display) == privateDisplay;
        return offscreen || xvfb;
    }

    struct Replay
    {
        const char* path = std::getenv("OPENMW_SDL_INPUT");
        std::streamoff offset = 0;
        unsigned long long sequence = 1;
        bool failed = false;
        std::array<Uint8, SDL_NUM_SCANCODES> held{};
        Uint32 buttons = 0;
        SDL_JoystickID virtualPad = -1;

        bool next(SDL_Event& event)
        {
            if (!path || failed)
                return false;
            std::ifstream input(path);
            if (!input)
                return fail(event, "cannot open input file");
            input.seekg(offset);
            std::string line;
            if (!std::getline(input, line) || input.eof())
                return false; // An append may not have completed the final newline yet.
            if (!isolatedDisplay())
                return fail(event, "replay requires offscreen or its declared private Xvfb display");
            const auto end = input.tellg();
            std::istringstream fields(line);
            unsigned long long ordinal = 0;
            std::string operation, extra;
            int code = 0;
            if (!(fields >> ordinal >> operation) || ordinal != sequence)
                return fail(event, "invalid input sequence");
            event = {};
            if (operation == "quit")
            {
                if (fields >> extra)
                    return fail(event, "unexpected quit arguments");
                event.type = SDL_QUIT;
            }
            else if (operation == "focus")
            {
                if (fields >> extra)
                    return fail(event, "unexpected focus arguments");
                event.type = SDL_WINDOWEVENT;
                event.window.timestamp = SDL_GetTicks();
                event.window.windowID = 1;
                event.window.event = SDL_WINDOWEVENT_FOCUS_GAINED;
            }
            else if (operation == "text")
            {
                std::string hex;
                if (!(fields >> hex) || (fields >> extra) || hex.size() % 2 != 0
                    || hex.size() >= 2 * SDL_TEXTINPUTEVENT_TEXT_SIZE)
                    return fail(event, "invalid text input size");
                const auto digit = [](char c) -> int {
                    if (c >= '0' && c <= '9') return c - '0';
                    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                    return -1;
                };
                event.type = SDL_TEXTINPUT;
                event.text.timestamp = SDL_GetTicks();
                event.text.windowID = 1;
                for (std::size_t i = 0; i < hex.size(); i += 2)
                {
                    const int high = digit(hex[i]), low = digit(hex[i + 1]);
                    if (high < 0 || low < 0 || high * 16 + low < 32 || high * 16 + low > 126)
                        return fail(event, "text must be printable ASCII");
                    event.text.text[i / 2] = static_cast<char>(high * 16 + low);
                }
            }
            else if (operation == "controller-axis" || operation == "controller-button"
                || operation == "pad-axis" || operation == "pad-button")
            {
                int value = 0;
                const bool axis = operation == "controller-axis" || operation == "pad-axis";
                const bool actuate = operation == "pad-axis" || operation == "pad-button";
                if (!(fields >> code >> value) || (fields >> extra) || code < 0
                    || code >= (axis ? static_cast<int>(SDL_CONTROLLER_AXIS_MAX)
                                     : static_cast<int>(SDL_CONTROLLER_BUTTON_MAX))
                    || (axis ? value < -32768 || value > 32767 : value < 0 || value > 1))
                    return fail(event, "invalid controller state barrier");
                const bool trigger = axis && (code == SDL_CONTROLLER_AXIS_TRIGGERLEFT
                    || code == SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
                if (actuate && (virtualPad < 0 || (trigger && value < 0)))
                    return fail(event, "invalid virtual gamepad request");
                SDL_GameController* controller = nullptr;
                for (int i = 0; i < SDL_NumJoysticks(); ++i)
                {
                    auto* opened = SDL_GameControllerFromInstanceID(SDL_JoystickGetDeviceInstanceID(i));
                    if (!opened)
                        continue;
                    if (controller)
                        return fail(event, "controller barrier requires one open controller");
                    controller = opened;
                }
                if (!controller)
                    return false;
                auto* joystick = SDL_GameControllerGetJoystick(controller);
                if (actuate && SDL_JoystickInstanceID(joystick) != virtualPad)
                    return fail(event, "expected this replay's virtual gamepad");
                const int actual = axis
                    ? SDL_GameControllerGetAxis(controller, static_cast<SDL_GameControllerAxis>(code))
                    : SDL_GameControllerGetButton(controller, static_cast<SDL_GameControllerButton>(code));
                if (actual != value)
                {
                    if (actuate)
                    {
                        // SDL maps the full signed joystick range to [0,32767]
                        // for triggers. Choose a value inside the requested bin.
                        const int raw = trigger ? (value == 0 ? -32768 : 2 * value - 32767) : value;
                        const int result = axis ? SDL_JoystickSetVirtualAxis(joystick, code, raw)
                                                : SDL_JoystickSetVirtualButton(joystick, code, value);
                        if (result != 0)
                            return fail(event, "cannot actuate virtual gamepad");
                        SDL_JoystickUpdate();
                    }
                    return false; // Retry next pump, without consuming or acknowledging the line.
                }
                event.type = SDL_USEREVENT; // Readiness receipt, never a synthetic controller input.
            }
            else if (operation == "motion")
            {
                Sint32 x = 0, y = 0;
                if (!(fields >> x >> y) || (fields >> extra))
                    return fail(event, "invalid relative mouse motion");
                event.type = SDL_MOUSEMOTION;
                event.motion.timestamp = SDL_GetTicks();
                event.motion.windowID = 1;
                event.motion.state = SDL_GetMouseState(&event.motion.x, &event.motion.y);
                event.motion.xrel = x;
                event.motion.yrel = y;
            }
            else if (operation == "button-down" || operation == "button-up")
            {
                if (!(fields >> code) || code < SDL_BUTTON_LEFT || code > SDL_BUTTON_X2 || (fields >> extra))
                    return fail(event, "invalid mouse button");
                const bool down = operation == "button-down";
                if (down) buttons |= SDL_BUTTON(code);
                else buttons &= ~SDL_BUTTON(code);
                event.type = down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
                event.button.timestamp = SDL_GetTicks();
                event.button.windowID = 1;
                event.button.button = static_cast<Uint8>(code);
                event.button.state = down ? SDL_PRESSED : SDL_RELEASED;
                event.button.clicks = 1;
                SDL_GetMouseState(&event.button.x, &event.button.y);
            }
            else
            {
                if ((operation != "down" && operation != "up") || !(fields >> code)
                    || code <= SDL_SCANCODE_UNKNOWN || code >= SDL_NUM_SCANCODES || (fields >> extra))
                    return fail(event, "invalid keyboard input");
                event.type = operation == "down" ? SDL_KEYDOWN : SDL_KEYUP;
                event.key.timestamp = SDL_GetTicks();
                event.key.windowID = 1; // OpenMW's sole SDL window.
                event.key.state = operation == "down" ? SDL_PRESSED : SDL_RELEASED;
                event.key.repeat = 0;
                event.key.keysym.scancode = static_cast<SDL_Scancode>(code);
                event.key.keysym.sym = SDL_GetKeyFromScancode(event.key.keysym.scancode);
                held[code] = event.key.state;
                SDL_Keymod mods = KMOD_NONE;
                for (const auto& [scan, flag] : std::array<std::pair<int, SDL_Keymod>, 8>{ {
                         { SDL_SCANCODE_LSHIFT, KMOD_LSHIFT }, { SDL_SCANCODE_RSHIFT, KMOD_RSHIFT },
                         { SDL_SCANCODE_LCTRL, KMOD_LCTRL }, { SDL_SCANCODE_RCTRL, KMOD_RCTRL },
                         { SDL_SCANCODE_LALT, KMOD_LALT }, { SDL_SCANCODE_RALT, KMOD_RALT },
                         { SDL_SCANCODE_LGUI, KMOD_LGUI }, { SDL_SCANCODE_RGUI, KMOD_RGUI } } })
                    if (held[scan])
                        mods = static_cast<SDL_Keymod>(mods | flag);
                SDL_SetModState(mods);
                event.key.keysym.mod = mods;
            }
            std::ofstream receipt(std::string(path) + ".delivered", std::ios::app);
            receipt << line << '\n';
            receipt.flush();
            if (!receipt)
                return fail(event, "cannot record delivered input");
            offset = end;
            ++sequence;
            return true;
        }

        bool fail(SDL_Event& event, const char* message)
        {
            std::fprintf(stderr, "SDL offscreen replay error: %s\n", message);
            failed = true;
            event = {};
            event.type = SDL_QUIT;
            return true;
        }
    };

    Replay& replay()
    {
        static Replay value;
        return value;
    }
}

extern "C" int SDL_Init(Uint32 flags)
{
    static auto original = reinterpret_cast<decltype(&SDL_Init)>(dlsym(RTLD_NEXT, "SDL_Init"));
    const int result = original(flags);
    const char* option = std::getenv("OPENMW_SDL_VIRTUAL_GAMEPAD");
    if (result || !(flags & SDL_INIT_GAMECONTROLLER) || !option || std::string(option) != "1"
        || !replay().path || !isolatedDisplay())
        return result;
    if (SDL_NumJoysticks() != 0)
        return SDL_SetError("SDL replay requires an isolated controller list");
    const int index = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,
        SDL_CONTROLLER_AXIS_MAX, SDL_CONTROLLER_BUTTON_MAX, 0);
    if (index < 0 || !SDL_IsGameController(index))
        return SDL_SetError("SDL replay could not attach its virtual gamepad");
    replay().virtualPad = SDL_JoystickGetDeviceInstanceID(index);
    return replay().virtualPad >= 0 ? 0 : -1;
}

extern "C" int SDL_PollEvent(SDL_Event* event)
{
    static auto original = reinterpret_cast<decltype(&SDL_PollEvent)>(dlsym(RTLD_NEXT, "SDL_PollEvent"));
    const int result = original(event);
    if (result || !event)
        return result;
    return replay().next(*event) ? 1 : 0;
}

extern "C" const Uint8* SDL_GetKeyboardState(int* count)
{
    static auto original
        = reinterpret_cast<decltype(&SDL_GetKeyboardState)>(dlsym(RTLD_NEXT, "SDL_GetKeyboardState"));
    if (!replay().path)
        return original(count);
    if (count)
        *count = SDL_NUM_SCANCODES;
    return replay().held.data();
}

extern "C" Uint32 SDL_GetMouseState(int* x, int* y)
{
    static auto original = reinterpret_cast<decltype(&SDL_GetMouseState)>(dlsym(RTLD_NEXT, "SDL_GetMouseState"));
    const auto native = original(x, y);
    return replay().path ? replay().buttons : native;
}
