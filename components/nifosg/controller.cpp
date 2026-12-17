#include "controller.hpp"
#include <components/sceneutil/nifscenetraversal.hpp>

#include <osg/Material>
#include <osg/MatrixTransform>
#include <osg/TexMat>
#include <osg/Texture2D>

#include <osgAnimation/Bone>

#include <osgParticle/Emitter>

#include <array>
#include <cmath>
#include <limits>

#include <components/nif/data.hpp>
#include <components/sceneutil/clone.hpp>
#include <components/sceneutil/morphgeometry.hpp>

#include "matrixtransform.hpp"

namespace NifOsg
{
    namespace
    {
        bool isValidTransformComponent(float value)
        {
            return std::isfinite(value) && std::abs(value) < std::numeric_limits<float>::max();
        }

        bool isValidTransformVector(const osg::Vec3f& value)
        {
            return isValidTransformComponent(value.x()) && isValidTransformComponent(value.y())
                && isValidTransformComponent(value.z());
        }

        bool isValidTransformQuaternion(const osg::Quat& value)
        {
            return isValidTransformComponent(value.x()) && isValidTransformComponent(value.y())
                && isValidTransformComponent(value.z()) && isValidTransformComponent(value.w());
        }
    }

    ControllerFunction::ControllerFunction(const Nif::NiTimeController* ctrl)
        : mFrequency(ctrl->mFrequency)
        , mPhase(ctrl->mPhase)
        , mStartTime(ctrl->mTimeStart)
        , mStopTime(ctrl->mTimeStop)
        , mExtrapolationMode(ctrl->extrapolationMode())
    {
    }

    float ControllerFunction::calculate(float value) const
    {
        float time = mFrequency * value + mPhase;
        if (time >= mStartTime && time <= mStopTime)
            return time;
        switch (mExtrapolationMode)
        {
            case Nif::NiTimeController::ExtrapolationMode::Cycle:
            {
                float delta = mStopTime - mStartTime;
                if (delta <= 0)
                    return mStartTime;
                float cycles = (time - mStartTime) / delta;
                float remainder = (cycles - std::floor(cycles)) * delta;
                return mStartTime + remainder;
            }
            case Nif::NiTimeController::ExtrapolationMode::Reverse:
            {
                float delta = mStopTime - mStartTime;
                if (delta <= 0)
                    return mStartTime;

                float cycles = (time - mStartTime) / delta;
                float remainder = (cycles - std::floor(cycles)) * delta;

                // Even number of cycles?
                if ((static_cast<int>(std::fabs(std::floor(cycles))) % 2) == 0)
                    return mStartTime + remainder;

                return mStopTime - remainder;
            }
            case Nif::NiTimeController::ExtrapolationMode::Constant:
            default:
            {
                if (time < mStartTime)
                    return mStartTime;
                if (time > mStopTime)
                    return mStopTime;
                return time;
            }
        }
    }

    float ControllerFunction::getMaximum() const
    {
        return mStopTime;
    }

    KeyframeController::KeyframeController() {}

    KeyframeController::KeyframeController(const KeyframeController& copy, const osg::CopyOp& copyop)
        : osg::Object(copy, copyop)
        , SceneUtil::KeyframeController(copy)
        , SceneUtil::NodeCallback<KeyframeController, NifOsg::MatrixTransform*>(copy, copyop)
        , mRotations(copy.mRotations)
        , mXRotations(copy.mXRotations)
        , mYRotations(copy.mYRotations)
        , mZRotations(copy.mZRotations)
        , mTranslations(copy.mTranslations)
        , mScales(copy.mScales)
        , mBSplineTracks(copy.mBSplineTracks)
        , mAxisOrder(copy.mAxisOrder)
    {
    }

    KeyframeController::KeyframeController(const Nif::NiKeyframeController* keyctrl)
    {
        if (!keyctrl->mInterpolator.empty())
        {
            if (keyctrl->mInterpolator->mRecordType == Nif::RC_NiTransformInterpolator)
            {
                const Nif::NiTransformInterpolator* interp
                    = static_cast<const Nif::NiTransformInterpolator*>(keyctrl->mInterpolator.getPtr());
                const Nif::NiQuatTransform& defaultTransform = interp->mDefaultValue;
                if (!interp->mData.empty())
                {
                    mRotations = QuaternionInterpolator(interp->mData->mRotations, defaultTransform.mRotation);
                    mXRotations = FloatInterpolator(interp->mData->mXRotations);
                    mYRotations = FloatInterpolator(interp->mData->mYRotations);
                    mZRotations = FloatInterpolator(interp->mData->mZRotations);
                    mTranslations = Vec3Interpolator(interp->mData->mTranslations, defaultTransform.mTranslation);
                    mScales = FloatInterpolator(interp->mData->mScales, defaultTransform.mScale);

                    mAxisOrder = interp->mData->mAxisOrder;
                }
                else
                {
                    mRotations = QuaternionInterpolator(Nif::QuaternionKeyMapPtr(), defaultTransform.mRotation);
                    mTranslations = Vec3Interpolator(Nif::Vector3KeyMapPtr(), defaultTransform.mTranslation);
                    mScales = FloatInterpolator(Nif::FloatKeyMapPtr(), defaultTransform.mScale);
                }
            }
        }
        else if (!keyctrl->mData.empty())
        {
            const Nif::NiKeyframeData* keydata = keyctrl->mData.getPtr();
            mRotations = QuaternionInterpolator(keydata->mRotations);
            mXRotations = FloatInterpolator(keydata->mXRotations);
            mYRotations = FloatInterpolator(keydata->mYRotations);
            mZRotations = FloatInterpolator(keydata->mZRotations);
            mTranslations = Vec3Interpolator(keydata->mTranslations);
            mScales = FloatInterpolator(keydata->mScales, 1.f);

            mAxisOrder = keydata->mAxisOrder;
        }
    }

    KeyframeController::KeyframeController(const Nif::NiTransformInterpolator* interp)
    {
        const Nif::NiQuatTransform& defaultTransform = interp->mDefaultValue;
        if (!interp->mData.empty())
        {
            mRotations = QuaternionInterpolator(interp->mData->mRotations, defaultTransform.mRotation);
            mXRotations = FloatInterpolator(interp->mData->mXRotations);
            mYRotations = FloatInterpolator(interp->mData->mYRotations);
            mZRotations = FloatInterpolator(interp->mData->mZRotations);
            mTranslations = Vec3Interpolator(interp->mData->mTranslations, defaultTransform.mTranslation);
            mScales = FloatInterpolator(interp->mData->mScales, defaultTransform.mScale);
            mAxisOrder = interp->mData->mAxisOrder;
        }
        else
        {
            mRotations = QuaternionInterpolator(Nif::QuaternionKeyMapPtr(), defaultTransform.mRotation);
            mTranslations = Vec3Interpolator(Nif::Vector3KeyMapPtr(), defaultTransform.mTranslation);
            mScales = FloatInterpolator(Nif::FloatKeyMapPtr(), defaultTransform.mScale);
        }
    }

