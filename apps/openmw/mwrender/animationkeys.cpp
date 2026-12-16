#include "animation.hpp"

#include <components/sceneutil/keyframe.hpp>

#include <stdexcept>

namespace MWRender
{
    float Animation::getTextKeyTimeInGroup(std::string_view group, std::string_view keyPrefix)
    {
        ensureAnimSource(group);
        const auto inspect = [&](const SceneUtil::TextKeyMap& keys, const AnimState& bounds) {
            for (auto it = keys.lowerBound(bounds.mStartTime), end = keys.upperBound(bounds.mStopTime);
                 it != end; ++it)
                if (it->second.starts_with(keyPrefix))
                    return it->first;
            return -1.f;
        };
        const auto state = mStates.find(group);
        if (state != mStates.end())
        {
            AnimState bounds;
            const auto& keys = state->second.mSource->getTextKeys();
            return reset(bounds, keys, group, "start", "stop", 0, false) ? inspect(keys, bounds) : -1.f;
        }
        for (auto it = mAnimSources.rbegin(); it != mAnimSources.rend(); ++it)
        {
            AnimState bounds;
            const auto& keys = (*it)->getTextKeys();
            if (reset(bounds, keys, group, "start", "stop", 0, false))
                return inspect(keys, bounds);
        }
        return -1.f;
    }

    std::shared_ptr<Animation::AnimSource> Animation::nativeSequenceSource(std::string_view group)
    {
        ensureAnimSource(group);
        const auto playing = mStates.find(group);
        if (playing != mStates.end())
            return playing->second.mSource;
        for (auto it = mAnimSources.rbegin(); it != mAnimSources.rend(); ++it)
        {
            AnimState bounds;
            if (reset(bounds, (*it)->getTextKeys(), group, "start", "stop", 0, false))
                return *it;
        }
        return {};
    }

    const SceneUtil::ControllerSequenceMetadata* Animation::getControllerSequenceMetadata(std::string_view group)
    {
        const auto source = nativeSequenceSource(group);
        const SceneUtil::ControllerSequenceMetadata* result = nullptr;
        if (source)
            for (const auto& sequence : source->mKeyframes->mControllerSequences)
                if (Misc::StringUtils::ciEqual(sequence.mGroup, group))
                {
                    if (result) return nullptr;
                    result = &sequence;
                }
        return result;
    }

    std::string_view Animation::getActiveAnimationGroup(BoneGroup group) const
    {
        const auto mask = static_cast<std::size_t>(group);
        if (mask >= sNumBlendMasks)
            throw std::invalid_argument("invalid animation body mask");
        auto active = mStates.end();
        for (auto state = mStates.begin(); state != mStates.end(); ++state)
            if (state->second.blendMaskContains(mask)
                && (active == mStates.end() || active->second.mPriority[group] < state->second.mPriority[group]))
                active = state;
        return active == mStates.end() ? std::string_view{} : std::string_view(active->first);
    }
}
