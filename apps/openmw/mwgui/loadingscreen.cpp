#include "loadingscreen.hpp"
#include "menuassets.hpp"

#include <array>

#include <osgViewer/Viewer>

#include <osg/Texture2D>

#include <MyGUI_Gui.h>
#include <MyGUI_RenderManager.h>
#include <MyGUI_ScrollBar.h>
#include <MyGUI_TextBox.h>
#include <MyGUI_UString.h>

#include <components/debug/debuglog.hpp>
#include <components/misc/pathhelpers.hpp>
#include <components/misc/rng.hpp>
#include <components/myguiplatform/myguitexture.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/settings/values.hpp>
#include <components/vfs/manager.hpp>
#include <components/vfs/recursivedirectoryiterator.hpp>

#include "../mwbase/environment.hpp"
#include "../mwbase/inputmanager.hpp"
#include "../mwbase/statemanager.hpp"
#include "../mwbase/windowmanager.hpp"

#include "backgroundimage.hpp"

namespace MWGui
{

    LoadingScreen::LoadingScreen(Resource::ResourceSystem* resourceSystem, osgViewer::Viewer* viewer,
        const MenuAssets* assets)
        : WindowBase("openmw_loading_screen.layout")
        , mAssets(assets)
        , mResourceSystem(resourceSystem)
        , mViewer(viewer)
        , mTargetFrameRate(120.0)
        , mLastWallpaperChangeTime(0.0)
        , mLastRenderTime(0.0)
        , mLoadingOnTime(0.0)
        , mImportantLabel(false)
        , mNestedLoadingCount(0)
        , mProgress(0)
        , mShowWallpaper(true)
    {
        getWidget(mLoadingText, "LoadingText");
        getWidget(mProgressBar, "ProgressBar");
        getWidget(mLoadingBox, "LoadingBox");
        getWidget(mSceneImage, "Scene");
        getWidget(mSplashImage, "Splash");

        mProgressBar->setScrollViewPage(1);

        if (assets && assets->mCreateView)
        {
            const auto& vfs = *resourceSystem->getVFS();
            mWallpaperView = assets->mCreateView(*mMainWidget, vfs, "menus/loading_menu.xml");
            mProgressView = assets->mCreateView(*mMainWidget, vfs, "menus/loading_bar_ingame_menu.xml");
            if (assets->mLoadingImage)
                mCellView = assets->mCreateView(*mMainWidget, vfs, "menus/loading_ingame_menu.xml");
            if (mWallpaperView)
                mWallpaperView->set("loadingmenu", "user2", std::string{});
        }
        findSplashScreens(assets);
    }

    LoadingScreen::~LoadingScreen() {}

    void LoadingScreen::findSplashScreens(const MenuAssets* assets)
    {
        auto isSupportedExtension = [](const std::string_view& ext) {
            static const std::array<std::string, 7> supportedExtensions{ { "tga", "dds", "ktx", "png", "bmp", "jpeg",
                "jpg" } };
            return !ext.empty()
                && std::find(supportedExtensions.begin(), supportedExtensions.end(), ext) != supportedExtensions.end();
        };

        constexpr VFS::Path::NormalizedView splash("splash/");
        if (!assets)
            for (const auto& name : mResourceSystem->getVFS()->getRecursiveDirectoryIterator(splash))
                if (isSupportedExtension(Misc::getFileExtension(name)))
                    mSplashScreens.push_back(name);
        if (mSplashScreens.empty() && assets)
        {
            for (const auto& name : mResourceSystem->getVFS()->getRecursiveDirectoryIterator(assets->mFallbackScreens))
                // The archive also stores logos, save frames and individual UI pieces here.
                if (name.value().starts_with("textures/menus/loading/load_")
                    && isSupportedExtension(Misc::getFileExtension(name)))
                    mSplashScreens.push_back(name);
            if (!mSplashScreens.empty() && assets->mReportScreens)
                assets->mReportScreens(mSplashScreens.size());
        }
        if (mSplashScreens.empty())
            Log(Debug::Warning) << "Warning: no splash screens found!";
    }