    KeyframeController::KeyframeController(const std::vector<SequenceTrack>& tracks)
    {
        std::vector<QuaternionInterpolator::SequenceSegment> rotations;
        std::vector<FloatInterpolator::SequenceSegment> xRotations;
        std::vector<FloatInterpolator::SequenceSegment> yRotations;
        std::vector<FloatInterpolator::SequenceSegment> zRotations;
        std::vector<Vec3Interpolator::SequenceSegment> translations;
        std::vector<FloatInterpolator::SequenceSegment> scales;
        const auto hasKeys = [](const auto& keys) { return keys != nullptr && !keys->mKeys.empty(); };
        for (const SequenceTrack& track : tracks)
        {
            if (track.mInterpolator == nullptr)
                continue;
            if (track.mInterpolator->mRecordType == Nif::RC_NiBSplineTransformInterpolator
                || track.mInterpolator->mRecordType == Nif::RC_NiBSplineCompTransformInterpolator)
            {
                const auto& spline = *static_cast<const Nif::NiBSplineTransformInterpolator*>(track.mInterpolator);
                if (spline.mSplineData.empty() || spline.mBasisData.empty())
                    continue;
                const Nif::NiBSplineData& data = *spline.mSplineData.getPtr();
                BSplineTransformTrack decoded;
                decoded.mTimelineStart = track.mTimelineStart;
                decoded.mTimelineStop = track.mTimelineStop;
                decoded.mSourceStart = track.mSourceStart;
                decoded.mSourceStop = track.mSourceStop;
                decoded.mSplineStart = spline.mStartTime;
                decoded.mSplineStop = spline.mStopTime;
                decoded.mControlPointCount = spline.mBasisData->mNumControlPoints;
                if (isValidTransformVector(spline.mValue.mTranslation))
                    decoded.mDefaultTranslation = spline.mValue.mTranslation;
                if (isValidTransformQuaternion(spline.mValue.mRotation))
                    decoded.mDefaultRotation = spline.mValue.mRotation;
                if (isValidTransformComponent(spline.mValue.mScale))
                    decoded.mDefaultScale = spline.mValue.mScale;

                const auto copyControlPoints = [&](std::uint32_t handle, std::size_t dimensions, float offset,
                                                   float halfRange, bool compact) {
                    std::vector<float> result;
                    if (handle == std::numeric_limits<std::uint32_t>::max() || decoded.mControlPointCount == 0
                        || dimensions > std::numeric_limits<std::size_t>::max() / decoded.mControlPointCount)
                        return result;
                    const std::size_t count = dimensions * decoded.mControlPointCount;
                    if (compact)
                    {
                        // Oblivion writes the 16-bit missing-channel sentinel
                        // in this 32-bit field, even if the pool is larger.
                        if (handle == std::numeric_limits<std::uint16_t>::max())
                            return result;
                        if (handle > data.mCompactControlPoints.size()
                            || count > data.mCompactControlPoints.size() - handle)
                            return result;
                        result.reserve(count);
                        for (std::size_t i = 0; i < count; ++i)
                            result.push_back(offset
                                + static_cast<float>(data.mCompactControlPoints[handle + i]) * halfRange / 32767.f);
                    }
                    else
                    {
                        if (handle > data.mFloatControlPoints.size() || count > data.mFloatControlPoints.size() - handle)
                            return result;
                        result.assign(data.mFloatControlPoints.begin() + handle,
                            data.mFloatControlPoints.begin() + handle + count);
                    }
                    return result;
                };

                if (track.mInterpolator->mRecordType == Nif::RC_NiBSplineCompTransformInterpolator)
                {
                    const auto& compressed = static_cast<const Nif::NiBSplineCompTransformInterpolator&>(spline);
                    decoded.mTranslations = copyControlPoints(spline.mTranslationHandle, 3,
                        compressed.mTranslationOffset, compressed.mTranslationHalfRange, true);
                    decoded.mRotations = copyControlPoints(
                        spline.mRotationHandle, 4, compressed.mRotationOffset, compressed.mRotationHalfRange, true);
                    decoded.mScales = copyControlPoints(
                        spline.mScaleHandle, 1, compressed.mScaleOffset, compressed.mScaleHalfRange, true);
                }
                else
                {
                    decoded.mTranslations
                        = copyControlPoints(spline.mTranslationHandle, 3, 0.f, 0.f, false);
                    decoded.mRotations = copyControlPoints(spline.mRotationHandle, 4, 0.f, 0.f, false);
                    decoded.mScales = copyControlPoints(spline.mScaleHandle, 1, 0.f, 0.f, false);
                }
                mBSplineTracks.push_back(std::move(decoded));
                continue;
            }
            if (track.mInterpolator->mRecordType != Nif::RC_NiTransformInterpolator)
                continue;
            const auto& interpolator = *static_cast<const Nif::NiTransformInterpolator*>(track.mInterpolator);
            const Nif::NiQuatTransform& value = interpolator.mDefaultValue;
            const auto makeSegment = [&](const auto& keys, const auto& defaultValue) {
                using Segment = typename std::remove_reference_t<decltype(keys)>::element_type;
                return typename ValueInterpolator<Segment>::SequenceSegment{ track.mTimelineStart, track.mTimelineStop,
                    track.mSourceStart, track.mSourceStop, keys, defaultValue };
            };
            if (interpolator.mData.empty())
            {
                if (isValidTransformQuaternion(value.mRotation))
                    rotations.push_back(makeSegment(Nif::QuaternionKeyMapPtr(), value.mRotation));
                if (isValidTransformVector(value.mTranslation))
                    translations.push_back(makeSegment(Nif::Vector3KeyMapPtr(), value.mTranslation));
                if (isValidTransformComponent(value.mScale))
                    scales.push_back(makeSegment(Nif::FloatKeyMapPtr(), value.mScale));
                continue;
            }
            const Nif::NiKeyframeData& data = *interpolator.mData.getPtr();
            const bool hasXyzRotation
                = hasKeys(data.mXRotations) || hasKeys(data.mYRotations) || hasKeys(data.mZRotations);
            if (hasKeys(data.mRotations) || (!hasXyzRotation && isValidTransformQuaternion(value.mRotation)))
                rotations.push_back(makeSegment(data.mRotations, value.mRotation));
            if (hasKeys(data.mXRotations))
                xRotations.push_back(makeSegment(data.mXRotations, 0.f));
            if (hasKeys(data.mYRotations))
                yRotations.push_back(makeSegment(data.mYRotations, 0.f));
            if (hasKeys(data.mZRotations))
                zRotations.push_back(makeSegment(data.mZRotations, 0.f));
            if (hasKeys(data.mTranslations) || isValidTransformVector(value.mTranslation))
                translations.push_back(makeSegment(data.mTranslations, value.mTranslation));
            if (hasKeys(data.mScales) || isValidTransformComponent(value.mScale))
                scales.push_back(makeSegment(data.mScales, value.mScale));
            mAxisOrder = data.mAxisOrder;
        }
        mRotations = QuaternionInterpolator(std::move(rotations));
        mXRotations = FloatInterpolator(std::move(xRotations));
        mYRotations = FloatInterpolator(std::move(yRotations));
        mZRotations = FloatInterpolator(std::move(zRotations));
        mTranslations = Vec3Interpolator(std::move(translations));
        mScales = FloatInterpolator(std::move(scales));
    }

