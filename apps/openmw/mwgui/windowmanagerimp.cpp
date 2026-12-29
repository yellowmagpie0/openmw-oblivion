#include "windowmanagerimp.hpp"

#include <algorithm>
#include <cassert>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <thread>
#include <utility>

#include <osgViewer/Viewer>

#include <MyGUI_ClipboardManager.h>
#include <MyGUI_FactoryManager.h>
#include <MyGUI_InputManager.h>
#include <MyGUI_LanguageManager.h>
#include <MyGUI_LayerManager.h>
#include <MyGUI_PointerManager.h>
#include <MyGUI_UString.h>

// For BT_NO_PROFILE
#include <LinearMath/btQuickprof.h>

#include <SDL_clipboard.h>
#include <SDL_keyboard.h>

#include <components/debug/debuglog.hpp>

#include <components/esm3/esmreader.hpp>
#include <components/esm3/esmwriter.hpp>
#include <components/esm4/loadspel.hpp>

#include <components/fontloader/fontloader.hpp>
#include "menuassets.hpp"
#include "presentationrules.hpp"
#include "gameplayermenu.hpp"
#include "gamewindow.hpp"
#include "gamedialog.hpp"
#include "messagebox.hpp"

#include <components/resource/imagemanager.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/resource/scenemanager.hpp>

#include <components/sceneutil/workqueue.hpp>

#include <components/translation/translation.hpp>

#include <components/myguiplatform/additivelayer.hpp>
#include <components/myguiplatform/myguiplatform.hpp>
#include <components/myguiplatform/guiruntime.hpp>
#include <components/myguiplatform/myguirendermanager.hpp>
#include <components/myguiplatform/scalinglayer.hpp>

#include <components/vfs/manager.hpp>

#include <components/widgets/tags.hpp>
#include <components/widgets/widgets.hpp>

#include <components/misc/frameratelimiter.hpp>

#include <components/l10n/manager.hpp>

#include <components/lua_ui/util.hpp>
#include <components/lua_ui/widget.hpp>

#include <components/settings/values.hpp>

#include "../mwbase/environment.hpp"
#include "../mwbase/inputmanager.hpp"
#include "../mwbase/luamanager.hpp"
#include "../mwbase/soundmanager.hpp"
#include "../mwbase/statemanager.hpp"
#include "../mwbase/world.hpp"

#include "../mwrender/vismask.hpp"

#include "../mwworld/cellstore.hpp"
#include "../mwworld/class.hpp"
#include "../mwworld/esmstore.hpp"
#include "../mwworld/globals.hpp"
#include "../mwworld/player.hpp"

#include "../mwmechanics/actorutil.hpp"
#include "../mwmechanics/npcstats.hpp"

#include "../mwrender/postprocessor.hpp"

#include "alchemywindow.hpp"
#include "backgroundimage.hpp"
#include "bookpage.hpp"
#include "bookwindow.hpp"
#include "companionwindow.hpp"
#include "confirmationdialog.hpp"
#include "console.hpp"
#include "container.hpp"
#include "controllerbuttonsoverlay.hpp"
#include "controllers.hpp"
#include "countdialog.hpp"
#include "cursor.hpp"
#include "debugwindow.hpp"
#include "dialogue.hpp"
#include "enchantingdialog.hpp"
#include "exposedwindow.hpp"
#include "hud.hpp"
#include "inventorytabsoverlay.hpp"
#include "inventorywindow.hpp"
#include "itemchargeview.hpp"
#include "itemtransfer.hpp"
#include "itemview.hpp"
#include "itemwidget.hpp"
#include "jailscreen.hpp"
#include "journalviewmodel.hpp"
#include "journalwindow.hpp"
#include "gamejournal.hpp"
#include "keyboardnavigation.hpp"
#include "levelupdialog.hpp"
#include "loadingscreen.hpp"
#include "mainmenu.hpp"
#include "merchantrepair.hpp"
#include "postprocessorhud.hpp"
#include "quickkeysmenu.hpp"
#include "recharge.hpp"
#include "repair.hpp"
#include "resourceskin.hpp"
#include "screenfader.hpp"
#include "scrollwindow.hpp"
#include "settingswindow.hpp"
#include "spellbuyingwindow.hpp"
#include "spellview.hpp"
#include "spellwindow.hpp"
#include "statswindow.hpp"
#include "tradewindow.hpp"
#include "trainingwindow.hpp"
#include "travelwindow.hpp"
#include "videowidget.hpp"
#include "waitdialog.hpp"

namespace MWGui
{
    namespace
    {
        void setMenuCursor(SDLUtil::SDLCursorManager& manager, Resource::ImageManager& images,
            const MenuCursor& cursor, int width, int height)
        {
            if (width <= 0 || height <= 0)
                return;
            auto image = images.getImage(cursor.mTexture);
            if (!image)
                return;
            const float scale = cursor.mScale(width, height);
            const int w = std::clamp(std::lround(image->s() * scale), 1l, 256l);
            const int h = std::clamp(std::lround(image->t() * scale), 1l, 256l);
            // Keep previously selected cursors alive across a resize. A retained
            // runtime can still hold a reference to the previous SDL cursor.
            const auto name = "menu-" + std::to_string(w) + "x" + std::to_string(h);
            manager.createCursor(name, 0, image, 0, 0, w, h);
            manager.cursorChanged(name);
        }

        Settings::SettingValue<bool>* findHiddenSetting(GuiWindow window)
        {
            switch (window)
            {
                case GW_Inventory:
                    return &Settings::windows().mInventoryHidden;
                case GW_Map:
                    return &Settings::windows().mMapHidden;
                case GW_Magic:
                    return &Settings::windows().mSpellsHidden;
                case GW_Stats:
                    return &Settings::windows().mStatsHidden;
                default:
                    return nullptr;
            }
        }
    }

    WindowManager::Runtime::Runtime() = default;

    WindowManager::Runtime::~Runtime()
    {
        mStatsWatcher.reset();
        mWindows.clear();
        mMessageBoxManager.reset();
        mToolTips.reset();
        mCharGen.reset();
        mSoulgemDialog.reset();
        mGarbageDialogs.clear();
        if (mVideoBackground)
            MyGUI::Gui::getInstance().destroyWidget(mVideoBackground);
        if (mInputBlocker)
            MyGUI::Gui::getInstance().destroyWidget(mInputBlocker);
        mKeyboardNavigation.reset();
    }

    struct WindowManager::RetainedRuntime::Data
    {
        WindowManager* mOwner;
        std::unique_ptr<Runtime> mArchive = std::make_unique<Runtime>();
        MyGUIPlatform::GuiRuntime::RetainedRuntime mGui;
        SDLUtil::SDLCursorManager::RuntimeState mCursor;
        SDL_Cursor* mActualCursor;
        int mCursorVisible;
        bool mTextInput;
        unsigned int mUpdateMask;
        unsigned int mCullMask;
        bool mDetached = false;
        bool mOriginalSelected = false;

        explicit Data(WindowManager& owner)
            : mOwner(&owner), mGui(MyGUIPlatform::GuiRuntime::retain())
            , mCursor(owner.mCursorManager->prepareRuntimeState())
            , mActualCursor(SDL_GetCursor()), mCursorVisible(SDL_ShowCursor(SDL_QUERY))
            , mTextInput(SDL_IsTextInputActive() == SDL_TRUE)
            , mUpdateMask(owner.mViewer->getUpdateVisitor()->getTraversalMask())
            , mCullMask(owner.getCullMask())
        {
            // User preferences persist into the incoming native frontend. Actual
            // outgoing windows, selections and transient queues stay in their bundle.
            const auto& original = *owner.mRuntime;
            mArchive->mHudEnabled = original.mHudEnabled;
            mArchive->mCursorVisible = original.mCursorVisible;
            mArchive->mCursorActive = original.mCursorActive;
            mArchive->mShown = original.mShown;
            mArchive->mAllowed = original.mAllowed;
            mArchive->mControllerTooltipEnabled = original.mControllerTooltipEnabled;
        }
        bool idle() const noexcept { return mOwner && mOwner->runtimeIdle(); }
        void exchangeFields() noexcept
        {
            const auto cursor = SDL_GetCursor();
            const int visible = SDL_ShowCursor(SDL_QUERY);
            const bool text = SDL_IsTextInputActive() == SDL_TRUE;
            const auto updateMask = mOwner->mViewer->getUpdateVisitor()->getTraversalMask();
            const auto cullMask = mOwner->getCullMask();
            mOwner->mRuntime.swap(mArchive);
            mOwner->mCursorManager->exchangeRuntimeState(mCursor);
            if (mActualCursor) SDL_SetCursor(mActualCursor);
            SDL_ShowCursor(mCursorVisible);
            if (mTextInput) SDL_StartTextInput(); else SDL_StopTextInput();
            mOwner->mViewer->getUpdateVisitor()->setTraversalMask(mUpdateMask);
            mOwner->setCullMask(mCullMask);
            mActualCursor = cursor; mCursorVisible = visible; mTextInput = text;
            mUpdateMask = updateMask; mCullMask = cullMask;
        }
        void retireSelected() noexcept
        {
            mOwner->mRetiringRuntime = true;
            mOwner->mRuntime.reset();
            mOwner->mRetiringRuntime = false;
        }
        void release() noexcept
        {
            mOwner->mRetainedRuntime = nullptr;
            mOwner = nullptr;
        }
        void ownerDestroyed() noexcept
        {
            if (mDetached)
            {
                // All external Lua/widget owners must already be retired by the
                // aggregate owner. Retire both bundles while their GUI is selected.
                retireSelected();
                if (!mGui.exchange()) std::terminate();
                exchangeFields();
                retireSelected();
                mGui.discard();
            }
            else mGui.restore();
            release();
        }
    };

    bool WindowManager::runtimeIdle() const noexcept
    {
        return !mPlayingVideo && !mRetiringRuntime && !mViewer->areThreadsRunning();
    }
    void WindowManager::requireMutableRuntime() const
    {
        if (mRetainedRuntime && !mRetainedRuntime->mDetached)
            throw std::logic_error("Native window runtime is frozen before detachment");
    }
    WindowManager::RetainedRuntime WindowManager::retainRuntime()
    {
        if (mRetainedRuntime || !mRuntime || !mRuntime->mHud || !runtimeIdle())
            throw std::logic_error("Native window retention requires initialized UI and idle users");
        auto data = std::make_unique<RetainedRuntime::Data>(*this);
        mRetainedRuntime = data.get();
        return RetainedRuntime(std::move(data));
    }
    WindowManager::RetainedRuntime::RetainedRuntime(std::unique_ptr<Data> data) : mData(std::move(data)) {}
    WindowManager::RetainedRuntime::~RetainedRuntime()
    { if (mData && mData->mOwner && !restore()) std::terminate(); }
    WindowManager::RetainedRuntime::RetainedRuntime(RetainedRuntime&&) noexcept = default;
    WindowManager::RetainedRuntime& WindowManager::RetainedRuntime::operator=(RetainedRuntime&& other) noexcept
    {
        if (this != &other)
        {
            if (mData && mData->mOwner && !restore()) std::terminate();
            mData = std::move(other.mData);
        }
        return *this;
    }
    bool WindowManager::RetainedRuntime::detach() noexcept
    {
        if (!mData || !mData->idle() || mData->mDetached || !mData->mGui.detach()) return false;
        mData->exchangeFields(); mData->mDetached = true; return true;
    }
    bool WindowManager::RetainedRuntime::exchange() noexcept
    {
        if (!mData || !mData->idle() || !mData->mDetached || !mData->mGui.exchange()) return false;
        mData->exchangeFields(); mData->mOriginalSelected = !mData->mOriginalSelected; return true;
    }
    void WindowManager::RetainedRuntime::initialiseIncoming()
    {
        if (!mData || !mData->idle() || !mData->mDetached || mData->mOriginalSelected
            || mData->mOwner->mRuntime->mLoadingScreen)
            throw std::logic_error("Incoming native frontend is unavailable or already initialized");
        MyGUI::ResourceManager::getInstance().load("openmw_layers.xml");
        auto& pointer = MyGUI::PointerManager::getInstance();
        pointer.setLayerName(pointer.getLayerName());
        pointer.setVisible(false);
        mData->mOwner->initialiseRuntimeSupport();
        mData->mOwner->initUI();
    }
    bool WindowManager::RetainedRuntime::restore() noexcept
    {
        if (!mData || !mData->idle()) return false;
        if (mData->mDetached)
        {
            if (mData->mOriginalSelected && !exchange()) return false;
            mData->retireSelected();
            if (!mData->mGui.restore()) std::terminate();
            mData->exchangeFields();
        }
        else if (!mData->mGui.restore()) std::terminate();
        mData->release(); mData.reset(); return true;
    }
    void WindowManager::RetainedRuntime::discard() noexcept
    {
        if (!mData || !mData->idle()) return;
        if (!mData->mDetached) { restore(); return; }
        if (!mData->mOriginalSelected && !exchange()) std::terminate();
        mData->retireSelected();
        mData->mGui.discard();
        mData->exchangeFields();
        mData->release(); mData.reset();
    }

    WindowManager::WindowManager(SDL_Window* window, osgViewer::Viewer* viewer, osg::Group* guiRoot,
        Resource::ResourceSystem* resourceSystem, SceneUtil::WorkQueue* workQueue, const std::filesystem::path& logpath,
        bool consoleOnlyScripts, Translation::Storage& translationDataStorage, ToUTF8::FromType encoding,
        bool exportFonts, const std::string& versionDescription, Files::ConfigurationManager& cfgMgr,
        const MenuAssets* assets)
        : mRuntime(std::make_unique<Runtime>())
        , mStore(nullptr)
        , mResourceSystem(resourceSystem)
        , mWorkQueue(workQueue)
        , mViewer(viewer)
        , mConsoleOnlyScripts(consoleOnlyScripts)
        , mTranslationDataStorage(translationDataStorage)
        , mEncoding(encoding)
        , mVersionDescription(versionDescription)
        , mMenuAssets(assets)
        , mWindowVisible(true)
        , mCfgMgr(cfgMgr)
    {
        int w, h;
        SDL_GetWindowSize(window, &w, &h);
        int dw, dh;
        SDL_GL_GetDrawableSize(window, &dw, &dh);

        mScalingFactor = Settings::gui().mScalingFactor * (dw / w);
        constexpr VFS::Path::NormalizedView resourcePath("mygui");
        mGuiPlatform = std::make_unique<MyGUIPlatform::Platform>(viewer, guiRoot, resourceSystem->getImageManager(),
            resourceSystem->getVFS(), mScalingFactor, resourcePath, logpath / "MyGUI.log");

        mGui = std::make_unique<MyGUI::Gui>();
        mGui->initialise({});

        createTextures();

        MyGUI::LanguageManager::getInstance().eventRequestTag = MyGUI::newDelegate(this, &WindowManager::onRetrieveTag);

        // Load fonts
        mFontLoader
            = std::make_unique<Gui::FontLoader>(encoding, resourceSystem->getVFS(), mScalingFactor, exportFonts,
                assets ? assets->mFonts : std::span<const Gui::BitmapFont>{});

        // Register own widgets with MyGUI
        MyGUI::FactoryManager::getInstance().registerFactory<MWGui::Widgets::MWSkill>("Widget");
        MyGUI::FactoryManager::getInstance().registerFactory<MWGui::Widgets::MWAttribute>("Widget");
        MyGUI::FactoryManager::getInstance().registerFactory<MWGui::Widgets::MWSpell>("Widget");
        MyGUI::FactoryManager::getInstance().registerFactory<MWGui::Widgets::MWEffectList>("Widget");
        MyGUI::FactoryManager::getInstance().registerFactory<MWGui::Widgets::MWSpellEffect>("Widget");
        MyGUI::FactoryManager::getInstance().registerFactory<MWGui::Widgets::MWDynamicStat>("Widget");
        MyGUI::FactoryManager::getInstance().registerFactory<MWGui::Window>("Widget");
        MyGUI::FactoryManager::getInstance().registerFactory<VideoWidget>("Widget");
        MyGUI::FactoryManager::getInstance().registerFactory<BackgroundImage>("Widget");
        MyGUI::FactoryManager::getInstance().registerFactory<MyGUIPlatform::AdditiveLayer>("Layer");
        MyGUI::FactoryManager::getInstance().registerFactory<MyGUIPlatform::ScalingLayer>("Layer");
        BookPage::registerMyGUIComponents();
        PostProcessorHud::registerMyGUIComponents();
        ItemView::registerComponents();
        ItemChargeView::registerComponents();
        ItemWidget::registerComponents();
        SpellView::registerComponents();
        Gui::registerAllWidgets();
        LuaUi::registerAllWidgets();

        MyGUI::FactoryManager::getInstance().registerFactory<MWGui::Controllers::ControllerFollowMouse>("Controller");

        MyGUI::FactoryManager::getInstance().registerFactory<ResourceImageSetPointerFix>(
            "Resource", "ResourceImageSetPointer");
        MyGUI::FactoryManager::getInstance().registerFactory<AutoSizedResourceSkin>(
            "Resource", "AutoSizedResourceSkin");
        MyGUI::ResourceManager::getInstance().load("core.xml");

        initialiseRuntimeSupport();

        // set up the hardware cursor manager
        mCursorManager = std::make_unique<SDLUtil::SDLCursorManager>();

        MyGUI::PointerManager::getInstance().eventChangeMousePointer
            += MyGUI::newDelegate(this, &WindowManager::onCursorChange);

        MyGUI::InputManager::getInstance().eventChangeKeyFocus
            += MyGUI::newDelegate(this, &WindowManager::onKeyFocusChanged);

        if (mMenuAssets && mMenuAssets->mCursor.mScale)
            setMenuCursor(*mCursorManager, *resourceSystem->getImageManager(), mMenuAssets->mCursor, w, h);
        else
        {
            createCursors();
            onCursorChange(MyGUI::PointerManager::getInstance().getDefaultPointer());
        }
        mCursorManager->setEnabled(true);

        // hide mygui's pointer
        MyGUI::PointerManager::getInstance().setVisible(false);

        // Removes default MyGUI system clipboard implementation, which supports windows only
        MyGUI::ClipboardManager::getInstance().eventClipboardChanged.clear();
        MyGUI::ClipboardManager::getInstance().eventClipboardRequested.clear();

        MyGUI::ClipboardManager::getInstance().eventClipboardChanged
            += MyGUI::newDelegate(this, &WindowManager::onClipboardChanged);
        MyGUI::ClipboardManager::getInstance().eventClipboardRequested
            += MyGUI::newDelegate(this, &WindowManager::onClipboardRequested);

        mVideoWrapper = std::make_unique<SDLUtil::VideoWrapper>(window, viewer);
        mVideoWrapper->setGammaContrast(Settings::video().mGamma, Settings::video().mContrast);

        mGuiPlatform->getRenderManagerPtr()->enableShaders(mResourceSystem->getSceneManager()->getShaderManager());

    }

