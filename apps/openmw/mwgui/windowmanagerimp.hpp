#ifndef MWGUI_WINDOWMANAGERIMP_H
#define MWGUI_WINDOWMANAGERIMP_H

/**
   This class owns and controls all the MW specific windows in the
   GUI. It can enable/disable Gui mode, and is responsible for sending
   and retrieving information from the Gui.
**/

#include <map>
#include <memory>
#include <span>
#include <vector>

#include <osg/ref_ptr>

#include "../mwbase/windowmanager.hpp"
#include "../mwrender/localmap.hpp"
#include "leveluprules.hpp"
#include "restrules.hpp"

#include <components/misc/guarded.hpp>
#include <components/myguiplatform/myguiplatform.hpp>
#include <components/sdlutil/events.hpp>
#include <components/sdlutil/sdlcursormanager.hpp>
#include <components/sdlutil/sdlvideowrapper.hpp>
#include <components/settings/settings.hpp>
#include <components/toutf8/toutf8.hpp>

#include "charactercreation.hpp"
#include "draganddrop.hpp"
#include "mapwindow.hpp"
#include "quickkeybindings.hpp"
#include "messagebox.hpp"
#include "settings.hpp"
#include "soulgemdialog.hpp"
#include "statswatcher.hpp"
#include "textcolours.hpp"
#include "tooltips.hpp"
#include "windowbase.hpp"

#include <MyGUI_Gui.h>
#include <MyGUI_KeyCode.h>
#include <MyGUI_Types.h>
#include <filesystem>

namespace MyGUI
{
    class Widget;
    class Window;
    class UString;
    class ImageBox;
}

namespace MWWorld
{
    class Cell;
    class ESMStore;
}

namespace Compiler
{
    class Extensions;
}

namespace Translation
{
    class Storage;
}

namespace osg
{
    class Group;
}
namespace osgViewer
{
    class Viewer;
}

namespace Resource
{
    class ResourceSystem;
}

namespace SceneUtil
{
    class WorkQueue;
}

namespace Gui
{
    class FontLoader;
}

namespace MWGui
{
    class HUD;
    class MapWindow;
    class GameJournal;
    class GamePlayerMenu;
    struct ContainerRules;
    struct MenuAssets;
    struct ConsoleRules;
    struct DialogueRules;
    class MainMenu;
    class StatsWindow;
    class InventoryWindow;
    struct JournalWindow;
    class TextInputDialog;
    class InfoBoxDialog;
    class SettingsWindow;
    class AlchemyWindow;
    class QuickKeysMenu;
    class LoadingScreen;
    class LevelupDialog;
    class WaitDialog;
    class SpellCreationDialog;
    class EnchantingDialog;
    class TrainingWindow;
    class SpellIcons;
    class MerchantRepair;
    class Recharge;
    class CompanionWindow;
    class VideoWidget;
    class WindowModal;
    class ScreenFader;
    class DebugWindow;
    class PostProcessorHud;
    class JailScreen;
    class KeyboardNavigation;
    class ItemTransfer;
    class ControllerButtonsOverlay;
    class InventoryTabsOverlay;

    class WindowManager : public MWBase::WindowManager
    {
    public:
        typedef std::pair<std::string, int> Faction;
        typedef std::vector<Faction> FactionList;

        WindowManager(SDL_Window* window, osgViewer::Viewer* viewer, osg::Group* guiRoot,
            Resource::ResourceSystem* resourceSystem, SceneUtil::WorkQueue* workQueue,
            const std::filesystem::path& logpath, bool consoleOnlyScripts, Translation::Storage& translationDataStorage,
            ToUTF8::FromType encoding, bool exportFonts, const std::string& versionDescription,
            Files::ConfigurationManager& cfgMgr, const MenuAssets* assets = nullptr);
        virtual ~WindowManager();