    osg::Quat KeyframeController::getXYZRotation(float time) const
    {
        float xrot = 0, yrot = 0, zrot = 0;
        if (!mXRotations.empty())
            xrot = mXRotations.interpKey(time);
        if (!mYRotations.empty())
            yrot = mYRotations.interpKey(time);
        if (!mZRotations.empty())
            zrot = mZRotations.interpKey(time);
        osg::Quat xr(xrot, osg::X_AXIS);
        osg::Quat yr(yrot, osg::Y_AXIS);
        osg::Quat zr(zrot, osg::Z_AXIS);
        switch (mAxisOrder)
        {
            case Nif::NiKeyframeData::AxisOrder::Order_XYZ:
                return xr * yr * zr;
            case Nif::NiKeyframeData::AxisOrder::Order_XZY:
                return xr * zr * yr;
            case Nif::NiKeyframeData::AxisOrder::Order_YZX:
                return yr * zr * xr;
            case Nif::NiKeyframeData::AxisOrder::Order_YXZ:
                return yr * xr * zr;
            case Nif::NiKeyframeData::AxisOrder::Order_ZXY:
                return zr * xr * yr;
            case Nif::NiKeyframeData::AxisOrder::Order_ZYX:
                return zr * yr * xr;
            case Nif::NiKeyframeData::AxisOrder::Order_XYX:
                return xr * yr * xr;
            case Nif::NiKeyframeData::AxisOrder::Order_YZY:
                return yr * zr * yr;
            case Nif::NiKeyframeData::AxisOrder::Order_ZXZ:
                return zr * xr * zr;
        }
        return xr * yr * zr;
    }

    KeyframeController::KfTransform KeyframeController::getBSplineTransformation(float time) const
    {
        KfTransform result;
        const BSplineTransformTrack* selected = nullptr;
        for (const BSplineTransformTrack& track : mBSplineTracks)
        {
            if (time >= track.mTimelineStart && time <= track.mTimelineStop)
            {
                selected = &track;
                break;
            }
        }
        if (selected == nullptr)
            return result;

        float sourceTime = selected->mSourceStart;
        const float timelineSpan = selected->mTimelineStop - selected->mTimelineStart;
        if (timelineSpan > 0.f)
        {
            const float amount = std::clamp((time - selected->mTimelineStart) / timelineSpan, 0.f, 1.f);
            sourceTime += amount * (selected->mSourceStop - selected->mSourceStart);
        }
        float normalized = 0.f;
        if (selected->mSplineStop > selected->mSplineStart)
            normalized = std::clamp((sourceTime - selected->mSplineStart)
                    / (selected->mSplineStop - selected->mSplineStart),
                0.f, 1.f);

        const auto evaluate = [&](const std::vector<float>& points, std::size_t dimensions, std::size_t component) {
            const std::size_t count = selected->mControlPointCount;
            if (count == 0 || points.size() != count * dimensions || component >= dimensions)
                return 0.f;
            if (count == 1)
                return points[component];
            constexpr std::size_t cubicOrder = 4;
            if (count < cubicOrder)
            {
                const float position = normalized * static_cast<float>(count - 1);
                const std::size_t low = std::min(static_cast<std::size_t>(position), count - 2);
                const float amount = position - static_cast<float>(low);
                return points[low * dimensions + component] * (1.f - amount)
                    + points[(low + 1) * dimensions + component] * amount;
            }

            const std::size_t segmentCount = count - (cubicOrder - 1);
            const float position = normalized * static_cast<float>(segmentCount);
            const std::size_t segment
                = std::min(static_cast<std::size_t>(position), segmentCount - 1);
            const float u = normalized >= 1.f ? 1.f : position - static_cast<float>(segment);
            const float oneMinusU = 1.f - u;
            const std::array<float, cubicOrder> basis = { oneMinusU * oneMinusU * oneMinusU / 6.f,
                (3.f * u * u * u - 6.f * u * u + 4.f) / 6.f,
                (-3.f * u * u * u + 3.f * u * u + 3.f * u + 1.f) / 6.f, u * u * u / 6.f };
            float value = 0.f;
            for (std::size_t i = 0; i < basis.size(); ++i)
                value += points[(segment + i) * dimensions + component] * basis[i];
            return value;
        };

        if (!selected->mTranslations.empty())
            result.mTranslation = osg::Vec3f(evaluate(selected->mTranslations, 3, 0),
                evaluate(selected->mTranslations, 3, 1), evaluate(selected->mTranslations, 3, 2));
        else
            result.mTranslation = selected->mDefaultTranslation;
        if (!selected->mRotations.empty())
        {
            // NiBSplineData stores quaternion control points in NIF's W, X,
            // Y, Z field order. osg::Quat's value constructor is X, Y, Z, W.
            osg::Quat rotation(evaluate(selected->mRotations, 4, 1), evaluate(selected->mRotations, 4, 2),
                evaluate(selected->mRotations, 4, 3), evaluate(selected->mRotations, 4, 0));
            if (rotation.length2() > 0.f)
                rotation /= std::sqrt(rotation.length2());
            result.mRotation = rotation;
        }
        else
            result.mRotation = selected->mDefaultRotation;
        if (!selected->mScales.empty())
            result.mScale = evaluate(selected->mScales, 1, 0);
        else
            result.mScale = selected->mDefaultScale;
        return result;
    }

    osg::Vec3f KeyframeController::getTranslation(float time) const
    {
        if (const auto value = getBSplineTransformation(time).mTranslation)
            return *value;
        if (!mTranslations.empty())
            return mTranslations.interpKey(time);
        return osg::Vec3f();
    }

    void KeyframeController::operator()(NifOsg::MatrixTransform* node, osg::NodeVisitor* nv)
    {
        auto [translation, rotation, scale] = getCurrentTransformation(nv);

        if (rotation)
        {
            node->setRotation(*rotation);
        }
        else
        {
            // This is necessary to prevent first person animations glitching out due to RotationController
            node->setRotation(node->mRotationScale);
        }

        if (translation)
            node->setTranslation(*translation);

        if (scale)
            node->setScale(*scale);

        traverse(node, nv);
    }