    void WindowManager::initialiseRuntimeSupport()
    {
        const bool keyboardNav = Settings::gui().mKeyboardNavigation;
        mRuntime->mKeyboardNavigation = std::make_unique<KeyboardNavigation>();
        mRuntime->mKeyboardNavigation->setEnabled(keyboardNav);
        Gui::ImageButton::setDefaultNeedKeyFocus(keyboardNav);

        auto loadingScreen = std::make_unique<LoadingScreen>(mResourceSystem, mViewer, mMenuAssets);
        mRuntime->mLoadingScreen = loadingScreen.get();
        mRuntime->mWindows.push_back(std::move(loadingScreen));

        mRuntime->mVideoBackground = MyGUI::Gui::getInstance().createWidgetReal<MyGUI::ImageBox>(
            "ImageBox", 0, 0, 1, 1, MyGUI::Align::Default, "Video");
        mRuntime->mVideoBackground->setImageTexture("black");
        mRuntime->mVideoBackground->setVisible(false);
        mRuntime->mVideoBackground->setNeedMouseFocus(true);
        mRuntime->mVideoBackground->setNeedKeyFocus(true);

        mRuntime->mVideoWidget = mRuntime->mVideoBackground->createWidgetReal<VideoWidget>("ImageBox", 0, 0, 1, 1, MyGUI::Align::Default);
        mRuntime->mVideoWidget->setNeedMouseFocus(true);
        mRuntime->mVideoWidget->setNeedKeyFocus(true);
        mRuntime->mVideoWidget->setVFS(mResourceSystem->getVFS());

        mRuntime->mStatsWatcher = std::make_unique<StatsWatcher>(mGameWindows.mBreath);
    }

    void WindowManager::initUI()
    {
        requireMutableRuntime();
        // The initial loading animation runs concurrently with plugin loading.
        // Only query content-backed tips after the loading worker has joined.
        mRuntime->mLoadingScreen->setContentReady();
        if (mGameWindows.mLoadMenuLabels && mMenuLabels.empty())
            mMenuLabels = mGameWindows.mLoadMenuLabels(*mStore);
        // Get size info from the Gui object
        int w = MyGUI::RenderManager::getInstance().getViewSize().width;
        int h = MyGUI::RenderManager::getInstance().getViewSize().height;

        mTextColours.loadColours();

        mRuntime->mDragAndDrop = std::make_unique<DragAndDrop>();
        mRuntime->mItemTransfer = std::make_unique<ItemTransfer>(*this);

        auto recharge = std::make_unique<Recharge>();
        mRuntime->mGuiModeStates[GM_Recharge] = GuiModeState(recharge.get());
        mRuntime->mWindows.push_back(std::move(recharge));

        auto menu = std::make_unique<MainMenu>(w, h, mResourceSystem->getVFS(), mVersionDescription, mMenuAssets);
        menu->mSaveSettings = [this] { mRuntime->mSettingsWindow->saveSettings(); };
        mRuntime->mGuiModeStates[GM_MainMenu] = GuiModeState(menu.get());
        mRuntime->mWindows.push_back(std::move(menu));

        mRuntime->mLocalMapRender = std::make_unique<MWRender::LocalMap>(mViewer->getSceneData()->asGroup());
        auto map = std::make_unique<MapWindow>(mRuntime->mCustomMarkers, mRuntime->mDragAndDrop.get(), mRuntime->mLocalMapRender.get(), mWorkQueue);
        mRuntime->mMap = map.get();
        mRuntime->mWindows.push_back(std::move(map));
        mRuntime->mMap->renderGlobalMap();
        trackWindow(mRuntime->mMap, makeMapWindowSettingValues());

        auto statsWindow = std::make_unique<StatsWindow>(mRuntime->mDragAndDrop.get());
        mRuntime->mStatsWindow = statsWindow.get();
        mRuntime->mWindows.push_back(std::move(statsWindow));
        trackWindow(mRuntime->mStatsWindow, makeStatsWindowSettingValues());

        auto inventoryWindow = std::make_unique<InventoryWindow>(
            *mRuntime->mDragAndDrop, *mRuntime->mItemTransfer, mViewer->getSceneData()->asGroup(), mResourceSystem,
            mMenuAssets ? mMenuAssets->mInventoryCamera : MWRender::InventoryCamera{});
        mRuntime->mInventoryWindow = inventoryWindow.get();
        mRuntime->mWindows.push_back(std::move(inventoryWindow));

        auto spellWindow = std::make_unique<SpellWindow>(mRuntime->mDragAndDrop.get());
        mRuntime->mSpellWindow = spellWindow.get();
        mRuntime->mWindows.push_back(std::move(spellWindow));
        trackWindow(mRuntime->mSpellWindow, makeSpellsWindowSettingValues());

        const MenuFactory menus{ mMenuAssets ? mMenuAssets->mCreateView : nullptr, mResourceSystem->getVFS() };
        mRuntime->mGuiModeStates[GM_None] = GuiModeState({ mRuntime->mMap, mRuntime->mInventoryWindow, mRuntime->mSpellWindow, mRuntime->mStatsWindow });

        auto tradeWindow = std::make_unique<TradeWindow>(mHagglePosition);
        mRuntime->mTradeWindow = tradeWindow.get();
        mRuntime->mWindows.push_back(std::move(tradeWindow));
        trackWindow(mRuntime->mTradeWindow, makeBarterWindowSettingValues());
        mRuntime->mGuiModeStates[GM_Barter] = GuiModeState({ mRuntime->mInventoryWindow, mRuntime->mTradeWindow });

        auto console = std::make_unique<Console>(w, h, mConsoleOnlyScripts, mCfgMgr, mGameWindows.mConsole);
        mRuntime->mConsole = console.get();
        mRuntime->mWindows.push_back(std::move(console));
        if (!mRuntime->mConsole->usesOverlay())
            trackWindow(mRuntime->mConsole, makeConsoleWindowSettingValues());

        if (menus && mMenuAssets->mCreatePlayerMenu)
        {
            auto playerMenu = mMenuAssets->mCreatePlayerMenu(
                menus, *mRuntime->mInventoryWindow, *mRuntime->mSpellWindow, *mRuntime->mMap);
            mRuntime->mPlayerMenu = playerMenu.get();
            mRuntime->mGuiModeStates[GM_Inventory] = GuiModeState(playerMenu.get());
            mRuntime->mGuiModeStates[GM_Journal] = GuiModeState(playerMenu.get());
            mRuntime->mWindows.push_back(std::move(playerMenu));
        }
        else
        {
            constexpr VFS::Path::NormalizedView menubookOptionsOverTexture("textures/tx_menubook_options_over.dds");
            const bool questList = mResourceSystem->getVFS()->exists(menubookOptionsOverTexture);
            auto journal = JournalWindow::create(JournalViewModel::create(), questList, mEncoding);
            mRuntime->mGuiModeStates[GM_Journal] = GuiModeState(journal.get());
            mRuntime->mWindows.push_back(std::move(journal));
            mRuntime->mGuiModeStates[GM_Inventory] = GuiModeState({ mRuntime->mMap,
                mRuntime->mInventoryWindow, mRuntime->mSpellWindow, mRuntime->mStatsWindow });
        }

        mRuntime->mMessageBoxManager = std::make_unique<MessageBoxManager>(
            mStore->get<ESM::GameSetting>().find("fMessageTimePerChar")->mValue.getFloat(), menus);

        auto spellBuyingWindow = std::make_unique<SpellBuyingWindow>();
        mRuntime->mGuiModeStates[GM_SpellBuying] = GuiModeState(spellBuyingWindow.get());
        mRuntime->mWindows.push_back(std::move(spellBuyingWindow));

        auto travelWindow = std::make_unique<TravelWindow>();
        mRuntime->mGuiModeStates[GM_Travel] = GuiModeState(travelWindow.get());
        mRuntime->mWindows.push_back(std::move(travelWindow));

        auto dialogueWindow = std::make_unique<DialogueWindow>(
            mGameWindows.mDialogue ? *mGameWindows.mDialogue : DialogueRules{});
        mRuntime->mDialogueWindow = dialogueWindow.get();
        mRuntime->mWindows.push_back(std::move(dialogueWindow));
        trackWindow(mRuntime->mDialogueWindow, makeDialogueWindowSettingValues());
        mRuntime->mGuiModeStates[GM_Dialogue] = GuiModeState(mRuntime->mDialogueWindow);
        mRuntime->mTradeWindow->eventTradeDone += MyGUI::newDelegate(mRuntime->mDialogueWindow, &DialogueWindow::onTradeComplete);

        auto containerWindow = std::make_unique<ContainerWindow>(
            *mRuntime->mDragAndDrop, *mRuntime->mItemTransfer, mGameWindows.mContainers);
        mRuntime->mContainerWindow = containerWindow.get();
        mRuntime->mWindows.push_back(std::move(containerWindow));
        trackWindow(mRuntime->mContainerWindow, makeContainerWindowSettingValues());
        mRuntime->mGuiModeStates[GM_Container] = GuiModeState({ mRuntime->mContainerWindow, mRuntime->mInventoryWindow });

        auto hud = std::make_unique<HUD>(mRuntime->mCustomMarkers, mRuntime->mDragAndDrop.get(), mRuntime->mLocalMapRender.get());
        if (mMenuAssets && mMenuAssets->mCreateView)
            hud->initViews(mMenuAssets->mCreateView, *mResourceSystem->getVFS());
        mRuntime->mHud = hud.get();
        mRuntime->mWindows.push_back(std::move(hud));

        mRuntime->mToolTips = std::make_unique<ToolTips>();

        auto scrollWindow = std::make_unique<ScrollWindow>();
        mRuntime->mScrollWindow = scrollWindow.get();
        mRuntime->mWindows.push_back(std::move(scrollWindow));
        mRuntime->mGuiModeStates[GM_Scroll] = GuiModeState(mRuntime->mScrollWindow);

        auto bookWindow = std::make_unique<BookWindow>();
        mRuntime->mBookWindow = bookWindow.get();
        mRuntime->mWindows.push_back(std::move(bookWindow));
        mRuntime->mGuiModeStates[GM_Book] = GuiModeState(mRuntime->mBookWindow);

        auto countDialog = menus && mMenuAssets->mCreateCountDialog
            ? mMenuAssets->mCreateCountDialog(menus)
            : std::make_unique<ClassicCountDialog>();
        mRuntime->mCountDialog = countDialog.get();
        mRuntime->mWindows.push_back(std::move(countDialog));

        auto settingsWindow = std::make_unique<SettingsWindow>(mCfgMgr);
        mRuntime->mSettingsWindow = settingsWindow.get();
        mRuntime->mWindows.push_back(std::move(settingsWindow));
        trackWindow(mRuntime->mSettingsWindow, makeSettingsWindowSettingValues());

        auto confirmationDialog = std::make_unique<ConfirmationDialog>(menus);
        mRuntime->mConfirmationDialog = confirmationDialog.get();
        mRuntime->mWindows.push_back(std::move(confirmationDialog));
        if (mMenuAssets && mMenuAssets->mPauseOverMenu)
        {
            // Settings opened from Pause can ask their own question. Do
            // not replace the outstanding offer or its purchase callback.
            auto service = std::make_unique<ConfirmationDialog>(menus);
            service->mPauseOverDialog = true;
            mRuntime->mServiceConfirmation = service.get();
            mRuntime->mWindows.push_back(std::move(service));
        }

        auto alchemyWindow = std::make_unique<AlchemyWindow>();
        trackWindow(alchemyWindow.get(), makeAlchemyWindowSettingValues());
        mRuntime->mGuiModeStates[GM_Alchemy] = GuiModeState(alchemyWindow.get());
        mRuntime->mWindows.push_back(std::move(alchemyWindow));

        auto quickKeysMenu = std::make_unique<QuickKeysMenu>(mGameWindows.mQuickKeys);
        mRuntime->mQuickKeysMenu = quickKeysMenu.get();
        mRuntime->mWindows.push_back(std::move(quickKeysMenu));
        if (mRuntime->mPlayerMenu)
        {
            mRuntime->mPlayerMenu->connectShortcuts(*mRuntime->mQuickKeysMenu);
            mRuntime->mGuiModeStates[GM_QuickKeysMenu] = GuiModeState(mRuntime->mPlayerMenu);
        }
        else
            mRuntime->mGuiModeStates[GM_QuickKeysMenu] = GuiModeState(mRuntime->mQuickKeysMenu);

        auto levelupDialog = std::make_unique<LevelupDialog>(mGameWindows.mLevelup);
        mRuntime->mGuiModeStates[GM_Levelup] = GuiModeState(levelupDialog.get());
        mRuntime->mWindows.push_back(std::move(levelupDialog));

        auto waitDialog = std::make_unique<WaitDialog>(mGameWindows.mRest);
        mRuntime->mWaitDialog = waitDialog.get();
        mRuntime->mWindows.push_back(std::move(waitDialog));
        mRuntime->mGuiModeStates[GM_Rest] = GuiModeState({ mRuntime->mWaitDialog->getProgressBar(), mRuntime->mWaitDialog });

        auto spellCreationDialog = std::make_unique<SpellCreationDialog>();
        mRuntime->mGuiModeStates[GM_SpellCreation] = GuiModeState(spellCreationDialog.get());
        mRuntime->mWindows.push_back(std::move(spellCreationDialog));

        auto enchantingDialog = std::make_unique<EnchantingDialog>();
        mRuntime->mGuiModeStates[GM_Enchanting] = GuiModeState(enchantingDialog.get());
        mRuntime->mWindows.push_back(std::move(enchantingDialog));

        auto trainingWindow = std::make_unique<TrainingWindow>();
        mRuntime->mGuiModeStates[GM_Training] = GuiModeState({ trainingWindow->getProgressBar(), trainingWindow.get() });
        mRuntime->mWindows.push_back(std::move(trainingWindow));

        auto merchantRepair = std::make_unique<MerchantRepair>();
        mRuntime->mGuiModeStates[GM_MerchantRepair] = GuiModeState(merchantRepair.get());
        mRuntime->mWindows.push_back(std::move(merchantRepair));

        auto repair = std::make_unique<Repair>();
        mRuntime->mGuiModeStates[GM_Repair] = GuiModeState(repair.get());
        mRuntime->mWindows.push_back(std::move(repair));

        mRuntime->mSoulgemDialog = std::make_unique<SoulgemDialog>(mRuntime->mMessageBoxManager.get());

        auto companionWindow
            = std::make_unique<CompanionWindow>(*mRuntime->mDragAndDrop, *mRuntime->mItemTransfer, mRuntime->mMessageBoxManager.get());
        trackWindow(companionWindow.get(), makeCompanionWindowSettingValues());
        mRuntime->mGuiModeStates[GM_Companion] = GuiModeState({ mRuntime->mInventoryWindow, companionWindow.get() });
        mRuntime->mWindows.push_back(std::move(companionWindow));

        auto jailScreen = std::make_unique<JailScreen>();
        mRuntime->mJailScreen = jailScreen.get();
        mRuntime->mWindows.push_back(std::move(jailScreen));
        mRuntime->mGuiModeStates[GM_Jail] = GuiModeState(mRuntime->mJailScreen);

        std::string werewolfFaderTex = "textures\\werewolfoverlay.dds";
        if (mResourceSystem->getVFS()->exists(werewolfFaderTex))
        {
            auto werewolfFader = std::make_unique<ScreenFader>(werewolfFaderTex);
            mRuntime->mWerewolfFader = werewolfFader.get();
            mRuntime->mWindows.push_back(std::move(werewolfFader));
        }
        auto blindnessFader = std::make_unique<ScreenFader>("black");
        mRuntime->mBlindnessFader = blindnessFader.get();
        mRuntime->mWindows.push_back(std::move(blindnessFader));

        // fall back to player_hit_01.dds if bm_player_hit_01.dds is not available
        std::string hitFaderTexture = "textures\\bm_player_hit_01.dds";
        const std::string hitFaderLayout = "openmw_screen_fader_hit.layout";
        MyGUI::FloatCoord hitFaderCoord(0, 0, 1, 1);
        if (!mResourceSystem->getVFS()->exists(hitFaderTexture))
        {
            hitFaderTexture = "textures\\player_hit_01.dds";
            hitFaderCoord = MyGUI::FloatCoord(0.2f, 0.25f, 0.6f, 0.5f);
        }
        auto hitFader = std::make_unique<ScreenFader>(hitFaderTexture, hitFaderLayout, hitFaderCoord);
        mRuntime->mHitFader = hitFader.get();
        mRuntime->mWindows.push_back(std::move(hitFader));

        auto screenFader = std::make_unique<ScreenFader>("black");
        mRuntime->mScreenFader = screenFader.get();
        mRuntime->mWindows.push_back(std::move(screenFader));

        auto debugWindow = std::make_unique<DebugWindow>();
        mRuntime->mDebugWindow = debugWindow.get();
        mRuntime->mWindows.push_back(std::move(debugWindow));
        trackWindow(mRuntime->mDebugWindow, makeDebugWindowSettingValues());

        auto postProcessorHud = std::make_unique<PostProcessorHud>(mCfgMgr);
        mRuntime->mPostProcessorHud = postProcessorHud.get();
        mRuntime->mWindows.push_back(std::move(postProcessorHud));
        trackWindow(mRuntime->mPostProcessorHud, makePostprocessorWindowSettingValues());

        auto controllerButtonsOverlay = std::make_unique<ControllerButtonsOverlay>();
        mRuntime->mControllerButtonsOverlay = controllerButtonsOverlay.get();
        mRuntime->mWindows.push_back(std::move(controllerButtonsOverlay));

        auto inventoryTabsOverlay = std::make_unique<InventoryTabsOverlay>();
        mRuntime->mInventoryTabsOverlay = inventoryTabsOverlay.get();
        mRuntime->mWindows.push_back(std::move(inventoryTabsOverlay));

        if (menus && mMenuAssets->mCreateWindow)
        {
            // These modes have no independent legacy window to adapt.
            for (GuiMode mode : { GM_Persuasion, GM_Name, GM_Race, GM_Birth, GM_Class, GM_ClassPick,
                     GM_ClassGenerate, GM_ClassCreate, GM_Review })
                mRuntime->mGuiModeStates.try_emplace(mode);
            for (auto& [mode, state] : mRuntime->mGuiModeStates)
            {
                if (auto window = mMenuAssets->mCreateWindow(menus, mode, state.mWindows, *mRuntime->mInventoryWindow))
                {
                    state = GuiModeState(window.get());
                    mRuntime->mWindows.push_back(std::move(window));
                }
            }
        }

        mRuntime->mControllerTooltipEnabled = Settings::gui().mControllerTooltips;
        mRuntime->mActiveControllerWindows[GM_Inventory] = mRuntime->mPlayerMenu ? 0 : 1; // Start on Inventory page

        mRuntime->mInputBlocker = MyGUI::Gui::getInstance().createWidget<MyGUI::Widget>(
            {}, 0, 0, w, h, MyGUI::Align::Stretch, "InputBlocker");

        mRuntime->mHud->setVisible(true);

        mRuntime->mCharGen = std::make_unique<CharacterCreation>(mViewer->getSceneData()->asGroup(),
            mResourceSystem, mGameWindows.mIndependentCharacterDialogs);

        updatePinnedWindows();

        // Set up visibility
        updateVisible();

        mRuntime->mStatsWatcher->addListener(mRuntime->mHud);
        mRuntime->mStatsWatcher->addListener(mRuntime->mStatsWindow);
        mRuntime->mStatsWatcher->addListener(mRuntime->mCharGen.get());

        for (auto& window : mRuntime->mWindows)
        {
            std::string_view id = window->getWindowIdForLua();
            if (!id.empty())
                mRuntime->mLuaIdToWindow.emplace(id, window.get());
        }
    }

