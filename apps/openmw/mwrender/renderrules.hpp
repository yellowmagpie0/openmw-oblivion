#pragma once

#include <osg/Vec4f>
#include <string_view>

namespace MWRender
{
    struct GrassSampler;

    // Profile-owned paths are immutable for the life of the renderer.
    struct SkyTextures
    {
        std::string_view mMoonPrefix;
        std::string_view mMoonShadow;
        std::string_view mSun;
        std::string_view mGlare;
        std::string_view mRaindrop;
    };

    struct RenderRules
    {
        // WRLD bit 0x10 suppresses landscape in later formats.
        bool mUseNoLandscapeFlag = true;
        bool mAnimateEmbeddedControllers = false;
        bool mSkipMissingPreloads = false;
        bool mExcludeUpdateOnlyNodes = false;
        const GrassSampler* mGrassSampler = nullptr;
        const SkyTextures* mLayeredSky = nullptr;
        float mQuadraticFalloff = 0.f;
        bool mUseHdrLighting = false;
        osg::Vec4f mInteriorBloom;
        osg::Vec4f mInteriorExposure;

        bool useSkyTexture(bool exists) const { return mLayeredSky && exists; }
    };
}