    KeyframeController::KfTransform KeyframeController::getCurrentTransformation(osg::NodeVisitor* nv)
    {
        KfTransform out;

        if (hasInput())
        {
            float time = getInputValue(nv);

            if (!mRotations.empty())
                out.mRotation = mRotations.interpKey(time);
            else if (!mXRotations.empty() || !mYRotations.empty() || !mZRotations.empty())
                out.mRotation = getXYZRotation(time);

            if (!mTranslations.empty())
                out.mTranslation = mTranslations.interpKey(time);

            if (!mScales.empty())
                out.mScale = mScales.interpKey(time);

            const KfTransform spline = getBSplineTransformation(time);
            if (spline.mRotation)
                out.mRotation = spline.mRotation;
            if (spline.mTranslation)
                out.mTranslation = spline.mTranslation;
            if (spline.mScale)
                out.mScale = spline.mScale;
        }

        return out;
    }

    GeomMorpherController::GeomMorpherController() {}

    GeomMorpherController::GeomMorpherController(const GeomMorpherController& copy, const osg::CopyOp& copyop)
        : Controller(copy)
        , SceneUtil::NodeCallback<GeomMorpherController, SceneUtil::MorphGeometry*>(copy, copyop)
        , mKeyFrames(copy.mKeyFrames)
        , mWeights(copy.mWeights)
    {
    }

    GeomMorpherController::GeomMorpherController(const Nif::NiGeomMorpherController* ctrl)
    {
        if (ctrl->mInterpolators.size() == 0)
        {
            if (!ctrl->mData.empty())
            {
                for (const auto& morph : ctrl->mData->mMorphs)
                    mKeyFrames.emplace_back(morph.mKeyFrames);
            }
            return;
        }

        mKeyFrames.resize(ctrl->mInterpolators.size());
        mWeights = ctrl->mWeights;

        for (std::size_t i = 0, n = ctrl->mInterpolators.size(); i < n; ++i)
        {
            if (!ctrl->mInterpolators[i].empty() && ctrl->mInterpolators[i]->mRecordType == Nif::RC_NiFloatInterpolator)
            {
                auto interpolator = static_cast<const Nif::NiFloatInterpolator*>(ctrl->mInterpolators[i].getPtr());
                mKeyFrames[i] = FloatInterpolator(interpolator);
            }
        }
    }

    GeomMorpherController::GeomMorpherController(const Nif::NiGeomMorpherController* ctrl,
        std::vector<std::vector<FloatInterpolator::SequenceSegment>> tracks)
        : GeomMorpherController(ctrl)
    {
        mKeyFrames.resize(tracks.size());
        for (std::size_t i = 0; i < tracks.size(); ++i)
            if (!tracks[i].empty())
                mKeyFrames[i] = FloatInterpolator(std::move(tracks[i]));
    }

    void GeomMorpherController::operator()(SceneUtil::MorphGeometry* node, osg::NodeVisitor* nv)
    {
        if (hasInput())
        {
            if (mKeyFrames.size() <= 1)
                return;
            float input = getInputValue(nv);
            unsigned int i = 1;
            for (std::vector<FloatInterpolator>::iterator it = mKeyFrames.begin() + 1; it != mKeyFrames.end();
                 ++it, ++i)
            {
                float val = 0;
                if (!(*it).empty())
                {
                    val = it->interpKey(input);
                    if (i < mWeights.size())
                        val *= mWeights[i];
                }

                SceneUtil::MorphGeometry::MorphTarget& target = node->getMorphTarget(i);
                if (target.getWeight() != val)
                {
                    target.setWeight(val);
                    node->dirty();
                }
            }
        }
    }

    UVController::UVController(const Nif::NiUVData* data, const std::set<unsigned int>& textureUnits)
        : mUTrans(data->mKeyList[0], 0.f)
        , mVTrans(data->mKeyList[1], 0.f)
        , mUScale(data->mKeyList[2], 1.f)
        , mVScale(data->mKeyList[3], 1.f)
        , mTextureUnits(textureUnits)
    {
    }

    UVController::UVController(const UVController& copy, const osg::CopyOp& copyop)
        : osg::Object(copy, copyop)
        , StateSetUpdater(copy, copyop)
        , Controller(copy)
        , mUTrans(copy.mUTrans)
        , mVTrans(copy.mVTrans)
        , mUScale(copy.mUScale)
        , mVScale(copy.mVScale)
        , mTextureUnits(copy.mTextureUnits)
    {
    }

    void UVController::setDefaults(osg::StateSet* stateset)
    {
        osg::ref_ptr<osg::TexMat> texMat(new osg::TexMat);
        for (unsigned int unit : mTextureUnits)
            stateset->setTextureAttribute(unit, texMat, osg::StateAttribute::ON);
    }

    void UVController::apply(osg::StateSet* stateset, osg::NodeVisitor* nv)
    {
        if (hasInput())
        {
            float value = getInputValue(nv);

            // First scale the UV relative to its center, then apply the offset.
            // U offset is flipped regardless of the graphics library
            osg::Vec3f uvOrigin(0.5f, 0.5f, 0.f);
            osg::Vec3f uvScale(mUScale.interpKey(value), mVScale.interpKey(value), 1.f);
            osg::Vec3f uvTrans(-mUTrans.interpKey(value), mVTrans.interpKey(value), 0.f);

            osg::Matrixf mat = osg::Matrixf::translate(uvOrigin);
            mat.preMultScale(uvScale);
            mat.preMultTranslate(-uvOrigin);
            mat.setTrans(mat.getTrans() + uvTrans);

            // setting once is enough because all other texture units share the same TexMat (see setDefaults).
            if (!mTextureUnits.empty())
            {
                osg::TexMat* texMat = static_cast<osg::TexMat*>(
                    stateset->getTextureAttribute(*mTextureUnits.begin(), osg::StateAttribute::TEXMAT));
                texMat->setMatrix(mat);
            }
        }
    }

    TextureTransformController::TextureTransformController(
        unsigned int textureUnit, unsigned int transformMember, FloatInterpolator data)
        : mTextureUnit(textureUnit)
        , mTransformMember(transformMember)
        , mData(std::move(data))
    {
    }

    TextureTransformController::TextureTransformController(
        const TextureTransformController& copy, const osg::CopyOp& copyop)
        : StateSetUpdater(copy, copyop)
        , Controller(copy)
        , mTextureUnit(copy.mTextureUnit)
        , mTransformMember(copy.mTransformMember)
        , mData(copy.mData)
    {
    }

    void TextureTransformController::setDefaults(osg::StateSet* stateset)
    {
        if (stateset->getTextureAttribute(mTextureUnit, osg::StateAttribute::TEXMAT) == nullptr)
            stateset->setTextureAttribute(mTextureUnit, new osg::TexMat, osg::StateAttribute::ON);
    }

    void TextureTransformController::apply(osg::StateSet* stateset, osg::NodeVisitor* nv)
    {
        if (!hasInput() || mData.empty())
            return;
        const float value = mData.interpKey(getInputValue(nv));
        osg::TexMat* texMat = static_cast<osg::TexMat*>(
            stateset->getTextureAttribute(mTextureUnit, osg::StateAttribute::TEXMAT));
        osg::Matrixf matrix = texMat->getMatrix();
        switch (mTransformMember)
        {
            case 0: // U translation is flipped in the render convention.
                matrix(3, 0) = -value;
                break;
            case 1:
                matrix(3, 1) = value;
                break;
            case 2:
            {
                const osg::Vec3f translation = matrix.getTrans();
                matrix = osg::Matrixf::rotate(value, osg::Z_AXIS);
                matrix.setTrans(translation);
                break;
            }
            case 3:
                matrix(0, 0) = value;
                break;
            case 4:
                matrix(1, 1) = value;
                break;
            default:
                return;
        }
        texMat->setMatrix(matrix);
    }

