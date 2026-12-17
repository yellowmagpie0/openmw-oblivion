#ifndef OPENMW_MWMECHANICS_OBLIVIONMAGICCASTER_H
#define OPENMW_MWMECHANICS_OBLIVIONMAGICCASTER_H

namespace MWBase { class World; }
namespace MWWorld { class Ptr; }

namespace MWMechanics
{
    // Use current equipment. NPCs, creatures and players in god mode cast at full power.
    float oblivionCombatSpellPower(MWBase::World& world, const MWWorld::Ptr& actor);
}

#endif
