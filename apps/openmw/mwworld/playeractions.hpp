#pragma once

#include <cstddef>
#include <optional>

#include <osg/Vec3f>

namespace VFS
{
    class Manager;
}

namespace MWWorld
{
    class World;
    class Ptr;

    // Installed at load time for player input, movement and view updates.
    struct PlayerActions
    {
        // A missing result delegates to the ordinary stack move. A handled
        // drop (including a refusal) must not debit the source a second time.
        std::optional<Ptr> (*mDrop)(World&, const Ptr&, const Ptr&, std::size_t, float, float);
        bool (*mYaw)(World&, float);
        bool (*mCanActivate)(World&, const Ptr& player, const Ptr& target);
        // No answer leaves combat status to the default mechanics manager.
        std::optional<bool> (*mInCombat)(const World&, const Ptr&);
        bool (*mSpendJump)(World&, const Ptr&);
        void (*mPlayerJump)(World&, const Ptr&, bool groundedTakeoff, float impulse, float before, float after);
        // Optional per-frame view adjustment from the active game's actor values.
        float (*mNightEye)(const World&) = nullptr;
        osg::Vec3f (*mNightEyeColor)(const VFS::Manager&) = nullptr;
    };
}
