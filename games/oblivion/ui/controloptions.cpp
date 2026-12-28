#include "options.hpp"
#include "calendartext.hpp"
#include "characterdata.hpp"
#include "windows.hpp"
#include "controllericon.hpp"
#include "recordlabels.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/inputmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwgui/gamedialog.hpp>
#include <apps/openmw/mwinput/actions.hpp>
#include <games/oblivion/input/gamepad.hpp>
#include <components/esm4/loadqust.hpp>
#include <components/settings/settings.hpp>
#include <components/settings/values.hpp>

#include <SDL_gamecontroller.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

namespace Oblivion::Ui
{
    namespace
    {
        using namespace MWGui;
        using MWBase::Environment;
        using MWInput::BindingDevice;

        constexpr std::string_view sControllerMenu = "menus/options/xcontrols_menu.xml";
        constexpr std::string_view sControlsMenu = "menus/options/controls_menu.xml";

        void controllerFooter(MenuView& view, bool mapping)
        {
            view.set("xcontrolsmenu", "user2", mapping ? 2 : 1);
            view.set("xcontrols_icon_1", "filename", mapping
                ? "Menus\\Icons\\icon_xbox_y_large.dds" : "Menus\\Icons\\icon_xbox_x_large.dds");
            view.set("xcontrols_text_1", "string", view.string(mapping ? "_defaults" : "_controls"));
        }

        std::string deviceName(const MenuView& view, BindingDevice device)
        {
            if (device == BindingDevice::Keyboard)
            {
                auto name = textSetting(*Environment::get().getESMStore(), "sKeyboard");
                return name.empty() ? view.string("_keys") : name;
            }
            const auto source = view.string(device == BindingDevice::Mouse ? "_mousesensitivity" : "_joysticksensitivity");
            return source.substr(0, source.find(' '));
        }

        std::string bindingName(const MenuView& view, int action, BindingDevice device)
        {
            if (device == BindingDevice::Controller)
                return actionBindingName(action, true);
            auto name = Environment::get().getInputManager()->getActionKeyBindingName(action, device);
            if (name.empty() || name == "#{Interface:None}")
                return "--";
            if (device == BindingDevice::Keyboard)
            {
                // Abbreviate the side of modifier keys to fit the single-line column.
                if (name.starts_with("Left ") || name.starts_with("Right "))
                    name.replace(1, name.find(' '), "-");
                if (name == "CapsLock")
                    name.resize(4);
                return name;
            }
            constexpr std::string_view mouse = "#{sMouse} ";
            if (!name.starts_with(mouse))
                return name;
            const auto button = view.string("_button");
            const auto number = name.substr(mouse.size());
            if (number == "1" || number == "3")
                return view.string(number == "1" ? "_leftstick" : "_rightstick").substr(0, 1) + "-" + button;
            return button + " " + number;
        }