    void WindowManager::setNewGame(bool newgame)
    {
        requireMutableRuntime();
        if (newgame)
        {
            if (mGameWindows.mScriptedMenuUnlock)
                disallowAll();
            else
                allow(GW_ALL);

            mRuntime->mStatsWatcher->removeListener(mRuntime->mCharGen.get());
            mRuntime->mCharGen = std::make_unique<CharacterCreation>(mViewer->getSceneData()->asGroup(),
                mResourceSystem, mGameWindows.mIndependentCharacterDialogs);
            mRuntime->mStatsWatcher->addListener(mRuntime->mCharGen.get());
        }
        else
            allow(GW_ALL);

        mRuntime->mStatsWatcher->forceUpdate();
    }

    WindowManager::~WindowManager()
    {
        try
        {
            LuaUi::clearGameInterface();
            LuaUi::clearMenuInterface();

            MyGUI::LanguageManager::getInstance().eventRequestTag.clear();
            MyGUI::PointerManager::getInstance().eventChangeMousePointer.clear();
            MyGUI::InputManager::getInstance().eventChangeKeyFocus.clear();
            MyGUI::ClipboardManager::getInstance().eventClipboardChanged.clear();
            MyGUI::ClipboardManager::getInstance().eventClipboardRequested.clear();

            if (mRetainedRuntime) mRetainedRuntime->ownerDestroyed();
            mRuntime.reset();

            mFontLoader.reset();

            MyGUIPlatform::GuiRuntime::beforeShutdown();
            mGui->shutdown();

            mGuiPlatform->shutdown();
        }
        catch (const MyGUI::Exception& e)
        {
            Log(Debug::Error) << "Error in the destructor: " << e.what();
        }
    }

    void WindowManager::setStore(const MWWorld::ESMStore& store)
    {
        mStore = &store;
    }

    void WindowManager::cleanupGarbage()
    {
        // Delete any dialogs which are no longer in use
        mRuntime->mGarbageDialogs.clear();
    }

    void WindowManager::enableScene(bool enable)
    {
        unsigned int disablemask = MWRender::Mask_GUI | MWRender::Mask_PreCompile;
        if (!enable && getCullMask() != disablemask)
        {
            mRuntime->mOldUpdateMask = mViewer->getUpdateVisitor()->getTraversalMask();
            mRuntime->mOldCullMask = getCullMask();
            mViewer->getUpdateVisitor()->setTraversalMask(disablemask);
            setCullMask(disablemask);
        }
        else if (enable && getCullMask() == disablemask)
        {
            mViewer->getUpdateVisitor()->setTraversalMask(mRuntime->mOldUpdateMask);
            setCullMask(mRuntime->mOldCullMask);
        }
    }

    void WindowManager::updateConsoleObjectPtr(const MWWorld::Ptr& currentPtr, const MWWorld::Ptr& newPtr)
    {
        mRuntime->mConsole->updateSelectedObjectPtr(currentPtr, newPtr);
    }

    namespace
    {
        bool keepsSceneColour(const WindowModal* modal)
        {
            const auto* dialog = dynamic_cast<const GameDialog*>(modal);
            return dialog && dialog->mKeepSceneColour;
        }
    }

    void WindowManager::updateVisible()
    {
        bool loading = (getMode() == GM_Loading || getMode() == GM_LoadingWallpaper);

        const auto state = MWBase::Environment::get().getStateManager()->getState();
        const bool mainmenucover = containsMode(GM_MainMenu) && state == MWBase::StateManager::State_NoGame;

        enableScene(!loading && !mainmenucover);

        if (!mRuntime->mMap)
            return; // UI not created yet

        if (mRuntime->mMessageBoxManager && mRuntime->mMessageBoxManager->promptPaused()
            && !containsMode(GM_MainMenu) && !loading && !mRuntime->mShowingBlockingModal
            && mRuntime->mCurrentModals.empty() && state == MWBase::StateManager::State_Running)
            mRuntime->mMessageBoxManager->resumePrompt();

        if (mMenuAssets && mMenuAssets->mMenuTint)
        {
            auto* world = MWBase::Environment::get().getWorldOrNull();
            if (world && world->getRenderingManager())
            {
                auto background = getMode();
                if (background == GM_MainMenu && mRuntime->mGuiModes.size() > 1)
                {
                    const auto previous = mRuntime->mGuiModes[mRuntime->mGuiModes.size() - 2];
                    if (mRuntime->mGuiModeStates[previous].mSuspended)
                        background = previous;
                }
                // The first lock tutorial precedes the lock's sepia effect.
                const bool notice = mRuntime->mMessageBoxManager && mRuntime->mMessageBoxManager->promptPaused();
                if (notice && mRuntime->mGuiModes.size() == 1 && background == GM_MainMenu)
                    background = GM_None;
                const auto tint = mMenuAssets->mMenuTint(background,
                    mRuntime->mShowingBlockingModal && !notice && !isInteractiveMessageBoxActive(), containsMode(GM_Dialogue),
                    mRuntime->mMessageBoxManager && mRuntime->mMessageBoxManager->hasPausablePrompt());
                const auto modeState = mRuntime->mGuiModeStates.find(background);
                const auto* page = modeState != mRuntime->mGuiModeStates.end() && modeState->second.mWindows.size() == 1
                    ? dynamic_cast<const GameWindow*>(modeState->second.mWindows.front())
                    : nullptr;
                const bool keepColour = mainmenucover || (page && page->mKeepSceneColour)
                    || std::any_of(mRuntime->mCurrentModals.begin(), mRuntime->mCurrentModals.end(), keepsSceneColour);
                world->getPostProcessor()->setMenuTint(keepColour ? osg::Vec3f() : tint);
            }
        }

        const auto current = mRuntime->mGuiModeStates.find(getMode());
        const bool standaloneWindow = mMenuAssets && current != mRuntime->mGuiModeStates.end()
            && current->second.mWindows.size() == 1 && dynamic_cast<GameWindow*>(current->second.mWindows.front());
        // Clear removes gameplay notices when returning to the title.
        // The title's Load page still needs short notices for deletion.
        const bool consoleOverlay = isConsoleMode() && mRuntime->mConsole->usesOverlay();
        const bool hideMessages = mRuntime->mShowingBlockingModal || consoleOverlay
            || (containsMode(GM_MainMenu) && state == MWBase::StateManager::State_Ended);
        const bool coveredPage = mRuntime->mPlayerMenu && mRuntime->mPlayerMenu->isVisible()
            && (getMode() == GM_MainMenu || getMode() == GM_Book || getMode() == GM_Scroll)
            && (containsMode(GM_Inventory) || containsMode(GM_Journal));
        const bool hideHud = mMenuAssets
            && (mRuntime->mShowingBlockingModal || (containsMode(GM_MainMenu) && !coveredPage) || consoleOverlay);
        if (mMenuAssets)
        {
            // The bottom strip belongs to the journal page behind the overlay.
            mRuntime->mHud->mMainWidget->setEnabledSilent(!coveredPage);
            mRuntime->mHud->setWorldPrompt(getMode() == GM_None && isInteractiveMessageBoxActive());
        }
        mRuntime->mHud->setVisible(mRuntime->mHudEnabled && !loading && (!standaloneWindow || coveredPage) && !hideHud);
        if (mMenuAssets)
            mRuntime->mMessageBoxManager->setVisible(mRuntime->mHudEnabled && !hideMessages);
        mRuntime->mToolTips->setVisible(mRuntime->mHudEnabled && !loading);

        bool gameMode = !isGuiMode();

        MWBase::Environment::get().getInputManager()->changeInputMode(!gameMode);

        mRuntime->mInputBlocker->setVisible(gameMode);

        if (loading)
            setCursorVisible(mRuntime->mMessageBoxManager && mRuntime->mMessageBoxManager->isInteractiveMessageBox());
        else
            setCursorVisible(!gameMode);

        updateMouseEmulationCursor();

        if (gameMode)
            setKeyFocusWidget(nullptr);

        const bool standalone = mRuntime->mPlayerMenu != nullptr;
        // Icons of forced hidden windows are displayed
        setMinimapVisibility((mRuntime->mAllowed & GW_Map) && (standalone || !mRuntime->mMap->pinned() || (mRuntime->mForceHidden & GW_Map)));
        setWeaponVisibility(
            (mRuntime->mAllowed & GW_Inventory) && (standalone || !mRuntime->mInventoryWindow->pinned() || (mRuntime->mForceHidden & GW_Inventory)));
        setSpellVisibility((mRuntime->mAllowed & GW_Magic) && (standalone || !mRuntime->mSpellWindow->pinned() || (mRuntime->mForceHidden & GW_Magic)));
        setHMSVisibility((mRuntime->mAllowed & GW_Stats) && (standalone || !mRuntime->mStatsWindow->pinned() || (mRuntime->mForceHidden & GW_Stats)));

        mRuntime->mInventoryWindow->setGuiMode(getMode());

        // If in game mode (or interactive messagebox), show the pinned windows
        if (mRuntime->mGuiModes.empty())
        {
            mRuntime->mMap->setVisible(!standalone && mRuntime->mMap->pinned() && !isConsoleMode() && !(mRuntime->mForceHidden & GW_Map) && (mRuntime->mAllowed & GW_Map));
            mRuntime->mStatsWindow->setVisible(
                !standalone && mRuntime->mStatsWindow->pinned() && !isConsoleMode() && !(mRuntime->mForceHidden & GW_Stats) && (mRuntime->mAllowed & GW_Stats));
            mRuntime->mInventoryWindow->setVisible(!standalone && mRuntime->mInventoryWindow->pinned() && !isConsoleMode()
                && !(mRuntime->mForceHidden & GW_Inventory) && (mRuntime->mAllowed & GW_Inventory));
            mRuntime->mSpellWindow->setVisible(
                !standalone && mRuntime->mSpellWindow->pinned() && !isConsoleMode() && !(mRuntime->mForceHidden & GW_Magic) && (mRuntime->mAllowed & GW_Magic));

            if (Settings::gui().mControllerMenus)
            {
                if (mRuntime->mControllerButtonsOverlay)
                    mRuntime->mControllerButtonsOverlay->setVisible(false);
                if (mRuntime->mInventoryTabsOverlay)
                    mRuntime->mInventoryTabsOverlay->setVisible(false);
            }
            return;
        }
        else if (getMode() != GM_Inventory)
        {
            mRuntime->mMap->setVisible(false);
            mRuntime->mStatsWindow->setVisible(false);
            mRuntime->mSpellWindow->setVisible(false);
            mRuntime->mHud->setDrowningBarVisible(false);
            mRuntime->mInventoryWindow->setVisible(
                !standaloneWindow && (getMode() == GM_Container || getMode() == GM_Barter || getMode() == GM_Companion));
        }

        GuiMode mode = mRuntime->mGuiModes.back();

        mRuntime->mInventoryWindow->setTrading(mode == GM_Barter);

        if ((getMode() == GM_Inventory || getMode() == GM_Journal || getMode() == GM_QuickKeysMenu)
            && mRuntime->mPlayerMenu)
        {
            int pages = mRuntime->mAllowed & ~mRuntime->mForceHidden;
            if (mRuntime->mStatsWindow->isDisabledByLua())
                pages &= ~GW_Stats;
            if (mRuntime->mInventoryWindow->isDisabledByLua())
                pages &= ~GW_Inventory;
            if (mRuntime->mSpellWindow->isDisabledByLua())
                pages &= ~GW_Magic;
            if (mRuntime->mMap->isDisabledByLua())
                pages &= ~GW_Map;
            mRuntime->mPlayerMenu->setAllowed(pages);
        }
        else if (getMode() == GM_Inventory)
        {
            // For the inventory mode, compute the effective set of windows to show.
            // This is controlled both by what windows the
            // user has opened/closed (the 'shown' variable) and by what
            // windows we are allowed to show (the 'allowed' var.)
            int eff = mRuntime->mShown & mRuntime->mAllowed & ~mRuntime->mForceHidden;
            mRuntime->mMap->setVisible(eff & GW_Map);
            mRuntime->mInventoryWindow->setVisible(eff & GW_Inventory);
            mRuntime->mSpellWindow->setVisible(eff & GW_Magic);
            mRuntime->mStatsWindow->setVisible(eff & GW_Stats);
        }

        updateControllerButtonsOverlay();

        switch (mode)
        {
            // FIXME: refactor chargen windows to use modes properly (or not use them at all)
            case GM_Name:
            case GM_Race:
            case GM_Class:
            case GM_ClassPick:
            case GM_ClassCreate:
            case GM_Birth:
            case GM_ClassGenerate:
            case GM_Review:
                if (!standaloneWindow)
                    mRuntime->mCharGen->spawnDialog(mode);
                break;
            default:
                break;
        }
    }

    void WindowManager::setDrowningTimeLeft(float time, float maxTime)
    {
        mRuntime->mHud->setDrowningTimeLeft(time, maxTime);
    }

    void WindowManager::removeDialog(std::unique_ptr<Layout>&& dialog)
    {
        if (!dialog)
            return;
        dialog->setVisible(false);
        mRuntime->mGarbageDialogs.push_back(std::move(dialog));
        updateControllerButtonsOverlay();
    }

    void WindowManager::exitCurrentGuiMode()
    {
        if (mRuntime->mDragAndDrop && mRuntime->mDragAndDrop->mIsOnDragAndDrop)
        {
            mRuntime->mDragAndDrop->finish();
            return;
        }

        if (mRuntime->mGuiModes.empty())
            return;

        GuiModeState& state = mRuntime->mGuiModeStates[mRuntime->mGuiModes.back()];
        for (const auto& window : state.mWindows)
        {
            if (!window->exit())
            {
                // unable to exit window, but give access to main menu
                if (!MyGUI::InputManager::getInstance().isModalAny() && getMode() != GM_MainMenu)
                    pushGuiMode(GM_MainMenu);
                return;
            }
        }

        popGuiMode();
    }

    void WindowManager::interactiveMessageBox(
        std::string_view message, const std::vector<std::string>& buttons, bool block, int defaultFocus)
    {
        auto& boxes = *mRuntime->mMessageBoxManager;
        // An item script can leave a non-blocking prompt over the player
        // book, even after killing the player. Keep its answer pending while
        // the pause menu or its save/load confirmation has input focus.
        const bool choice = mMenuAssets && !boxes.promptPaused()
            && (block ? mMenuAssets->mPauseOverChoice && mMenuAssets->mPauseOverChoice(getMode(), buttons.size())
                      : getMode() == GM_Inventory || getMode() == GM_Journal);
        boxes.createInteractiveMessageBox(message, buttons, block, defaultFocus, choice);
        updateVisible();

        if (block)
        {
            const auto pending = [&] {
                if (choice && boxes.promptPaused())
                    return !MWBase::Environment::get().getStateManager()->shouldEndBlockingMenu(
                        boxes.readPressedButton(false));
                return boxes.readPressedButton(false) == -1;
            };
            runBlockingModal(pending, [&](float dt) {
                if (choice && boxes.promptPaused())
                    updateBlockingPause(dt);
                boxes.onFrame(dt);
            });
            boxes.resetInteractiveMessageBox();
            if (choice || (mMenuAssets && getMode() == GM_None))
                updateVisible();
        }
    }