        using MenuLabels = std::map<std::string, std::string, std::less<>>;
        struct GameWindows
        {
            const ConsoleRules* mConsole = nullptr;
            const DialogueRules* mDialogue = nullptr;
            const ContainerRules* mContainers = nullptr;
            QuickKeyBindings mQuickKeys;
            LevelupRules mLevelup;
            RestRules mRest;
            bool mIndependentCharacterDialogs = false;
            StatsWatcher::Breath mBreath;
            bool mScriptedMenuUnlock = true;
            bool mRestRequiresChargen = true;
            std::string_view mEncumbranceMessage = "#{sNotifyMessage59}";
            std::span<const std::string_view> mInterfaceLabels;
            MenuLabels (*mLoadMenuLabels)(const MWWorld::ESMStore&) = nullptr;
            const std::string& (*mSpellName)(const MWWorld::ESMStore&, const ESM::RefId&) = nullptr;
            bool (*mHasSpell)(const MWWorld::ESMStore&, const ESM::RefId&) = nullptr;
            int (*mItemCharge)(const MWWorld::ESMStore&, const MWWorld::Ptr&) = nullptr;
        };
        void queueGameNotification(GameNotification notice);
        GameJournal* getGameJournal() const;
        void showSubtitle(std::string_view text, float duration, bool fromMenu);
        void queueHudNotice(std::string text, std::string icon);
        void configure(GameWindows windows) { mGameWindows = std::move(windows); }

        class RetainedRuntime
        {
            friend class WindowManager;
            struct Data;
            std::unique_ptr<Data> mData;
            explicit RetainedRuntime(std::unique_ptr<Data> data);
        public:
            ~RetainedRuntime();
            RetainedRuntime(RetainedRuntime&&) noexcept;
            RetainedRuntime& operator=(RetainedRuntime&&) noexcept;
            RetainedRuntime(const RetainedRuntime&) = delete;
            bool detach() noexcept;
            bool exchange() noexcept;
            // Build incoming native UI under its matching selected World/backend.
            void initialiseIncoming();
            // Retire candidate Lua elements first, with the candidate GUI selected.
            bool restore() noexcept;
            void discard() noexcept;
        };
        // Requires stopped viewer/UI/input users. LuaManager must separately retain
        // elements/core without swapping adapters; backend ownership remains caller-owned.
        RetainedRuntime retainRuntime();

        /// Set the ESMStore to use for retrieving of GUI-related strings.
        void setStore(const MWWorld::ESMStore& store);

        void initUI();

        Loading::Listener* getLoadingScreen() override;

        /// @note This method will block until the video finishes playing
        /// (and will continually update the window while doing so)
        void playVideo(std::string_view name, bool allowSkipping, bool overrideSounds = true) override;

        /// Warning: do not use MyGUI::InputManager::setKeyFocusWidget directly. Instead use this.
        void setKeyFocusWidget(MyGUI::Widget* widget) override;

        void setNewGame(bool newgame) override;

        void pushGuiMode(GuiMode mode, const MWWorld::Ptr& arg) override;
        void pushGuiMode(GuiMode mode) override;
        void popGuiMode(bool forceExit = false) override;
        void removeGuiMode(GuiMode mode) override; ///< can be anywhere in the stack

        void goToJail(int days) override;

        GuiMode getMode() const override;
        bool containsMode(GuiMode mode) const override;

        bool isGuiMode() const override;

        bool isConsoleMode() const override;
        bool isPostProcessorHudVisible() const override;
        bool isSettingsWindowVisible() const override;
        bool isInteractiveMessageBoxActive() const override;

        void toggleVisible(GuiWindow wnd) override;

        void forceHide(MWGui::GuiWindow wnd) override;
        void unsetForceHide(MWGui::GuiWindow wnd) override;

        /// Disallow all inventory mode windows
        void disallowAll() override;

        /// Allow one or more windows
        void allow(GuiWindow wnd) override;

        bool isAllowed(GuiWindow wnd) const override;