        std::string actionName(const MenuView& view, int action, bool controller)
        {
            using namespace MWInput;
            if (action >= A_QuickKey1 && action <= A_QuickKey8)
            {
                auto hotkey = view.string("_quickkey");
                if (hotkey.ends_with(" X"))
                    hotkey.resize(hotkey.size() - 2);
                return std::format("{} {}", hotkey, action - A_QuickKey1 + 1);
            }
            const RecordLabels labels{ *Environment::get().getESMStore() };
            // The controls XML has empty action slots. Use the same wording
            // as the installed lessons, lookup screens and menu captions.
            const auto lesson = [&](std::string_view key, std::string fallback) {
                if (const auto* quest = labels.record<ESM4::Quest>(0x1e723))
                    for (const auto& entry : quest->mJournalEntries)
                        if (auto word = recordWord(entry.mText, key); !word.empty())
                            return word;
                return fallback;
            };
            const auto pair = [](std::string first, const std::string& second) {
                if (first.empty())
                    return second;
                if (!second.empty())
                    first += " " + second;
                return first;
            };
            switch (action)
            {
                case A_MoveForward: return lesson("Forward", labels.hint(0x6ab02, "Forward"));
                case A_MoveBackward: return view.string("_back");
                case A_MoveLeft:
                case A_MoveRight:
                {
                    const bool left = action == A_MoveLeft;
                    return pair(labels.book(0x1fb51, "Slide"),
                        recordWord(view.string(left ? "_leftstick" : "_rightstick"), left ? "Left" : "Right"));
                }
                case A_TogglePOV: return pair(view.string("_change"), view.string("_view"));
                case A_ZoomIn:
                case A_ZoomOut:
                {
                    auto zoom = labels.hint(0x6ab15, "Zoom");
                    if (zoom.empty())
                        zoom = view.string("_view");
                    return zoom + (action == A_ZoomIn ? " +" : " -");
                }
                case A_Run: return labels.hint(0x6aac4, "Run");
                case A_AlwaysRun: return pair(labels.hint(0x6aafe, "Always"), labels.hint(0x6aac4, "Run"));
                case A_AutoMove: return pair(labels.book(0x24532, "Automatically").substr(0, 4), view.string("_move"));
                case A_Sneak: return skillLabel(labels.mStore, ESM4::AV::Sneak);
                case A_Activate: return view.string("_activate");
                case A_Grab: return view.string("_grab");
                case A_Use: return labels.topic(0xdc);
                case A_Block: return skillLabel(labels.mStore, ESM4::AV::Block);
                case A_ToggleWeapon: return pair(lesson("Ready", {}), lesson("Weapon", view.string("_weapons")));
                case A_ToggleSpell: return lesson("Cast", view.string("_magic"));
                case A_CycleSpellLeft:
                case A_CycleSpellRight:
                    return pair(view.string(action == A_CycleSpellLeft ? "_prev" : "_next"),
                        lesson("Spell", view.string("_spells")));
                case A_CycleWeaponLeft:
                case A_CycleWeaponRight:
                    return pair(view.string(action == A_CycleWeaponLeft ? "_prev" : "_next"),
                        lesson("Weapon", view.string("_weapons")));
                case A_Jump: return labels.hint(0x6ab12, "Jump");
                case A_Inventory: return controller ? labels.topic(0xb2b7) : lesson("Journal", view.string("_map"));
                case A_Journal: return pair(view.string("_map"), lesson("Journal", {}));
                case A_Rest:
                    return waitLabel(view.string("_rest"), view.string("_saveonrest"), view.string("_saveonwait"));
                case A_Console: return labels.book(0x8239f, "Console");
                case A_QuickSave:
                case A_QuickLoad:
                    return labels.reply(0x90995, "Quick") + view.string(action == A_QuickSave ? "_save" : "_load");
                case A_ToggleHUD: return pair(labels.topic(0x3e700, "Display"), view.string("_onoff"));
                case A_Screenshot: return pair(labels.book(0xb1581, "Screen"), labels.book(0x24530, "Shot"));
                default: return {};
            }
        }

        class Bindings final : public ListPanel
        {
            std::vector<int> mActions;
            std::array<std::string, MWInput::A_Last> mLabels;
            const bool mControllerPage;
            BindingDevice mDevice;
            bool mDetecting = false;

