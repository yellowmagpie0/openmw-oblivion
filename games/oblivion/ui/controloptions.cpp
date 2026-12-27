#include "options.hpp"
#include "calendartext.hpp"
#include "characterdata.hpp"
#include "windows.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/inputmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwgui/confirmationdialog.hpp>
#include <apps/openmw/mwgui/gamedialog.hpp>
#include <apps/openmw/mwinput/actions.hpp>
#include <games/oblivion/input/gamepad.hpp>
#include <components/sdlutil/sdlmappings.hpp>
#include <components/settings/settings.hpp>
#include <components/settings/values.hpp>

#include <SDL_gamecontroller.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <format>

namespace Oblivion::Ui
{
    namespace
    {
        using namespace MWGui;
        using MWBase::Environment;

        constexpr std::string_view sControllerMenu = "menus/options/xcontrols_menu.xml";
        constexpr std::string_view sControlsMenu = "menus/options/controls_menu.xml";

        // The PC and Xbox panels read the same bindings. The XML's crop
        // table indexes the atlas by the original button order.
        int controllerIcon(std::string_view binding)
        {
            constexpr std::array buttons{ SDL_CONTROLLER_BUTTON_START, SDL_CONTROLLER_BUTTON_BACK,
                SDL_CONTROLLER_BUTTON_LEFTSTICK, SDL_CONTROLLER_BUTTON_RIGHTSTICK, SDL_CONTROLLER_BUTTON_A,
                SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y,
                SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_CONTROLLER_BUTTON_LEFTSHOULDER };
            for (std::size_t i = 0; i < buttons.size(); ++i)
                if (binding == SDLUtil::sdlControllerButtonToString(buttons[i]))
                    return static_cast<int>(i);
            if (binding == SDLUtil::sdlControllerAxisToString(SDL_CONTROLLER_AXIS_TRIGGERLEFT))
                return 10;
            if (binding == SDLUtil::sdlControllerAxisToString(SDL_CONTROLLER_AXIS_TRIGGERRIGHT))
                return 11;
            return -1;
        }

        void controllerFooter(MenuView& view, bool mapping)
        {
            view.set("xcontrolsmenu", "user2", mapping ? 2 : 1);
            view.set("xcontrols_icon_1", "filename", mapping
                ? "Menus\\Icons\\icon_xbox_y_large.dds" : "Menus\\Icons\\icon_xbox_x_large.dds");
            view.set("xcontrols_text_1", "string", view.string(mapping ? "_defaults" : "_controls"));
        }

        std::string deviceName(const MenuView& view, bool keyboard)
        {
            const auto source = view.string(keyboard ? "_mousesensitivity" : "_joysticksensitivity");
            return source.substr(0, source.find(' '));
        }

        std::string actionName(const MenuView& view, int action)
        {
            using namespace MWInput;
            if (action >= A_QuickKey1 && action <= A_QuickKey8)
            {
                auto hotkey = view.string("_quickkey");
                if (hotkey.ends_with(" X"))
                    hotkey.resize(hotkey.size() - 2);
                return std::format("{} {}", hotkey, action - A_QuickKey1 + 1);
            }
            if (action == A_Activate)
                return view.string("_activate");
            if (action == A_Rest)
                return waitLabel(view.string("_rest"), view.string("_saveonrest"), view.string("_saveonwait"));
            if (action == A_Journal)
                return view.string("_map");
            if (action == A_ToggleWeapon)
                return view.string("_weapons");
            if (action == A_ToggleSpell)
                return view.string("_magic");
            if (action == A_Sneak || action == A_Block)
            {
                const auto actorValue = action == A_Sneak ? ESM4::AV::Sneak : ESM4::AV::Block;
                if (const auto* world = Environment::get().getWorldOrNull())
                    if (auto label = skillLabel(world->getStore(), actorValue); !label.empty())
                        return label;
            }

            // Key bindings are engine metadata. The PC XML only supplies
            // empty label slots. Expose the registered action identifier
            // for actions without a menu string, without resolving TES3 tags.
            std::string_view key = Environment::get().getInputManager()->getActionDescription(action);
            if (key.starts_with("#{") && key.ends_with('}'))
            {
                key.remove_prefix(2);
                key.remove_suffix(1);
                if (const auto split = key.find(':'); split != key.npos)
                    key.remove_prefix(split + 1);
                else if (key.starts_with('s'))
                    key.remove_prefix(1);
            }
            if (key.ends_with("Cmd"))
                key.remove_suffix(3);
            if (key.ends_with("_name"))
                key.remove_suffix(5);
            std::string label;
            for (unsigned char c : key)
            {
                if (!label.empty() && std::isupper(c) && std::islower(static_cast<unsigned char>(label.back())))
                    label += ' ';
                label += c == '_' ? ' ' : c;
            }
            return label;
        }

