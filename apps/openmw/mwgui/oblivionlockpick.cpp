#include "oblivionlockpick.hpp"

#include <algorithm>
#include <bit>

#include <MyGUI_Button.h>
#include <MyGUI_TextBox.h>

namespace MWGui
{
    namespace
    {
        using Action = MWBase::WindowManager::OblivionLockpickAction;
        using Result = MWBase::WindowManager::OblivionLockpickResult;
        constexpr int sTop = 6;
        constexpr int sBottom = 68;
    }

    OblivionLockpickDialog::OblivionLockpickDialog(
        std::string_view name, int level, int tumblers, int security, int picks, unsigned setTumblers)
        : WindowModal("openmw_oblivion_lockpick.layout")
        , mTumblerCount(tumblers)
        , mSecurity(security)
        , mSetTumblers(setTumblers)
    {
        MyGUI::TextBox* label;
        getWidget(label, "LockName");
        label->setCaption(std::string(name));
        getWidget(label, "Status");
        label->setCaption("Lock level " + std::to_string(level) + "   •   Lockpicks " + std::to_string(picks));

        MyGUI::Widget* panel;
        getWidget(panel, "Tumblers");
        for (int i = 0; i < mTumblerCount; ++i)
        {
            const int left = (400 - 76 * mTumblerCount) / 2 + i * 76;
            auto* button = panel->createWidget<MyGUI::Button>("MW_Button", { left + 4, 4, 68, 94 }, MyGUI::Align::Default);
            button->eventMouseButtonClick += MyGUI::newDelegate(this, &OblivionLockpickDialog::clickTumbler);
            mColumns[i] = button;
            auto* pin = button->createWidget<MyGUI::TextBox>("SandText", { 4, sBottom, 60, 22 }, MyGUI::Align::Default);
            pin->setTextAlign(MyGUI::Align::Center);
            pin->setNeedMouseFocus(false);
            mPins[i] = pin;
            drawTumbler(i, sBottom);
        }

        MyGUI::Button* button;
        getWidget(button, "AutoAttempt");
        button->eventMouseButtonClick += MyGUI::newDelegate(this, &OblivionLockpickDialog::clickAutoAttempt);
        getWidget(button, "Cancel");
        button->eventMouseButtonClick += MyGUI::newDelegate(this, &OblivionLockpickDialog::clickCancel);
        center();
    }

    void OblivionLockpickDialog::drawTumbler(int index, int top)
    {
        const bool set = (mSetTumblers & (1u << index)) != 0;
        mPins[index]->setPosition(4, set ? sTop : top);
        mPins[index]->setCaption(set ? "Set" : top == sTop ? "◆" : "▬");
    }

    void OblivionLockpickDialog::onFrame(float duration)
    {
        if (mLifting < 0 || mResult)
            return;
        mElapsed += duration;
        constexpr float fall = 0.28f;
        if (mElapsed >= mRise + mAtTop + fall)
        {
            drawTumbler(mLifting, sBottom);
            mLifting = -1;
            return;
        }
        const float progress = mElapsed < mRise ? mElapsed / mRise
            : 1.f - std::max(0.f, mElapsed - mRise - mAtTop) / fall;
        drawTumbler(mLifting, static_cast<int>(sBottom + progress * (sTop - sBottom)));
    }

    void OblivionLockpickDialog::clickTumbler(MyGUI::Widget* sender)
    {
        const int index
            = static_cast<int>(std::ranges::find(mColumns, sender->castType<MyGUI::Button>()) - mColumns.begin());
        if (mResult || (mSetTumblers & (1u << index)))
            return;
        if (mLifting != index)
        {
            if (mLifting >= 0)
                drawTumbler(mLifting, sBottom);
            mLifting = index;
            mElapsed = 0.f;
            constexpr std::array rise{0.48f, 0.32f, 0.57f, 0.40f};
            mRise = rise[(mLiftCount++ + index) % rise.size()];
            mAtTop = 0.15f + std::clamp(mSecurity, 0, 100) * 0.0014f;
            return;
        }
        if (mElapsed >= mRise && mElapsed <= mRise + mAtTop)
        {
            mSetTumblers |= 1u << index;
            drawTumbler(index, sTop);
            mLifting = -1;
            if (std::popcount(mSetTumblers) == mTumblerCount)
                mResult = Result{ Action::Picked, mSetTumblers };
            return;
        }

        // At lower Security ranks a broken pick drops more set tumblers.
        const int toDrop = std::max(0, 4 - mSecurity / 25);
        for (int i = 0; i < toDrop && mSetTumblers; ++i)
            mSetTumblers &= mSetTumblers - 1;
        mResult = Result{ Action::Broken, mSetTumblers };
    }

    void OblivionLockpickDialog::clickAutoAttempt(MyGUI::Widget*)
    {
        mResult = Result{ Action::AutoAttempt, mSetTumblers };
    }

    void OblivionLockpickDialog::clickCancel(MyGUI::Widget*)
    {
        exit();
    }

    bool OblivionLockpickDialog::exit()
    {
        mResult = Result{};
        return true;
    }
}