        /// \todo investigate, if we really need to expose every single lousy UI element to the outside world
        MWGui::InventoryWindow* getInventoryWindow() override;
        MWGui::CountDialog* getCountDialog() override;
        MWGui::ConfirmationDialog* getConfirmationDialog() override;
        MWGui::TradeWindow* getTradeWindow() override;
        MWGui::HUD* getHud() override;
        MWGui::PostProcessorHud* getPostProcessorHud() override;
        std::vector<MWGui::WindowBase*> getGuiModeWindows(GuiMode mode) override;

        /// Make the player use an item, while updating GUI state accordingly
        void useItem(const MWWorld::Ptr& item, bool bypassBeastRestrictions = false) override;

        void updateSpellWindow() override;

        void setConsoleSelectedObject(const MWWorld::Ptr& object) override;
        MWWorld::Ptr getConsoleSelectedObject() const override;
        void printToConsole(const std::string& msg, std::string_view color) override;
        void setConsoleMode(std::string_view mode) override;
        const std::string& getConsoleMode() override;

        /// Set time left for the player to start drowning (update the drowning bar)
        /// @param time time left to start drowning
        /// @param maxTime how long we can be underwater (in total) until drowning starts
        void setDrowningTimeLeft(float time, float maxTime) override;

        void changeCell(const MWWorld::CellStore* cell) override; ///< change the active cell

        void setFocusObject(const MWWorld::Ptr& focus) override;
        void setFocusObjectScreenCoords(float x, float y) override;

        void getMousePosition(int& x, int& y) override;
        void getMousePosition(float& x, float& y) override;
        void setDragDrop(bool dragDrop) override;
        bool getWorldMouseOver() override;

        float getScalingFactor() const override;

        bool toggleFogOfWar() override;
        bool toggleFullHelp() override; ///< show extra info in item tooltips (owner, script)
        bool getFullHelp() const override;

        /// sets the visibility of the drowning bar
        void setDrowningBarVisibility(bool visible) override;

        // sets the visibility of the hud health/magicka/stamina bars
        void setHMSVisibility(bool visible) override;
        // sets the visibility of the hud minimap
        void setMinimapVisibility(bool visible) override;
        void setWeaponVisibility(bool visible) override;
        void setSpellVisibility(bool visible) override;
        void setSneakVisibility(bool visible) override;

        /// activate selected quick key
        void activateQuickKey(int index) override;
        /// update activated quick key state (if action executing was delayed for some reason)
        void updateActivatedQuickKey() override;

        const ESM::RefId& getSelectedSpell() override { return mRuntime->mSelectedSpell; }
        void setSelectedSpell(const ESM::RefId& spellId, int successChancePercent) override;
        void setSelectedEnchantItem(const MWWorld::Ptr& item) override;
        const MWWorld::Ptr& getSelectedEnchantItem() const override;
        void setSelectedWeapon(const MWWorld::Ptr& item) override;
        const MWWorld::Ptr& getSelectedWeapon() const override;
        void unsetSelectedSpell() override;
        void unsetSelectedWeapon() override;

        void updateConsoleObjectPtr(const MWWorld::Ptr& currentPtr, const MWWorld::Ptr& newPtr) override;

        void showCrosshair(bool show) override;

        /// Turn visibility of HUD on or off
        bool setHudVisibility(bool show) override;
        bool isHudVisible() const override { return mRuntime->mHudEnabled; }

        void disallowMouse() override;
        void allowMouse() override;
        void notifyInputActionBound() override;

        void addVisitedLocation(const std::string& name, int x, int y) override;

        /// Hides dialog and schedules dialog to be deleted.
        void removeDialog(std::unique_ptr<Layout>&& dialog) override;

        /// Gracefully attempts to exit the topmost GUI mode
        void exitCurrentGuiMode() override;

