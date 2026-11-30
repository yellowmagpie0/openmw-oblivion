#ifndef OPENMW_MWWORLD_OBLIVIONANIMATEDREFERENCE_H
#define OPENMW_MWWORLD_OBLIVIONANIMATEDREFERENCE_H

#include <optional>
#include <string_view>

#include <components/esm3/animationstate.hpp>

namespace Nif { class FileView; }
namespace Resource { class ResourceSystem; }
namespace MWWorld
{
    class ConstPtr;
    std::optional<ESM::AnimationState::ScriptedAnimation> pendingOblivionActivatorAnimation(
        const ConstPtr& ptr, Resource::ResourceSystem* resources, std::string_view group);

    // Scenery with multiple positive-mass keyframed bodies, optionally anchored
    // by mass-zero fixed bodies. Ordinary mass-zero doors remain excluded.
    bool isOblivionAnimatedReferenceAsset(Nif::FileView file);
}
#endif