            void populate() override
            {
                using namespace MWInput;
                auto input = Environment::get().getInputManager();
                const bool controller = mDevice == BindingDevice::Controller;
                const auto& actions = controller ? input->getActionControllerSorting() : input->getActionKeySorting();
                mActions.clear();
                if (controller)
                {
                    // Present the stock bindable buttons first. Keep other
                    // engine actions reachable, including unassigned ones.
                    mActions = { A_Activate, A_Use, A_Block, A_ToggleWeapon, A_ToggleSpell, A_Jump,
                        A_Inventory, A_Grab, A_Sneak, A_TogglePOV, A_Rest };
                }
                else
                {
                    mActions = { A_MoveForward, A_MoveBackward, A_MoveLeft, A_MoveRight, A_Use, A_Activate,
                        A_Block, A_ToggleSpell, A_ToggleWeapon, A_Sneak, A_Run, A_AlwaysRun, A_AutoMove, A_Jump,
                        A_TogglePOV, A_Inventory, A_Rest, A_QuickSave, A_QuickLoad, A_Grab };
                }
                for (int action : actions)
                {
                    if (action == A_QuickKey9 || action == A_QuickKey10 || action == A_QuickKeysMenu
                        || action == A_TogglePostProcessorHUD
                        || std::ranges::find(mActions, action) != mActions.end())
                        continue;
                    mActions.push_back(action);
                }
                // Resolve text once per list. Missing translated records must
                // never make the corresponding binding inaccessible.
                for (int action : mActions)
                {
                    auto& label = mLabels[action];
                    label = actionName(*mView, action, controller);
                    if (label.empty())
                        label = std::format("{} {}", mView->string("_button"), action);
                }
                mCount = static_cast<int>(mActions.size());
                if (mControllerPage)
                {
                    mView->set("xcontrols_list_pane", "childcount", mCount);
                    mView->set("xcontrolsmenu", "user1", mDetecting ? 1 : 2);
                    return;
                }
                mView->set("controls_list_pane", "childcount", mCount);
                mView->set("controlsmenu", "user5", deviceName(*mView, mDevice));
                mView->set("controlsmenu", "user4", mDetecting ? 1 : 2);
            }

            void changeDevice(int step)
            {
                if (mDetecting || mControllerPage)
                    return;
                static constexpr std::array devices{ BindingDevice::Keyboard, BindingDevice::Mouse,
                    BindingDevice::Controller };
                const auto index = std::ranges::find(devices, mDevice) - devices.begin();
                const auto next = devices[(index + step + devices.size()) % devices.size()];
                // Keep the same action in view between the two parallel PC lists.
                if (mDevice == BindingDevice::Controller || next == BindingDevice::Controller)
                    mSelected = mTop = 0;
                mDevice = next;
                populate();
                selectRow(mSelected);
            }

            void display(int index, const std::string& tile, MyGUI::Button*) override
            {
                const int action = mActions[index];
                std::string binding = bindingName(*mView, action, mDevice);
                if (mControllerPage && index == mSelected && mDetecting)
                    binding.clear();
                mView->set(tile, "user0", index);
                auto label = mLabels[action];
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
                    mView->set(tile, channel, mDetecting && index != mSelected ? 112 : mView->number("controlsmenu", channel));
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
                    mView->string("_change") + " " + mLabels[mActions[index]]);
                redraw();
                Environment::get().getWindowManager()->disallowMouse();
                Environment::get().getInputManager()->enableDetectingBindingMode(mActions[index], mDevice);
            }

            void confirmReset()
            {
                auto windows = Environment::get().getWindowManager();
                const auto prompt = mView->string("_reset") + " " + deviceName(*mView, mDevice) + " "
                    + mView->string("_controls") + "?";
                windows->interactiveMessageBox(prompt, { "#{sNo}", "#{sYes}" }, true, 0);
                if (windows->readPressedButton() != 1)
                    return;
                auto input = Environment::get().getInputManager();
                if (mDevice == BindingDevice::Controller)
                    input->resetToDefaultControllerBindings();
                else
                    input->resetToDefaultKeyBindings(mDevice);
                refresh();
            }

        public:
            Bindings(MyGUI::Widget& parent, MenuFactory menus, bool controller, Command back)
                : ListPanel(parent, menus, controller ? sControllerMenu : sControlsMenu)
                , mControllerPage(controller)
                , mDevice(controller ? BindingDevice::Controller : BindingDevice::Keyboard)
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
                bind("controls_device_toggle_left", [this] { changeDevice(-1); });
                bind("controls_device_toggle_right", [this] { changeDevice(1); });
                bind("controls_device_activate_highlight", [this] { changeDevice(1); });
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
                        changeDevice(code == MyGUI::KeyCode::ArrowLeft ? -1 : 1);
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
                sizeRowLabel("controls_sensitivity_label");
                sizeRowLabel("controls_invert_y_label");
                sizeRowLabel("controls_left_stick_label");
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