    void WindowManager::updateBlockingPause(float dt)
    {
        for (auto* window : mRuntime->mGuiModeStates[GM_MainMenu].mWindows)
            window->onFrame(dt);
        if (!mRuntime->mCurrentModals.empty())
            mRuntime->mCurrentModals.back()->onFrame(dt);
    }

    void WindowManager::runBlockingModal(
        const std::function<bool()>& pending, const std::function<void(float)>& update)
    {
        auto frameRateLimiter = Misc::makeFrameRateLimiter(MWBase::Environment::get().getFrameRateLimit());
        while (pending() && !MWBase::Environment::get().getStateManager()->hasQuitRequest())
        {
            const float dt
                = std::chrono::duration_cast<std::chrono::duration<float>>(frameRateLimiter.getLastFrameDuration())
                      .count();
            mRuntime->mKeyboardNavigation->onFrame();
            update(dt);
            MWBase::Environment::get().getInputManager()->update(dt, true, false);

            if (!mWindowVisible)
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            else
            {
                mViewer->eventTraversal();
                mViewer->updateTraversal();
                mViewer->renderingTraversals();
            }
            // Advance after rendering because activation interrupted Engine::go in mid-frame.
            mViewer->advance(mViewer->getFrameStamp()->getSimulationTime());
            frameRateLimiter.limit();
        }
    }

    void WindowManager::showBlockingModal(WindowModal& dialog, const std::function<bool()>& pending)
    {
        const bool previous = mRuntime->mShowingBlockingModal;
        mRuntime->mShowingBlockingModal = true;
        try
        {
            dialog.setVisible(true);
            updateVisible();
            auto& boxes = *mRuntime->mMessageBoxManager;
            const auto state = MWBase::Environment::get().getStateManager();
            const auto active = [&] {
                return pending() && !state->shouldEndBlockingMenu(boxes.readPressedButton(false));
            };
            runBlockingModal(active, [&](float dt) {
                if (getMode() == GM_MainMenu)
                {
                    updateBlockingPause(dt);
                    boxes.onFrame(dt);
                    return;
                }
                if (boxes.promptPaused())
                {
                    // Reinstall the lock's modal input first, then place its
                    // tutorial above it. Do not advance either on this frame.
                    dialog.onFrame(0.f);
                    if (boxes.resumePrompt())
                        updateVisible();
                    return;
                }
                if (boxes.showNextNotification())
                    updateVisible();
                if (boxes.isInteractiveMessageBox())
                {
                    // Freeze the underlying interaction until the tutorial
                    // releases focus, including on the dismissal frame.
                    if (!mRuntime->mCurrentModals.empty())
                        mRuntime->mCurrentModals.back()->onFrame(dt);
                    boxes.onFrame(dt);
                    if (!boxes.isInteractiveMessageBox())
                        updateVisible();
                }
                else
                    dialog.onFrame(dt);
            });
        }
        catch (...)
        {
            mRuntime->mShowingBlockingModal = previous;
            dialog.setVisible(false);
            updateVisible();
            throw;
        }
        dialog.setVisible(false);
        mRuntime->mShowingBlockingModal = previous;
        updateVisible();
    }

    void WindowManager::showSubtitle(std::string_view text, float duration, bool fromMenu)
    {
        if (mMenuAssets && mRuntime && mRuntime->mMessageBoxManager)
            mRuntime->mMessageBoxManager->showSubtitle(text, duration, fromMenu);
    }

    void WindowManager::queueHudNotice(std::string text, std::string icon)
    {
        if (mMenuAssets && mRuntime && mRuntime->mMessageBoxManager)
            mRuntime->mMessageBoxManager->queueHudNotice(std::move(text), std::move(icon));
    }

    void WindowManager::queueGameNotification(GameNotification notice)
    {
        if (mRuntime && mRuntime->mMessageBoxManager)
            mRuntime->mMessageBoxManager->queueNotification(std::move(notice));
    }

    void WindowManager::showHudEvent(HudEventKind kind, std::string text)
    {
        if (mMenuAssets)
            queueHudNotice(std::move(text), {});
        else if (mRuntime && mRuntime->mHud)
            mRuntime->mHud->addEvent(kind, std::move(text));
    }

    void WindowManager::messageBox(std::string_view message, enum MWGui::ShowInDialogueMode showInDialogueMode)
    {
        if (getMode() == GM_Dialogue && showInDialogueMode != MWGui::ShowInDialogueMode_Never)
        {
            MyGUI::UString text = MyGUI::LanguageManager::getInstance().replaceTags(MyGUI::UString(message));
            if (mRuntime->mDialogueWindow->isVisible())
                mRuntime->mDialogueWindow->addMessageBox(text);
            else
                mRuntime->mMessageBoxManager->createMessageBox(text.asUTF8());
        }
        else if (showInDialogueMode != MWGui::ShowInDialogueMode_Only)
        {
            // A fast save can finish while the original request is still
            // visible. Do not put a second copy of the same label below it.
            if (auto it = mMenuLabels.find("Interface:Autosaving"); it != mMenuLabels.end() && it->second == message)
                for (const auto& box : mRuntime->mMessageBoxManager->getActiveMessageBoxes())
                    if (box->getMessage() == message)
                        return;
            mRuntime->mMessageBoxManager->createMessageBox(message);
        }
    }

    void WindowManager::scheduleMessageBox(std::string message, enum MWGui::ShowInDialogueMode showInDialogueMode)
    {
        mRuntime->mScheduledMessageBoxes.lock()->emplace_back(std::move(message), showInDialogueMode);
    }

    void WindowManager::staticMessageBox(std::string_view message)
    {
        mRuntime->mMessageBoxManager->createMessageBox(message, true);
    }

    void WindowManager::removeStaticMessageBox()
    {
        mRuntime->mMessageBoxManager->removeStaticMessageBox();
    }

    int WindowManager::readPressedButton()
    {
        return mRuntime->mMessageBoxManager->readPressedButton();
    }

    std::string_view WindowManager::getGameSettingString(std::string_view id, std::string_view defaultValue)
    {
        if (auto it = mMenuLabels.find(id); it != mMenuLabels.end())
            return it->second;
        const ESM::GameSetting* setting = mStore->get<ESM::GameSetting>().search(id);

        if (setting && setting->mValue.getType() == ESM::VT_String)
            return setting->mValue.getString();

        return defaultValue;
    }

    void WindowManager::updateMap()
    {
        if (!mRuntime->mLocalMapRender)
            return;

        MWWorld::ConstPtr player = MWMechanics::getPlayer();

        osg::Vec3f playerPosition = player.getRefData().getPosition().asVec3();
        osg::Quat playerOrientation(-player.getRefData().getPosition().rot[2], osg::Vec3(0, 0, 1));

        osg::Vec3f playerdirection;
        int x, y;
        float u, v;
        mRuntime->mLocalMapRender->updatePlayer(playerPosition, playerOrientation, u, v, x, y, playerdirection);

        if (!player.getCell()->isExterior())
        {
            setActiveMap(*player.getCell()->getCell());
        }
        // else: need to know the current grid center, call setActiveMap from changeCell

        mRuntime->mMap->setPlayerDir(playerdirection.x(), playerdirection.y());
        mRuntime->mMap->setPlayerPos(x, y, u, v);
        mRuntime->mHud->setPlayerDir(playerdirection.x(), playerdirection.y());
        mRuntime->mHud->setPlayerPos(x, y, u, v);
    }

    WindowBase* WindowManager::getActiveControllerWindow()
    {
        if (!mRuntime->mCurrentModals.empty())
            return mRuntime->mCurrentModals.back();

        if (mRuntime->mWindows.empty())
            return nullptr;

        if (isSettingsWindowVisible())
            return mRuntime->mSettingsWindow;

        if (!mRuntime->mGuiModes.empty())
        {
            GuiMode mode = mRuntime->mGuiModes.back();
            GuiModeState& state = mRuntime->mGuiModeStates[mode];
            if (state.mWindows.empty())
                return nullptr;

            size_t activeIndex = std::clamp<size_t>(mRuntime->mActiveControllerWindows[mode], 0, state.mWindows.size() - 1);

            // If the active window is no longer visible, find the next visible window.
            if (!state.mWindows[activeIndex]->isVisible())
                cycleActiveControllerWindow(true);

            return state.mWindows[activeIndex];
        }

        return nullptr;
    }

    void WindowManager::cycleActiveControllerWindow(bool next)
    {
        if (mRuntime->mGuiModes.empty())
            return;

        GuiMode mode = mRuntime->mGuiModes.back();
        if ((mode == GM_Inventory || mode == GM_Journal || mode == GM_QuickKeysMenu) && mRuntime->mPlayerMenu)
        {
            if (mRuntime->mCurrentModals.empty())
                mRuntime->mPlayerMenu->cycle(next);
            return;
        }
        // A profile can present several pages inside a single window.
        // Deliver the trigger edge to that window, including when the
        // profile enables controller menus independently of the GUI setting.
        if (mMenuAssets && mRuntime->mCurrentModals.empty() && !isConsoleMode())
        {
            const auto it = mRuntime->mGuiModeStates.find(mode);
            if (it != mRuntime->mGuiModeStates.end() && it->second.mWindows.size() == 1)
            {
                if (auto* window = dynamic_cast<GameWindow*>(it->second.mWindows.front());
                    window && window->isVisible())
                {
                    window->cycle(next);
                    return;
                }
            }
        }
        if (!Settings::gui().mControllerMenus)
            return;
        size_t winCount = mRuntime->mGuiModeStates[mode].mWindows.size();

        size_t activeIndex = 0;
        if (winCount > 1)
        {
            // Find next/previous visible window
            activeIndex = mRuntime->mActiveControllerWindows[mode];
            int delta = next ? 1 : -1;

            for (size_t i = 0; i < winCount; ++i)
            {
                activeIndex = wrap(activeIndex, winCount, delta);
                if (mRuntime->mGuiModeStates[mode].mWindows[activeIndex]->isVisible())
                    break;
            }
        }

        if (mRuntime->mActiveControllerWindows[mode] != activeIndex)
            setActiveControllerWindow(mode, activeIndex);
    }

    void WindowManager::reapplyActiveControllerWindow()
    {
        if (!Settings::gui().mControllerMenus || mRuntime->mGuiModes.empty())
            return;

        const GuiMode mode = mRuntime->mGuiModes.back();
        size_t winCount = mRuntime->mGuiModeStates[mode].mWindows.size();

        for (size_t i = 0; i < winCount; i++)
        {
            // Set active window last so inactive windows don't stomp on changes it makes, e.g. to tooltips.
            if (i != mRuntime->mActiveControllerWindows[mode])
                mRuntime->mGuiModeStates[mode].mWindows[i]->setActiveControllerWindow(false);
        }
        if (winCount > 0)
            mRuntime->mGuiModeStates[mode].mWindows[mRuntime->mActiveControllerWindows[mode]]->setActiveControllerWindow(true);
    }

    void WindowManager::setActiveControllerWindow(GuiMode mode, size_t activeIndex)
    {
        if (!Settings::gui().mControllerMenus)
            return;

        size_t winCount = mRuntime->mGuiModeStates[mode].mWindows.size();
        if (winCount == 0)
            return;

        activeIndex = std::clamp<size_t>(activeIndex, 0, winCount - 1);
        mRuntime->mActiveControllerWindows[mode] = activeIndex;

        reapplyActiveControllerWindow();

        MWBase::Environment::get().getInputManager()->setGamepadGuiCursorEnabled(
            mRuntime->mGuiModeStates[mode].mWindows[activeIndex]->isGamepadCursorAllowed());

        WindowBase* activeWindow = mRuntime->mGuiModeStates[mode].mWindows[activeIndex];
        if (activeWindow->isVisible())
            MyGUI::LayerManager::getInstance().upLayerItem(activeWindow->mMainWidget);

        updateControllerButtonsOverlay();
        setCursorActive(false);

        if (winCount > 1)
            playSound(ESM::RefId::stringRefId("Menu Size"));
    }

    void WindowManager::update(float frameDuration)
    {
        requireMutableRuntime();
        if (mRuntime->mLoadingScreen)
            mRuntime->mLoadingScreen->onFrame(frameDuration);
        handleScheduledMessageBoxes();

        bool gameRunning
            = MWBase::Environment::get().getStateManager()->getState() != MWBase::StateManager::State_NoGame;

        if (gameRunning)
            updateMap();

        if (!mRuntime->mGuiModes.empty())
        {
            GuiModeState& state = mRuntime->mGuiModeStates[mRuntime->mGuiModes.back()];
            for (WindowBase* window : state.mWindows)
                window->onFrame(frameDuration);
        }
        else
        {
            // update pinned windows if visible
            for (WindowBase* window : mRuntime->mGuiModeStates[GM_Inventory].mWindows)
                if (window->isVisible())
                    window->onFrame(frameDuration);
        }

        // Tutorial stages raised by a MenuMode script need to appear while
        // their target is still on screen. Do not interrupt an active drag,
        // conversation, loading screen or nested prompt.
        const auto mode = getMode();
        const bool tutorialMenu = mMenuAssets && (mode == GM_Inventory || mode == GM_Journal
            || mode == GM_Class || mode == GM_ClassGenerate || mode == GM_ClassPick
            || mode == GM_Persuasion || mode == GM_Alchemy);
        if (mRuntime->mMessageBoxManager && (!isGuiMode() || (tutorialMenu && !isConsoleMode()
                && !isPostProcessorHudVisible() && !mRuntime->mShowingBlockingModal
                && !(mRuntime->mDragAndDrop && mRuntime->mDragAndDrop->mIsOnDragAndDrop)))
            && mRuntime->mCurrentModals.empty()
            && MWBase::Environment::get().getStateManager()->getState() == MWBase::StateManager::State_Running
            && mRuntime->mMessageBoxManager->showNextNotification())
            updateVisible();

        // Make sure message boxes are always in front
        // This is an awful workaround for a series of awfully interwoven issues that couldn't be worked around
        // in a better way because of an impressive number of even more awfully interwoven issues.
        if (mRuntime->mMessageBoxManager && mRuntime->mMessageBoxManager->isInteractiveMessageBox()
            && mRuntime->mCurrentModals.back() != mRuntime->mMessageBoxManager->getInteractiveMessageBox())
        {
            std::vector<WindowModal*>::iterator found = std::find(
                mRuntime->mCurrentModals.begin(), mRuntime->mCurrentModals.end(), mRuntime->mMessageBoxManager->getInteractiveMessageBox());
            if (found != mRuntime->mCurrentModals.end())
            {
                WindowModal* msgbox = *found;
                std::swap(*found, mRuntime->mCurrentModals.back());
                MyGUI::InputManager::getInstance().addWidgetModal(msgbox->mMainWidget);
                mRuntime->mKeyboardNavigation->setModalWindow(msgbox->mMainWidget);
                mRuntime->mKeyboardNavigation->setDefaultFocus(msgbox->mMainWidget, msgbox->getDefaultKeyFocus());
            }
        }

        if (!mRuntime->mCurrentModals.empty())
            mRuntime->mCurrentModals.back()->onFrame(frameDuration);

        mRuntime->mKeyboardNavigation->onFrame();

        if (auto& boxes = mRuntime->mMessageBoxManager)
        {
            // An in-world prompt can close without popping a GUI mode.
            const bool coveringHud = mMenuAssets && boxes->isInteractiveMessageBox();
            boxes->onFrame(frameDuration);
            if (coveringHud && !boxes->isInteractiveMessageBox())
                updateVisible();
        }

        mRuntime->mToolTips->onFrame(frameDuration);

        if (mRuntime->mLocalMapRender)
            mRuntime->mLocalMapRender->cleanupCameras();

        mRuntime->mDebugWindow->onFrame(frameDuration);

        if (isConsoleMode())
            mRuntime->mConsole->onFrame(frameDuration);

        if (isSettingsWindowVisible())
            mRuntime->mSettingsWindow->onFrame(frameDuration);

        if (mRuntime->mControllerButtonsOverlay && mRuntime->mControllerButtonsOverlay->isVisible())
            mRuntime->mControllerButtonsOverlay->onFrame(frameDuration);

        if (mRuntime->mInventoryTabsOverlay && mRuntime->mInventoryTabsOverlay->isVisible())
            mRuntime->mInventoryTabsOverlay->onFrame(frameDuration);

        updateMouseEmulationCursor();

        if (!gameRunning)
            return;

        // We should display message about crime only once per frame, even if there are several crimes.
        // Otherwise we will get message spam when stealing several items via Take All button.
        const MWWorld::Ptr player = MWMechanics::getPlayer();
        const MWWorld::Class& playerCls = player.getClass();
        int currentBounty = playerCls.getNpcStats(player).getBounty();
        if (currentBounty != mRuntime->mPlayerBounty)
        {
            if (mRuntime->mPlayerBounty >= 0 && currentBounty > mRuntime->mPlayerBounty)
            {
                auto& world = *MWBase::Environment::get().getWorld();
                if (const auto* rules = presentationRules(world); rules && rules->mCrimeMessage)
                {
                    auto message = rules->mCrimeMessage(world, currentBounty);
                    if (!message.empty())
                        showHudEvent(HudEventKind::Loss, std::move(message));
                }
                else
                    messageBox("#{sCrimeMessage}");
            }

            mRuntime->mPlayerBounty = currentBounty;
        }

        MWBase::LuaManager::ActorControls* playerControls
            = MWBase::Environment::get().getLuaManager()->getActorControls(player);
        // A greeting can pause movement mid-stride and give the player heavy items.
        // Held controls in menus must not append a warning to dialogue every frame.
        const bool triedToMove = !isGuiMode() && playerControls
            && (playerControls->mMovement != 0 || playerControls->mSideMovement != 0 || playerControls->mJump);
        if (mRuntime->mMessageBoxManager && triedToMove && playerCls.getEncumbrance(player) > playerCls.getCapacity(player))
        {
            const std::string_view message = mGameWindows.mEncumbranceMessage;
            const auto& msgboxs = mRuntime->mMessageBoxManager->getActiveMessageBoxes();
            auto it
                = std::find_if(msgboxs.begin(), msgboxs.end(), [message](const std::unique_ptr<MWGui::MessageBox>& msgbox) {
                      return msgbox->getMessage() == message;
                  });

            // if an overencumbered messagebox is already present, reset its expiry timer,
            // otherwise create a new one.
            if (it != msgboxs.end())
                (*it)->mCurrentTime = 0;
            else
                messageBox(message);
        }

        mRuntime->mDragAndDrop->onFrame();

        if (auto* journal = getGameJournal(); journal && (mRuntime->mQuestObjectiveRefresh -= frameDuration) <= 0.f)
        {
            mRuntime->mQuestObjectiveRefresh = 0.2f;
            const auto objective = journal->refreshObjective();
            mRuntime->mHud->setQuestObjective(objective);
            mRuntime->mMap->setQuestObjective(objective);
        }
        mRuntime->mHud->onFrame(frameDuration);

        mRuntime->mPostProcessorHud->onFrame(frameDuration);

        if (mRuntime->mCharGen)
            mRuntime->mCharGen->onFrame(frameDuration);

        updateActivatedQuickKey();

        mRuntime->mStatsWatcher->update();

        cleanupGarbage();
    }

