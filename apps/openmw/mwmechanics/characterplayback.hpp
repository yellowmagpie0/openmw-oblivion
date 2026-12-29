#pragma once

#include <memory>
#include <string>
#include <string_view>

namespace MWMechanics
{
    class CharacterController;

    // Bound once when the controller attaches to an animation. Each concrete
    // playback compiles its own character frame with direct calls inside it.
    struct CharacterPlayback
    {
        enum class IdleStance { Standing, Sneaking, Swimming };

        virtual ~CharacterPlayback() = default;
        virtual std::string idleGroup(IdleStance stance) const = 0;
        virtual std::string_view selectedIdle() const = 0;
        virtual bool loops(std::string_view group) const = 0;
        virtual bool attackPreparing(bool fallback) const = 0;
        virtual void adjustVisibility(float& visibility, float& alpha, float& chameleon) const = 0;
        virtual void update(float duration) = 0;
        virtual void cancel() = 0;
        virtual void persist() const = 0;
        virtual bool consumeTextKey(std::string_view group, std::string_view event) = 0;
    };

    using PlaybackFactory = std::unique_ptr<CharacterPlayback> (*)(CharacterController&);
}
