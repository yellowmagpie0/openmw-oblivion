#include "messagebox.hpp"
#include "gamewindow.hpp"
#include "hud.hpp"

#include <MyGUI_Button.h>
#include <MyGUI_EditBox.h>
#include <MyGUI_InputManager.h>
#include <MyGUI_LanguageManager.h>
#include <MyGUI_LayerManager.h>
#include <MyGUI_RenderManager.h>
#include <MyGUI_TextIterator.h>
#include <MyGUI_UString.h>

#include <algorithm>

#include <components/debug/debuglog.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <components/settings/values.hpp>

#include "../mwbase/environment.hpp"
#include "../mwbase/inputmanager.hpp"
#include "../mwbase/windowmanager.hpp"

namespace MWGui
{
    namespace
    {
        bool reading()
        {
            const auto* windows = MWBase::Environment::get().getWindowManagerOrNull();
            return windows && (windows->containsMode(GM_Book) || windows->containsMode(GM_Scroll));
        }
    }

    MessageBoxManager::MessageBoxManager(float timePerChar, MenuFactory menus)
        : mMenus(menus)
    {
        mStaticMessageBox = nullptr;
        mLastButtonPressed = -1;
        mMessageBoxSpeed = timePerChar;
    }

    MessageBoxManager::~MessageBoxManager()
    {
        MessageBoxManager::clear();
    }

    std::size_t MessageBoxManager::getMessagesCount()
    {
        return mMessageBoxes.size();
    }

    void MessageBoxManager::clear()
    {
        mPausedPrompt.reset();
        if (mInterMessageBoxe)
        {
            mInterMessageBoxe->setVisible(false);
            mInterMessageBoxe.reset();
        }

        mNotifications.clear();
        mHudNotices.clear();
        mSubtitle.reset();
        mMessageBoxes.clear();
        mStaticMessageBox = nullptr;

        mLastButtonPressed = -1;
    }

    void MessageBoxManager::resetInteractiveMessageBox()
    {
        if (mInterMessageBoxe)
        {
            mInterMessageBoxe->setVisible(false);
            mInterMessageBoxe.reset();
        }
    }

    void MessageBoxManager::setLastButtonPressed(int index)
    {
        mLastButtonPressed = index;
    }

    void MessageBoxManager::onFrame(float frameDuration)
    {
        if (mSubtitle)
        {
            const auto windows = MWBase::Environment::get().getWindowManager();
            const bool paused = mSubtitleFromMenu ? windows->containsMode(GM_MainMenu) : windows->isGuiMode();
            if (!paused)
                mSubtitle->mCurrentTime += frameDuration;
            if (mSubtitle->mCurrentTime >= mSubtitle->mMaxTime || (!mSubtitleFromMenu && !Settings::gui().mSubtitles))
                mSubtitle.reset();
            else
            {
                mSubtitle->setVisible(mVisible && !paused && !mInterMessageBoxe);
                mSubtitle->update(0, mSubtitleFromMenu);
            }
        }

        // The top of the open book can reach the native notice tile.
        // Pause both the current notice and its queue while the reader
        // owns the page, including when Pause is open above the book.
        const bool holdNotices = mMenus && (!mMessageBoxes.empty() || !mHudNotices.empty()) && reading();
        for (auto it = mMessageBoxes.begin(); it != mMessageBoxes.end();)
        {
            if (mMenus && it->get() != mStaticMessageBox)
            {
                (*it)->setVisible(mVisible && !holdNotices);
                if (holdNotices)
                {
                    ++it;
                    continue;
                }
            }
            (*it)->mCurrentTime += frameDuration;
            if ((*it)->mCurrentTime >= (*it)->mMaxTime && it->get() != mStaticMessageBox)
            {
                it = mMessageBoxes.erase(it);
            }
            else
                ++it;
        }

        // Take All and scripted rewards can deliver several changes in
        // one frame. Keep the text and icon together until their turn in
        // the notice tile. The original instance may already be gone.
        if (mVisible && !holdNotices && mMessageBoxes.empty() && !mHudNotices.empty())
        {
            const auto& notice = mHudNotices.front();
            displayMessageBox(notice.mMessage, false, notice.mIcon);
            mHudNotices.pop_front();
        }

        float height = 0;
        auto it = mMessageBoxes.begin();
        while (it != mMessageBoxes.end())
        {
            (*it)->update(static_cast<int>(height));
            height += (*it)->getHeight();
            ++it;
        }

        if (mInterMessageBoxe != nullptr && mInterMessageBoxe->mMarkedToDelete)
        {
            if (!mInterMessageBoxe->isNotification())
                mLastButtonPressed = mInterMessageBoxe->readPressedButton();
            else if (!mNotifications.empty())
            {
                if (mInterMessageBoxe->readPressedButton() == 1 && mNotifications.front().mTrackQuest)
                    mNotifications.front().mTrackQuest();
                mNotifications.pop_front();
            }
            mInterMessageBoxe->setVisible(false);
            mInterMessageBoxe.reset();
            MWBase::Environment::get().getInputManager()->changeInputMode(
                MWBase::Environment::get().getWindowManager()->isGuiMode());
        }
    }

