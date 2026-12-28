#include "dialogs.hpp"
#include "numberpanel.hpp"
#include "paneldialog.hpp"

#include <apps/openmw/mwgui/countdialog.hpp>

#include <algorithm>
#include <array>

namespace Oblivion::Ui
{
    namespace
    {
        class QuantityDialog final : public BasicPanelDialog<MWGui::CountDialog>
        {
            int mMaximum = 1;
            bool mEnteringDigits = false;

            NumberPanel& selector() { return static_cast<NumberPanel&>(*mPanel); }

            void accept()
            {
                const auto count = selector().value();
                setVisible(false);
                eventOkClicked(nullptr, count);
            }

        public:
            explicit QuantityDialog(MWGui::MenuFactory menus)
            {
                mPauseOverDialog = true;
                mPanel = std::make_unique<NumberPanel>(*mMainWidget, menus, "menus/quantity_menu.xml", "quantity",
                    "okay", [this] { accept(); }, [this] { setVisible(false); });
            }

            void openCountDialog(const std::string&, const std::string&, int maxCount) override
            {
                mEnteringDigits = false;
                mMaximum = std::max(1, maxCount);
                setCount(mMaximum);
                setVisible(true);
            }

            void setCount(int count) override { selector().range(1, mMaximum, count); }

            bool keyPress(MyGUI::KeyCode key, bool repeat) override
            {
                using Key = MyGUI::KeyCode;
                static constexpr std::array keypad{ Key::Numpad0, Key::Numpad1, Key::Numpad2, Key::Numpad3,
                    Key::Numpad4, Key::Numpad5, Key::Numpad6, Key::Numpad7, Key::Numpad8, Key::Numpad9 };
                int digit = -1;
                if (key >= Key::One && key <= Key::Zero)
                    digit = (key.getValue() - Key::One + 1) % 10;
                else if (auto it = std::ranges::find(keypad, key); it != keypad.end())
                    digit = static_cast<int>(it - keypad.begin());
                if (digit >= 0)
                {
                    const long long value = mEnteringDigits ? selector().value() : 0;
                    const auto next = value * 10 + digit;
                    setCount(static_cast<int>(std::min<long long>(next, mMaximum)));
                    mEnteringDigits = next > 0;
                    return true;
                }
                if (key == Key::Backspace && mEnteringDigits)
                {
                    const int next = selector().value() / 10;
                    setCount(next);
                    mEnteringDigits = next > 0;
                    return true;
                }
                if (key != Key::Escape)
                    mEnteringDigits = false;
                return BasicPanelDialog::keyPress(key, repeat);
            }
        };
    }

    std::unique_ptr<MWGui::CountDialog> createCountDialog(MWGui::MenuFactory menus)
    {
        return std::make_unique<QuantityDialog>(menus);
    }
}
