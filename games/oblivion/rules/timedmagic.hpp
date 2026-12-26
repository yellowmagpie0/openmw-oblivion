#pragma once

#include <components/esm/formkey.hpp>
#include <components/esm4/actorvalueids.hpp>

#include <cmath>
#include <stdexcept>

namespace ESM4
{
    // Player-applied effects are owned by the recipient. The lifetime and
    // resolved magnitude survive use of the last bottle, scroll or charge.
    enum class MagicOrigin : std::uint8_t { Potion, Poison, Spell, Scroll, Strike, Apparel, Ingredient };

    struct TimedMagic
    {
        ESM::FormKey mSource;
        MagicOrigin mOrigin{};
        std::uint32_t mApplication = 0;
        std::uint32_t mCode = 0;
        std::uint32_t mActorValue = 0;
        float mMagnitude = 0;
        float mDuration = 0;
        float mElapsed = 0;

        void validate() const
        {
            if ((!mSource.isContent() && !(mSource.isDynamic() && mSource.mNamespace == "shared-item"))
                || !mSource.mValue || ESM::FormKey::deserialize(mSource.serialize()) != mSource
                || mOrigin > MagicOrigin::Ingredient || !mApplication || !mCode
                || (mActorValue >= AV::Count && mActorValue != 0xffffffffu)
                || !(mMagnitude >= 0.f && mMagnitude <= 65535.f) || !(mDuration > 0.f && mDuration <= 65535.f)
                || !(mElapsed >= 0.f && mElapsed < mDuration))
                throw std::invalid_argument("Invalid TES4 magic source, magnitude or lifetime");
        }

        friend bool operator==(const TimedMagic&, const TimedMagic&) = default;
    };
}
