#pragma once

#include <memory>

namespace ESM { struct NPC; class RefId; struct Class; }
namespace MWGui { struct PresentationRules; }
namespace MWBase { class World; }
namespace MWWorld { class Ptr; class World; class InventoryStore; struct TravelRules; }

namespace MWClass
{
    // Immutable across save changes. The class registry is process-wide,
    // so the selected rules belong to the world rather than the NPC class.
    enum class CharacterChange { Rebuild, Race, Class, BirthSign };

    struct ItemRules;

    struct ActorRules
    {
        // Stage before publishing custom data. Restore the actor view only once
        // the inventory and stats can be accessed without recursive construction.
        std::unique_ptr<MWWorld::InventoryStore> (*mSavedInventory)(const MWWorld::World&, const MWWorld::Ptr&);
        void (*mAfterActorCreated)(MWWorld::World&, const MWWorld::Ptr&);
        void (*mRebuild)(MWBase::World&, const ESM::NPC&, const ESM::RefId&, const ESM::Class*, CharacterChange);
        float (*mWalkSpeed)(float speed, float encumbrance, float capacity, bool sneaking);
        float (*mRunSpeed)(float speed, float encumbrance, float capacity);
        float (*mJumpVelocity)(float skill, float encumbrance, float capacity, float fatigueTerm);
        bool mSwimAtLandSpeed;
        float (*mInventoryWeight)(MWBase::World&, const MWWorld::Ptr&, float defaultWeight);
        float (*mPlayerEncumbrance)(MWBase::World&);
        float (*mPlayerArmor)(MWBase::World&, const MWWorld::Ptr&);
        bool (*mQuestItem)(MWBase::World&, const MWWorld::Ptr&);
        const MWWorld::TravelRules* mTravel = nullptr;
        const MWGui::PresentationRules* mPresentation = nullptr;
        const ItemRules* mItems = nullptr;
        bool (*mWaterWalking)(const MWWorld::Ptr&) = nullptr;
        bool mKeepOpenDialogue = false;
        bool mSeparateMagic = false;
        bool (*mConsume)(MWBase::World&, const MWWorld::Ptr& item, const MWWorld::Ptr& actor);
        bool (*mHidePlayerQuestItems)(const MWBase::World&) = nullptr;
    };
}