        class Bindings final : public ListPanel
        {
            std::vector<int> mActions;
            const bool mControllerPage;
            bool mKeyboard;
            bool mDetecting = false;

            void populate() override
            {
                using namespace MWInput;
                auto input = Environment::get().getInputManager();
                const auto& actions = mKeyboard ? input->getActionKeySorting() : input->getActionControllerSorting();
                mActions.clear();
                if (mControllerPage)
                {
                    // Present the stock bindable buttons first. Keep other
                    // engine actions reachable, including unassigned ones.
                    mActions = { A_Activate, A_Use, A_Block, A_ToggleWeapon, A_ToggleSpell, A_Jump,
                        A_Inventory, A_Journal, A_Sneak, A_TogglePOV, A_Rest };
                }
                for (int action : actions)
                {
                    if (action == A_QuickKey9 || action == A_QuickKey10 || action == A_QuickKeysMenu
                        || action == A_TogglePostProcessorHUD || actionName(*mView, action).empty()
                        || std::ranges::find(mActions, action) != mActions.end())
                        continue;
                    mActions.push_back(action);
                }
                mCount = static_cast<int>(mActions.size());
                if (mControllerPage)
                {
                    mView->set("xcontrols_list_pane", "childcount", mCount);
                    mView->set("xcontrolsmenu", "user1", mDetecting ? 1 : 2);
                    return;
                }
                mView->set("controls_list_pane", "childcount", mCount);
                mView->set("controlsmenu", "user5",
                    (mKeyboard ? mView->string("_keys") + " / " : "") + deviceName(*mView, mKeyboard));
                mView->set("controlsmenu", "user4", mDetecting ? 1 : 2);
            }

            void changeDevice()
            {
                if (mDetecting || mControllerPage)
                    return;
                mKeyboard = !mKeyboard;
                mSelected = mTop = 0;
                populate();
                selectRow(0);
            }

            void display(int index, const std::string& tile, MyGUI::Button*) override
            {
                const int action = mActions[index];
                std::string binding = actionBindingName(action, !mKeyboard);
                if (index == mSelected && mDetecting)
                    binding = mControllerPage ? std::string() : mView->string("_change");
                mView->set(tile, "user0", index);
                auto label = actionName(*mView, action);
                if (mControllerPage)
                {
                    const auto icon = tile + "/xcontrols_template_button_icon";
                    const int button = controllerIcon(binding);
                    mView->set(icon, "visible", button >= 0 ? 2 : 1);
                    if (button >= 0)
                        mView->set(icon, "cropx", mView->number(icon, "_crop_" + std::to_string(button)));
                    else if (!binding.empty())
                        label += "  " + binding;
                    mView->set(tile + "/xcontrols_template_label", "zoom", label.size() > 20 ? 76 : 95);
                    mView->set(tile, "user1", std::move(label));
                    mView->set(tile, "height", 64);
                    mView->set(tile, "y", index * 64);
                    for (auto* channel : { "red", "green", "blue" })
                        mView->set(tile, channel, mView->number("xcontrolsmenu", channel));
                    return;
                }
                mView->set(tile + "/controls_template_label", "zoom", label.size() > 15 ? 72 : 92);
                mView->set(tile + "/controls_template_button", "zoom", binding.size() > 10 ? 72 : 92);
                mView->set(tile, "user1", std::move(label));
                mView->set(tile, "user3", std::move(binding));
                mView->set(tile, "height", 400.f / 6);
                for (auto* channel : { "red", "green", "blue" })
                    mView->set(tile, channel, mView->number("controlsmenu", channel));
                mView->set(tile + "/controls_template_label", "wrapwidth", 290);
                mView->set(tile + "/controls_template_button", "wrapwidth", 200);
            }

