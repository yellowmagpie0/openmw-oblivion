#include "confirmationdialog.hpp"

#include <MyGUI_Button.h>
#include <MyGUI_EditBox.h>
#include <MyGUI_LanguageManager.h>
#include <MyGUI_RenderManager.h>
#include <MyGUI_TextIterator.h>

#include <components/settings/values.hpp>

#include "../mwbase/environment.hpp"
#include "../mwbase/windowmanager.hpp"

namespace MWGui
{
    ConfirmationDialog::ConfirmationDialog(MenuFactory menus)
        : GameDialog(menus ? "" : "openmw_confirmation_dialog.layout")
        , mView(menus(*mMainWidget, "menus/message_menu.xml"))
    {
        if (mView)
        {
            mView->set("button_2", "visible", 2);
            mOkButton = mView->button("button_1");
            mCancelButton = mView->button("button_2");
            if (!mOkButton || !mCancelButton)
                throw std::runtime_error("Missing confirmation buttons");
        }
        else
        {
            getWidget(mMessage, "Message");
            getWidget(mOkButton, "OkButton");
            getWidget(mCancelButton, "CancelButton");
        }

        mCancelButton->eventMouseButtonClick += MyGUI::newDelegate(this, &ConfirmationDialog::onCancelButtonClicked);
        mOkButton->eventMouseButtonClick += MyGUI::newDelegate(this, &ConfirmationDialog::onOkButtonClicked);

        if (Settings::gui().mControllerMenus)
        {
            mDisableGamepadCursor = true;
            mControllerButtons.mA = "#{Interface:OK}";
            mControllerButtons.mB = "#{Interface:Cancel}";
        }
    }

    void ConfirmationDialog::onResChange(int width, int height)
    {
        if (mView)
        {
            setCoord(0, 0, width, height);
            mView->render(width, height);
        }
    }

    void ConfirmationDialog::askForConfirmation(const std::string& message)
    {
        askForConfirmation(message, {}, {});
    }

    void ConfirmationDialog::askForConfirmation(const std::string& message, std::string accept, std::string cancel)
    {
        setVisible(true);

        if (mView)
        {
            // Reset both captions on every use, including default labels.
            mView->set("button_1", "string", accept.empty() ? mView->string("_ok") : std::move(accept));
            mView->set("button_2", "string", cancel.empty() ? mView->string("_cancel") : std::move(cancel));
            mView->set("message_text", "string", MyGUI::TextIterator::getOnlyText(
                MyGUI::LanguageManager::getInstance().replaceTags(message)).asUTF8());
            const auto size = MyGUI::RenderManager::getInstance().getViewSize();
            onResChange(size.width, size.height);
            mOkButtonFocus = true;
            MWBase::Environment::get().getWindowManager()->setKeyFocusWidget(mOkButton);
            return;
        }

        mMessage->setCaptionWithReplacing(message);

        int height = mMessage->getTextSize().height + 60;

        int width = mMessage->getTextSize().width + 24;

        mMainWidget->setSize(width, height);

        mMessage->setSize(mMessage->getWidth(), mMessage->getTextSize().height + 24);

        MWBase::Environment::get().getWindowManager()->setKeyFocusWidget(mOkButton);

        if (Settings::gui().mControllerMenus)
        {
            mOkButtonFocus = true;
            mOkButton->setStateSelected(true);
            mCancelButton->setStateSelected(false);
        }

        center();
    }

    bool ConfirmationDialog::exit()
    {
        setVisible(false);
        eventCancelClicked();
        return true;
    }

    void ConfirmationDialog::onCancelButtonClicked(MyGUI::Widget* /*sender*/)
    {
        exit();
    }

    void ConfirmationDialog::onOkButtonClicked(MyGUI::Widget* /*sender*/)
    {
        setVisible(false);

        eventOkClicked();
    }

    MyGUI::Widget* ConfirmationDialog::getDefaultKeyFocus()
    {
        if (!mPauseOverDialog)
            return nullptr;
        return mOkButtonFocus ? mOkButton : mCancelButton;
    }

    bool ConfirmationDialog::keyPress(MyGUI::KeyCode code, bool repeat)
    {
        if (!mPauseOverDialog)
            return false;
        using Key = MyGUI::KeyCode;
        if (code == Key::ArrowUp || code == Key::ArrowLeft || code == Key::Home)
            mOkButtonFocus = true;
        else if (code == Key::ArrowDown || code == Key::ArrowRight || code == Key::End)
            mOkButtonFocus = false;
        else if (code == Key::Return || code == Key::NumpadEnter || code == Key::Space)
        {
            if (!repeat)
            {
                if (mOkButtonFocus)
                    onOkButtonClicked(mOkButton);
                else
                    onCancelButtonClicked(mCancelButton);
            }
            return true;
        }
        else
            return GameDialog::keyPress(code, repeat);
        MWBase::Environment::get().getWindowManager()->setKeyFocusWidget(getDefaultKeyFocus());
        return true;
    }

    bool ConfirmationDialog::onControllerButtonEvent(const SDL_ControllerButtonEvent& arg)
    {
        if (pauseOnStart(arg))
            return true;
        if (arg.button == SDL_CONTROLLER_BUTTON_A)
        {
            if (mOkButtonFocus)
                onOkButtonClicked(mOkButton);
            else
                onCancelButtonClicked(mCancelButton);
        }
        else if (arg.button == SDL_CONTROLLER_BUTTON_B)
        {
            onCancelButtonClicked(mCancelButton);
        }
        else if (((arg.button == SDL_CONTROLLER_BUTTON_DPAD_LEFT
                       || (mView && arg.button == SDL_CONTROLLER_BUTTON_DPAD_UP)) && !mOkButtonFocus)
            || ((arg.button == SDL_CONTROLLER_BUTTON_DPAD_RIGHT
                    || (mView && arg.button == SDL_CONTROLLER_BUTTON_DPAD_DOWN)) && mOkButtonFocus))
        {
            mOkButtonFocus = !mOkButtonFocus;
            if (mView)
                MWBase::Environment::get().getWindowManager()->setKeyFocusWidget(
                    mOkButtonFocus ? mOkButton : mCancelButton);
            mOkButton->setStateSelected(mOkButtonFocus);
            mCancelButton->setStateSelected(!mOkButtonFocus);
        }

        return true;
    }
}