    void LoadingScreen::setLabel(const std::string& label, bool important)
    {
        mImportantLabel = important;
        mLoadingSave = mWallpaperView && label == "#{OMWEngine:LoadingInProgress}";

        if (mProgressView && label == "#{OMWEngine:SavingInProgress}")
        {
            // The in-game ribbon defaults to Loading. Use the supplied save
            // label both on the ribbon and for short saves that only toast.
            const auto save = mProgressView->string("_save");
            mProgressView->set("load_loading", "string", save);
            mLoadingText->setCaption(save);
        }
        else
        {
            if (mProgressView)
                mProgressView->reset("load_loading", "string");
            mLoadingText->setCaptionWithReplacing(label);
        }
        int padding = mLoadingBox->getWidth() - mLoadingText->getWidth();
        MyGUI::IntSize size(mLoadingText->getTextSize().width + padding, mLoadingBox->getHeight());
        size.width = std::max(300, size.width);
        mLoadingBox->setSize(size);

        if (MWBase::Environment::get().getWindowManager()->getMessagesCount() > 0)
            mLoadingBox->setPosition(mMainWidget->getWidth() / 2 - mLoadingBox->getWidth() / 2,
                mMainWidget->getHeight() / 2 - mLoadingBox->getHeight() / 2);
        else
            mLoadingBox->setPosition(mMainWidget->getWidth() / 2 - mLoadingBox->getWidth() / 2,
                mMainWidget->getHeight() - mLoadingBox->getHeight() - 8);
    }

    void LoadingScreen::setVisible(bool visible)
    {
        mSceneFrames = 0;
        WindowBase::setVisible(visible);
        mSplashImage->setVisible(visible);
        mSceneImage->setVisible(visible);
    }

    void LoadingScreen::onFrame(float)
    {
        if (mSceneFrames && --mSceneFrames == 0)
            setVisible(false);
    }

    double LoadingScreen::getTargetFrameRate() const
    {
        double frameRateLimit = MWBase::Environment::get().getFrameRateLimit();
        if (frameRateLimit > 0)
            return std::min(frameRateLimit, mTargetFrameRate);
        else
            return mTargetFrameRate;
    }

    class CopyFramebufferToTextureCallback : public osg::Camera::DrawCallback
    {
    public:
        CopyFramebufferToTextureCallback(osg::Texture2D* texture)
            : mOneshot(true)
            , mTexture(texture)
        {
        }

        void operator()(osg::RenderInfo& renderInfo) const override
        {
            const osg::Viewport* viewPort = renderInfo.getCurrentCamera()->getViewport();
            int w = static_cast<int>(viewPort->width());
            int h = static_cast<int>(viewPort->height());
            mTexture->copyTexImage2D(*renderInfo.getState(), 0, 0, w, h);

            mOneshot = false;
        }

        void reset() { mOneshot = true; }

    private:
        mutable bool mOneshot;
        osg::ref_ptr<osg::Texture2D> mTexture;
    };

    class DontComputeBoundCallback : public osg::Node::ComputeBoundingSphereCallback
    {
    public:
        osg::BoundingSphere computeBound(const osg::Node&) const override { return osg::BoundingSphere(); }
    };

