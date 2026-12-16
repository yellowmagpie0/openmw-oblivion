#pragma once

#include <optional>

namespace MWWorld
{
    class World;
    class Ptr;

    // Installed at load time. Only queried for the corresponding player
    // event or a jump that reached physics, never for each physics step.
    struct PlayerActions
    {
        bool (*mYaw)(World&, float);
        bool (*mCanActivate)(World&, const Ptr& player, const Ptr& target);
        // No answer leaves combat status to the default mechanics manager.
        std::optional<bool> (*mInCombat)(const World&, const Ptr&);
        bool (*mSpendJump)(World&, const Ptr&);
        void (*mPlayerJump)(World&, const Ptr&, bool groundedTakeoff, float impulse, float before, float after);
    };
}
