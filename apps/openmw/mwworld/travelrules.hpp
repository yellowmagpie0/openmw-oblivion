#pragma once

#include "../mwbase/world.hpp"
#include "../mwclass/actorrules.hpp"

#include <optional>
#include <string>
#include <vector>

namespace MWWorld
{
    struct TravelMarker
    {
        ESM::FormId mId;
        float mX, mY;
        std::string mName, mTexture;
        bool mEnabled;
    };

    struct TravelRules
    {
        std::vector<TravelMarker> (*mMarkers)(MWBase::World&, const ESM::RefId&);
        std::optional<std::string_view> (*mTravel)(MWBase::World&, ESM::FormId);
        void (*mParty)(MWBase::World&, const ESM::RefId&, const ESM::Position&, ESM::FormId);
        std::optional<ESM::RefId> (*mInteriorAtlas)(const MWBase::World&);
        Ptr (*mPlayer)(MWBase::World&, const Ptr&, const ESM::RefId&, const ESM::Position&, ESM::FormId);
        std::optional<osg::Vec3f> (*mInteriorMapPosition)(
            const MWBase::World&, const ESM::RefId& cell, const ESM::RefId& atlas);
    };

    inline const TravelRules* travelRules(const MWBase::World& world)
    {
        const auto* rules = world.classRules();
        return rules ? rules->mTravel : nullptr;
    }
}