    void WindowManager::changeCell(const MWWorld::CellStore* cell)
    {
        mRuntime->mMap->requestMapRender(cell);

        std::string name{ MWBase::Environment::get().getWorld()->getCellName(cell) };

        mRuntime->mMap->setCellName(name);
        mRuntime->mHud->setCellName(name);
        auto cellCommon = cell->getCell();

        if (cellCommon->isExterior())
        {
            mRuntime->mMap->selectGlobalMapForExterior(*cellCommon);
            if (!cellCommon->getNameId().empty())
                mRuntime->mMap->addVisitedLocation(name, cellCommon->getGridX(), cellCommon->getGridY());

            mRuntime->mMap->cellExplored(cellCommon->getGridX(), cellCommon->getGridY());
        }
        else
        {
            osg::Vec3f worldPos;
            if (!MWBase::Environment::get().getWorld()->findInteriorPositionInWorldSpace(cell, worldPos))
                worldPos = MWBase::Environment::get().getWorld()->getPlayer().getLastKnownExteriorPosition();
            else
                MWBase::Environment::get().getWorld()->getPlayer().setLastKnownExteriorPosition(worldPos);
            mRuntime->mMap->setGlobalMapPlayerPosition(worldPos.x(), worldPos.y());
        }
        setActiveMap(*cellCommon);
    }

    void WindowManager::setActiveMap(const MWWorld::Cell& cell)
    {
        mRuntime->mMap->setActiveCell(cell);
        mRuntime->mHud->setActiveCell(cell);
    }

    void WindowManager::setDrowningBarVisibility(bool visible)
    {
        mRuntime->mHud->setDrowningBarVisible(visible);
    }

    void WindowManager::setHMSVisibility(bool visible)
    {
        mRuntime->mHud->setHmsVisible(visible);
    }

    void WindowManager::setMinimapVisibility(bool visible)
    {
        mRuntime->mHud->setMinimapVisible(visible);
    }

    bool WindowManager::toggleFogOfWar()
    {
        mRuntime->mMap->toggleFogOfWar();
        return mRuntime->mHud->toggleFogOfWar();
    }

    void WindowManager::setFocusObject(const MWWorld::Ptr& focus)
    {
        mRuntime->mToolTips->setFocusObject(focus);

        const int showOwned = Settings::game().mShowOwned;
        if (mRuntime->mHud && (mMenuAssets || showOwned == 2 || showOwned == 3))
        {
            bool owned = mRuntime->mToolTips->checkOwned();
            mRuntime->mHud->setCrosshairOwned(owned);
        }
    }

    void WindowManager::setFocusObjectScreenCoords(float x, float y)
    {
        mRuntime->mToolTips->setFocusObjectScreenCoords(x, y);
    }

    bool WindowManager::toggleFullHelp()
    {
        return mRuntime->mToolTips->toggleFullHelp();
    }

    bool WindowManager::getFullHelp() const
    {
        return mRuntime->mToolTips->getFullHelp();
    }

    void WindowManager::setWeaponVisibility(bool visible)
    {
        mRuntime->mHud->setWeapVisible(visible);
    }

    void WindowManager::setSpellVisibility(bool visible)
    {
        mRuntime->mHud->setSpellVisible(visible);
        mRuntime->mHud->setEffectVisible(visible);
    }

    void WindowManager::setSneakVisibility(bool visible)
    {
        mRuntime->mHud->setSneakVisible(visible);
    }

    void WindowManager::setDragDrop(bool dragDrop)
    {
        mRuntime->mToolTips->setEnabled(!dragDrop);
        MWBase::Environment::get().getInputManager()->setDragDrop(dragDrop);
    }

    void WindowManager::setCursorVisible(bool visible)
    {
        mRuntime->mCursorVisible = visible;
    }

    void WindowManager::setCursorActive(bool active)
    {
        mRuntime->mCursorActive = active;
    }

    void WindowManager::onRetrieveTag(const MyGUI::UString& tag, MyGUI::UString& result)
    {
        std::string_view tagView = tag;

        constexpr std::string_view myGuiPrefix = "setting=";

        constexpr std::string_view tokenToFind = "sCell=";

        if (tagView.starts_with(myGuiPrefix))
        {
            tagView = tagView.substr(myGuiPrefix.length());
            const size_t commaPos = tagView.find(',');
            if (commaPos == std::string_view::npos)
                throw std::runtime_error("Invalid setting tag (expected comma): " + std::string(tagView));

            std::string_view settingSection = tagView.substr(0, commaPos);
            std::string_view settingTag = tagView.substr(commaPos + 1, tagView.length());

            result = Settings::get<MyGUI::Colour>(settingSection, settingTag).get().print();
        }
        else if (tagView.starts_with(tokenToFind))
        {
            std::string_view cellName = mTranslationDataStorage.translateCellName(tagView.substr(tokenToFind.length()));
            result.assign(cellName.data(), cellName.size());
            result = MyGUI::TextIterator::toTagsString(result);
        }
        else if (auto it = mMenuLabels.find(tagView); it != mMenuLabels.end())
            result = it->second;
        else if (Gui::replaceTag(tagView, result))
        {
            return;
        }
        else
        {
            std::vector<std::string> split;
            Misc::StringUtils::split(tagView, split, ":");

            L10n::Manager& l10nManager = *MWBase::Environment::get().getL10nManager();

            // If a key has a "Context:KeyName" format, use YAML to translate data
            if (split.size() == 2)
            {
                result = l10nManager.getContext(split[0])->formatMessage(split[1], {}, {});
                return;
            }

            // If not, treat is as GMST name from legacy localization
            if (!mStore)
            {
                Log(Debug::Error) << "Error: WindowManager::onRetrieveTag: no Store set up yet, can not replace '"
                                  << tagView << "'";
                result.assign(tagView.data(), tagView.size());
                return;
            }
            const ESM::GameSetting* setting = mStore->get<ESM::GameSetting>().search(tagView);

            if (setting && setting->mValue.getType() == ESM::VT_String)
                result = setting->mValue.getString();
            else
            {
                const auto labels = mGameWindows.mInterfaceLabels;
                if (MWBase::Environment::get().getWorldOrNull() && std::ranges::find(labels, tagView) != labels.end())
                {
                    result = l10nManager.getMessage("Interface", tagView.substr(1));
                    return;
                }
                result.assign(tagView.data(), tagView.size());
            }
        }
    }

    void WindowManager::processChangedSettings(const Settings::CategorySettingVector& changed)
    {
        bool changeRes = false;
        for (const auto& setting : changed)
        {
            if (setting.first == "GUI" && setting.second == "menu transparency")
                setMenuTransparency(Settings::gui().mMenuTransparency);
            else if (setting.first == "Video"
                && (setting.second == "resolution x" || setting.second == "resolution y"
                    || setting.second == "window mode" || setting.second == "window border"))
                changeRes = true;

            else if (setting.first == "Video" && setting.second == "vsync mode")
                mVideoWrapper->setSyncToVBlank(Settings::video().mVsyncMode);
            else if (setting.first == "Video" && (setting.second == "gamma" || setting.second == "contrast"))
                mVideoWrapper->setGammaContrast(Settings::video().mGamma, Settings::video().mContrast);
        }

        if (changeRes)
        {
            mVideoWrapper->setVideoMode(Settings::video().mResolutionX, Settings::video().mResolutionY,
                Settings::video().mWindowMode, Settings::video().mWindowBorder);
        }
    }

    void WindowManager::windowResized(int x, int y)
    {
        Settings::video().mResolutionX.set(x);
        Settings::video().mResolutionY.set(y);

        // We only want to process changes to window-size related settings.
        Settings::CategorySettingVector filter = { { "Video", "resolution x" }, { "Video", "resolution y" } };

        // If the HUD has not been initialised, the World singleton will not be available.
        if (mRuntime->mHud)
        {
            MWBase::Environment::get().getWorld()->processChangedSettings(Settings::Manager::getPendingChanges(filter));
        }

        Settings::Manager::resetPendingChanges(filter);

        mGuiPlatform->getRenderManagerPtr()->setViewSize(x, y);
        if (mMenuAssets && mMenuAssets->mCursor.mScale)
            setMenuCursor(*mCursorManager, *mResourceSystem->getImageManager(), mMenuAssets->mCursor, x, y);

        // scaled size
        const MyGUI::IntSize& viewSize = MyGUI::RenderManager::getInstance().getViewSize();
        x = viewSize.width;
        y = viewSize.height;

        sizeVideo(x, y);

        if (!mRuntime->mHud)
            return; // UI not initialized yet

        for (const auto& [window, settings] : mRuntime->mTrackedWindows)
        {
            const WindowRectSettingValues& rect = settings.mIsMaximized ? settings.mMaximized : settings.mRegular;
            window->setPosition(MyGUI::IntPoint(static_cast<int>(rect.mX * x), static_cast<int>(rect.mY * y)));
            window->setSize(MyGUI::IntSize(static_cast<int>(rect.mW * x), static_cast<int>(rect.mH * y)));

            WindowBase::clampWindowCoordinates(window);
        }

        for (const auto& window : mRuntime->mWindows)
            window->onResChange(x, y);

        // Interactive messages and nested menu dialogs can be owned by the
        // invoking window or message manager, outside the window registry.
        if (mMenuAssets)
            for (auto* modal : mRuntime->mCurrentModals)
                if (std::ranges::none_of(mRuntime->mWindows, [=](const auto& window) { return window.get() == modal; }))
                    modal->onResChange(x, y);

        // Re-apply any controller-specific window changes.
        reapplyActiveControllerWindow();

        MWBase::Environment::get().getLuaManager()->viewportResized(x, y);

        // TODO: check if any windows are now off-screen and move them back if so
    }

    bool WindowManager::isWindowVisible() const
    {
        return mWindowVisible;
    }

    void WindowManager::windowVisibilityChange(bool visible)
    {
        mWindowVisible = visible;
    }

    void WindowManager::windowClosed()
    {
        MWBase::Environment::get().getStateManager()->requestQuit();
    }

    void WindowManager::onCursorChange(std::string_view name)
    {
        if (!mMenuAssets || !mMenuAssets->mCursor.mScale)
            mCursorManager->cursorChanged(name);
    }

    void WindowManager::pushGuiMode(GuiMode mode)
    {
        pushGuiMode(mode, MWWorld::Ptr());
    }

    void WindowManager::pushGuiMode(GuiMode mode, const MWWorld::Ptr& arg)
    {
        pushGuiMode(mode, arg, false);
    }

    void WindowManager::forceLootMode(const MWWorld::Ptr& ptr)
    {
        pushGuiMode(MWGui::GM_Container, ptr, true);
    }

    void WindowManager::pushGuiMode(GuiMode mode, const MWWorld::Ptr& arg, bool force)
    {
        if (mode == GM_Inventory && mRuntime->mAllowed == GW_None)
            return;

        if (mRuntime->mGuiModes.empty() || mRuntime->mGuiModes.back() != mode)
        {
            if (mode == GM_MainMenu && mMenuAssets && mRuntime->mMessageBoxManager && !mRuntime->mCurrentModals.empty())
            {
                auto& boxes = *mRuntime->mMessageBoxManager;
                const auto* notice = boxes.getInteractiveMessageBox();
                if (notice && notice->canPause() && !notice->mMarkedToDelete && mRuntime->mCurrentModals.back() == notice)
                {
                    if (mRuntime->mShowingBlockingModal && mRuntime->mCurrentModals.size() > 1)
                    {
                        auto* parent = mRuntime->mCurrentModals[mRuntime->mCurrentModals.size() - 2];
                        if (auto* dialog = dynamic_cast<GameDialog*>(parent))
                            dialog->suspendForPause();
                    }
                    boxes.suspendPrompt();
                }
            }
            // If this mode already exists somewhere in the stack, just bring it to the front.
            if (std::find(mRuntime->mGuiModes.begin(), mRuntime->mGuiModes.end(), mode) != mRuntime->mGuiModes.end())
            {
                mRuntime->mGuiModes.erase(std::find(mRuntime->mGuiModes.begin(), mRuntime->mGuiModes.end(), mode));
            }

            if (!mRuntime->mGuiModes.empty())
            {
                const auto previous = mRuntime->mGuiModes.back();
                auto& state = mRuntime->mGuiModeStates[previous];
                const bool reading = mRuntime->mPlayerMenu && (mode == GM_Book || mode == GM_Scroll)
                    && (previous == GM_Inventory || previous == GM_Journal);
                // A tutorial can overlay a menu whose own Escape binding
                // normally backs out (for example, picking a class).
                const bool paused = mode == GM_MainMenu && mMenuAssets
                    && ((mMenuAssets->mPauseOverMenu && mMenuAssets->mPauseOverMenu(previous))
                        || (mRuntime->mMessageBoxManager && mRuntime->mMessageBoxManager->promptPaused()));
                if (reading || paused)
                {
                    auto* dialog = paused && !mRuntime->mCurrentModals.empty()
                        ? dynamic_cast<GameDialog*>(mRuntime->mCurrentModals.back())
                        : nullptr;
                    state.suspend(dialog && dialog->mPauseOverDialog ? dialog : nullptr);
                    mRuntime->mKeyboardNavigation->saveFocus(previous);
                }
                else
                {
                    mRuntime->mKeyboardNavigation->saveFocus(previous);
                    state.update(false);
                }
            }
            mRuntime->mGuiModes.push_back(mode);

            mRuntime->mGuiModeStates[mode].update(true);
        }
        if (force)
            mRuntime->mContainerWindow->treatNextOpenAsLoot();

        MyGUI::Widget* initialFocus = nullptr;
        try
        {
            for (WindowBase* window : mRuntime->mGuiModeStates[mode].mWindows)
            {
                window->setPtr(arg);
                if (auto* page = dynamic_cast<GameWindow*>(window))
                    initialFocus = page->getDefaultKeyFocus();
            }
        }
        catch (...)
        {
            popGuiMode();
            throw;
        }

        // A newly bound service may have different actions from the last
        // visit. Returning from Pause still restores the suspended focus.
        if (initialFocus)
            setKeyFocusWidget(initialFocus);
        else
            mRuntime->mKeyboardNavigation->restoreFocus(mode);

        updateVisible();
        MWBase::Environment::get().getLuaManager()->uiModeChanged(arg);

        if (Settings::gui().mControllerMenus)
        {
            if ((mode == GM_Inventory || mode == GM_Journal || mode == GM_QuickKeysMenu) && mRuntime->mPlayerMenu)
                setActiveControllerWindow(mode, 0);
            else if (mode == GM_Container)
            {
                // Ensure controller focus is on container when entering container mode.
                setActiveControllerWindow(mode, 0);
            }
            else
            {
                // Activate first visible window. This needs to be called after updateVisible.
                if (mRuntime->mActiveControllerWindows[mode] != 0)
                    mRuntime->mActiveControllerWindows[mode] = mRuntime->mActiveControllerWindows[mode] - 1;
                cycleActiveControllerWindow(true);
            }
        }
    }

    void WindowManager::setCullMask(uint32_t mask)
    {
        mViewer->getCamera()->setCullMask(mask);

        // We could check whether stereo is enabled here, but these methods are
        // trivial and have no effect in mono or multiview so just call them regardless.
        mViewer->getCamera()->setCullMaskLeft(mask);
        mViewer->getCamera()->setCullMaskRight(mask);
    }

    uint32_t WindowManager::getCullMask()
    {
        return mViewer->getCamera()->getCullMask();
    }