    VisController::VisController(const Nif::NiVisController* ctrl, unsigned int mask)
        : mMask(mask)
    {
        if (!ctrl->mInterpolator.empty())
        {
            if (ctrl->mInterpolator->mRecordType != Nif::RC_NiBoolInterpolator)
                return;

            mInterpolator = { static_cast<const Nif::NiBoolInterpolator*>(ctrl->mInterpolator.getPtr()) };
        }
        else if (!ctrl->mData.empty())
            mData = ctrl->mData->mKeys;
    }

    VisController::VisController() {}

    VisController::VisController(std::vector<BoolInterpolator::SequenceSegment> segments, unsigned int mask)
        : mInterpolator(std::move(segments))
        , mMask(mask)
    {
    }

    VisController::VisController(const VisController& copy, const osg::CopyOp& copyop)
        : SceneUtil::NodeCallback<VisController>(copy, copyop)
        , Controller(copy)
        , mData(copy.mData)
        , mInterpolator(copy.mInterpolator)
        , mMask(copy.mMask)
    {
    }

    bool VisController::calculate(float time) const
    {
        if (!mInterpolator.empty())
            return mInterpolator.interpKey(time);

        if (mData->empty())
            return true;

        auto iter = std::upper_bound(mData->begin(), mData->end(), time,
            [](float t, const std::pair<float, bool>& key) { return t < key.first; });
        if (iter != mData->begin())
            --iter;
        return iter->second;
    }

    void VisController::operator()(osg::Node* node, osg::NodeVisitor* nv)
    {
        if (hasInput())
        {
            bool vis = calculate(getInputValue(nv));
            node->setNodeMask(vis ? ~0 : mMask);
        }
        traverse(node, nv);
    }

    RollController::RollController(const Nif::NiRollController* ctrl)
    {
        if (!ctrl->mInterpolator.empty())
        {
            if (ctrl->mInterpolator->mRecordType == Nif::RC_NiFloatInterpolator)
                mData = FloatInterpolator(static_cast<const Nif::NiFloatInterpolator*>(ctrl->mInterpolator.getPtr()));
        }
        else if (!ctrl->mData.empty())
            mData = FloatInterpolator(ctrl->mData->mKeyList, 1.f);
    }

    RollController::RollController(const RollController& copy, const osg::CopyOp& copyop)
        : SceneUtil::NodeCallback<RollController, osg::MatrixTransform*>(copy, copyop)
        , Controller(copy)
        , mData(copy.mData)
        , mStartingTime(copy.mStartingTime)
    {
    }

    void RollController::operator()(osg::MatrixTransform* node, osg::NodeVisitor* nv)
    {
        traverse(node, nv);

        if (hasInput())
        {
            double newTime = nv->getFrameStamp()->getSimulationTime();
            double duration = newTime - mStartingTime;
            mStartingTime = newTime;

            float value = mData.interpKey(getInputValue(nv));

            // Rotate around "roll" axis.
            // Note: in original game rotation speed is the framerate-dependent in a very tricky way.
            // Do not replicate this behaviour until we will really need it.
            // For now consider controller's current value as an angular speed in radians per 1/60 seconds.
            node->preMult(osg::Matrix::rotate(value * duration * 60.f, 0, 0, 1));

            // Note: doing it like this means RollControllers are not compatible with KeyframeControllers.
            // KeyframeController currently wins the conflict.
            // However unlikely that is, NetImmerse might combine the transformations somehow.
        }
    }

    AlphaController::AlphaController() {}

    AlphaController::AlphaController(const Nif::NiAlphaController* ctrl, const osg::Material* baseMaterial)
        : mBaseMaterial(baseMaterial)
    {
        if (!ctrl->mInterpolator.empty())
        {
            if (ctrl->mInterpolator->mRecordType == Nif::RC_NiFloatInterpolator)
                mData = FloatInterpolator(static_cast<const Nif::NiFloatInterpolator*>(ctrl->mInterpolator.getPtr()));
        }
        else if (!ctrl->mData.empty())
            mData = FloatInterpolator(ctrl->mData->mKeyList, 1.f);
    }

    AlphaController::AlphaController(
        std::vector<FloatInterpolator::SequenceSegment> segments, const osg::Material* baseMaterial)
        : mData(std::move(segments))
        , mBaseMaterial(baseMaterial)
    {
    }

    AlphaController::AlphaController(const AlphaController& copy, const osg::CopyOp& copyop)
        : StateSetUpdater(copy, copyop)
        , Controller(copy)
        , mData(copy.mData)
        , mBaseMaterial(copy.mBaseMaterial)
    {
    }

    void AlphaController::setDefaults(osg::StateSet* stateset)
    {
        stateset->setAttribute(
            static_cast<osg::Material*>(mBaseMaterial->clone(osg::CopyOp::DEEP_COPY_ALL)), osg::StateAttribute::ON);
    }

    void AlphaController::apply(osg::StateSet* stateset, osg::NodeVisitor* nv)
    {
        if (hasInput())
        {
            float value = mData.interpKey(getInputValue(nv));
            osg::Material* mat = static_cast<osg::Material*>(stateset->getAttribute(osg::StateAttribute::MATERIAL));
            osg::Vec4f diffuse = mat->getDiffuse(osg::Material::FRONT_AND_BACK);
            diffuse.a() = value;
            mat->setDiffuse(osg::Material::FRONT_AND_BACK, diffuse);
        }
    }

    MaterialColorController::MaterialColorController() = default;

    MaterialColorController::MaterialColorController(
        const Nif::NiMaterialColorController* ctrl, const osg::Material* baseMaterial)
        : mTargetColor(ctrl->mTargetColor)
        , mBaseMaterial(baseMaterial)
    {
        if (!ctrl->mInterpolator.empty())
        {
            if (ctrl->mInterpolator->mRecordType == Nif::RC_NiPoint3Interpolator)
                mData = Vec3Interpolator(static_cast<const Nif::NiPoint3Interpolator*>(ctrl->mInterpolator.getPtr()));
        }
        else if (!ctrl->mData.empty())
            mData = Vec3Interpolator(ctrl->mData->mKeyList, osg::Vec3f(1, 1, 1));
    }

    MaterialColorController::MaterialColorController(std::vector<Vec3Interpolator::SequenceSegment> segments,
        Nif::NiMaterialColorController::TargetColor targetColor, const osg::Material* baseMaterial)
        : mData(std::move(segments))
        , mTargetColor(targetColor)
        , mBaseMaterial(baseMaterial)
    {
    }