    void MessageBoxManager::showSubtitle(std::string_view text, float duration, bool fromMenu)
    {
        mSubtitle.reset();
        if (!mMenus || text.empty())
            return;
        mSubtitleFromMenu = fromMenu;
        mSubtitle = std::make_unique<MessageBox>(*this, text, true);
        mSubtitle->mMaxTime = duration > 0 ? duration : std::max(2.5f, text.size() * mMessageBoxSpeed);
        mSubtitle->setVisible(mVisible);
        mSubtitle->update(0, fromMenu);
    }

    void MessageBoxManager::queueHudNotice(std::string message, std::string icon)
    {
        mHudNotices.push_back({ std::move(message), std::move(icon) });
    }

    void MessageBoxManager::createMessageBox(std::string_view message, bool stat)
    {
        // Menu profiles share one HUD slot between item icons and text.
        // Holding a movement key while encumbered can request the same
        // feedback every frame.
        if (mMenus && !stat && (!mMessageBoxes.empty() || !mHudNotices.empty()))
        {
            if (mHudNotices.empty() ? mMessageBoxes.back()->getMessage() != message
                                    : mHudNotices.back().mMessage != message)
                queueHudNotice(std::string(message), {});
            return;
        }
        displayMessageBox(message, stat, {});
    }

    void MessageBoxManager::displayMessageBox(std::string_view message, bool stat, std::string_view icon)
    {
        auto box = std::make_unique<MessageBox>(*this, message, false, icon);
        box->mCurrentTime = 0;
        auto realMessage = MyGUI::LanguageManager::getInstance().replaceTags({ message.data(), message.size() });
        box->mMaxTime = realMessage.length() * mMessageBoxSpeed;
        if (mMenus)
            box->mMaxTime = std::max(2.5f, box->mMaxTime);

        if (stat)
            mStaticMessageBox = box.get();

        box->setVisible(mVisible && (stat || !mMenus || !reading()));

        mMessageBoxes.push_back(std::move(box));

        if (mMessageBoxes.size() > 3)
        {
            mMessageBoxes.erase(mMessageBoxes.begin());
        }

        int height = 0;
        for (const auto& messageBox : mMessageBoxes)
        {
            messageBox->update(height);
            height += messageBox->getHeight();
        }
    }

    void MessageBoxManager::removeStaticMessageBox()
    {
        removeMessageBox(mStaticMessageBox);
        mStaticMessageBox = nullptr;
    }

    void MessageBoxManager::queueNotification(GameNotification notice)
    {
        if (mMenus)
            mNotifications.push_back(std::move(notice));
    }

    bool MessageBoxManager::showNextNotification()
    {
        if (mInterMessageBoxe || mPausedPrompt || mNotifications.empty())
            return false;
        const auto& notice = mNotifications.front();
        mInterMessageBoxe = std::make_unique<InteractiveMessageBox>(
            *this, notice.mText, std::vector<std::string>{}, false, 0, &notice);
        return true;
    }

    bool MessageBoxManager::hasPausablePrompt() const
    {
        return (mPausedPrompt && mPausedPrompt->mAllowPause)
            || (mInterMessageBoxe && mInterMessageBoxe->mAllowPause);
    }

    void MessageBoxManager::suspendPrompt()
    {
        if (!mInterMessageBoxe || !mInterMessageBoxe->canPause() || mInterMessageBoxe->mMarkedToDelete)
            return;
        // Leave a separate slot for a confirmation opened from Pause.
        mPausedPrompt = std::move(mInterMessageBoxe);
        mPausedPrompt->suspend();
    }

