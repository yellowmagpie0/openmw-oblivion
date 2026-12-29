#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace SceneUtil
{
    // An external KF can animate a named shape on an attached model.
    // The sampler takes source time, just like the sequence's raw keys.
    struct SequenceMorph
    {
        std::string mNode;
        std::string mFrame;
        std::function<float(float)> mSample;
    };

    // Original controller-sequence coordinates, before renderer normalization.
    // Raw keys retain their authored order/text; interpretation belongs to the
    // consuming game profile, not the shared renderer.
    struct ControllerSequenceMetadata
    {
        std::string mGroup;
        // Authored NiControllerSequence name, before resource aliases or native
        // group suffix handling. A KF filename need not name the same group.
        std::string mSequenceName;
        // Authored sequence root name, retained verbatim for native scene binding.
        std::string mAccumRootName;
        float mStartTime = 0;
        float mStopTime = 0;
        float mFrequency = 1;
        // Serialized NiControllerSequence cycle type and the coordinates used
        // by the multiplexed renderer track. These are not the raw key times.
        std::uint32_t mCycleType = 2;
        float mTimelineStart = 0;
        float mTimelineStop = 0;
        std::vector<std::pair<float, std::string>> mTextKeys;
        // Native sequence mixing uses the authored weight and each transform
        // block's priority. Keep raw names/order/duplicates for the consumer;
        // a map would silently choose a priority for ambiguous bindings.
        float mWeight = 1;
        std::vector<std::pair<std::string, std::uint8_t>> mTransformPriorities;
        std::vector<std::shared_ptr<const SequenceMorph>> mMorphs;
        friend bool operator==(const ControllerSequenceMetadata&, const ControllerSequenceMetadata&) = default;
    };
}