        void messageBox(std::string_view message,
            enum MWGui::ShowInDialogueMode showInDialogueMode = MWGui::ShowInDialogueMode_IfPossible) override;
        void scheduleMessageBox(std::string message,
            enum MWGui::ShowInDialogueMode showInDialogueMode = MWGui::ShowInDialogueMode_IfPossible) override;
        void staticMessageBox(std::string_view message) override;
        void removeStaticMessageBox() override;
        void interactiveMessageBox(std::string_view message, const std::vector<std::string>& buttons = {},
            bool block = false, int defaultFocus = -1) override;

        int readPressedButton() override; ///< returns the index of the pressed button or -1 if no button was pressed

        void showBlockingModal(WindowModal& dialog, const std::function<bool()>& pending);

        void update(float duration);

        void updateMouseEmulationCursor();

        /**
         * Fetches a GMST string from the store, if there is no setting with the given
         * ID or it is not a string the default string is returned.
         *
         * @param id Identifier for the GMST setting, e.g. "aName"
         * @param default Default value if the GMST setting cannot be used.
         */
        std::string_view getGameSettingString(std::string_view id, std::string_view defaultValue) override;

        void processChangedSettings(const Settings::CategorySettingVector& changed) override;

        void windowVisibilityChange(bool visible) override;
        void windowResized(int x, int y) override;
        void windowClosed() override;
        bool isWindowVisible() const override;

        void watchActor(const MWWorld::Ptr& ptr) override;
        MWWorld::Ptr getWatchedActor() const override;

        void executeInConsole(const std::filesystem::path& path) override;

        void enableRest() override { mRuntime->mRestAllowed = true; }
        bool getRestEnabled() override;

        bool getJournalAllowed() override { return (mRuntime->mAllowed & GW_Magic) != 0; }

        bool getPlayerSleeping() override;
        bool isResting() const override;
        void wakeUpPlayer() override;

        void updatePlayer() override;

        void showSoulgemDialog(MWWorld::Ptr item) override;

        void changePointer(const std::string& name) override;

        void setEnemy(const MWWorld::Ptr& enemy) override;

        std::size_t getMessagesCount() const override;

        const Translation::Storage& getTranslationDataStorage() const override;

        bool getCursorVisible() override;

        /// Call when mouse cursor or buttons are used.
        void setCursorActive(bool active) override;

        /// Clear all savegame-specific data
        void clear() override;

        void write(ESM::ESMWriter& writer, Loading::Listener& progress) override;
        void readRecord(ESM::ESMReader& reader, uint32_t type) override;
        std::function<void()> prepareGlobalMap(const ESM::GlobalMap& map) override;
        size_t countSavedGameRecords() const override;

        /// Does the current stack of GUI-windows permit saving?
        bool isSavingAllowed() const override;

        /// Send exit command to active Modal window **/
        void exitCurrentModal() override;

        /// Sets the current Modal
        /** Used to send exit command to active Modal when Esc is pressed **/
        void addCurrentModal(WindowModal* input) override;

        /// Removes the top Modal
        /** Used when one Modal adds another Modal
            \param input Pointer to the current modal, to ensure proper modal is removed **/
        void removeCurrentModal(WindowModal* input) override;

        void pinWindow(MWGui::GuiWindow window) override;
        void toggleMaximized(Layout* layout) override;

        /// Fade the screen in, over \a time seconds
        void fadeScreenIn(const float time, bool clearQueue, float delay) override;
        /// Fade the screen out to black, over \a time seconds
        void fadeScreenOut(const float time, bool clearQueue, float delay) override;
        /// Fade the screen to a specified percentage of black, over \a time seconds
        void fadeScreenTo(const int percent, const float time, bool clearQueue, float delay) override;
        /// Darken the screen to a specified percentage
        void setBlindness(const int percent) override;

        void activateHitOverlay(bool interrupt) override;
        void setWerewolfOverlay(bool set) override;

