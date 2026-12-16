#pragma once

#include <memory>
#include <string_view>

namespace MWMechanics
{
    class CharacterController;

    // Bound once when the controller attaches to an animation. Each concrete
    // playback compiles its own character frame with direct calls inside it.
    struct CharacterPlayback
    {
        virtual ~CharacterPlayback() = default;
        virtual void update(float duration) = 0;
        virtual void cancel() = 0;
        virtual void persist() const = 0;
        virtual bool consumeTextKey(std::string_view group, std::string_view event) = 0;
    };

    using PlaybackFactory = std::unique_ptr<CharacterPlayback> (*)(CharacterController&);
}
