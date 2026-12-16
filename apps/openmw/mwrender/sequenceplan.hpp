#pragma once

#include "animation.hpp"

#include <components/sceneutil/nodecallback.hpp>
#include <osg/MatrixTransform>

namespace MWRender
{
    class ResetAccumRootCallback : public SceneUtil::NodeCallback<ResetAccumRootCallback, osg::MatrixTransform*>
    {
    public:
        void operator()(osg::MatrixTransform* transform, osg::NodeVisitor* nv)
        {
            osg::Matrix mat = transform->getMatrix();
            osg::Vec3f position = mat.getTrans();
            position = osg::componentMultiply(mResetAxes, position);
            mat.setTrans(position);
            transform->setMatrix(mat);

            traverse(transform, nv);
        }

        void setAccumulate(const osg::Vec3f& accumulate)
        {
            // anything that accumulates (1.f) should be reset in the callback to (0.f)
            mResetAxes.x() = accumulate.x() != 0.f ? 0.f : 1.f;
            mResetAxes.y() = accumulate.y() != 0.f ? 0.f : 1.f;
            mResetAxes.z() = accumulate.z() != 0.f ? 0.f : 1.f;
        }

    private:
        osg::Vec3f mResetAxes;
    };

    struct Animation::NativeSequencePlan
    {
        std::vector<NativeSequenceLayer> mLayers;
        std::vector<std::shared_ptr<AnimSource>> mSources;
        std::vector<std::shared_ptr<const float>> mClocks;
        std::vector<std::shared_ptr<NativeSequenceFrame>> mFrames;
        ActiveControllersVector mControllers;
        bool mSame = false;

        // Retain the old sources and callbacks until the graph has been rebound.
        void install(Animation& owner)
        {
            owner.mNativeSequenceLayers.swap(mLayers);
            owner.mNativeSequenceSources.swap(mSources);
            owner.mNativeSequenceFrames.swap(mFrames);
            owner.mNativeSequenceControllers.swap(mControllers);
            owner.resetActiveGroups();
        }
    };
}