            void activate(int index) override
            {
                if (mDetecting)
                    return;
                mSelected = index;
                mDetecting = true;
                if (mControllerPage)
                    mView->set("xcontrolsmenu", "user1", 1);
                else
                    mView->set("controlsmenu", "user4", 1);
                mView->set(mControllerPage ? "xcontrols_instructions" : "controls_instructions", "string",
                    mView->string("_change") + " " + actionName(*mView, mActions[index]));
                redraw();
                Environment::get().getWindowManager()->disallowMouse();
                Environment::get().getInputManager()->enableDetectingBindingMode(mActions[index], mKeyboard);
            }

            void resetBindings()
            {
                auto input = Environment::get().getInputManager();
                if (mKeyboard)
                    input->resetToDefaultKeyBindings();
                else
                    input->resetToDefaultControllerBindings();
                refresh();
            }

            void confirmReset()
            {
                auto* box = Environment::get().getWindowManager()->getConfirmationDialog();
                box->askForConfirmation(mView->string("_defaults") + "?");
                box->eventOkClicked.clear();
                box->eventCancelClicked.clear();
                box->eventOkClicked += MyGUI::newDelegate(this, &Bindings::resetBindings);
            }

        public:
            Bindings(MyGUI::Widget& parent, MenuFactory menus, bool controller, Command back)
                : ListPanel(parent, menus, controller ? sControllerMenu : sControlsMenu)
                , mControllerPage(controller)
                , mKeyboard(!controller)
            {
                if (controller)
                {
                    controllerFooter(*mView, true);
                    mView->set("xcontrols_main_rect", "clipwindow", 1);
                    mView->set("xcontrols_main_rect", "height", 384);
                    mView->set("xcontrolsmenu", "user0", 64);
                    for (auto* tile : { "xcontrols_icon_1", "xcontrols_text_1" })
                        bind(tile, [this] { confirmReset(); });
                    for (auto* tile : { "xcontrols_icon_2", "xcontrols_text_2" })
                        bind(tile, back);
                    makeList("xcontrols_template", "xcontrols_list_pane", 6, "xcontrols_vertical_scroll");
                    return;
                }
                mView->set("controlsmenu", "user0", 2);
                mView->set("controls_page_1", "visible", 1);
                mView->set("controls_main_rect", "clipwindow", 1);
                for (auto* tile : { "controls_device_toggle_left", "controls_device_toggle_right",
                         "controls_device_activate_highlight" })
                    bind(tile, [this] { changeDevice(); });
                bind("controls_defaults_button", [this] { confirmReset(); });
                bind("controls_return_button", std::move(back));
                makeList("controls_template", "controls_list_pane", 6, "controls_vertical_scroll");
            }

            void open() override
            {
                mHost->setVisible(true);
                refresh();
            }

            void refresh()
            {
                mDetecting = false;
                populate();
                redraw();
                selectRow(mSelected);
            }

            bool key(MyGUI::KeyCode code, bool repeat) override
            {
                if (mDetecting)
                    return true;
                if (code == MyGUI::KeyCode::ArrowLeft || code == MyGUI::KeyCode::ArrowRight)
                {
                    if (!repeat)
                        changeDevice();
                    return true;
                }
                return ListPanel::key(code, repeat);
            }

            bool controller(int button) override
            {
                if (button != SDL_CONTROLLER_BUTTON_Y)
                    return ListPanel::controller(button);
                confirmReset();
                return true;
            }
        };

        class Controls final : public OptionPanel
        {
            GameDialog& mOwner;
            const bool mControllerPage;
            Bindings mBindings;

            void showBindings()
            {
                OptionPanel::close();
                mBindings.open();
            }

            void stickSensitivity(const std::string& tile, bool vertical)
            {
                slider(tile, 99, [vertical] {
                    const float value = Gamepad::sensitivity(vertical, Settings::input().mCameraSensitivity);
                    return std::clamp(static_cast<int>(std::lround(value * 20)) - 1, 0, 99);
                }, [vertical](int value) {
                    Settings::Manager::setFloat(Gamepad::sensitivityKey(vertical), "Oblivion", (value + 1) / 20.f);
                }, [vertical] {
                    Settings::Manager::setFloat(Gamepad::sensitivityKey(vertical), "Oblivion", 1.f);
                });
            }

