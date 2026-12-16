#ifndef OPENMW_MWGUI_OBLIVIONLOCKPICK_HPP
#define OPENMW_MWGUI_OBLIVIONLOCKPICK_HPP

#include <array>
#include <optional>

#include <games/oblivion/world/oblivioninteraction.hpp>

#include <apps/openmw/mwgui/windowbase.hpp>

namespace MyGUI
{
    class Button;
    class TextBox;
}

namespace MWGui
{
    class OblivionLockpickDialog final : public WindowModal
    {
    public:
        OblivionLockpickDialog(std::string_view name, int level, int tumblers, int security, int picks,
            unsigned setTumblers);

        void onFrame(float duration) override;
        bool exit() override;
        const auto& result() const { return mResult; }

    private:
        void clickTumbler(MyGUI::Widget* sender);
        void clickAutoAttempt(MyGUI::Widget* sender);
        void clickCancel(MyGUI::Widget* sender);
        void drawTumbler(int index, int top);

        std::array<MyGUI::Button*, 5> mColumns{};
        std::array<MyGUI::TextBox*, 5> mPins{};
        int mTumblerCount;
        int mSecurity;
        unsigned mSetTumblers;
        unsigned mLiftCount = 0;
        int mLifting = -1;
        float mElapsed = 0.f;
        float mRise = 0.f;
        float mAtTop = 0.f;
        std::optional<MWWorld::LockpickResult> mResult;
    };
}

#endif