    void WindowManager::popGuiMode(bool forceExit)
    {
        if (mRuntime->mDragAndDrop && mRuntime->mDragAndDrop->mIsOnDragAndDrop)
        {
            mRuntime->mDragAndDrop->finish();
        }

        if (!mRuntime->mGuiModes.empty())
        {
            const GuiMode mode = mRuntime->mGuiModes.back();
            if (forceExit)
            {
                GuiModeState& state = mRuntime->mGuiModeStates[mode];
                for (const auto& window : state.mWindows)
                    window->exit();
            }
            mRuntime->mKeyboardNavigation->saveFocus(mode);
            if (containsMode(mode))
            {
                mRuntime->mGuiModes.pop_back();
                mRuntime->mGuiModeStates[mode].update(false);
                MWBase::Environment::get().getLuaManager()->uiModeChanged(MWWorld::Ptr());
            }
        }

        if (!mRuntime->mGuiModes.empty())
        {
            const GuiMode mode = mRuntime->mGuiModes.back();
            mRuntime->mGuiModeStates[mode].update(true);
            if (mRuntime->mCurrentModals.empty() || !mMenuAssets)
                mRuntime->mKeyboardNavigation->restoreFocus(mode);
        }

        updateVisible();

        // To make sure that console window get focus again
        if (mRuntime->mConsole && mRuntime->mConsole->isVisible())
            mRuntime->mConsole->onOpen();

        if (Settings::gui().mControllerMenus)
        {
            if (mRuntime->mGuiModes.empty())
            {
                setControllerTooltipVisible(false);
                // When all windows are hidden, reset tooltip visibility to user's preference.
                mRuntime->mControllerTooltipEnabled = Settings::gui().mControllerTooltips;
            }
            else
                reapplyActiveControllerWindow();
        }
    }

    void WindowManager::removeGuiMode(GuiMode mode)
    {
        if (!mRuntime->mGuiModes.empty() && mRuntime->mGuiModes.back() == mode)
        {
            popGuiMode();
            return;
        }

        std::vector<GuiMode>::iterator it = mRuntime->mGuiModes.begin();
        while (it != mRuntime->mGuiModes.end())
        {
            if (*it == mode)
                it = mRuntime->mGuiModes.erase(it);
            else
                ++it;
        }

        // A script may remove the page underneath Pause without resuming it.
        if (auto state = mRuntime->mGuiModeStates.find(mode);
            state != mRuntime->mGuiModeStates.end() && state->second.mSuspended)
            state->second.update(false);
        updateVisible();
        MWBase::Environment::get().getLuaManager()->uiModeChanged(MWWorld::Ptr());
    }

    void WindowManager::goToJail(int days)
    {
        pushGuiMode(MWGui::GM_Jail);
        mRuntime->mJailScreen->goToJail(days);
    }

    void WindowManager::setSelectedSpell(const ESM::RefId& spellId, int successChancePercent)
    {
        mRuntime->mSelectedSpell = spellId;
        mRuntime->mSelectedEnchantItem = MWWorld::Ptr();
        mRuntime->mHud->setSelectedSpell(spellId, successChancePercent);

        mRuntime->mSpellWindow->setTitle(mGameWindows.mSpellName
            ? mGameWindows.mSpellName(*mStore, spellId)
            : mStore->get<ESM::Spell>().find(spellId)->mName);
    }

    void WindowManager::setSelectedEnchantItem(const MWWorld::Ptr& item)
    {
        int chargePercent;
        if (mGameWindows.mItemCharge)
            chargePercent = mGameWindows.mItemCharge(*mStore, item);
        else
        {
            const auto* ench = mStore->get<ESM::Enchantment>().find(item.getClass().getEnchantment(item));
            chargePercent = static_cast<int>(item.getCellRef().getNormalizedEnchantmentCharge(*ench) * 100);
        }
        mRuntime->mSelectedEnchantItem = item;
        mRuntime->mSelectedSpell = ESM::RefId();
        mRuntime->mHud->setSelectedEnchantItem(item, chargePercent);
        mRuntime->mSpellWindow->setTitle(item.getClass().getName(item));
    }

    const MWWorld::Ptr& WindowManager::getSelectedEnchantItem() const
    {
        return mRuntime->mSelectedEnchantItem;
    }

    void WindowManager::setSelectedWeapon(const MWWorld::Ptr& item)
    {
        mRuntime->mSelectedWeapon = item;
        int durabilityPercent = 100;
        if (item.getClass().hasItemHealth(item))
        {
            durabilityPercent = static_cast<int>(item.getClass().getItemNormalizedHealth(item) * 100);
        }
        mRuntime->mHud->setSelectedWeapon(item, durabilityPercent);
        mRuntime->mInventoryWindow->setTitle(item.getClass().getName(item));
    }

    const MWWorld::Ptr& WindowManager::getSelectedWeapon() const
    {
        return mRuntime->mSelectedWeapon;
    }

    void WindowManager::unsetSelectedSpell()
    {
        mRuntime->mSelectedSpell = ESM::RefId();
        mRuntime->mSelectedEnchantItem = MWWorld::Ptr();
        mRuntime->mHud->unsetSelectedSpell();

        MWWorld::Player* player = &MWBase::Environment::get().getWorld()->getPlayer();
        if (player->getDrawState() == MWMechanics::DrawState::Spell)
            player->setDrawState(MWMechanics::DrawState::Nothing);

        mRuntime->mSpellWindow->setTitle("#{Interface:None}");
    }

    void WindowManager::unsetSelectedWeapon()
    {
        mRuntime->mSelectedWeapon = MWWorld::Ptr();
        mRuntime->mHud->unsetSelectedWeapon();
        mRuntime->mInventoryWindow->setTitle("#{sSkillHandtohand}");
    }

    void WindowManager::getMousePosition(int& x, int& y)
    {
        const MyGUI::IntPoint& pos = MyGUI::InputManager::getInstance().getMousePosition();
        x = pos.left;
        y = pos.top;
    }

    void WindowManager::getMousePosition(float& x, float& y)
    {
        const MyGUI::IntPoint& pos = MyGUI::InputManager::getInstance().getMousePosition();
        x = static_cast<float>(pos.left);
        y = static_cast<float>(pos.top);
        const MyGUI::IntSize& viewSize = MyGUI::RenderManager::getInstance().getViewSize();
        x /= viewSize.width;
        y /= viewSize.height;
    }

    bool WindowManager::getWorldMouseOver()
    {
        return mRuntime->mHud->getWorldMouseOver();
    }

    float WindowManager::getScalingFactor() const
    {
        return mScalingFactor;
    }

    void WindowManager::executeInConsole(const std::filesystem::path& path)
    {
        mRuntime->mConsole->executeFile(path);
    }

    std::vector<MWGui::WindowBase*> WindowManager::getGuiModeWindows(GuiMode mode)
    {
        if (const auto it = mRuntime->mGuiModeStates.find(mode); it != mRuntime->mGuiModeStates.end())
            return it->second.mWindows;
        return {};
    }
    MWGui::InventoryWindow* WindowManager::getInventoryWindow()
    {
        return mRuntime->mInventoryWindow;
    }
    MWGui::CountDialog* WindowManager::getCountDialog()
    {
        return mRuntime->mCountDialog;
    }
    MWGui::ConfirmationDialog* WindowManager::getConfirmationDialog()
    {
        if (mRuntime->mServiceConfirmation && mMenuAssets->mPauseOverMenu(getMode()))
            return mRuntime->mServiceConfirmation;
        return mRuntime->mConfirmationDialog;
    }
    MWGui::HUD* WindowManager::getHud()
    {
        return mRuntime->mHud;
    }
    MWGui::TradeWindow* WindowManager::getTradeWindow()
    {
        return mRuntime->mTradeWindow;
    }
    MWGui::PostProcessorHud* WindowManager::getPostProcessorHud()
    {
        return mRuntime->mPostProcessorHud;
    }

    void WindowManager::useItem(const MWWorld::Ptr& item, bool bypassBeastRestrictions)
    {
        if (mRuntime->mInventoryWindow)
            mRuntime->mInventoryWindow->useItem(item, bypassBeastRestrictions);
    }

    bool WindowManager::isAllowed(GuiWindow wnd) const
    {
        return (mRuntime->mAllowed & wnd) != 0;
    }

    void WindowManager::allow(GuiWindow wnd)
    {
        mRuntime->mAllowed = (GuiWindow)(mRuntime->mAllowed | wnd);

        if (wnd & GW_Inventory)
        {
            mRuntime->mBookWindow->setInventoryAllowed(true);
            mRuntime->mScrollWindow->setInventoryAllowed(true);
        }

        updateVisible();
    }

    void WindowManager::disallowAll()
    {
        mRuntime->mAllowed = GW_None;
        mRuntime->mRestAllowed = false;

        mRuntime->mBookWindow->setInventoryAllowed(false);
        mRuntime->mScrollWindow->setInventoryAllowed(false);

        updateVisible();
    }

    void WindowManager::toggleVisible(GuiWindow wnd)
    {
        if (getMode() != GM_Inventory && !(mRuntime->mPlayerMenu && getMode() == GM_Journal))
            return;

        if (mRuntime->mPlayerMenu)
        {
            mRuntime->mPlayerMenu->select(wnd);
            return;
        }
        if (Settings::SettingValue<bool>* const hidden = findHiddenSetting(wnd))
            hidden->set(!hidden->get());

        mRuntime->mShown = (GuiWindow)(mRuntime->mShown ^ wnd);
        updateVisible();
    }

    void WindowManager::forceHide(GuiWindow wnd)
    {
        mRuntime->mForceHidden = (GuiWindow)(mRuntime->mForceHidden | wnd);
        updateVisible();
    }

    void WindowManager::unsetForceHide(GuiWindow wnd)
    {
        mRuntime->mForceHidden = (GuiWindow)(mRuntime->mForceHidden & ~wnd);
        updateVisible();
    }

    bool WindowManager::isGuiMode() const
    {
        return !mRuntime->mGuiModes.empty() || isConsoleMode() || isPostProcessorHudVisible()
            || isInteractiveMessageBoxActive() || mRuntime->mShowingBlockingModal;
    }

    bool WindowManager::isConsoleMode() const
    {
        return mRuntime->mConsole && mRuntime->mConsole->isVisible();
    }

    bool WindowManager::isPostProcessorHudVisible() const
    {
        return mRuntime->mPostProcessorHud && mRuntime->mPostProcessorHud->isVisible();
    }

    bool WindowManager::isSettingsWindowVisible() const
    {
        return mRuntime->mSettingsWindow && mRuntime->mSettingsWindow->isVisible();
    }

    bool WindowManager::isInteractiveMessageBoxActive() const
    {
        return mRuntime->mMessageBoxManager && mRuntime->mMessageBoxManager->isInteractiveMessageBox();
    }

    MWGui::GuiMode WindowManager::getMode() const
    {
        if (mRuntime->mGuiModes.empty())
            return GM_None;
        return mRuntime->mGuiModes.back();
    }

    void WindowManager::disallowMouse()
    {
        mRuntime->mInputBlocker->setVisible(true);
    }

    void WindowManager::allowMouse()
    {
        mRuntime->mInputBlocker->setVisible(!isGuiMode());
    }

    void WindowManager::notifyInputActionBound()
    {
        allowMouse();
        if (!mRuntime->mCurrentModals.empty())
            if (auto* modal = dynamic_cast<GameDialog*>(mRuntime->mCurrentModals.back()); modal && modal->mBindingChanged)
            {
                modal->mBindingChanged();
                return;
            }
        mRuntime->mSettingsWindow->updateControlsBox();
    }

    bool WindowManager::containsMode(GuiMode mode) const
    {
        if (mRuntime->mGuiModes.empty())
            return false;

        return std::find(mRuntime->mGuiModes.begin(), mRuntime->mGuiModes.end(), mode) != mRuntime->mGuiModes.end();
    }

    void WindowManager::showCrosshair(bool show)
    {
        if (mRuntime->mHud)
            mRuntime->mHud->setCrosshairVisible(show && Settings::hud().mCrosshair);
    }

    void WindowManager::updateActivatedQuickKey()
    {
        mRuntime->mQuickKeysMenu->updateActivatedQuickKey();
    }

    void WindowManager::activateQuickKey(int index)
    {
        mRuntime->mQuickKeysMenu->activateQuickKey(index);
    }

    bool WindowManager::setHudVisibility(bool show)
    {
        mRuntime->mHudEnabled = show;
        updateVisible();
        mRuntime->mMessageBoxManager->setVisible(mRuntime->mHudEnabled);
        return mRuntime->mHudEnabled;
    }

    bool WindowManager::getRestEnabled()
    {
        if (!mRuntime->mRestAllowed
            && (!mGameWindows.mRestRequiresChargen
                || MWBase::Environment::get().getWorld()->getGlobalFloat(MWWorld::Globals::sCharGenState) == -1))
            mRuntime->mRestAllowed = true;
        return mRuntime->mRestAllowed;
    }

    bool WindowManager::getPlayerSleeping()
    {
        return mRuntime->mWaitDialog->getSleeping();
    }

    bool WindowManager::isResting() const
    {
        return mRuntime->mWaitDialog && mRuntime->mWaitDialog->isResting();
    }

    void WindowManager::wakeUpPlayer()
    {
        mRuntime->mWaitDialog->wakeUp();
    }

    void WindowManager::addVisitedLocation(const std::string& name, int x, int y)
    {
        mRuntime->mMap->addVisitedLocation(name, x, y);
    }

    const Translation::Storage& WindowManager::getTranslationDataStorage() const
    {
        return mTranslationDataStorage;
    }

    void WindowManager::changePointer(const std::string& name)
    {
        MyGUI::PointerManager::getInstance().setPointer(name);
        onCursorChange(name);
    }

    void WindowManager::showSoulgemDialog(MWWorld::Ptr item)
    {
        mRuntime->mSoulgemDialog->show(item);
        updateVisible();
    }

    void WindowManager::updatePlayer()
    {
        mRuntime->mInventoryWindow->updatePlayer();

        const MWWorld::Ptr player = MWMechanics::getPlayer();
        if (player.getClass().getNpcStats(player).isWerewolf())
        {
            setWerewolfOverlay(true);
            forceHide((GuiWindow)(MWGui::GW_Inventory | MWGui::GW_Magic));
        }
    }

    // Remove this wrapper once onKeyFocusChanged call is rendered unnecessary
    void WindowManager::setKeyFocusWidget(MyGUI::Widget* widget)
    {
        MyGUI::InputManager::getInstance().setKeyFocusWidget(widget);
        onKeyFocusChanged(widget);
    }

    void WindowManager::onKeyFocusChanged(MyGUI::Widget* widget)
    {
        bool capturesInput = false;
        if (widget)
        {
            LuaUi::WidgetExtension* luaWidget = dynamic_cast<LuaUi::WidgetExtension*>(widget);
            if (luaWidget)
                capturesInput = luaWidget->isTextInput();
            else
                capturesInput = widget->castType<MyGUI::EditBox>(false);
        }

        // The SDL_IsTextInputActive() check helps to avoid duplicate calls in SDL2.
        // This may no longer be required when switching to SDL3 where the function
        // has also been renamed to SDL_TextInputActive() and returns bool instead
        // of SDL_bool.

        const bool inputActive = SDL_IsTextInputActive() == SDL_TRUE;
        if (capturesInput == inputActive)
            return;

        if (capturesInput)
            SDL_StartTextInput();
        else
            SDL_StopTextInput();
    }

    void WindowManager::setEnemy(const MWWorld::Ptr& enemy)
    {
        mRuntime->mHud->setEnemy(enemy);
    }

    std::size_t WindowManager::getMessagesCount() const
    {
        std::size_t count = 0;
        if (mRuntime->mMessageBoxManager)
            count = mRuntime->mMessageBoxManager->getMessagesCount();

        return count;
    }

    Loading::Listener* WindowManager::getLoadingScreen()
    {
        return mRuntime->mLoadingScreen;
    }

    bool WindowManager::getCursorVisible()
    {
        return mRuntime->mCursorVisible && mRuntime->mCursorActive;
    }

    void WindowManager::updateMouseEmulationCursor()
    {
        if (!mRuntime->mHud)
            return;

        bool mouseEmulation = MWBase::Environment::get().getInputManager()->joystickLastUsed()
            && MWBase::Environment::get().getInputManager()->isGamepadGuiCursorEnabled();

        bool showCursor = mouseEmulation && Settings::hud().mMouseEmulationCursor && getCursorVisible();
        mRuntime->mHud->setMouseEmulationCursorVisible(showCursor);

        if (showCursor)
        {
            MyGUI::IntPoint pos = MyGUI::InputManager::getInstance().getMousePosition();
            mRuntime->mHud->setMouseEmulationCursorPosition(pos.left, pos.top);
        }
    }

    void WindowManager::trackWindow(Layout* layout, const WindowSettingValues& settings)
    {
        MyGUI::IntSize viewSize = MyGUI::RenderManager::getInstance().getViewSize();

        const WindowRectSettingValues& rect = settings.mIsMaximized ? settings.mMaximized : settings.mRegular;

        MyGUI::Window* window = layout->mMainWidget->castType<MyGUI::Window>();
        window->setPosition(
            MyGUI::IntPoint(static_cast<int>(rect.mX * viewSize.width), static_cast<int>(rect.mY * viewSize.height)));
        window->setSize(
            MyGUI::IntSize(static_cast<int>(rect.mW * viewSize.width), static_cast<int>(rect.mH * viewSize.height)));

        window->eventWindowChangeCoord += MyGUI::newDelegate(this, &WindowManager::onWindowChangeCoord);
        WindowBase::clampWindowCoordinates(window);

        mRuntime->mTrackedWindows.emplace(window, settings);
    }

    void WindowManager::toggleMaximized(Layout* layout)
    {
        MyGUI::Window* window = layout->mMainWidget->castType<MyGUI::Window>();
        const auto it = mRuntime->mTrackedWindows.find(window);
        if (it == mRuntime->mTrackedWindows.end())
            return;

        const WindowSettingValues& settings = it->second;
        const WindowRectSettingValues& rect = settings.mIsMaximized ? settings.mRegular : settings.mMaximized;

        MyGUI::IntSize viewSize = MyGUI::RenderManager::getInstance().getViewSize();
        const int x = static_cast<int>(rect.mX * viewSize.width);
        const int y = static_cast<int>(rect.mY * viewSize.height);
        const int w = static_cast<int>(rect.mW * viewSize.width);
        const int h = static_cast<int>(rect.mH * viewSize.height);
        window->setCoord(x, y, w, h);

        settings.mIsMaximized.set(!settings.mIsMaximized.get());
    }

