#pragma once

#include <components/esm/refid.hpp>

namespace MWBase { class World; }

namespace MWWorld
{
    class Ptr;

    // Script property setters can run later than the cache write. Both use
    // the same stat identifier and the rules of the current world.
    struct StatKey
    {
        enum Kind { Resource, Attribute, Skill, Ai } mKind;
        int mIndex = 0;
        ESM::RefId mSkill{};
    };

    struct BindingRules
    {
        float (*mCacheBase)(const Ptr&, StatKey, float);
        void (*mWrite)(const Ptr&, StatKey, std::string_view property, float);
        float (*mSkillRequirement)(const Ptr&, const ESM::RefId&);
        void (*mReputation)(const Ptr&, int);
        void (*mCrime)(int);
        bool (*mParalyzed)(MWBase::World&, const Ptr&);
        ESM::RefId (*mWeatherRegion)(MWBase::World&);
    };
}
