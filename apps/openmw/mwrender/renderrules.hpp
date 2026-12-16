#pragma once

#include <osg/Vec4f>

namespace MWRender
{
    struct GrassSampler;

    struct RenderRules
    {
        // WRLD bit 0x10 suppresses landscape in later formats.
        bool mUseNoLandscapeFlag = true;
        bool mAnimateEmbeddedControllers = false;
        bool mSkipMissingPreloads = false;
        bool mExcludeUpdateOnlyNodes = false;
        const GrassSampler* mGrassSampler = nullptr;
        bool mLayeredSky = false;
        float mQuadraticFalloff = 0.f;
        bool mUseHdrLighting = false;
        osg::Vec4f mInteriorBloom;
        osg::Vec4f mInteriorExposure;

        bool useSkyTexture(bool exists) const { return mLayeredSky && exists; }
    };
}