    MaterialColorController::MaterialColorController(const MaterialColorController& copy, const osg::CopyOp& copyop)
        : StateSetUpdater(copy, copyop)
        , Controller(copy)
        , mData(copy.mData)
        , mTargetColor(copy.mTargetColor)
        , mBaseMaterial(copy.mBaseMaterial)
    {
    }

    void MaterialColorController::setDefaults(osg::StateSet* stateset)
    {
        stateset->setAttribute(
            static_cast<osg::Material*>(mBaseMaterial->clone(osg::CopyOp::DEEP_COPY_ALL)), osg::StateAttribute::ON);
    }

    void MaterialColorController::apply(osg::StateSet* stateset, osg::NodeVisitor* nv)
    {
        if (hasInput())
        {
            osg::Vec3f value = mData.interpKey(getInputValue(nv));
            osg::Material* mat = static_cast<osg::Material*>(stateset->getAttribute(osg::StateAttribute::MATERIAL));
            using TargetColor = Nif::NiMaterialColorController::TargetColor;
            switch (mTargetColor)
            {
                case TargetColor::Diffuse:
                {
                    osg::Vec4f diffuse = mat->getDiffuse(osg::Material::FRONT_AND_BACK);
                    diffuse.set(value.x(), value.y(), value.z(), diffuse.a());
                    mat->setDiffuse(osg::Material::FRONT_AND_BACK, diffuse);
                    break;
                }
                case TargetColor::Specular:
                {
                    osg::Vec4f specular = mat->getSpecular(osg::Material::FRONT_AND_BACK);
                    specular.set(value.x(), value.y(), value.z(), specular.a());
                    mat->setSpecular(osg::Material::FRONT_AND_BACK, specular);
                    break;
                }
                case TargetColor::Emissive:
                {
                    osg::Vec4f emissive = mat->getEmission(osg::Material::FRONT_AND_BACK);
                    emissive.set(value.x(), value.y(), value.z(), emissive.a());
                    mat->setEmission(osg::Material::FRONT_AND_BACK, emissive);
                    break;
                }
                case TargetColor::Ambient:
                default:
                {
                    osg::Vec4f ambient = mat->getAmbient(osg::Material::FRONT_AND_BACK);
                    ambient.set(value.x(), value.y(), value.z(), ambient.a());
                    mat->setAmbient(osg::Material::FRONT_AND_BACK, ambient);
                }
            }
        }
    }

    FlipController::FlipController(
        const Nif::NiFlipController* ctrl, const std::vector<osg::ref_ptr<osg::Texture2D>>& textures)
        : mTexSlot(0) // always affects diffuse
        , mDelta(ctrl->mDelta)
        , mTextures(textures)
    {
        if (!ctrl->mInterpolator.empty() && ctrl->mInterpolator->mRecordType == Nif::RC_NiFloatInterpolator)
            mData = static_cast<const Nif::NiFloatInterpolator*>(ctrl->mInterpolator.getPtr());
    }

    FlipController::FlipController(const Nif::NiFlipController* ctrl,
        std::vector<FloatInterpolator::SequenceSegment> segments,
        const std::vector<osg::ref_ptr<osg::Texture2D>>& textures)
        : mTexSlot(0)
        , mDelta(ctrl->mDelta)
        , mTextures(textures)
        , mData(std::move(segments))
    {
    }

    FlipController::FlipController(int texSlot, float delta, const std::vector<osg::ref_ptr<osg::Texture2D>>& textures)
        : mTexSlot(texSlot)
        , mDelta(delta)
        , mTextures(textures)
    {
    }

    FlipController::FlipController(const FlipController& copy, const osg::CopyOp& copyop)
        : StateSetUpdater(copy, copyop)
        , Controller(copy)
        , mTexSlot(copy.mTexSlot)
        , mDelta(copy.mDelta)
        , mTextures(copy.mTextures)
        , mData(copy.mData)
    {
    }

    void FlipController::apply(osg::StateSet* stateset, osg::NodeVisitor* nv)
    {
        if (hasInput() && !mTextures.empty())
        {
            int curTexture = 0;
            if (mDelta != 0)
                curTexture = int(getInputValue(nv) / mDelta) % mTextures.size();
            else
                curTexture = int(mData.interpKey(getInputValue(nv))) % mTextures.size();
            stateset->setTextureAttribute(mTexSlot, mTextures[curTexture]);
        }
    }

    ParticleSystemController::ParticleSystemController(const Nif::NiParticleSystemController* ctrl)
        : mEmitStart(ctrl->mEmitStartTime)
        , mEmitStop(ctrl->mEmitStopTime)
    {
    }

    ParticleSystemController::ParticleSystemController(const ParticleSystemController& copy, const osg::CopyOp& copyop)
        : SceneUtil::NodeCallback<ParticleSystemController, osgParticle::ParticleProcessor*>(copy, copyop)
        , Controller(copy)
        , mEmitStart(copy.mEmitStart)
        , mEmitStop(copy.mEmitStop)
    {
    }

    void ParticleSystemController::operator()(osgParticle::ParticleProcessor* node, osg::NodeVisitor* nv)
    {
        if (hasInput())
        {
            float time = getInputValue(nv);
            node->getParticleSystem()->setFrozen(false);
            node->setEnabled(time >= mEmitStart && time < mEmitStop);
        }
        else
            node->getParticleSystem()->setFrozen(true);
        traverse(node, nv);
    }

    PathController::PathController(const PathController& copy, const osg::CopyOp& copyop)
        : SceneUtil::NodeCallback<PathController, NifOsg::MatrixTransform*>(copy, copyop)
        , Controller(copy)
        , mPath(copy.mPath)
        , mPercent(copy.mPercent)
        , mFlags(copy.mFlags)
        , mNativeInterpolator(copy.mNativeInterpolator)
        , mFollowAxis(copy.mFollowAxis)
        , mFrameSampleDistance(copy.mFrameSampleDistance)
        , mArcLength(copy.mArcLength)
    {
    }

    PathController::PathController(const Nif::NiPathController* ctrl)
        : mPath(ctrl->mPathData->mKeyList, osg::Vec3f())
        , mPercent(ctrl->mPercentData->mKeyList, 1.f)
        , mFlags(ctrl->mPathFlags)
    {
    }