    bool MessageBoxManager::resumePrompt()
    {
        if (!mPausedPrompt || mInterMessageBoxe)
            return false;
        mInterMessageBoxe = std::move(mPausedPrompt);
        mInterMessageBoxe->resume();
        return true;
    }

    bool MessageBoxManager::createInteractiveMessageBox(
        std::string_view message, const std::vector<std::string>& buttons, bool immediate, int defaultFocus, bool choice)
    {
        if (mInterMessageBoxe != nullptr)
        {
            // Script prompts take priority. The interrupted notification stays
            // at the front of the queue until the player acknowledges it.
            if (!mInterMessageBoxe->isNotification())
                Log(Debug::Warning) << "Warning: replacing an interactive message box that was not answered yet";
            mInterMessageBoxe->setVisible(false);
        }

        mInterMessageBoxe
            = std::make_unique<InteractiveMessageBox>(*this, std::string{ message }, buttons, immediate, defaultFocus);
        mInterMessageBoxe->mAllowPause = choice;
        mLastButtonPressed = -1;

        return true;
    }

    bool MessageBoxManager::isInteractiveMessageBox()
    {
        return mInterMessageBoxe != nullptr;
    }

    bool MessageBoxManager::removeMessageBox(MessageBox* msgbox)
    {
        for (auto it = mMessageBoxes.begin(); it != mMessageBoxes.end(); ++it)
        {
            if (it->get() == msgbox)
            {
                mMessageBoxes.erase(it);
                return true;
            }
        }
        return false;
    }

    const std::vector<std::unique_ptr<MessageBox>>& MessageBoxManager::getActiveMessageBoxes() const
    {
        return mMessageBoxes;
    }

    int MessageBoxManager::readPressedButton(bool reset)
    {
        int pressed = mLastButtonPressed;
        if (reset)
            mLastButtonPressed = -1;
        return pressed;
    }

    void MessageBoxManager::setVisible(bool value)
    {
        mVisible = value;
        if (!value && mSubtitle)
            mSubtitle->setVisible(false);
        const bool holdNotices = value && mMenus && !mMessageBoxes.empty() && reading();
        for (const auto& messageBox : mMessageBoxes)
            messageBox->setVisible(value && (!holdNotices || messageBox.get() == mStaticMessageBox));
    }

    MessageBox::MessageBox(MessageBoxManager& parMessageBoxManager, std::string_view message, bool subtitle,
        std::string_view icon)
        : Layout(parMessageBoxManager.menus() ? "" : "openmw_messagebox.layout")
        , mCurrentTime(0)
        , mMaxTime(0)
        , mMessageBoxManager(parMessageBoxManager)
        , mMessage(message)
    {
        // defines
        mBottomPadding = 48;
        mNextBoxPadding = 4;

        if (const auto menus = parMessageBoxManager.menus())
        {
            MyGUI::LayerManager::getInstance().attachToLayerNode("Notification", mMainWidget);
            mMainWidget->setInheritsPick(true);
            mView = menus(*mMainWidget, "menus/main/hud_subtitle_menu.xml");
            if (!mView)
                throw std::runtime_error("Missing notification menu");
            mView->set("hudsubtitlemenu", "visible", 2);
            const auto* label = subtitle ? "hudsubtitle_text" : "hudsubtitle_notice";
            mView->set(label, "visible", 2);
            if (subtitle)
                mView->set(label, "user1", 100000); // Use the XML's bottom margin.
            else if (!icon.empty())
            {
                mView->set(label, "user1", std::string(icon));
                mView->set(label, "user2", 2);
            }
            mView->set(label, "string", MyGUI::TextIterator::getOnlyText(
                MyGUI::LanguageManager::getInstance().replaceTags(mMessage)).asUTF8());
            return;
        }

        getWidget(mMessageWidget, "message");

        mMessageWidget->setCaptionWithReplacing(mMessage);
    }