    void LoadingScreen::loadingOn()
    {
        // Early-out if already on
        if (mNestedLoadingCount++ > 0 && mMainWidget->getVisible())
            return;

        // Loading mutates the scene between progress draws. The first draw's
        // GLObjectsVisitor can still traverse that graph on the graphics
        // thread after renderingTraversals returns, even for masked nodes.
        // Join it before rebuilding objects, and keep loading draws synchronous.
        // Restore the user's rendering model when the outer load completes.
        if (mNestedLoadingCount == 1)
        {
            mLoadingThreadingModel = mViewer->getThreadingModel();
            mViewer->setThreadingModel(osgViewer::ViewerBase::SingleThreaded);
        }

        mLoadingOnTime = mTimer.time_m();
        // Navigation may start a separate loading scope before the first
        // world frame. Keep the destination and its picture across that gap.
        mHaveDestination = mSceneFrames && !mImportantLabel;

        // Assign dummy bounding sphere callback to avoid the bounding sphere of the entire scene being recomputed after
        // each frame of loading We are already using node masks to avoid the scene from being updated/rendered, but
        // node masks don't work for computeBound()
        mViewer->getSceneData()->setComputeBoundingSphereCallback(new DontComputeBoundCallback);

        if (const osgUtil::IncrementalCompileOperation* ico = mViewer->getIncrementalCompileOperation())
        {
            mOldIcoMin = ico->getMinimumTimeAvailableForGLCompileAndDeletePerFrame();
            mOldIcoMax = ico->getMaximumNumOfObjectsToCompilePerFrame();
        }

        if (!mHaveDestination)
            setVisible(true);

        mShowWallpaper = mHaveDestination || mLoadingSave
            || MWBase::Environment::get().getStateManager()->getState() == MWBase::StateManager::State_NoGame;
        mLoadingSave = false;

        if (mShowWallpaper && !mHaveDestination)
        {
            changeWallpaper();
        }

        MWBase::Environment::get().getWindowManager()->pushGuiMode(mShowWallpaper ? GM_LoadingWallpaper : GM_Loading);
    }

    void LoadingScreen::loadingOff()
    {
        if (--mNestedLoadingCount > 0)
            return;

        if (mLastRenderTime < mLoadingOnTime)
        {
            // the loading was so fast that we didn't show loading screen at all
            // we may still want to show the label if the caller requested it
            if (mImportantLabel)
            {
                MWBase::Environment::get().getWindowManager()->messageBox(mLoadingText->getCaption());
                mImportantLabel = false;
            }
        }
        else
            mImportantLabel = false; // label was already shown on loading screen

        mViewer->getSceneData()->setComputeBoundingSphereCallback(nullptr);
        mViewer->getSceneData()->dirtyBound();

        // A newly attached world can initially draw only the clear colour or
        // sky while its camera and object queues catch up. Release the loading
        // mode now so scene updates and culling resume, keeping the installed
        // artwork over those first two frames. Never prolong a save ribbon.
        if (mWallpaperView && mShowWallpaper && mHaveDestination && (mSceneFrames || mLastRenderTime >= mLoadingOnTime)
            && MWBase::Environment::get().getStateManager()->getState() == MWBase::StateManager::State_Running)
            mSceneFrames = 3;
        else
            setVisible(false);

        if (osgUtil::IncrementalCompileOperation* ico = mViewer->getIncrementalCompileOperation())
        {
            ico->setMinimumTimeAvailableForGLCompileAndDeletePerFrame(mOldIcoMin);
            ico->setMaximumNumOfObjectsToCompilePerFrame(mOldIcoMax);
        }

        MWBase::Environment::get().getWindowManager()->removeGuiMode(GM_Loading);
        MWBase::Environment::get().getWindowManager()->removeGuiMode(GM_LoadingWallpaper);
        mViewer->setThreadingModel(mLoadingThreadingModel);
    }

    void LoadingScreen::setDestination(const MWWorld::Cell& cell)
    {
        if (!mContentReady || !mCellView || !mWallpaperView)
            return;
        auto image = mAssets->mLoadingImage(
            *MWBase::Environment::get().getESMStore(), *mResourceSystem->getVFS(), &cell);
        if (image.mTexture.empty())
            return;

        mHaveDestination = true;
        if (mShowWallpaper)
        {
            mWallpaperView->set("loadingmenu", "user0", 1);
            mWallpaperView->set("loadingmenu", "user1", std::move(image.mTexture));
            mWallpaperView->set("loadingmenu", "user2", std::move(image.mCaption));
        }
        else
        {
            mCellView->set("load_main", "filename", std::move(image.mTexture));
            mCellView->set("load_text", "string", std::move(image.mCaption));
        }
    }