    PathController::PathController(const Nif::NiPathInterpolator* interpolator)
        : mFlags(interpolator->mFlags)
        , mNativeInterpolator(true)
        , mFollowAxis(interpolator->mFollowAxis)
    {
        if (interpolator->mPathData.empty() || interpolator->mPercentData.empty()
            || !interpolator->mPathData->mKeyList || !interpolator->mPercentData->mKeyList)
            throw std::runtime_error("NiPathInterpolator requires path and percent data");
        // Banking adds a separate angle about the path tangent.
        constexpr unsigned supported = Nif::NiPathController::Flag_CVDataNeedsUpdate
            | Nif::NiPathController::Flag_OpenCurve | Nif::NiPathController::Flag_ConstVelocity
            | Nif::NiPathController::Flag_Follow | Nif::NiPathController::Flag_FlipFollowAxis
            | Nif::NiPathController::Flag_AllowFlip;
        if ((mFlags & ~supported) != 0)
            throw std::runtime_error("Unsupported NiPathInterpolator flags");
        if ((mFlags & Nif::NiPathController::Flag_Follow) && (mFlags & Nif::NiPathController::Flag_AllowFlip))
        {
            if (!std::isfinite(interpolator->mSmoothing))
                throw std::runtime_error("NiPathInterpolator frame smoothing is non-finite");
            mFrameSampleDistance = std::clamp(interpolator->mSmoothing, 0.001f, 0.25f);
        }
        if ((mFlags & Nif::NiPathController::Flag_Follow) && mFollowAxis > 2)
            throw std::runtime_error("NiPathInterpolator follow axis is outside X/Y/Z");
        const auto& path = interpolator->mPathData->mKeyList;
        const auto& percent = interpolator->mPercentData->mKeyList;
        const auto validate = [](const auto& keys, const auto& valid) {
            if (keys.mKeys.empty())
                throw std::runtime_error("NiPathInterpolator has an empty key track");
            if (keys.mInterpolationType != Nif::InterpolationType_Linear
                && keys.mInterpolationType != Nif::InterpolationType_Quadratic
                && keys.mInterpolationType != Nif::InterpolationType_TCB
                && keys.mInterpolationType != Nif::InterpolationType_Constant)
                throw std::runtime_error("NiPathInterpolator has an unsupported key interpolation type");
            float previous = -std::numeric_limits<float>::infinity();
            for (const auto& [time, value] : keys.mKeys)
            {
                if (!std::isfinite(time) || time <= previous || !valid(value.mValue)
                    || ((keys.mInterpolationType == Nif::InterpolationType_Quadratic
                            || keys.mInterpolationType == Nif::InterpolationType_TCB)
                        && (!valid(value.mInTan) || !valid(value.mOutTan))))
                    throw std::runtime_error("NiPathInterpolator has invalid or unordered keys");
                previous = time;
            }
        };
        validate(*path, isValidTransformVector);
        validate(*percent, isValidTransformComponent);
        mPath = Vec3Interpolator(path, osg::Vec3f());
        mPercent = FloatInterpolator(percent, 0.f);
        if (mFlags & Nif::NiPathController::Flag_ConstVelocity)
        {
            if (path->mInterpolationType == Nif::InterpolationType_Constant)
                throw std::runtime_error("NiPathInterpolator constant velocity requires a continuous path");
            buildArcLength(*path);
        }
    }

    void PathController::buildArcLength(const Nif::Vector3KeyMap& path)
    {
        mArcLength.emplace_back(0.f, 0.);
        const auto subdivide = [&](const auto& self, float begin, const osg::Vec3f& a,
                                   float end, const osg::Vec3f& b, unsigned depth) -> void {
            const float middle = (begin + end) * 0.5f;
            const osg::Vec3f mid = mPath.interpKey(middle);
            const float quarterTime = begin + (end - begin) * 0.25f;
            const float threeQuarterTime = begin + (end - begin) * 0.75f;
            const osg::Vec3f quarter = mPath.interpKey(quarterTime);
            const osg::Vec3f threeQuarter = mPath.interpKey(threeQuarterTime);
            if (!isValidTransformVector(a) || !isValidTransformVector(b) || !isValidTransformVector(mid)
                || !isValidTransformVector(quarter) || !isValidTransformVector(threeQuarter))
                throw std::runtime_error("NiPathInterpolator path evaluation is non-finite");
            // Check parameterization as well as curvature: a straight cubic
            // can have zero chord error and still have nonconstant speed.
            const osg::Vec3d start(a);
            const osg::Vec3d delta = osg::Vec3d(b) - start;
            const auto linear = [&](float time) {
                return start + delta * ((double(time) - begin) / (double(end) - begin));
            };
            const double error = std::max({ (osg::Vec3d(mid) - linear(middle)).length(),
                (osg::Vec3d(quarter) - linear(quarterTime)).length(),
                (osg::Vec3d(threeQuarter) - linear(threeQuarterTime)).length() });
            // Use the actual rounded sample times, not nominal fractions:
            // between adjacent float times a "midpoint" can be 1/3 or 2/3.
            // Position interpolation itself also has a float roundoff floor.
            constexpr double roundoffMultiplier = 4.;
            constexpr double absoluteTolerance = 0.0001;
            constexpr double relativeTolerance = 0.0001;
            constexpr unsigned maxSubdivisionDepth = 16;
            constexpr std::size_t maxArcSamples = 262144;
            const double roundoff = roundoffMultiplier * std::numeric_limits<float>::epsilon()
                * std::max(start.length(), osg::Vec3d(b).length());
            const double tolerance = absoluteTolerance + delta.length() * relativeTolerance + roundoff;
            if (error > tolerance)
            {
                if (depth == maxSubdivisionDepth || middle == begin || middle == end)
                    throw std::runtime_error("NiPathInterpolator arc-length precision limit exceeded");
                self(self, begin, a, middle, mid, depth + 1);
                self(self, middle, mid, end, b, depth + 1);
                return;
            }
            if (mArcLength.size() >= maxArcSamples)
                throw std::runtime_error("NiPathInterpolator arc-length sample limit exceeded");
            mArcLength.emplace_back(end, mArcLength.back().second + (osg::Vec3d(b) - osg::Vec3d(a)).length());
        };
        float begin = 0.f;
        for (const auto& [time, _] : path.mKeys)
        {
            const float end = std::clamp(time, 0.f, 1.f);
            if (end > begin)
                subdivide(subdivide, begin, mPath.interpKey(begin), end, mPath.interpKey(end), 0);
            begin = end;
        }
        if (begin < 1.f)
            subdivide(subdivide, begin, mPath.interpKey(begin), 1.f, mPath.interpKey(1.f), 0);
    }

