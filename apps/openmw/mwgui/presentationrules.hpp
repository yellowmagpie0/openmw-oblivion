#pragma once

#include "../mwbase/world.hpp"
#include "../mwclass/actorrules.hpp"

#include <optional>
#include <string>
#include <vector>

namespace MWGui
{
    struct Spell;
    class MenuView;

    struct SpellDisplay
    {
        std::string mName, mDescription, mIcon;
    };

    struct ActiveIcon
    {
        ESM::RefId mId;
        std::string_view mName; // Record storage, valid for the current update.
        std::optional<float> mRemaining;
        float mDuration = 0;
        // A spell or item can have several simultaneous effects. Keep
        // the source for the journal and resolve its HUD symbol separately.
        ESM::RefId mIconId{};
    };

    struct HudTarget
    {
        int mIcon = 0;
        bool mVisible = false;
        bool mShowHealth = false;
    };

    enum class SaveEvent
    {
        Sleep,
        Wait,
        Travel,
    };

    struct PresentationRules
    {
        void (*mList)(MWBase::World&, const MWWorld::Ptr&, const std::string&, std::vector<Spell>&);
        SpellDisplay (*mDisplay)(MWBase::World&, const ESM::RefId&);
        std::vector<ActiveIcon> (*mActive)(MWBase::World&);
        float (*mHealthBarTime)(const MWBase::World&);
        bool mFade;
        bool mShowClassPortrait;
        bool mAllowSpellRemoval;
        std::optional<int> mCastChance;
        HudTarget (*mTarget)(MWBase::World&, MenuView&, const MWWorld::Ptr&) = nullptr;
        bool (*mAutosave)(SaveEvent) = nullptr;
        const char* mNearbyPin = nullptr;
        const char* mDestinationPin = nullptr;
        std::string (*mTravelPrompt)(const MWBase::World&, std::string_view) = nullptr;
        void (*mStatus)(MWBase::World&, MenuView&) = nullptr;
        bool (*mUseIsCrime)(MWBase::World&, const MWWorld::Ptr&) = nullptr;
        std::string (*mCrimeMessage)(const MWBase::World&, int bounty) = nullptr;
        void (*mMapDoors)(const MWBase::World&, const MWWorld::CellStore&, std::vector<MWBase::World::DoorMarker>&)
            = nullptr;
        const char* mDoorPin = nullptr;
    };

    inline const PresentationRules* presentationRules(const MWBase::World& world)
    {
        const auto* rules = world.classRules();
        return rules ? rules->mPresentation : nullptr;
    }
}