    void MessageBox::update(int height, bool serviceReply)
    {
        MyGUI::IntSize gameWindowSize = MyGUI::RenderManager::getInstance().getViewSize();
        if (mView)
        {
            mMainWidget->setCoord(0, height, gameWindowSize.width, gameWindowSize.height);
            if (!serviceReply && mView->number("hudsubtitle_text", "visible") == 2)
            {
                const auto* hud = MWBase::Environment::get().getWindowManager()->getHud();
                if (hud)
                    mView->set("hudsubtitle_text", "user1", hud->getSubtitleBottom() - 12);
            }
            mView->render(gameWindowSize.width, gameWindowSize.height);
            if (serviceReply)
            {
                // A merchant can still be speaking after a service returns
                // to dialogue or the player leaves. Use the space below the
                // paper only while that area is free of topics and HUD text.
                const auto windows = MWBase::Environment::get().getWindowManager();
                float bottom = gameWindowSize.height / mView->scale() - 20;
                if (windows->isGuiMode())
                {
                    if (const auto* page = dynamic_cast<GameWindow*>(windows->getActiveControllerWindow()))
                        if (const auto limit = page->getSubtitleBottom())
                            bottom = std::min(bottom, *limit - 12);
                }
                else if (const auto* hud = windows->getHud())
                    bottom = std::min(bottom, hud->getSubtitleBottom() - 12);
                mView->set("hudsubtitle_text", "y", bottom - mView->number("hudsubtitle_text", "height"));
                mView->render(gameWindowSize.width, gameWindowSize.height);
            }
            return;
        }
        MyGUI::IntPoint pos;
        pos.left = (gameWindowSize.width - mMainWidget->getWidth()) / 2;
        pos.top = (gameWindowSize.height - mMainWidget->getHeight() - height - mBottomPadding);

        mMainWidget->setPosition(pos);
    }

    int MessageBox::getHeight()
    {
        if (mView)
        {
            const int iconHeight = mView->number("hudsubtitle_notice", "user2") == 2
                ? mView->bounds("hudsubtitle_icon").height : 0;
            return std::max(mView->bounds("hudsubtitle_notice").height, iconHeight) + mNextBoxPadding;
        }
        return mMainWidget->getHeight() + mNextBoxPadding;
    }

    void MessageBox::setVisible(bool value)
    {
        mMainWidget->setVisible(value);
    }