    void LoadingScreen::changeWallpaper()
    {
        if (!mSplashScreens.empty())
        {
            std::string const& randomSplash = mSplashScreens.at(Misc::Rng::rollDice(mSplashScreens.size()));

            if (mWallpaperView)
            {
                LoadingImage image;
                if (mContentReady && mAssets->mLoadingImage)
                    image = mAssets->mLoadingImage(
                        *MWBase::Environment::get().getESMStore(), *mResourceSystem->getVFS(), nullptr);
                mWallpaperView->set("loadingmenu", "user0", mContentReady || mLastWallpaperChangeTime != 0 ? 1 : 0);
                mWallpaperView->set("loadingmenu", "user1", image.mTexture.empty() ? randomSplash : image.mTexture);
                mWallpaperView->set("loadingmenu", "user2", std::move(image.mCaption));
                mSplashImage->setVisible(false);
                mSceneImage->setVisible(false);
                return;
            }

            // TODO: add option (filename pattern?) to use image aspect ratio instead of 4:3
            // we can't do this by default, because the Morrowind splash screens are 1024x1024, but should be displayed
            // as 4:3
            mSplashImage->setVisible(true);
            mSplashImage->setBackgroundImage(randomSplash, true, Settings::gui().mStretchMenuBackground);
        }
        mSceneImage->setBackgroundImage({});
        mSceneImage->setVisible(false);
    }

    void LoadingScreen::setProgressRange(size_t range)
    {
        mProgressBar->setScrollRange(range + 1);
        mProgressBar->setScrollPosition(0);
        mProgressBar->setTrackSize(0);
        mProgress = 0;
    }

    void LoadingScreen::setProgress(size_t value)
    {
        // skip expensive update if there isn't enough visible progress
        if (mProgressBar->getWidth() <= 0
            || value - mProgress < mProgressBar->getScrollRange() / mProgressBar->getWidth())
            return;
        value = std::min(value, mProgressBar->getScrollRange() - 1);
        mProgress = value;
        mProgressBar->setScrollPosition(0);
        mProgressBar->setTrackSize(
            static_cast<int>(value / (float)(mProgressBar->getScrollRange()) * mProgressBar->getLineSize()));
        draw();
    }

    void LoadingScreen::increaseProgress(size_t increase)
    {
        mProgressBar->setScrollPosition(0);
        size_t value = mProgress + increase;
        value = std::min(value, mProgressBar->getScrollRange() - 1);
        mProgress = value;
        mProgressBar->setTrackSize(
            static_cast<int>(value / (float)(mProgressBar->getScrollRange()) * mProgressBar->getLineSize()));
        draw();
    }

    bool LoadingScreen::needToDrawLoadingScreen()
    {
        if (mTimer.time_m() <= mLastRenderTime + (1.0 / getTargetFrameRate()) * 1000.0)
            return false;

        // the minimal delay before a loading screen shows
        constexpr float initialDelay = 0.05f;

        bool alreadyShown = (mLastRenderTime > mLoadingOnTime);
        double diff = (mTimer.time_m() - mLoadingOnTime);

        if (!alreadyShown)
        {
            // bump the delay by the current progress - i.e. if during the initial delay the loading
            // has almost finished, no point showing the loading screen now
            diff -= mProgress / static_cast<float>(mProgressBar->getScrollRange()) * 100.f;
        }

        if (!mShowWallpaper && diff < initialDelay * 1000)
            return false;
        return true;
    }

