#include "oblivionlockpick.hpp"

#include <algorithm>
#include <bit>

#include <MyGUI_Button.h>
#include <MyGUI_TextBox.h>

namespace MWGui
{
    namespace
    {
        using Action = MWWorld::LockpickAction;
        using Result = MWWorld::LockpickResult;
        namespace Pin = Oblivion::Lockpick;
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
            const int left = Pin::columnLeft(panel->getClientCoord().width, mTumblerCount, i);
            auto* button = panel->createWidget<MyGUI::Button>("MW_Button",
                { left, Pin::Inset, Pin::ButtonWidth, Pin::ButtonHeight }, MyGUI::Align::Default);
            button->eventMouseButtonClick += MyGUI::newDelegate(this, &OblivionLockpickDialog::clickTumbler);
            mColumns[i] = button;
            auto* pin = button->createWidget<MyGUI::TextBox>("SandText",
                { Pin::Inset, Pin::Bottom, Pin::PinWidth, Pin::PinHeight }, MyGUI::Align::Default);
            pin->setTextAlign(MyGUI::Align::Center);
            pin->setNeedMouseFocus(false);
            mPins[i] = pin;
            drawTumbler(i, Pin::Bottom);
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
        mPins[index]->setPosition(Pin::Inset, set ? Pin::Top : top);
        mPins[index]->setCaption(set ? "Set" : top == Pin::Top ? "◆" : "▬");
    }

    void OblivionLockpickDialog::onFrame(float duration)
    {
        if (mLifting < 0 || mResult)
            return;
        mElapsed += duration;
        if (mElapsed >= mRise + mAtTop + Pin::FallSeconds)
        {
            drawTumbler(mLifting, Pin::Bottom);
            mLifting = -1;
            return;
        }
        const float progress = mElapsed < mRise ? mElapsed / mRise
            : 1.f - std::max(0.f, mElapsed - mRise - mAtTop) / Pin::FallSeconds;
        drawTumbler(mLifting, static_cast<int>(Pin::Bottom + progress * (Pin::Top - Pin::Bottom)));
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
                drawTumbler(mLifting, Pin::Bottom);
            mLifting = index;
            mElapsed = 0.f;
            mRise = Pin::riseSeconds(mLiftCount++, index);
            mAtTop = Pin::holdSeconds(mSecurity);
            return;
        }
        if (mElapsed >= mRise && mElapsed <= mRise + mAtTop)
        {
            mSetTumblers |= 1u << index;
            drawTumbler(index, Pin::Top);
            mLifting = -1;
            if (std::popcount(mSetTumblers) == mTumblerCount)
                mResult = Result{ Action::Picked, mSetTumblers };
            return;
        }

        // At lower Security ranks a broken pick drops more set tumblers.
        const int toDrop = Pin::droppedTumblers(mSecurity);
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
