#pragma once

#include "../mwclass/itemrules.hpp"

namespace MWMechanics
{
    struct ServiceRules
    {
        void (*mRepair)(MWBase::World&, const MWWorld::Ptr& player, const MWWorld::Ptr& tool, const MWWorld::Ptr& item);
        int (*mRepairCost)(int basePrice, int condition, int maximum);
        int (*mTrainingCost)(int skill);
        float (*mSkillProgress)(const MWWorld::Ptr&, const ESM::RefId&);
    };
}
