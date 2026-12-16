#include "posesnapshot.hpp"
#include "actormovementstate.hpp"
#include "runtimelimits.hpp"

#include <cmath>
#include <limits>
#include <set>
#include <stdexcept>
#include <utility>

namespace ESM4
{
    void RuntimeActorMovement::validate() const
    {
        if (mBase.isNull())
            throw std::runtime_error("Missing TES4 movement actor base");
        const auto finite = [](const auto& vector) {
            for (const auto value : vector)
                if (!std::isfinite(value) || std::abs(value) > std::numeric_limits<float>::max())
                    throw std::runtime_error("Invalid TES4 actor movement vector");
        };
        finite(mPosition);
        finite(mPreviousPosition);
        for (const auto* vector : {&mSimulationPosition, &mVelocity, &mPositionOffset, &mInertia, &mLastStuckPosition})
            finite(*vector);
    }

    void RuntimeMeleePoseTrack::validate() const
    {
        if (mBone.empty() || mBone.size() > sMaximumStringSize || mBone.find('\0') != std::string::npos
            || !std::isfinite(mScale))
            throw std::runtime_error("Invalid TES4 captured melee pose track");
        for (float value : mTranslation)
            if (!std::isfinite(value)) throw std::runtime_error("Nonfinite TES4 captured pose translation");
        bool rotation = false;
        for (float value : mRotation)
        {
            if (!std::isfinite(value)) throw std::runtime_error("Nonfinite TES4 captured pose rotation");
            rotation |= value != 0;
        }
        if (!rotation) throw std::runtime_error("Zero TES4 captured pose quaternion");
    }

    void RuntimeMeleePoseSnapshot::validate() const
    {
        if (!std::isfinite(mDestinationFrame) || mTracks.size() > sMaximumCollectionSize)
            throw std::runtime_error("Invalid TES4 melee pose snapshot");
        std::set<std::string> bones;
        for (const auto& track : mTracks)
        {
            track.validate();
            auto bone = track.mBone;
            for (char& value : bone)
                if (value >= 'A' && value <= 'Z') value += 'a' - 'A';
            if (!bones.insert(std::move(bone)).second)
                throw std::runtime_error("Duplicate TES4 captured pose bone");
        }
    }
}