        void toggleConsole() override;
        void toggleDebugWindow() override;
        void togglePostProcessorHud() override;
        void toggleSettingsWindow() override;

        /// Cycle to next or previous spell
        void cycleSpell(bool next) override;
        /// Cycle to next or previous weapon
        void cycleWeapon(bool next) override;

        void playSound(const ESM::RefId& soundId, float volume = 1.f, float pitch = 1.f) override;

        void addCell(MWWorld::CellStore* cell) override;
        void removeCell(MWWorld::CellStore* cell) override;
        void writeFog(MWWorld::CellStore* cell) override;

        const MWGui::TextColours& getTextColours() override;

        bool injectKeyPress(MyGUI::KeyCode key, unsigned int text, bool repeat = false) override;
        bool injectKeyRelease(MyGUI::KeyCode key) override;

        const std::string& getVersionDescription() const override;

        void onDeleteCustomData(const MWWorld::Ptr& ptr) override;
        void forceLootMode(const MWWorld::Ptr& ptr) override;

        void asyncPrepareSaveMap() override;

        WindowBase* getActiveControllerWindow() override;
        int getControllerMenuHeight() override;
        void cycleActiveControllerWindow(bool next) override;
        void setActiveControllerWindow(GuiMode mode, size_t activeIndex) override;
        bool getControllerTooltipVisible() const override { return mRuntime->mControllerTooltipVisible; }
        void setControllerTooltipVisible(bool visible) override;
        bool getControllerTooltipEnabled() const override { return mRuntime->mControllerTooltipEnabled; }
        void setControllerTooltipEnabled(bool enabled) override;
        void restoreControllerTooltips() override;
        void updateControllerButtonsOverlay() override;

        // Used in Lua bindings
        const std::vector<GuiMode>& getGuiModeStack() const override { return mRuntime->mGuiModes; }
        void setDisabledByLua(std::string_view windowId, bool disabled) override;
        bool isWindowVisible(std::string_view windowId) const override;
        std::vector<std::string_view> getAllWindowIds() const override;
        std::vector<std::string_view> getAllowedWindowIds(GuiMode mode) const override;

    private:
        struct GuiModeState
        {
            GuiModeState(WindowBase* window) { mWindows.push_back(window); }
            GuiModeState(const std::vector<WindowBase*>& windows)
                : mWindows(windows)
            {
            }
            GuiModeState() {}

            void update(bool visible);
            void suspend(WindowModal* dialog);

            std::vector<WindowBase*> mWindows;
            WindowModal* mSuspendedDialog = nullptr;
            bool mSuspended = false;
        };
        struct ScheduledMessageBox
        {
            std::string mMessage;
            MWGui::ShowInDialogueMode mShowInDialogueMode;

            ScheduledMessageBox(std::string&& message, MWGui::ShowInDialogueMode showInDialogueMode)
                : mMessage(std::move(message))
                , mShowInDialogueMode(showInDialogueMode)
            {
            }
        };