    InteractiveMessageBox::InteractiveMessageBox(MessageBoxManager& parMessageBoxManager, const std::string& message,
        const std::vector<std::string>& buttons, bool immediate, size_t defaultFocus, const GameNotification* notice)
        : WindowModal(parMessageBoxManager.menus() && buttons.size() <= 10
                ? ""
                : MWBase::Environment::get().getWindowManager()->isGuiMode()
                ? "openmw_interactive_messagebox_notransp.layout"
                : "openmw_interactive_messagebox.layout")
        , mMessageBoxManager(parMessageBoxManager)
        , mButtonPressed(-1)
        , mDefaultFocus(defaultFocus)
        , mImmediate(immediate)
        , mControllerFocus(0)
    {
        mMarkedToDelete = false;
        if (parMessageBoxManager.menus() && buttons.size() <= 10)
        {
            mNotification = notice != nullptr;
            const bool quest = notice && notice->mKind == GameNotification::Kind::Quest;
            // The PC mastery notice uses the plain one-button message layout.
            // Both presentations stay in the notification queue, separate
            // from scripts waiting for an interactive message box result.
            const bool perk = notice && notice->mKind == GameNotification::Kind::SkillPerk
                && MWBase::Environment::get().getInputManager()->joystickLastUsed();
            mMessageLayout = !quest && !perk;
            mView = parMessageBoxManager.menus()(*mMainWidget,
                perk ? "menus/generic/skill_perk.xml" : quest ? "menus/generic/quest_added.xml" : "menus/message_menu.xml");
            if (!mView)
                throw std::runtime_error("Missing game message menu");
            const auto bind = [&](const std::string& name) {
                auto* button = mView->button(name);
                if (!button)
                    throw std::runtime_error("Missing message menu button " + name);
                button->eventMouseButtonClick += MyGUI::newDelegate(this, &InteractiveMessageBox::mousePressed);
                mButtons.push_back(button);
            };
            if (perk)
            {
                mView->set("skillperkmenu", "user0", notice->mIcon);
                mView->set("skillperkmenu", "user1", notice->mText);
                mView->set("skillperkmenu", "user2", mView->string("_ok"));
                bind("skillperk_ok_button");
            }
            else if (quest)
            {
                const auto windows = MWBase::Environment::get().getWindowManager();
                std::string heading;
                if (notice->mFirst && !notice->mFinished)
                    heading = windows->getGameSettingString("Interface:QuestAdded", mView->string("_questadded"));
                if (heading.empty())
                    heading = windows->getGameSettingString(
                        notice->mFinished ? "Interface:QuestCompleted" : "Interface:QuestUpdate", notice->mTitle);
                if (heading.size() >= 2 && heading.front() == '"' && heading.back() == '"')
                    heading = heading.substr(1, heading.size() - 2);
                mView->set("questaddedmenu", "user0", heading);
                mView->set("questaddedmenu", "user1", heading == notice->mTitle ? std::string{} : notice->mTitle);
                mView->set("questaddedmenu", "user2", notice->mDate);
                mView->set("questaddedmenu", "user3", notice->mText);
                mView->set("questaddedmenu", "user4", notice->mIcon);
                mView->set("questaddedmenu", "user5", mView->string("_continue"));
                const bool canTrack = notice->mTrackQuest && (!notice->mCanTrackQuest || notice->mCanTrackQuest());
                mView->set("questaddedmenu", "user6", canTrack ? 2 : 1);
                bind("qadd_button");
                if (canTrack)
                {
                    const auto fallback = mView->string("_setmarker");
                    const auto label = windows->getGameSettingString("Interface:TrackQuest", fallback);
                    mView->set("questaddedmenu", "user7", std::string(label));
                    bind("qadd_button_2");
                }
                mCancel = mButtons.front();
            }
            else
            {
                const auto expand = [](const std::string& value) {
                    std::string text = MyGUI::TextIterator::getOnlyText(
                        MyGUI::LanguageManager::getInstance().replaceTags(value)).asUTF8();
                    Misc::StringUtils::replaceAll(text, "\\n", "\n");
                    return text;
                };
                mView->set("message_text", "string", expand(message));
                for (std::size_t i = 0; i < std::max<std::size_t>(1, buttons.size()); ++i)
                {
                    const auto name = "button_" + std::to_string(i + 1);
                    mView->set(name, "visible", 2);
                    const auto label = buttons.empty() || buttons[i] == "#{sOK}" ? mView->string("_ok")
                        : buttons[i] == "#{sCancel}" ? mView->string("_cancel") : expand(buttons[i]);
                    mView->set(name, "string", label);
                    bind(name);
                    if (i < buttons.size() && (buttons[i] == "#{sCancel}" || buttons[i] == "#{sNo}"
                            || buttons[i] == "#{Interface:LeaveMarker}"))
                        mCancel = mButtons.back();
                }
            }
            mDefaultFocus = defaultFocus < mButtons.size() ? defaultFocus : 0;
            mControllerFocus = mDefaultFocus;
            mDisableGamepadCursor = true;
            const auto size = MyGUI::RenderManager::getInstance().getViewSize();
            onResChange(size.width, size.height);
            setVisible(true);
            return;
        }

        int textPadding = 10; // padding between text-widget and main-widget
        int textButtonPadding = 10; // padding between the text-widget und the button-widget
        int buttonLeftPadding = 10; // padding between the buttons if horizontal
        int buttonTopPadding = 10; // ^-- if vertical
        int buttonLabelLeftPadding = 12; // padding between button label and button itself, from left
        int buttonLabelTopPadding = 4; // padding between button label and button itself, from top
        int buttonMainPadding = 10; // padding between buttons and bottom of the main widget

        getWidget(mMessageWidget, "message");
        getWidget(mButtonsWidget, "buttons");

        mMessageWidget->setSize(400, mMessageWidget->getHeight());
        mMessageWidget->setCaptionWithReplacing(message);

        MyGUI::IntSize textSize = mMessageWidget->getTextSize();

        MyGUI::IntSize gameWindowSize = MyGUI::RenderManager::getInstance().getViewSize();

        int biggestButtonWidth = 0;
        int buttonsWidth = 0;
        int buttonsHeight = 0;
        int buttonHeight = 0;
        MyGUI::IntCoord dummyCoord(0, 0, 0, 0);

        for (const std::string& buttonId : buttons)
        {
            MyGUI::Button* button = mButtonsWidget->createWidget<MyGUI::Button>(
                MyGUI::WidgetStyle::Child, std::string("MW_Button"), dummyCoord, MyGUI::Align::Default);
            button->setCaptionWithReplacing(buttonId);

            button->eventMouseButtonClick += MyGUI::newDelegate(this, &InteractiveMessageBox::mousePressed);

            mButtons.push_back(button);

            if (buttonsWidth != 0)
                buttonsWidth += buttonLeftPadding;

            int buttonWidth = button->getTextSize().width + 2 * buttonLabelLeftPadding;
            buttonsWidth += buttonWidth;

            buttonHeight = button->getTextSize().height + 2 * buttonLabelTopPadding;

            if (buttonsHeight != 0)
                buttonsHeight += buttonTopPadding;
            buttonsHeight += buttonHeight;

            if (buttonWidth > biggestButtonWidth)
            {
                biggestButtonWidth = buttonWidth;
            }
        }

        if (Settings::gui().mControllerMenus)
        {
            mDisableGamepadCursor = true;
            mControllerButtons.mA = "#{Interface:OK}";

            // If we have more than one button, we need to set the focus to the first one.
            if (mButtons.size() > 1)
            {
                mControllerFocus = 0;
                if (mDefaultFocus < mButtons.size())
                    mControllerFocus = mDefaultFocus;
                for (size_t i = 0; i < mButtons.size(); ++i)
                    mButtons[i]->setStateSelected(i == mControllerFocus);
            }
        }

        MyGUI::IntSize mainWidgetSize;
        if (buttonsWidth < textSize.width)
        {
            // on one line
            mainWidgetSize.width = textSize.width + 3 * textPadding;
            mainWidgetSize.height
                = textPadding + textSize.height + textButtonPadding + buttonHeight + buttonMainPadding;

            MyGUI::IntSize realSize = mainWidgetSize +
                // To account for borders
                (mMainWidget->getSize() - mMainWidget->getClientWidget()->getSize());

            MyGUI::IntPoint absPos;
            absPos.left = (gameWindowSize.width - realSize.width) / 2;
            absPos.top = (gameWindowSize.height - realSize.height) / 2;

            mMainWidget->setPosition(absPos);
            mMainWidget->setSize(realSize);

            MyGUI::IntCoord messageWidgetCoord;
            messageWidgetCoord.left = (mainWidgetSize.width - textSize.width) / 2;
            messageWidgetCoord.top = textPadding;
            mMessageWidget->setCoord(messageWidgetCoord);

            mMessageWidget->setSize(textSize);

            MyGUI::IntCoord buttonCord;
            MyGUI::IntSize buttonSize(0, buttonHeight);
            int left = (mainWidgetSize.width - buttonsWidth) / 2;

            for (MyGUI::Button* button : mButtons)
            {
                buttonCord.left = left;
                buttonCord.top = messageWidgetCoord.top + textSize.height + textButtonPadding;

                buttonSize.width = button->getTextSize().width + 2 * buttonLabelLeftPadding;
                buttonSize.height = button->getTextSize().height + 2 * buttonLabelTopPadding;

                button->setCoord(buttonCord);
                button->setSize(buttonSize);

                left += buttonSize.width + buttonLeftPadding;
            }
        }
        else
        {
            // among each other
            if (biggestButtonWidth > textSize.width)
            {
                mainWidgetSize.width = biggestButtonWidth + buttonTopPadding * 2;
            }
            else
            {
                mainWidgetSize.width = textSize.width + 3 * textPadding;
            }

            MyGUI::IntCoord buttonCord;
            MyGUI::IntSize buttonSize(0, buttonHeight);

            int top = textPadding + textSize.height + textButtonPadding;

            for (MyGUI::Button* button : mButtons)
            {
                buttonSize.width = button->getTextSize().width + buttonLabelLeftPadding * 2;
                buttonSize.height = button->getTextSize().height + buttonLabelTopPadding * 2;

                buttonCord.top = top;
                buttonCord.left = (mainWidgetSize.width - buttonSize.width) / 2;

                button->setCoord(buttonCord);
                button->setSize(buttonSize);

                top += buttonSize.height + buttonTopPadding;
            }

            mainWidgetSize.height
                = textPadding + textSize.height + textButtonPadding + buttonsHeight + buttonMainPadding;
            mMainWidget->setSize(mainWidgetSize +
                // To account for borders
                (mMainWidget->getSize() - mMainWidget->getClientWidget()->getSize()));

            MyGUI::IntPoint absPos;
            absPos.left = (gameWindowSize.width - mainWidgetSize.width) / 2;
            absPos.top = (gameWindowSize.height - mainWidgetSize.height) / 2;

            mMainWidget->setPosition(absPos);

            MyGUI::IntCoord messageWidgetCoord;
            messageWidgetCoord.left = (mainWidgetSize.width - textSize.width) / 2;
            messageWidgetCoord.top = textPadding;
            messageWidgetCoord.width = textSize.width;
            messageWidgetCoord.height = textSize.height;
            mMessageWidget->setCoord(messageWidgetCoord);
        }

        setVisible(true);
    }