    SceneUtil::KeyframeController::KfTransform PathController::evaluate(float time) const
    {
        if (!std::isfinite(time))
            throw std::runtime_error("NiPathInterpolator input time is non-finite");
        float parameter = getPercent(time);
        if (!std::isfinite(parameter))
            throw std::runtime_error("NiPathInterpolator percent is non-finite");
        if (!mArcLength.empty() && mArcLength.back().second > 0.)
        {
            const double distance = parameter * mArcLength.back().second;
            const auto high = std::lower_bound(mArcLength.begin(), mArcLength.end(), distance,
                [](const auto& sample, double value) { return sample.second < value; });
            if (high == mArcLength.begin())
                parameter = high->first;
            else if (high == mArcLength.end())
                parameter = 1.f;
            else
            {
                const auto low = std::prev(high);
                const double fraction = (distance - low->second) / (high->second - low->second);
                parameter = low->first + (high->first - low->first) * fraction;
            }
        }
        SceneUtil::KeyframeController::KfTransform result;
        result.mTranslation = mPath.interpKey(parameter);
        if (!isValidTransformVector(*result.mTranslation))
            throw std::runtime_error("NiPathInterpolator translation is non-finite");
        if (mNativeInterpolator && (mFlags & Nif::NiPathController::Flag_Follow))
        {
            constexpr float epsilon = 0.0001f;
            const auto sample = [&](float offset) {
                const float u = parameter + offset;
                return mPath.interpKey((mFlags & Nif::NiPathController::Flag_OpenCurve)
                    ? std::clamp(u, 0.f, 1.f) : u - std::floor(u));
            };
            osg::Vec3f tangent = sample(epsilon) - sample(-epsilon);
            if (!isValidTransformVector(tangent))
                throw std::runtime_error("NiPathInterpolator tangent is non-finite");
            if (tangent.normalize() > 0.f)
            {
                osg::Vec3f axis;
                axis[mFollowAxis] = (mFlags & Nif::NiPathController::Flag_FlipFollowAxis) ? -1.f : 1.f;
                osg::Quat rotation;
                rotation.makeRotate(axis, tangent);
                if (mFrameSampleDistance > 0.f)
                {
                    // With AllowFlip the second axis tracks the curve normal, including through loops.
                    const osg::Vec3f center = *result.mTranslation;
                    osg::Vec3f incoming = center - sample(-mFrameSampleDistance);
                    osg::Vec3f outgoing = sample(mFrameSampleDistance) - center;
                    if (incoming.normalize() > 0.f && outgoing.normalize() > 0.f)
                    {
                        osg::Vec3f normal = outgoing - incoming;
                        normal -= tangent * (normal * tangent);
                        if (normal.normalize() > 1e-5f)
                        {
                            osg::Vec3f secondary;
                            secondary[(mFollowAxis + 1) % 3] = 1.f;
                            const osg::Vec3f initialNormal = rotation * secondary;
                            const float roll = std::atan2((initialNormal ^ normal) * tangent, initialNormal * normal);
                            rotation *= osg::Quat(roll, tangent);
                        }
                    }
                }
                result.mRotation = rotation;
            }
        }
        return result;
    }

    float PathController::getPercent(float time) const
    {
        float percent = mPercent.interpKey(time);
        if (percent < 0.f)
            percent = std::fmod(percent, 1.f) + 1.f;
        else if (percent > 1.f)
            percent = std::fmod(percent, 1.f);
        return percent;
    }

    void PathController::operator()(NifOsg::MatrixTransform* node, osg::NodeVisitor* nv)
    {
        if (mPath.empty() || mPercent.empty() || !hasInput())
        {
            traverse(node, nv);
            return;
        }

        float time = getInputValue(nv);
        const auto transform = evaluate(time);
        node->setTranslation(*transform.mTranslation);
        if (transform.mRotation)
            node->setRotation(*transform.mRotation);

        traverse(node, nv);
    }

    LookAtController::LookAtController(const Nif::NiLookAtController& ctrl)
        : mFlags(ctrl.mLookAtFlags)
    {
    }

    LookAtController::LookAtController(const LookAtController& copy, const osg::CopyOp& copyop)
        : SceneUtil::NodeCallback<LookAtController, NifOsg::MatrixTransform*>(copy, copyop)
        , SceneUtil::Controller(copy)
        , mFlags(copy.mFlags)
        , mTarget(copy.mTarget)
    {
    }

    void LookAtController::setTarget(osg::Group* target)
    {
        mTarget = target;
    }

    void LookAtController::operator()(NifOsg::MatrixTransform* node, osg::NodeVisitor* nv)
    {
        osg::ref_ptr<osg::Group> target;
        if (!mTarget.lock(target))
        {
            traverse(node, nv);
            return;
        }

        osg::MatrixList targetMats = target->getWorldMatrices();
        if (targetMats.empty())
        {
            traverse(node, nv);
            return;
        }

        const osg::NodePath& nodePath = nv->getNodePath();
        const osg::Matrixf nodeWorldMat = osg::computeLocalToWorld(nodePath);
        osg::Vec3f worldDir = targetMats.front().getTrans() - nodeWorldMat.getTrans();
        float len = worldDir.length();
        if (len < 1e-6f)
        {
            traverse(node, nv);
            return;
        }

        worldDir /= len;

        osg::Matrixf parentWorldInv;
        if (const auto parent = SceneUtil::NifSceneTraversal::nativeRootParentWorld(nv, node))
        {
            if (!parentWorldInv.invert(parent->toMatrix()))
            {
                traverse(node, nv);
                return;
            }
        }
        else if (nodePath.size() > 1 && !SceneUtil::NifSceneTraversal::isReferenceRoot(nv, node))
        {
            osg::NodePath parentPath(nodePath.begin(), nodePath.end() - 1);
            osg::Matrixf parentWorld = osg::computeLocalToWorld(parentPath);
            if (!parentWorldInv.invert(parentWorld))
            {
                traverse(node, nv);
                return;
            }
        }

        // Build a constrained look-at rotation matrix.
        // Which axis is "forward" depends on the flag; preferred up is world Z.
        // Per MWSE: negate forward when flip is NOT set. No idea why.
        osg::Vec3f forward = osg::Matrixf::transform3x3(worldDir, parentWorldInv);
        forward.normalize();
        if (!(mFlags & Nif::NiLookAtController::Flag_Flip))
            forward = -forward;

        osg::Vec3f up = osg::Matrixf::transform3x3(osg::Vec3f(0.f, 0.f, 1.f), parentWorldInv);
        up.normalize();

        osg::Vec3f left = up ^ forward;
        float leftLen = left.length();
        if (leftLen < 1e-6f)
        {
            traverse(node, nv);
            return;
        }

        left /= leftLen;
        up = forward ^ left;

        osg::Vec3f rowX, rowY, rowZ;
        if (mFlags & Nif::NiLookAtController::Flag_LookZAxis)
        {
            rowX = left;
            rowY = up;
            rowZ = forward;
        }
        else if (mFlags & Nif::NiLookAtController::Flag_LookYAxis)
        {
            rowX = forward ^ up;
            rowY = forward;
            rowZ = up;
        }
        else
        {
            rowX = forward;
            rowY = left;
            rowZ = up;
        }

        osg::Matrixf rotMat(rowX.x(), rowX.y(), rowX.z(), 0.0, rowY.x(), rowY.y(), rowY.z(), 0.0, rowZ.x(), rowZ.y(),
            rowZ.z(), 0.0, 0.0, 0.0, 0.0, 1.0);

        osg::Quat rotation;
        rotation.set(rotMat);
        node->setRotation(rotation);

        traverse(node, nv);
    }

    void LookAtController::remapTargets(const SceneUtil::CopyOp& copyop)
    {
        if (!mTarget)
            return;

        if (osg::Node* clonedTarget = copyop.getClonedNode(mTarget.get()))
            mTarget = clonedTarget->asGroup();
    }

}