    void WindowManager::onWindowChangeCoord(MyGUI::Window* window)
    {
        if (!mRuntime || mRetiringRuntime) return;
        // If using controller menus, don't persist changes to size of the stats or magic
        // windows.
        if (Settings::gui().mControllerMenus
            && ((mRuntime->mStatsWindow && window == mRuntime->mStatsWindow->mMainWidget->castType<MyGUI::Window>())
                || (mRuntime->mSpellWindow && window == mRuntime->mSpellWindow->mMainWidget->castType<MyGUI::Window>())))
            return;

        const auto it = mRuntime->mTrackedWindows.find(window);
        if (it == mRuntime->mTrackedWindows.end())
            return;

        WindowBase::clampWindowCoordinates(window);

        const WindowSettingValues& settings = it->second;

        MyGUI::IntSize viewSize = MyGUI::RenderManager::getInstance().getViewSize();
        settings.mRegular.mX.set(window->getPosition().left / static_cast<float>(viewSize.width));
        settings.mRegular.mY.set(window->getPosition().top / static_cast<float>(viewSize.height));
        settings.mRegular.mW.set(window->getSize().width / static_cast<float>(viewSize.width));
        settings.mRegular.mH.set(window->getSize().height / static_cast<float>(viewSize.height));

        settings.mIsMaximized.set(false);
    }

    void WindowManager::clear()
    {
        requireMutableRuntime();
        mRuntime->mPlayerBounty = -1;

        for (const auto& window : mRuntime->mWindows)
        {
            window->clear();
            window->setDisabledByLua(false);
        }

        if (mRuntime->mLocalMapRender)
            mRuntime->mLocalMapRender->clear();

        mRuntime->mMessageBoxManager->clear();

        mRuntime->mToolTips->clear();

        mRuntime->mSelectedSpell = ESM::RefId();
        mRuntime->mCustomMarkers.clear();

        mRuntime->mForceHidden = GW_None;
        mRuntime->mRestAllowed = true;

        while (!mRuntime->mGuiModes.empty())
            popGuiMode();

        updateVisible();
    }

    void WindowManager::write(ESM::ESMWriter& writer, Loading::Listener& progress)
    {
        mRuntime->mMap->write(writer, progress);

        mRuntime->mQuickKeysMenu->write(writer);

        if (const auto* journal = getGameJournal())
            journal->write(writer);

        if (!mRuntime->mSelectedSpell.empty())
        {
            writer.startRecord(ESM::REC_ASPL);
            writer.writeHNRefId("ID__", mRuntime->mSelectedSpell);
            writer.endRecord(ESM::REC_ASPL);
        }

        for (const auto& [_, marker] : mRuntime->mCustomMarkers)
        {
            writer.startRecord(ESM::REC_MARK);
            marker.save(writer);
            writer.endRecord(ESM::REC_MARK);
        }
    }

    std::function<void()> WindowManager::prepareGlobalMap(const ESM::GlobalMap& map)
    {
        return mRuntime->mMap->prepareGlobalMap(map);
    }

    void WindowManager::readRecord(ESM::ESMReader& reader, uint32_t type)
    {
        if (type == ESM::REC_GMAP)
            mRuntime->mMap->readRecord(reader, type);
        else if (type == ESM::REC_KEYS)
            mRuntime->mQuickKeysMenu->readRecord(reader, type);
        else if (type == ESM::REC_ASPL)
        {
            reader.getSubNameIs("ID__");
            ESM::RefId spell = reader.getRefId();
            if (mGameWindows.mHasSpell ? mGameWindows.mHasSpell(*mStore, spell)
                                      : mStore->get<ESM::Spell>().search(spell) != nullptr)
                mRuntime->mSelectedSpell = spell;
        }
        else if (type == ESM::REC_MARK)
        {
            ESM::CustomMarker marker;
            marker.load(reader);
            mRuntime->mCustomMarkers.addMarker(marker, false);
        }
        else if (auto* journal = getGameJournal())
            journal->readRecord(reader, type);
    }

    GameJournal* WindowManager::getGameJournal() const
    {
        return mRuntime && mRuntime->mPlayerMenu ? &mRuntime->mPlayerMenu->journal() : nullptr;
    }

    size_t WindowManager::countSavedGameRecords() const
    {
        const auto* journal = getGameJournal();
        return 1 // Global map
            + 1 // QuickKeysMenu
            + mRuntime->mCustomMarkers.size() + (!mRuntime->mSelectedSpell.empty() ? 1 : 0)
            + (journal ? journal->countSavedGameRecords() : 0);
    }

    bool WindowManager::isSavingAllowed() const
    {
        return !mRuntime->mShowingBlockingModal && !MyGUI::InputManager::getInstance().isModalAny()
            && !(mRuntime->mMessageBoxManager && mRuntime->mMessageBoxManager->promptPaused())
            && !isConsoleMode()
            // TODO: remove this, once we have properly serialized the state of open windows
            && (!isGuiMode() || (mRuntime->mGuiModes.size() == 1 && (getMode() == GM_MainMenu || getMode() == GM_Rest)));
    }