    void InteractiveMessageBox::onResChange(int width, int height)
    {
        if (mView)
        {
            setCoord(0, 0, width, height);
            if (!mMessageLayout)
                return mView->render(width, height);

            // The message menu reserves one extra button gap per text
            // block. Wrapped paragraphs still use the regular font pitch.
            // Measure the XML gap afresh so resizing cannot accumulate it.
            mView->reset("message_text", "height");
            for (std::size_t i = 0; i < mButtons.size(); ++i)
                mView->reset("button_" + std::to_string(i + 1), "height");
            mView->render(width, height);
            const float gap = mView->number("button_2", "y") - mView->number("button_1", "y")
                - mView->number("button_1", "height");
            if (gap > 0)
            {
                mView->set("message_text", "height", mView->number("message_text", "height") + gap);
                for (std::size_t i = 0; i < mButtons.size(); ++i)
                {
                    const auto name = "button_" + std::to_string(i + 1);
                    mView->set(name, "height", mView->number(name, "height") + gap);
                }
                mView->render(width, height);
            }
        }
    }

    MyGUI::Widget* InteractiveMessageBox::getDefaultKeyFocus()
    {
        if (mDefaultFocus < mButtons.size())
            return mButtons[mDefaultFocus];
        auto& languageManager = MyGUI::LanguageManager::getInstance();
        std::vector<MyGUI::UString> keywords{ languageManager.replaceTags("#{sOk}"),
            languageManager.replaceTags("#{sYes}") };

        for (MyGUI::Button* button : mButtons)
        {
            for (const MyGUI::UString& keyword : keywords)
            {
                if (Misc::StringUtils::ciEqual(keyword, button->getCaption()))
                {
                    return button;
                }
            }
        }
        return nullptr;
    }

