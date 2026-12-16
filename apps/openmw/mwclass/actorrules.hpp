#pragma once

namespace MWBase { class World; }
namespace MWWorld { class Ptr; }

namespace MWClass
{
    // Immutable across save changes. The class registry is process-wide,
    // so the selected rules belong to the world rather than the NPC class.
    struct ActorRules
    {
        float (*mWalkSpeed)(float speed, float encumbrance, float capacity, bool sneaking);
        float (*mRunSpeed)(float speed, float encumbrance, float capacity);
        float (*mJumpVelocity)(float skill, float encumbrance, float capacity, float fatigueTerm);
        bool mSwimAtLandSpeed;
        float (*mInventoryWeight)(MWBase::World&, const MWWorld::Ptr&, float defaultWeight);
        float (*mPlayerEncumbrance)(MWBase::World&);
        float (*mPlayerArmor)(MWBase::World&, const MWWorld::Ptr&);
        bool (*mConsume)(MWBase::World&, const MWWorld::Ptr& item, const MWWorld::Ptr& actor);
    };
}
