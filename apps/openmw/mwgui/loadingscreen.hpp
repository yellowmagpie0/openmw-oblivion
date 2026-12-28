#ifndef MWGUI_LOADINGSCREEN_H
#define MWGUI_LOADINGSCREEN_H

#include <memory>

#include <osg/Timer>
#include <osg/ref_ptr>
#include <osgViewer/ViewerBase>

#include "windowbase.hpp"

#include "../mwbase/cellloadinglistener.hpp"

namespace osgViewer
{
    class Viewer;
}

namespace osg
{
    class Texture2D;
}

namespace Resource
{
    class ResourceSystem;
}

namespace MWGui
{
    struct MenuAssets;
    class MenuView;
    class BackgroundImage;
    class CopyFramebufferToTextureCallback;

    class LoadingScreen : public WindowBase, public MWBase::CellLoadingListener
    {
    public:
        LoadingScreen(Resource::ResourceSystem* resourceSystem, osgViewer::Viewer* viewer,
            const MenuAssets* assets = nullptr);
        virtual ~LoadingScreen();

        /// Overridden from Loading::Listener, see the Loading::Listener documentation for usage details
        void setLabel(const std::string& label, bool important) override;
        void loadingOn() override;
        void loadingOff() override;
        void setProgressRange(size_t range) override;
        void setProgress(size_t value) override;
        void increaseProgress(size_t increase = 1) override;
        void setDestination(const MWWorld::Cell& cell) override;
        void setContentReady() { mContentReady = true; }

        void setVisible(bool visible) override;
        void onFrame(float duration) override;

        double getTargetFrameRate() const;

    private:
        std::unique_ptr<MenuView> mWallpaperView;
        std::unique_ptr<MenuView> mProgressView;
        std::unique_ptr<MenuView> mCellView;
        const MenuAssets* mAssets;
        bool mHaveDestination = false;
        bool mContentReady = false;
        bool mLoadingSave = false;
        bool mSavingWithHud = false;
        unsigned int mSceneFrames = 0;
        void findSplashScreens(const MenuAssets* assets);
        bool needToDrawLoadingScreen();

        void setupCopyFramebufferToTextureCallback();

        Resource::ResourceSystem* mResourceSystem;
        osg::ref_ptr<osgViewer::Viewer> mViewer;

        double mTargetFrameRate;

        double mLastWallpaperChangeTime;
        double mLastRenderTime;
        osg::Timer mTimer;
        double mLoadingOnTime;

        bool mImportantLabel;

        int mNestedLoadingCount;
        osgViewer::ViewerBase::ThreadingModel mLoadingThreadingModel = osgViewer::ViewerBase::SingleThreaded;

        size_t mProgress;

        bool mShowWallpaper;
        double mOldIcoMin = 0.0;
        unsigned int mOldIcoMax = 0;

        MyGUI::Widget* mLoadingBox;

        MyGUI::TextBox* mLoadingText;
        MyGUI::ScrollBar* mProgressBar;
        BackgroundImage* mSplashImage;
        BackgroundImage* mSceneImage;

        std::vector<std::string> mSplashScreens;

        osg::ref_ptr<osg::Texture2D> mTexture;
        osg::ref_ptr<CopyFramebufferToTextureCallback> mCopyFramebufferToTextureCallback;
        std::unique_ptr<MyGUI::ITexture> mGuiTexture;

        void changeWallpaper();

        void draw();
    };

}

#endif