    void InteractiveMessageBox::mousePressed(MyGUI::Widget* widget)
    {
        buttonActivated(widget);
    }

    void InteractiveMessageBox::buttonActivated(MyGUI::Widget* widget)
    {
        mMarkedToDelete = true;
        int index = 0;
        for (const MyGUI::Button* button : mButtons)
        {
            if (button == widget)
            {
                mButtonPressed = index;
                if (mNotification)
                    return;
                mMessageBoxManager.onButtonPressed(mButtonPressed);
                if (!mImmediate)
                    return;

                mMessageBoxManager.setLastButtonPressed(mButtonPressed);
                MWBase::Environment::get().getInputManager()->changeInputMode(
                    MWBase::Environment::get().getWindowManager()->isGuiMode());
                return;
            }
            index++;
        }
    }

    int InteractiveMessageBox::readPressedButton()
    {
        return mButtonPressed;
    }

    bool InteractiveMessageBox::exit()
    {
        if (mCancel && !mMarkedToDelete)
            buttonActivated(mCancel);
        // The message manager owns closing the modal and publishing its result.
        return false;
    }

    void InteractiveMessageBox::syncFocus()
    {
        if (!mView)
            return;
        const auto* focus = MyGUI::InputManager::getInstance().getKeyFocusWidget();
        const auto it = std::find(mButtons.begin(), mButtons.end(), focus);
        if (it != mButtons.end())
            mControllerFocus = it - mButtons.begin();
    }

    void InteractiveMessageBox::suspend()
    {
        syncFocus();
        mDefaultFocus = mControllerFocus;
        WindowModal::onClose();
        mMainWidget->setEnabledSilent(false);
        MyGUI::LayerManager::getInstance().attachToLayerNode("Windows", mMainWidget);
    }

    void InteractiveMessageBox::resume()
    {
        MyGUI::LayerManager::getInstance().attachToLayerNode("Modal", mMainWidget);
        mMainWidget->setEnabledSilent(true);
        WindowModal::onOpen();
    }