        // Addresses inside this bundle stay stable with their widgets. In particular,
        // HUD/map listeners keep references to this bundle's marker collection.
        struct Runtime
        {
            Runtime();
            ~Runtime();
            Runtime(const Runtime&) = delete;
            Runtime& operator=(const Runtime&) = delete;
            unsigned int mOldUpdateMask = 0;
            unsigned int mOldCullMask = 0;
            std::unique_ptr<StatsWatcher> mStatsWatcher;
            std::map<MyGUI::Window*, WindowSettingValues> mTrackedWindows;
            ESM::RefId mSelectedSpell;
            MWWorld::Ptr mSelectedEnchantItem;
            MWWorld::Ptr mSelectedWeapon;
            std::vector<WindowModal*> mCurrentModals;
            // Shared by HUD and map windows, including their listener delegates.
            CustomMarkerCollection mCustomMarkers;
            HUD* mHud = nullptr;
            MapWindow* mMap = nullptr;
            float mQuestObjectiveRefresh = 0.f;
            std::unique_ptr<MWRender::LocalMap> mLocalMapRender;
            std::unique_ptr<ToolTips> mToolTips;
            StatsWindow* mStatsWindow = nullptr;
            std::unique_ptr<MessageBoxManager> mMessageBoxManager;
            Console* mConsole = nullptr;
            DialogueWindow* mDialogueWindow = nullptr;
            std::unique_ptr<DragAndDrop> mDragAndDrop;
            std::unique_ptr<ItemTransfer> mItemTransfer;
            InventoryWindow* mInventoryWindow = nullptr;
            ScrollWindow* mScrollWindow = nullptr;
            BookWindow* mBookWindow = nullptr;
            CountDialog* mCountDialog = nullptr;
            TradeWindow* mTradeWindow = nullptr;
            SettingsWindow* mSettingsWindow = nullptr;
            ConfirmationDialog* mConfirmationDialog = nullptr;
            ConfirmationDialog* mServiceConfirmation = nullptr;
            SpellWindow* mSpellWindow = nullptr;
            QuickKeysMenu* mQuickKeysMenu = nullptr;
            LoadingScreen* mLoadingScreen = nullptr;
            WaitDialog* mWaitDialog = nullptr;
            std::unique_ptr<SoulgemDialog> mSoulgemDialog;
            ScreenFader* mWerewolfFader = nullptr;
            ScreenFader* mBlindnessFader = nullptr;
            ScreenFader* mHitFader = nullptr;
            ScreenFader* mScreenFader = nullptr;
            DebugWindow* mDebugWindow = nullptr;
            PostProcessorHud* mPostProcessorHud = nullptr;
            JailScreen* mJailScreen = nullptr;
            ContainerWindow* mContainerWindow = nullptr;
            ControllerButtonsOverlay* mControllerButtonsOverlay = nullptr;
            InventoryTabsOverlay* mInventoryTabsOverlay = nullptr;
            std::vector<std::unique_ptr<WindowBase>> mWindows;
            // Views refer to the actual windows in this bundle.
            std::map<std::string_view, WindowBase*> mLuaIdToWindow;
            std::unique_ptr<CharacterCreation> mCharGen;
            MyGUI::ImageBox* mVideoBackground = nullptr;
            VideoWidget* mVideoWidget = nullptr;
            MyGUI::Widget* mInputBlocker = nullptr;
            bool mHudEnabled = true;
            bool mCursorVisible = true;
            bool mShowingBlockingModal = false;
            bool mCursorActive = true;
            int mPlayerBounty = -1;
            std::map<GuiMode, GuiModeState> mGuiModeStates;
            std::vector<GuiMode> mGuiModes;
            std::map<GuiMode, size_t> mActiveControllerWindows;
            bool mControllerTooltipVisible = false;
            bool mControllerTooltipEnabled = false;
            std::vector<std::unique_ptr<Layout>> mGarbageDialogs;
            GuiWindow mShown = GW_ALL;
            GuiWindow mForceHidden = GW_None;
            // New-game scripts enable inventory windows incrementally.
            GuiWindow mAllowed = GW_ALL;
            bool mRestAllowed = true;
            std::unique_ptr<KeyboardNavigation> mKeyboardNavigation;
            Misc::ScopeGuarded<std::vector<ScheduledMessageBox>> mScheduledMessageBoxes;
            GamePlayerMenu* mPlayerMenu = nullptr;
        };
        GameWindows mGameWindows;
        MenuLabels mMenuLabels;
        // The last accepted haggle slider belongs to this UI session.
        // Item and spell vendors share it across runtime replacements on load.
        int mHagglePosition = 0;
        std::unique_ptr<Runtime> mRuntime;
        RetainedRuntime::Data* mRetainedRuntime = nullptr;
        bool mPlayingVideo = false;
        bool mRetiringRuntime = false;
        bool runtimeIdle() const noexcept;
        void requireMutableRuntime() const;
        void initialiseRuntimeSupport();