    void LoadingScreen::setupCopyFramebufferToTextureCallback()
    {
        // Copy the current framebuffer onto a texture and display that texture as the background image
        // Note, we could also set the camera to disable clearing and have the background image transparent,
        // but then we get shaking effects on buffer swaps.

        if (!mTexture)
        {
            mTexture = new osg::Texture2D;
            mTexture->setWrap(osg::Texture::WRAP_S, osg::Texture::CLAMP_TO_EDGE);
            mTexture->setWrap(osg::Texture::WRAP_T, osg::Texture::CLAMP_TO_EDGE);
            mTexture->setInternalFormat(GL_RGB);
            mTexture->setResizeNonPowerOfTwoHint(false);
        }

        if (!mGuiTexture.get())
        {
            mGuiTexture = std::make_unique<MyGUIPlatform::OSGTexture>(mTexture);
        }

        if (!mCopyFramebufferToTextureCallback)
        {
            mCopyFramebufferToTextureCallback = new CopyFramebufferToTextureCallback(mTexture);
        }

        mViewer->getCamera()->removeInitialDrawCallback(mCopyFramebufferToTextureCallback);
        mViewer->getCamera()->addInitialDrawCallback(mCopyFramebufferToTextureCallback);
        mCopyFramebufferToTextureCallback->reset();

        mSplashImage->setBackgroundImage({});
        mSplashImage->setVisible(false);

        mSceneImage->setRenderItemTexture(mGuiTexture.get());
        // The widget is Y-down, the RTT image is Y-up, so this UV is inverted
        mSceneImage->getSubWidgetMain()->_setUVSet(MyGUI::FloatRect(0.f, 1.f, 1.f, 0.f));
        mSceneImage->setVisible(true);
    }

    void LoadingScreen::draw()
    {
        if (!needToDrawLoadingScreen())
            return;

        if (mShowWallpaper && !mHaveDestination && mTimer.time_m() > mLastWallpaperChangeTime + 5000)
        {
            mLastWallpaperChangeTime = mTimer.time_m();
            changeWallpaper();
        }

        if (!mShowWallpaper && mLastRenderTime < mLoadingOnTime)
        {
            setupCopyFramebufferToTextureCallback();
        }

        // Preserve the small ribbon over the last frame for short transitions.
        const bool showCell = !mShowWallpaper && mHaveDestination && mTimer.time_m() - mLoadingOnTime >= 600;
        if (mCellView)
            mCellView->setVisible(showCell);
        if (showCell)
            mSceneImage->setVisible(false);
        if (mWallpaperView)
            mWallpaperView->setVisible(mShowWallpaper);
        if (mProgressView)
            mProgressView->setVisible(!mShowWallpaper && !showCell);
        auto& view = mShowWallpaper ? mWallpaperView : (showCell ? mCellView : mProgressView);
        mLoadingBox->setVisible(!view);
        if (view)
        {
            const auto& size = MyGUI::RenderManager::getInstance().getViewSize();
            const auto range = mProgressBar->getScrollRange();
            const float percent = range > 1 ? 100.f * mProgress / (range - 1) : 0;
            if (mShowWallpaper)
                view->set("loadingmenu", "user3", percent);
            else
                view->set("load_progress_ribbon", "user1", percent);
            view->render(size.width, size.height);
        }

        MWBase::Environment::get().getInputManager()->update(0, true, true);

        osg::Stats* const stats = mViewer->getViewerStats();
        const unsigned frameNumber = mViewer->getFrameStamp()->getFrameNumber();

        stats->setAttribute(frameNumber, "Loading", 1);

        mResourceSystem->reportStats(frameNumber, stats);
        if (osgUtil::IncrementalCompileOperation* ico = mViewer->getIncrementalCompileOperation())
        {
            ico->setMinimumTimeAvailableForGLCompileAndDeletePerFrame(1.f / getTargetFrameRate());
            ico->setMaximumNumOfObjectsToCompilePerFrame(1000);
        }

        // at the time this function is called we are in the middle of a frame,
        // so out of order calls are necessary to get a correct frameNumber for the next frame.
        // refer to the advance() and frame() order in Engine::go()
        mViewer->eventTraversal();
        mViewer->updateTraversal();
        mViewer->renderingTraversals();
        mViewer->advance(mViewer->getFrameStamp()->getSimulationTime());

        mLastRenderTime = mTimer.time_m();
    }

}