    bool InteractiveMessageBox::keyPress(MyGUI::KeyCode key, bool repeat)
    {
        if (!mView || mButtons.empty() || mMarkedToDelete)
            return false;

        // The installed menu centers each button independently. A long
        // caption can put the next row's left edge farther away horizontally
        // than vertically, so navigate by the script's button order.
        syncFocus();
        auto next = mControllerFocus;
        switch (key.getValue())
        {
            case MyGUI::KeyCode::Return:
            case MyGUI::KeyCode::NumpadEnter:
            case MyGUI::KeyCode::Space:
                if (!canPause())
                    return false;
                // On return from Pause the menu can still be restoring its
                // keyboard focus. The notice already owns a valid selection.
                if (!repeat && mControllerFocus < mButtons.size())
                    buttonActivated(mButtons[mControllerFocus]);
                return true;
            case MyGUI::KeyCode::Escape:
                if (canPause())
                {
                    if (!repeat)
                        MWBase::Environment::get().getWindowManager()->pushGuiMode(GM_MainMenu);
                    return true;
                }
                // Blocking prompts suspend gameplay bindings. Deliver Escape
                // through the same cancel choice as the controller's B button.
                if (mButtons.size() == 1)
                    buttonActivated(mButtons.front());
                else
                    exit();
                return true;
            case MyGUI::KeyCode::Backspace:
                if (!mAllowPause)
                    return false;
                if (!repeat && mButtons.size() == 1)
                    buttonActivated(mButtons.front());
                else if (!repeat)
                    exit();
                return true;
            case MyGUI::KeyCode::Home: next = 0; break;
            case MyGUI::KeyCode::End: next = mButtons.size() - 1; break;
            case MyGUI::KeyCode::ArrowUp:
            case MyGUI::KeyCode::ArrowLeft:
                if (next > 0)
                    --next;
                break;
            case MyGUI::KeyCode::ArrowDown:
            case MyGUI::KeyCode::ArrowRight:
                if (next + 1 < mButtons.size())
                    ++next;
                break;
            default: return false;
        }
        setControllerFocus(mButtons, mControllerFocus, false);
        mControllerFocus = next;
        MWBase::Environment::get().getWindowManager()->setKeyFocusWidget(mButtons[next]);
        return true;
    }

    bool InteractiveMessageBox::onControllerButtonEvent(const SDL_ControllerButtonEvent& arg)
    {
        syncFocus();
        if (arg.button == SDL_CONTROLLER_BUTTON_START && canPause() && !mMarkedToDelete)
            MWBase::Environment::get().getWindowManager()->pushGuiMode(GM_MainMenu);
        else if (arg.button == SDL_CONTROLLER_BUTTON_X && mNotification && mButtons.size() == 2)
            buttonActivated(mButtons[1]);
        else if (arg.button == SDL_CONTROLLER_BUTTON_A)
        {
            if (!mButtons.empty())
            {
                if (mControllerFocus >= mButtons.size())
                    mControllerFocus = mButtons.size() - 1;
                buttonActivated(mButtons[mControllerFocus]);
            }
        }
        else if (arg.button == SDL_CONTROLLER_BUTTON_B)
        {
            if (mButtons.size() == 1)
                buttonActivated(mButtons[0]);
            else
                exit();
        }
        else if (arg.button == SDL_CONTROLLER_BUTTON_DPAD_UP || arg.button == SDL_CONTROLLER_BUTTON_DPAD_LEFT)
        {
            if (mButtons.size() <= 1)
                return true;
            if (mButtons.size() == 2 && mControllerFocus == 0)
                return true;

            setControllerFocus(mButtons, mControllerFocus, false);
            mControllerFocus = wrap(mControllerFocus, mButtons.size(), -1);
            setControllerFocus(mButtons, mControllerFocus, true);
            if (mView)
                MWBase::Environment::get().getWindowManager()->setKeyFocusWidget(mButtons[mControllerFocus]);
        }
        else if (arg.button == SDL_CONTROLLER_BUTTON_DPAD_DOWN || arg.button == SDL_CONTROLLER_BUTTON_DPAD_RIGHT)
        {
            if (mButtons.size() <= 1)
                return true;
            if (mButtons.size() == 2 && mControllerFocus == 1)
                return true;

            setControllerFocus(mButtons, mControllerFocus, false);
            mControllerFocus = wrap(mControllerFocus, mButtons.size(), 1);
            setControllerFocus(mButtons, mControllerFocus, true);
            if (mView)
                MWBase::Environment::get().getWindowManager()->setKeyFocusWidget(mButtons[mControllerFocus]);
        }

        return true;
    }
}
