#ifndef OPENMW_MWMECHANICS_OBLIVIONSCRIPTLOS_H
#define OPENMW_MWMECHANICS_OBLIVIONSCRIPTLOS_H

namespace MWWorld
{
    class ConstPtr;
    class World;
}

namespace MWMechanics
{
    bool oblivionScriptLineOfSight(MWWorld::World& world, const MWWorld::ConstPtr& observer,
        const MWWorld::ConstPtr& target);
}

#endif