            void setupController(Command exit)
            {
                controllerFooter(*mView, false);
                // Leave room for the selected slider's highlight under its caption.
                mView->set("xcontrols_vertsens_slider", "y", 36);
                mView->set("xcontrols_horizsens_slider", "y", 36);
                stickSensitivity("xcontrols_vertsens_slider", true);
                stickSensitivity("xcontrols_horizsens_slider", false);
                const auto invert = [](bool value) { Settings::Manager::setBool("invert stick y", "Oblivion", value); };
                toggle("xcontrols_invert_y_button", [] { return Gamepad::inverted(Settings::input().mInvertYAxis); },
                    invert, [invert] { invert(false); });
                const auto vibrate = [](bool value) { Settings::Manager::setBool("vibration", "Oblivion", value); };
                toggle("xcontrols_rumble_button", Gamepad::vibration, [vibrate](bool value) {
                    vibrate(value);
                    if (value)
                        Gamepad::vibrate(Gamepad::Feedback::Preview);
                }, [vibrate] { vibrate(true); });
                for (auto* tile : { "xcontrols_icon_1", "xcontrols_text_1" })
                    bind(tile, [this] { showBindings(); });
                for (auto* tile : { "xcontrols_icon_2", "xcontrols_text_2" })
                    bind(tile, exit);
            }

            void back()
            {
                mBindings.close();
                OptionPanel::open();
            }

        public:
            Controls(MyGUI::Widget& parent, MenuFactory menus, GameDialog& owner, bool controller, Command exit)
                : OptionPanel(parent, menus, controller ? sControllerMenu : sControlsMenu)
                , mOwner(owner)
                , mControllerPage(controller)
                , mBindings(parent, menus, controller, [this] { back(); })
            {
                if (controller)
                {
                    setupController(std::move(exit));
                    return;
                }
                mView->set("controlsmenu", "user0", 1);
                mView->set("controls_main_rect", "visible", 1);
                mView->set("controls_device_activate_highlight", "visible", 1);
                mView->set("controls_sensitivity_label", "y", 76);
                mView->set("controls_sensitivity_slider", "y", 142);
                range("controls_sensitivity_slider", Settings::input().mCameraSensitivity, .1f, 5.f);
                toggle("controls_invert_y_button", Settings::input().mInvertYAxis);
                button("controls_swap_button", [this] {
                    const bool swapped = Gamepad::swapped();
                    mView->set("controlsmenu", "user2", mView->string(swapped ? "_look" : "_move"));
                    mView->set("controlsmenu", "user3", mView->string(swapped ? "_move" : "_look"));
                    return mView->string("_swapstickcontrols");
                }, [](int) { Gamepad::swapSticks(!Gamepad::swapped()); }, [] { Gamepad::swapSticks(false); });
                command("controls_more_button", [this] { showBindings(); });
                command("controls_return_button_2", std::move(exit));
            }

            void open() override
            {
                mOwner.mBindingChanged = [this] { mBindings.refresh(); };
                OptionPanel::open();
            }

            void close() override
            {
                mOwner.mBindingChanged = {};
                mBindings.close();
                OptionPanel::close();
            }

            void redraw() override
            {
                if (mBindings.host().getVisible())
                    mBindings.redraw();
                else
                    OptionPanel::redraw();
            }

            bool key(MyGUI::KeyCode code, bool repeat) override
            {
                if (mControllerPage && code == MyGUI::KeyCode::X && !mBindings.host().getVisible())
                {
                    if (!repeat)
                        showBindings();
                    return true;
                }
                if (!mBindings.host().getVisible())
                    return OptionPanel::key(code, repeat);
                if (code != MyGUI::KeyCode::Backspace)
                    return mBindings.key(code, repeat);
                back();
                return true;
            }

            bool controller(int button) override
            {
                if (mControllerPage && button == SDL_CONTROLLER_BUTTON_X && !mBindings.host().getVisible())
                {
                    showBindings();
                    return true;
                }
                return mBindings.host().getVisible() ? mBindings.controller(button) : OptionPanel::controller(button);
            }
        };
    }

    std::unique_ptr<Panel> createControlOptions(MyGUI::Widget& parent, MWGui::MenuFactory menus,
        MWGui::GameDialog& owner, bool controller, Panel::Command back)
    {
        return std::make_unique<Controls>(parent, menus, owner, controller, std::move(back));
    }
}
