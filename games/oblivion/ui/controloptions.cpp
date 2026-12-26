#include "options.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/inputmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwgui/confirmationdialog.hpp>
#include <apps/openmw/mwgui/gamedialog.hpp>
#include <apps/openmw/mwinput/actions.hpp>
#include <components/settings/values.hpp>

#include <SDL_gamecontroller.h>

#include <algorithm>
#include <cctype>
#include <format>

namespace Oblivion::Ui
{
    namespace
    {
        using namespace MWGui;
        using MWBase::Environment;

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
                return view.string("_rest");
            if (action == A_Journal)
                return view.string("_map");
            if (action == A_ToggleWeapon)
                return view.string("_weapons");
            if (action == A_ToggleSpell)
                return view.string("_magic");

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
            bool mKeyboard = true;
            bool mDetecting = false;

            void populate() override
            {
                using namespace MWInput;
                auto input = Environment::get().getInputManager();
                const auto& actions = mKeyboard ? input->getActionKeySorting() : input->getActionControllerSorting();
                mActions.clear();
                for (int action : actions)
                {
                    if (action == A_QuickKey9 || action == A_QuickKey10 || action == A_QuickKeysMenu
                        || action == A_TogglePostProcessorHUD || actionName(*mView, action).empty())
                        continue;
                    mActions.push_back(action);
                }
                mCount = static_cast<int>(mActions.size());
                mView->set("controls_list_pane", "childcount", mCount);
                mView->set("controlsmenu", "user5",
                    (mKeyboard ? mView->string("_keys") + " / " : "") + deviceName(*mView, mKeyboard));
                mView->set("controlsmenu", "user4", mDetecting ? 1 : 2);
            }

            void changeDevice()
            {
                if (mDetecting)
                    return;
                mKeyboard = !mKeyboard;
                mSelected = mTop = 0;
                populate();
                selectRow(0);
            }

            void display(int index, const std::string& tile, MyGUI::Button*) override
            {
                const int action = mActions[index];
                auto input = Environment::get().getInputManager();
                std::string binding = mKeyboard ? input->getActionKeyBindingName(action)
                                                : input->getActionControllerBindingName(action);
                if (binding.starts_with("#{sMouse}"))
                    binding.replace(0, 9, deviceName(*mView, true));
                if (binding.empty() || binding == "#{Interface:None}")
                    binding = mView->string("_none");
                if (index == mSelected && mDetecting)
                    binding = mView->string("_change");
                mView->set(tile, "user0", index);
                auto label = actionName(*mView, action);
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
                mView->set("controlsmenu", "user4", 1);
                mView->set("controls_instructions", "string",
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
            Bindings(MyGUI::Widget& parent, MenuFactory menus, Command back)
                : ListPanel(parent, menus, "menus/options/controls_menu.xml")
            {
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
            Bindings mBindings;

            void back()
            {
                mBindings.close();
                OptionPanel::open();
            }

        public:
            Controls(MyGUI::Widget& parent, MenuFactory menus, GameDialog& owner, Command exit)
                : OptionPanel(parent, menus, "menus/options/controls_menu.xml")
                , mBindings(parent, menus, [this] { back(); })
            {
                owner.mBindingChanged = [this] { mBindings.refresh(); };
                mView->set("controlsmenu", "user0", 1);
                mView->set("controls_main_rect", "visible", 1);
                mView->set("controls_device_activate_highlight", "visible", 1);
                // The stick swap entries are Xbox settings, outside the PC input pages.
                for (auto* tile : { "controls_swap_button", "controls_left_stick_label", "controls_left_stick_setting",
                         "controls_right_stick_label", "controls_right_stick_setting" })
                    mView->set(tile, "visible", 1);
                mView->set("controls_sensitivity_label", "y", 76);
                mView->set("controls_sensitivity_slider", "y", 142);
                range("controls_sensitivity_slider", Settings::input().mCameraSensitivity, .1f, 5.f);
                toggle("controls_invert_y_button", Settings::input().mInvertYAxis);
                command("controls_more_button", [this] {
                    OptionPanel::close();
                    mBindings.open();
                });
                command("controls_return_button_2", std::move(exit));
            }

            void close() override
            {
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
                if (!mBindings.host().getVisible())
                    return OptionPanel::key(code, repeat);
                if (code != MyGUI::KeyCode::Backspace)
                    return mBindings.key(code, repeat);
                back();
                return true;
            }

            bool controller(int button) override
            {
                return mBindings.host().getVisible() ? mBindings.controller(button) : OptionPanel::controller(button);
            }
        };
    }

    std::unique_ptr<Panel> createControlOptions(MyGUI::Widget& parent, MWGui::MenuFactory menus,
        MWGui::GameDialog& owner, Panel::Command back)
    {
        return std::make_unique<Controls>(parent, menus, owner, std::move(back));
    }
}