    void WindowManager::playVideo(std::string_view name, bool allowSkipping, bool overrideSounds)
    {
        requireMutableRuntime();
        struct Activity
        {
            bool& mFlag;
            Activity(bool& flag) : mFlag(flag) { mFlag = true; }
            ~Activity() { mFlag = false; }
        } activity(mPlayingVideo);

        mRuntime->mVideoWidget->playVideo("video\\" + std::string{ name });

        mRuntime->mVideoWidget->eventKeyButtonPressed.clear();
        mRuntime->mVideoBackground->eventKeyButtonPressed.clear();
        if (allowSkipping)
        {
            mRuntime->mVideoWidget->eventKeyButtonPressed += MyGUI::newDelegate(this, &WindowManager::onVideoKeyPressed);
            mRuntime->mVideoBackground->eventKeyButtonPressed += MyGUI::newDelegate(this, &WindowManager::onVideoKeyPressed);
        }

        enableScene(false);

        MyGUI::IntSize screenSize = MyGUI::RenderManager::getInstance().getViewSize();
        sizeVideo(screenSize.width, screenSize.height);

        MyGUI::Widget* oldKeyFocus = MyGUI::InputManager::getInstance().getKeyFocusWidget();
        setKeyFocusWidget(mRuntime->mVideoWidget);

        mRuntime->mVideoBackground->setVisible(true);

        if (mRuntime->mInputBlocker)
            mRuntime->mInputBlocker->setVisible(false);

        bool cursorWasVisible = mRuntime->mCursorVisible;
        setCursorVisible(false);

        if (overrideSounds && mRuntime->mVideoWidget->hasAudioStream())
            MWBase::Environment::get().getSoundManager()->pauseSounds(
                MWSound::VideoPlayback, ~MWSound::Type::Movie & MWSound::Type::Mask);

        Misc::FrameRateLimiter frameRateLimiter
            = Misc::makeFrameRateLimiter(MWBase::Environment::get().getFrameRateLimit());
        while (mRuntime->mVideoWidget->update() && !MWBase::Environment::get().getStateManager()->hasQuitRequest())
        {
            const float dt
                = std::chrono::duration_cast<std::chrono::duration<float>>(frameRateLimiter.getLastFrameDuration())
                      .count();

            MWBase::Environment::get().getInputManager()->update(dt, true, false);

            if (!mWindowVisible)
            {
                mRuntime->mVideoWidget->pause();
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            else
            {
                if (mRuntime->mVideoWidget->isPaused())
                    mRuntime->mVideoWidget->resume();

                mRuntime->mVideoWidget->commitFrame();

                mViewer->eventTraversal();
                mViewer->updateTraversal();
                mViewer->renderingTraversals();
            }
            // at the time this function is called we are in the middle of a frame,
            // so out of order calls are necessary to get a correct frameNumber for the next frame.
            // refer to the advance() and frame() order in Engine::go()
            mViewer->advance(mViewer->getFrameStamp()->getSimulationTime());

            frameRateLimiter.limit();
        }
        mRuntime->mVideoWidget->stop();

        MWBase::Environment::get().getSoundManager()->resumeSounds(MWSound::VideoPlayback);

        setKeyFocusWidget(oldKeyFocus);

        setCursorVisible(cursorWasVisible);

        // Restore normal rendering
        updateVisible();

        mRuntime->mVideoBackground->setVisible(false);
    }

    void WindowManager::sizeVideo(int screenWidth, int screenHeight)
    {
        // Use black bars to correct aspect ratio
        mRuntime->mVideoBackground->setSize(screenWidth, screenHeight);
        mRuntime->mVideoWidget->autoResize(Settings::gui().mStretchMenuBackground);
    }

    void WindowManager::exitCurrentModal()
    {
        if (!mRuntime->mCurrentModals.empty())
        {
            WindowModal* window = mRuntime->mCurrentModals.back();
            if (!window->exit())
                return;
            window->setVisible(false);
            updateControllerButtonsOverlay();
        }
    }

    void WindowManager::addCurrentModal(WindowModal* input)
    {
        if (mRuntime->mCurrentModals.empty())
            mRuntime->mKeyboardNavigation->saveFocus(getMode());

        mRuntime->mCurrentModals.push_back(input);
        mRuntime->mKeyboardNavigation->restoreFocus(-1);

        mRuntime->mKeyboardNavigation->setModalWindow(input->mMainWidget, mMenuAssets != nullptr);
        mRuntime->mKeyboardNavigation->setDefaultFocus(input->mMainWidget, input->getDefaultKeyFocus());

        if (keepsSceneColour(input))
            updateVisible();
        updateControllerButtonsOverlay();
    }

    void WindowManager::removeCurrentModal(WindowModal* input)
    {
        // Runtime destruction closes interactive message boxes after reset()
        // has released the selected runtime. There is no surviving modal stack
        // or keyboard focus to update in that case.
        if (!mRuntime)
            return;

        // A script can close an editor while its owner is under Pause.
        // It already gave up modal input when suspended.
        if (mMenuAssets)
        {
            for (auto& [mode, state] : mRuntime->mGuiModeStates)
            {
                if (state.mSuspendedDialog == input)
                {
                    state.mSuspendedDialog = nullptr;
                    MyGUI::LayerManager::getInstance().attachToLayerNode("Modal", input->mMainWidget);
                    input->mMainWidget->setEnabledSilent(true);
                    return;
                }
            }
        }

        if (!mRuntime->mCurrentModals.empty())
        {
            if (input == mRuntime->mCurrentModals.back())
            {
                mRuntime->mCurrentModals.pop_back();
                mRuntime->mKeyboardNavigation->saveFocus(-1);
            }
            else
            {
                auto found = std::find(mRuntime->mCurrentModals.begin(), mRuntime->mCurrentModals.end(), input);
                if (found != mRuntime->mCurrentModals.end())
                    mRuntime->mCurrentModals.erase(found);
                else
                    Log(Debug::Warning) << "Warning: can't find modal window " << input;
            }
        }
        if (mRuntime->mCurrentModals.empty())
        {
            mRuntime->mKeyboardNavigation->setModalWindow(nullptr);
            mRuntime->mKeyboardNavigation->restoreFocus(getMode());
        }
        else
            mRuntime->mKeyboardNavigation->setModalWindow(mRuntime->mCurrentModals.back()->mMainWidget);
        if (keepsSceneColour(input))
            updateVisible();
    }

    void WindowManager::onVideoKeyPressed(MyGUI::Widget* /*sender*/, MyGUI::KeyCode key, MyGUI::Char value)
    {
        if (key == MyGUI::KeyCode::Escape)
            mRuntime->mVideoWidget->stop();
    }

    void WindowManager::updatePinnedWindows()
    {
        if (Settings::gui().mControllerMenus)
        {
            // In controller mode, don't hide any menus and only allow pinning the map.
            mRuntime->mInventoryWindow->setPinned(false);
            mRuntime->mMap->setPinned(Settings::windows().mMapPin);
            mRuntime->mSpellWindow->setPinned(false);
            mRuntime->mStatsWindow->setPinned(false);
            return;
        }

        mRuntime->mInventoryWindow->setPinned(Settings::windows().mInventoryPin);
        if (Settings::windows().mInventoryHidden)
            mRuntime->mShown = (GuiWindow)(mRuntime->mShown ^ GW_Inventory);

        mRuntime->mMap->setPinned(Settings::windows().mMapPin);
        if (Settings::windows().mMapHidden)
            mRuntime->mShown = (GuiWindow)(mRuntime->mShown ^ GW_Map);

        mRuntime->mSpellWindow->setPinned(Settings::windows().mSpellsPin);
        if (Settings::windows().mSpellsHidden)
            mRuntime->mShown = (GuiWindow)(mRuntime->mShown ^ GW_Magic);

        mRuntime->mStatsWindow->setPinned(Settings::windows().mStatsPin);
        if (Settings::windows().mStatsHidden)
            mRuntime->mShown = (GuiWindow)(mRuntime->mShown ^ GW_Stats);
    }

    void WindowManager::pinWindow(GuiWindow window)
    {
        switch (window)
        {
            case GW_Inventory:
                mRuntime->mInventoryWindow->setPinned(true);
                break;
            case GW_Map:
                mRuntime->mMap->setPinned(true);
                break;
            case GW_Magic:
                mRuntime->mSpellWindow->setPinned(true);
                break;
            case GW_Stats:
                mRuntime->mStatsWindow->setPinned(true);
                break;
            default:
                break;
        }

        updateVisible();
    }

    void WindowManager::fadeScreenIn(const float time, bool clearQueue, float delay)
    {
        if (clearQueue)
            mRuntime->mScreenFader->clearQueue();
        mRuntime->mScreenFader->fadeOut(time, delay);
    }

    void WindowManager::fadeScreenOut(const float time, bool clearQueue, float delay)
    {
        if (clearQueue)
            mRuntime->mScreenFader->clearQueue();
        mRuntime->mScreenFader->fadeIn(time, delay);
    }

    void WindowManager::fadeScreenTo(const int percent, const float time, bool clearQueue, float delay)
    {
        if (clearQueue)
            mRuntime->mScreenFader->clearQueue();
        mRuntime->mScreenFader->fadeTo(percent, time, delay);
    }

    void WindowManager::setBlindness(const int percent)
    {
        mRuntime->mBlindnessFader->notifyAlphaChanged(percent / 100.f);
    }

    void WindowManager::activateHitOverlay(bool interrupt)
    {
        if (!Settings::gui().mHitFader)
            return;

        if (!interrupt && !mRuntime->mHitFader->isEmpty())
            return;

        mRuntime->mHitFader->clearQueue();
        mRuntime->mHitFader->fadeTo(100, 0.0f);
        mRuntime->mHitFader->fadeTo(0, 0.5f);
    }

    void WindowManager::setWerewolfOverlay(bool set)
    {
        if (!Settings::gui().mWerewolfOverlay)
            return;

        if (mRuntime->mWerewolfFader)
            mRuntime->mWerewolfFader->notifyAlphaChanged(set ? 1.0f : 0.0f);
    }

    void WindowManager::onClipboardChanged(std::string_view type, std::string_view data)
    {
        if (type == "Text")
            SDL_SetClipboardText(MyGUI::TextIterator::getOnlyText(MyGUI::UString(data)).asUTF8().c_str());
    }

    void WindowManager::onClipboardRequested(std::string_view type, std::string& data)
    {
        if (type != "Text")
            return;
        char* text = nullptr;
        text = SDL_GetClipboardText();
        if (text)
            data = MyGUI::TextIterator::toTagsString(text);

        SDL_free(text);
    }

    void WindowManager::toggleConsole()
    {
        bool visible = mRuntime->mConsole->isVisible();

        if (!visible && !mRuntime->mGuiModes.empty())
            mRuntime->mKeyboardNavigation->saveFocus(mRuntime->mGuiModes.back());

        mRuntime->mConsole->setVisible(!visible);

        if (visible)
        {
            // Console::onOpen() moves keyboard focus to its command line.  A
            // hidden command line must not keep consuming input after the
            // console is closed, especially when no GUI mode is active and
            // there is no saved navigation focus to restore.
            setKeyFocusWidget(nullptr);
            if (!mRuntime->mGuiModes.empty())
                mRuntime->mKeyboardNavigation->restoreFocus(mRuntime->mGuiModes.back());
        }

        updateVisible();
    }

    void WindowManager::toggleDebugWindow()
    {
        mRuntime->mDebugWindow->setVisible(!mRuntime->mDebugWindow->isVisible());
    }

    void WindowManager::togglePostProcessorHud()
    {
        if (!MWBase::Environment::get().getWorld()->getPostProcessor()->isEnabled())
        {
            messageBox("#{OMWEngine:PostProcessingIsNotEnabled}");
            return;
        }

        bool visible = mRuntime->mPostProcessorHud->isVisible();

        if (!visible && !mRuntime->mGuiModes.empty())
            mRuntime->mKeyboardNavigation->saveFocus(mRuntime->mGuiModes.back());

        mRuntime->mPostProcessorHud->setVisible(!visible);

        if (visible && !mRuntime->mGuiModes.empty())
            mRuntime->mKeyboardNavigation->restoreFocus(mRuntime->mGuiModes.back());

        updateVisible();
    }

    void WindowManager::toggleSettingsWindow()
    {
        bool visible = mRuntime->mSettingsWindow->isVisible();

        if (!visible && !mRuntime->mGuiModes.empty())
            mRuntime->mKeyboardNavigation->saveFocus(mRuntime->mGuiModes.back());

        mRuntime->mSettingsWindow->setVisible(!visible);

        if (visible && !mRuntime->mGuiModes.empty())
            mRuntime->mKeyboardNavigation->restoreFocus(mRuntime->mGuiModes.back());

        updateVisible();
    }

    void WindowManager::cycleSpell(bool next)
    {
        if (!isGuiMode())
            mRuntime->mSpellWindow->cycle(next);
    }

    void WindowManager::cycleWeapon(bool next)
    {
        if (!isGuiMode())
            mRuntime->mInventoryWindow->cycle(next);
    }

    void WindowManager::playSound(const ESM::RefId& soundId, float volume, float pitch)
    {
        if (soundId.empty())
            return;

        MWBase::Environment::get().getSoundManager()->playSound(
            soundId, volume, pitch, MWSound::Type::Sfx, MWSound::PlayMode::NoEnvNoScaling);
    }

    void WindowManager::updateSpellWindow()
    {
        if (mRuntime->mSpellWindow)
            mRuntime->mSpellWindow->updateSpells();
    }

    void WindowManager::setConsoleSelectedObject(const MWWorld::Ptr& object)
    {
        mRuntime->mConsole->setSelectedObject(object);
    }

    MWWorld::Ptr WindowManager::getConsoleSelectedObject() const
    {
        return mRuntime->mConsole->getSelectedObject();
    }

    void WindowManager::printToConsole(const std::string& msg, std::string_view color)
    {
        mRuntime->mConsole->print(msg, color);
    }

    void WindowManager::setConsoleMode(std::string_view mode)
    {
        mRuntime->mConsole->setConsoleMode(mode);
    }

    const std::string& WindowManager::getConsoleMode()
    {
        return mRuntime->mConsole->getConsoleMode();
    }

    void WindowManager::createCursors()
    {
        MyGUI::ResourceManager::EnumeratorPtr enumerator = MyGUI::ResourceManager::getInstance().getEnumerator();
        while (enumerator.next())
        {
            MyGUI::IResource* resource = enumerator.current().second;
            ResourceImageSetPointerFix* imgSetPointer = resource->castType<ResourceImageSetPointerFix>(false);
            if (!imgSetPointer)
                continue;

            const VFS::Path::Normalized path(imgSetPointer->getImageSet()->getIndexInfo(0, 0).texture);

            osg::ref_ptr<osg::Image> image = mResourceSystem->getImageManager()->getImage(path);

            if (image.valid())
            {
                // everything looks good, send it to the cursor manager
                const Uint8 hotspotX = static_cast<Uint8>(imgSetPointer->getHotSpot().left);
                const Uint8 hotspotY = static_cast<Uint8>(imgSetPointer->getHotSpot().top);
                int rotation = imgSetPointer->getRotation();
                MyGUI::IntSize pointerSize = imgSetPointer->getSize();

                mCursorManager->createCursor(imgSetPointer->getResourceName(), rotation, image, hotspotX, hotspotY,
                    pointerSize.width, pointerSize.height);
            }
        }
    }

    void WindowManager::createTextures()
    {
        {
            MyGUI::ITexture* tex = MyGUI::RenderManager::getInstance().createTexture("white");
            tex->createManual(8, 8, MyGUI::TextureUsage::Write, MyGUI::PixelFormat::R8G8B8);
            unsigned char* data = reinterpret_cast<unsigned char*>(tex->lock(MyGUI::TextureUsage::Write));
            for (int x = 0; x < 8; ++x)
                for (int y = 0; y < 8; ++y)
                {
                    *(data++) = 255;
                    *(data++) = 255;
                    *(data++) = 255;
                }
            tex->unlock();
        }

        {
            MyGUI::ITexture* tex = MyGUI::RenderManager::getInstance().createTexture("black");
            tex->createManual(8, 8, MyGUI::TextureUsage::Write, MyGUI::PixelFormat::R8G8B8);
            unsigned char* data = reinterpret_cast<unsigned char*>(tex->lock(MyGUI::TextureUsage::Write));
            for (int x = 0; x < 8; ++x)
                for (int y = 0; y < 8; ++y)
                {
                    *(data++) = 0;
                    *(data++) = 0;
                    *(data++) = 0;
                }
            tex->unlock();
        }

        {
            MyGUI::ITexture* tex = MyGUI::RenderManager::getInstance().createTexture("transparent");
            tex->createManual(8, 8, MyGUI::TextureUsage::Write, MyGUI::PixelFormat::R8G8B8A8);
            setMenuTransparency(Settings::gui().mMenuTransparency);
        }
    }

    void WindowManager::setMenuTransparency(float value)
    {
        MyGUI::ITexture* tex = MyGUI::RenderManager::getInstance().getTexture("transparent");
        unsigned char* data = reinterpret_cast<unsigned char*>(tex->lock(MyGUI::TextureUsage::Write));
        for (int x = 0; x < 8; ++x)
            for (int y = 0; y < 8; ++y)
            {
                *(data++) = 255;
                *(data++) = 255;
                *(data++) = 255;
                *(data++) = static_cast<unsigned char>(value * 255);
            }
        tex->unlock();
    }

    void WindowManager::addCell(MWWorld::CellStore* cell)
    {
        mRuntime->mLocalMapRender->addCell(cell);
    }

    void WindowManager::removeCell(MWWorld::CellStore* cell)
    {
        mRuntime->mLocalMapRender->removeCell(cell);
    }

    void WindowManager::writeFog(MWWorld::CellStore* cell)
    {
        mRuntime->mLocalMapRender->saveFogOfWar(cell);
    }

    const MWGui::TextColours& WindowManager::getTextColours()
    {
        return mTextColours;
    }

    bool WindowManager::injectKeyPress(MyGUI::KeyCode key, unsigned int text, bool repeat)
    {
        if (!mRuntime->mCurrentModals.empty() && !isConsoleMode())
        {
            if (auto* box = dynamic_cast<InteractiveMessageBox*>(mRuntime->mCurrentModals.back());
                box && box->keyPress(key, repeat))
                return true;
            if (auto* modal = dynamic_cast<GameDialog*>(mRuntime->mCurrentModals.back());
                modal && modal->keyPress(key, repeat))
                return true;
        }
        // Blocking input suppresses gameplay actions, including the usual
        // menu toggle. Give text fields and message boxes first refusal,
        // then dismiss only the topmost level of the pause menu.
        if (getMode() == GM_MainMenu && key == MyGUI::KeyCode::Escape
            && (mRuntime->mShowingBlockingModal
                || (mRuntime->mMessageBoxManager && mRuntime->mMessageBoxManager->hasPausablePrompt())))
        {
            if (!repeat)
            {
                if (!mRuntime->mCurrentModals.empty())
                    exitCurrentModal();
                else
                    exitCurrentGuiMode();
            }
            return true;
        }
        // An inline editor may own Escape. Let the active window consume
        // cancellation before the global pause action sees the same key.
        if (mMenuAssets && !isConsoleMode() && !MyGUI::InputManager::getInstance().isModalAny()
            && (SDL_IsTextInputActive() != SDL_TRUE || key == MyGUI::KeyCode::Escape))
        {
            auto it = mRuntime->mGuiModeStates.find(getMode());
            if (it != mRuntime->mGuiModeStates.end() && it->second.mWindows.size() == 1)
                if (auto* window = dynamic_cast<GameWindow*>(it->second.mWindows.front());
                    window && window->isVisible() && window->keyPress(key, repeat))
                    return true;
        }
        if (mRuntime->mPlayerMenu && key >= MyGUI::KeyCode::F1 && key <= MyGUI::KeyCode::F4
            && !isGuiMode() && !repeat && !mPlayingVideo
            && MWBase::Environment::get().getStateManager()->getState() == MWBase::StateManager::State_Running
            && MWBase::Environment::get().getInputManager()->getControlSwitch("playercontrols"))
            pushGuiMode(GM_Inventory);
        if ((getMode() == GM_Inventory || getMode() == GM_Journal || getMode() == GM_QuickKeysMenu)
            && mRuntime->mPlayerMenu && !isConsoleMode()
            && !MyGUI::InputManager::getInstance().isModalAny() && SDL_IsTextInputActive() != SDL_TRUE
            && mRuntime->mPlayerMenu->keyPress(key, repeat))
            return true;
        if (key == MyGUI::KeyCode::Escape && mMenuAssets && mMenuAssets->mPauseOverMenu
            && mMenuAssets->mPauseOverMenu(getMode()) && !isConsoleMode()
            && !MyGUI::InputManager::getInstance().isModalAny() && SDL_IsTextInputActive() != SDL_TRUE)
        {
            if (!repeat)
                pushGuiMode(GM_MainMenu);
            return true;
        }
        // Player-page shortcuts still belong to the menu while a modal,
        // movie or control lock prevents opening it. Do not dispatch a
        // second action (e.g. the post-processor HUD) for that same key.
        if (mRuntime->mPlayerMenu && key >= MyGUI::KeyCode::F1 && key <= MyGUI::KeyCode::F4)
            return true;
        if ((key == MyGUI::KeyCode::PageDown || key == MyGUI::KeyCode::PageUp) && getMode() == GM_Inventory && !isConsoleMode()
            && SDL_IsTextInputActive() != SDL_TRUE && !MyGUI::InputManager::getInstance().isModalAny()
            && mRuntime->mMap->browseMapPlace(key == MyGUI::KeyCode::PageDown ? 1 : -1))
            return true;
        if (key == MyGUI::KeyCode::T && getMode() == GM_Inventory && !isConsoleMode()
            && SDL_IsTextInputActive() != SDL_TRUE
            && !MyGUI::InputManager::getInstance().isModalAny() && mRuntime->mMap->travelToMapSelection(repeat))
            return true;
        if (key >= MyGUI::KeyCode::One && key <= MyGUI::KeyCode::Nine && getMode() == GM_Dialogue
            && !isConsoleMode() && !MyGUI::InputManager::getInstance().isModalAny()
            && mRuntime->mDialogueWindow->isVisible()
            && mRuntime->mDialogueWindow->selectNumberedReply(key.getValue() - MyGUI::KeyCode::One, repeat))
            return true;
        if (!mRuntime->mKeyboardNavigation->injectKeyPress(key, text, repeat))
        {
            MyGUI::Widget* focus = MyGUI::InputManager::getInstance().getKeyFocusWidget();
            bool widgetActive = MyGUI::InputManager::getInstance().injectKeyPress(key, text);
            if (!widgetActive || !focus)
                return false;
            // FIXME: MyGUI doesn't allow widgets to state if a given key was actually used, so make a guess
            if (focus->getTypeName().find("Button") != std::string::npos)
            {
                switch (key.getValue())
                {
                    case MyGUI::KeyCode::ArrowDown:
                    case MyGUI::KeyCode::ArrowUp:
                    case MyGUI::KeyCode::ArrowLeft:
                    case MyGUI::KeyCode::ArrowRight:
                    case MyGUI::KeyCode::Return:
                    case MyGUI::KeyCode::NumpadEnter:
                    case MyGUI::KeyCode::Space:
                        return true;
                    default:
                        return false;
                }
            }
            return false;
        }
        else
            return true;
    }

    bool WindowManager::injectKeyRelease(MyGUI::KeyCode key)
    {
        if (mRuntime->mPlayerMenu && mRuntime->mPlayerMenu->isVisible() && mRuntime->mPlayerMenu->keyRelease(key))
            return true;
        return MyGUI::InputManager::getInstance().injectKeyRelease(key);
    }

    void WindowManager::GuiModeState::suspend(WindowModal* dialog)
    {
        if (dialog)
        {
            // Running the editor's onClose would discard the draft and its
            // completion callback. Only detach it from the modal input stack.
            dialog->WindowModal::onClose();
            dialog->mMainWidget->setEnabledSilent(false);
            MyGUI::LayerManager::getInstance().attachToLayerNode("Windows", dialog->mMainWidget);
            mSuspendedDialog = dialog;
        }
        // Keep the current list, focus and model alive without sending input
        // through the pause screen or running the trade/loot close actions.
        for (const auto& window : mWindows)
            window->mMainWidget->setEnabledSilent(false);
        mSuspended = true;
    }

    void WindowManager::GuiModeState::update(bool visible)
    {
        if (mSuspended)
        {
            mSuspended = false;
            for (const auto& window : mWindows)
                window->mMainWidget->setEnabledSilent(true);
            if (auto* dialog = std::exchange(mSuspendedDialog, nullptr))
            {
                MyGUI::LayerManager::getInstance().attachToLayerNode("Modal", dialog->mMainWidget);
                dialog->mMainWidget->setEnabledSilent(true);
                dialog->WindowModal::onOpen();
                if (!visible)
                    dialog->setVisible(false);
            }
            if (visible)
                return;
        }
        for (const auto& window : mWindows)
            window->setVisible(visible);
    }

    void WindowManager::watchActor(const MWWorld::Ptr& ptr)
    {
        mRuntime->mStatsWatcher->watchActor(ptr);
    }

    MWWorld::Ptr WindowManager::getWatchedActor() const
    {
        return mRuntime->mStatsWatcher->getWatchedActor();
    }

    const std::string& WindowManager::getVersionDescription() const
    {
        return mVersionDescription;
    }

    void WindowManager::handleScheduledMessageBoxes()
    {
        const auto scheduledMessageBoxes = mRuntime->mScheduledMessageBoxes.lock();
        for (const ScheduledMessageBox& v : *scheduledMessageBoxes)
            messageBox(v.mMessage, v.mShowInDialogueMode);
        scheduledMessageBoxes->clear();
    }

    void WindowManager::onDeleteCustomData(const MWWorld::Ptr& ptr)
    {
        for (const auto& window : mRuntime->mWindows)
            window->onDeleteCustomData(ptr);
    }

    void WindowManager::asyncPrepareSaveMap()
    {
        mRuntime->mMap->asyncPrepareSaveMap();
    }

    void WindowManager::setDisabledByLua(std::string_view windowId, bool disabled)
    {
        mRuntime->mLuaIdToWindow.at(windowId)->setDisabledByLua(disabled);
        updateVisible();
    }

    bool WindowManager::isWindowVisible(std::string_view windowId) const
    {
        auto it = mRuntime->mLuaIdToWindow.find(windowId);
        if (it == mRuntime->mLuaIdToWindow.end())
            throw std::logic_error("Invalid window name: " + std::string(windowId));
        if (mRuntime->mPlayerMenu && mRuntime->mPlayerMenu->isVisible()
            && mRuntime->mPlayerMenu->getWindowIdForLua() == windowId)
            return true;
        return it->second->isVisible();
    }

    std::vector<std::string_view> WindowManager::getAllWindowIds() const
    {
        std::vector<std::string_view> res;
        for (const auto& [id, _] : mRuntime->mLuaIdToWindow)
            res.push_back(id);
        return res;
    }

    std::vector<std::string_view> WindowManager::getAllowedWindowIds(GuiMode mode) const
    {
        std::vector<std::string_view> res;
        if (mode == GM_Inventory)
        {
            if (mRuntime->mAllowed & GW_Map)
                res.push_back(mRuntime->mMap->getWindowIdForLua());
            if (mRuntime->mAllowed & GW_Inventory)
                res.push_back(mRuntime->mInventoryWindow->getWindowIdForLua());
            if (mRuntime->mAllowed & GW_Magic)
                res.push_back(mRuntime->mSpellWindow->getWindowIdForLua());
            if (mRuntime->mAllowed & GW_Stats)
                res.push_back(mRuntime->mStatsWindow->getWindowIdForLua());
        }
        else
        {
            auto it = mRuntime->mGuiModeStates.find(mode);
            if (it != mRuntime->mGuiModeStates.end())
            {
                for (const auto* w : it->second.mWindows)
                    if (!w->getWindowIdForLua().empty())
                        res.push_back(w->getWindowIdForLua());
            }
        }
        return res;
    }

    int WindowManager::getControllerMenuHeight()
    {
        int height = MyGUI::RenderManager::getInstance().getViewSize().height;
        if (mRuntime->mControllerButtonsOverlay != nullptr && mRuntime->mControllerButtonsOverlay->isVisible())
            height -= mRuntime->mControllerButtonsOverlay->getHeight();
        if (mRuntime->mInventoryTabsOverlay != nullptr && mRuntime->mInventoryTabsOverlay->isVisible())
            height -= mRuntime->mInventoryTabsOverlay->getHeight();
        return height;
    }

    void WindowManager::setControllerTooltipVisible(bool visible)
    {
        if (!Settings::gui().mControllerMenus)
            return;

        mRuntime->mControllerTooltipVisible = visible;
    }

    void WindowManager::setControllerTooltipEnabled(bool enabled)
    {
        if (!Settings::gui().mControllerMenus)
            return;

        mRuntime->mControllerTooltipEnabled = enabled;
        // When user toggles the setting, also update visibility
        mRuntime->mControllerTooltipVisible = enabled;
    }

    void WindowManager::restoreControllerTooltips()
    {
        // Restore tooltip visibility if user has them enabled but they were hidden by mouse movement
        if (mRuntime->mControllerTooltipEnabled && !mRuntime->mControllerTooltipVisible)
            setControllerTooltipVisible(true);
    }

    void WindowManager::updateControllerButtonsOverlay()
    {
        if (!mRuntime || !Settings::gui().mControllerMenus || !mRuntime->mControllerButtonsOverlay)
            return;

        if (mRuntime->mWindows.empty())
            return;

        WindowBase* topWin = getActiveControllerWindow();
        if (mMenuAssets || !topWin || !topWin->isVisible())
        {
            mRuntime->mControllerButtonsOverlay->setVisible(false);
            mRuntime->mInventoryTabsOverlay->setVisible(false);
            return;
        }

        // setButtons will handle setting visibility based on if any buttons are defined.
        mRuntime->mControllerButtonsOverlay->setButtons(topWin->getControllerButtons());
        if (getMode() == GM_Inventory)
        {
            mRuntime->mInventoryTabsOverlay->setVisible(true);
            mRuntime->mInventoryTabsOverlay->setTab(mRuntime->mActiveControllerWindows[GM_Inventory]);
        }
        else
            mRuntime->mInventoryTabsOverlay->setVisible(false);
    }

    void WindowManager::inventoryUpdated(const MWWorld::Ptr& ptr) const
    {
        for (const auto& window : mRuntime->mWindows)
            window->onInventoryUpdate(ptr);
    }
}