        const MWWorld::ESMStore* mStore;
        Resource::ResourceSystem* mResourceSystem;
        osg::ref_ptr<SceneUtil::WorkQueue> mWorkQueue;

        std::unique_ptr<MyGUIPlatform::Platform> mGuiPlatform;
        osgViewer::Viewer* mViewer;

        std::unique_ptr<Gui::FontLoader> mFontLoader;

        bool mConsoleOnlyScripts;

        void trackWindow(Layout* layout, const WindowSettingValues& settings);
        void onWindowChangeCoord(MyGUI::Window* sender);


        Translation::Storage& mTranslationDataStorage;

        void setCursorVisible(bool visible) override;

        std::unique_ptr<MyGUI::Gui> mGui; // Gui

        void reapplyActiveControllerWindow();

        std::unique_ptr<SDLUtil::SDLCursorManager> mCursorManager;

        void cleanupGarbage();

        void updateVisible(); // Update visibility of all windows based on mode, shown and allowed settings
        void runBlockingModal(const std::function<bool()>& pending, const std::function<void(float)>& update);
        void updateBlockingPause(float dt);

        void updateMap();

        ToUTF8::FromType mEncoding;

        std::string mVersionDescription;
        const MenuAssets* mMenuAssets;

        bool mWindowVisible;

        MWGui::TextColours mTextColours;

        std::unique_ptr<SDLUtil::VideoWrapper> mVideoWrapper;

        float mScalingFactor;

        /**
         * Called when MyGUI tries to retrieve a tag's value. Tags must be denoted in #{tag} notation and will be
         * replaced upon setting a user visible text/property. Supported syntax:
         * #{GMSTName}: retrieves String value of the GMST called GMSTName
         * #{setting=CATEGORY_NAME,SETTING_NAME}: retrieves String value of SETTING_NAME under category CATEGORY_NAME
         * from settings.cfg
         * #{sCell=CellID}: retrieves translated name of the given CellID (used only by some Morrowind localisations, in
         * others cell ID is == cell name)
         * #{fontcolour=FontColourName}: retrieves the value of the fallback setting "FontColor_color_<FontColourName>"
         * from openmw.cfg, in the format "r g b a", float values in range 0-1. Useful for "Colour" and "TextColour"
         * properties in skins.
         * #{fontcolourhtml=FontColourName}: retrieves the value of the fallback setting
         * "FontColor_color_<FontColourName>" from openmw.cfg, in the format "#xxxxxx" where x are hexadecimal numbers.
         * Useful in an EditBox's caption to change the color of following text.
         */
        void onRetrieveTag(const MyGUI::UString& tag, MyGUI::UString& result);

        void onCursorChange(std::string_view name);
        void onKeyFocusChanged(MyGUI::Widget* widget);

        // Key pressed while playing a video
        void onVideoKeyPressed(MyGUI::Widget* sender, MyGUI::KeyCode key, MyGUI::Char value);

        void sizeVideo(int screenWidth, int screenHeight);

        void onClipboardChanged(std::string_view type, std::string_view data);
        void onClipboardRequested(std::string_view type, std::string& data);

        void createTextures();
        void createCursors();
        void setMenuTransparency(float value);

        void updatePinnedWindows();

        void enableScene(bool enable);

        void handleScheduledMessageBoxes();

        void pushGuiMode(GuiMode mode, const MWWorld::Ptr& arg, bool force);

        void setCullMask(uint32_t mask) override;
        uint32_t getCullMask() override;

        void setActiveMap(const MWWorld::Cell& cell);
        ///< set the indices of the map texture that should be used

        void showHudEvent(HudEventKind kind, std::string text) override;
        void inventoryUpdated(const MWWorld::Ptr& ptr) const override;

        Files::ConfigurationManager& mCfgMgr;
    };
}

#endif
