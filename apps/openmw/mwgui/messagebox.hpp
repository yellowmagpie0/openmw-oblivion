#ifndef MWGUI_MESSAGE_BOX_H
#define MWGUI_MESSAGE_BOX_H

#include <deque>
#include <functional>
#include <memory>
#include <string>

#include <MyGUI_KeyCode.h>

#include "menuview.hpp"

#include "windowbase.hpp"

namespace MyGUI
{
    class Widget;
    class Button;
    class EditBox;
}

namespace MWGui
{
    struct GameNotification
    {
        enum class Kind { Quest, SkillPerk, Message };

        std::string mTitle;
        std::string mText;
        std::string mIcon;
        std::string mDate;
        bool mFirst = false;
        bool mFinished = false;
        Kind mKind = Kind::Quest;
        // An earlier notification may have changed the current selection.
        std::function<bool()> mCanTrackQuest;
        std::function<void()> mTrackQuest;
    };

    class InteractiveMessageBox;
    class MessageBoxManager;
    class MessageBox;
    class MessageBoxManager
    {
    public:
        MessageBoxManager(float timePerChar, MenuFactory menus = {});
        void queueNotification(GameNotification notice);
        bool showNextNotification();
        void suspendPrompt();
        bool resumePrompt();
        bool promptPaused() const { return mPausedPrompt != nullptr; }
        bool hasPausablePrompt() const;
        MenuFactory menus() const { return mMenus; }
        ~MessageBoxManager();
        void onFrame(float frameDuration);
        void showSubtitle(std::string_view text, float duration, bool fromMenu);
        void queueHudNotice(std::string message, std::string icon, float duration = 0);
        void createMessageBox(std::string_view message, bool stat = false);
        void removeStaticMessageBox();
        bool createInteractiveMessageBox(std::string_view message, const std::vector<std::string>& buttons,
            bool immediate = false, int defaultFocus = -1, bool choice = false);
        bool isInteractiveMessageBox();

        std::size_t getMessagesCount();

        const InteractiveMessageBox* getInteractiveMessageBox() const { return mInterMessageBoxe.get(); }

        /// Remove all message boxes
        void clear();

        bool removeMessageBox(MessageBox* msgbox);

        /// @param reset Reset the pressed button to -1 after reading it.
        int readPressedButton(bool reset = true);

        void resetInteractiveMessageBox();

        void setLastButtonPressed(int index);

        typedef MyGUI::delegates::MultiDelegate<int> EventHandle_Int;

        // Note: this delegate unassigns itself after it was fired, i.e. works once.
        EventHandle_Int eventButtonPressed;

        void onButtonPressed(int button)
        {
            eventButtonPressed(button);
            eventButtonPressed.clear();
        }

        void setVisible(bool value);

        const std::vector<std::unique_ptr<MessageBox>>& getActiveMessageBoxes() const;

    private:
        void displayMessageBox(std::string_view message, bool stat, std::string_view icon, float duration = 0);
        MenuFactory mMenus;
        struct HudNotice
        {
            std::string mMessage;
            std::string mIcon;
            float mDuration;
        };
        std::deque<HudNotice> mHudNotices;
        std::deque<GameNotification> mNotifications;
        std::unique_ptr<MessageBox> mSubtitle;
        bool mSubtitleFromMenu = false;
        std::vector<std::unique_ptr<MessageBox>> mMessageBoxes;
        std::unique_ptr<InteractiveMessageBox> mInterMessageBoxe;
        std::unique_ptr<InteractiveMessageBox> mPausedPrompt;
        MessageBox* mStaticMessageBox;
        float mMessageBoxSpeed;
        int mLastButtonPressed;
        bool mVisible = true;
    };

    class MessageBox : public Layout
    {
    public:
        MessageBox(MessageBoxManager& parMessageBoxManager, std::string_view message, bool subtitle = false,
            std::string_view icon = {});
        const std::string& getMessage() { return mMessage; }
        int getHeight();
        void update(int height, bool serviceReply = false);
        void setVisible(bool value);

        float mCurrentTime;
        float mMaxTime;

    protected:
        MessageBoxManager& mMessageBoxManager;
        std::string mMessage;
        MyGUI::EditBox* mMessageWidget = nullptr;
        std::unique_ptr<MenuView> mView;
        int mBottomPadding;
        int mNextBoxPadding;
    };

    class InteractiveMessageBox : public WindowModal
    {
    public:
        InteractiveMessageBox(MessageBoxManager& parMessageBoxManager, const std::string& message,
            const std::vector<std::string>& buttons, bool immediate, size_t defaultFocus,
            const GameNotification* notice = nullptr);
        bool isNotification() const { return mNotification; }
        bool canPause() const { return mNotification || mAllowPause; }
        bool keyPress(MyGUI::KeyCode key, bool repeat);
        void suspend();
        void resume();
        void onResChange(int width, int height) override;
        void mousePressed(MyGUI::Widget* widget);
        int readPressedButton();

        MyGUI::Widget* getDefaultKeyFocus() override;

        bool exit() override;

        bool mMarkedToDelete;
        bool mAllowPause = false;

        bool onControllerButtonEvent(const SDL_ControllerButtonEvent& arg) override;

    private:
        void buttonActivated(MyGUI::Widget* widget);
        void syncFocus();
        MyGUI::Button* mCancel = nullptr;
        std::unique_ptr<MenuView> mView;
        bool mNotification = false;

        MessageBoxManager& mMessageBoxManager;
        MyGUI::EditBox* mMessageWidget = nullptr;
        MyGUI::Widget* mButtonsWidget = nullptr;
        std::vector<MyGUI::Button*> mButtons;

        int mButtonPressed;
        size_t mDefaultFocus;
        bool mImmediate;
        size_t mControllerFocus = 0;
    };

}

#endif
