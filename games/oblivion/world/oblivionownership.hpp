#ifndef OPENMW_MWWORLD_OBLIVIONOWNERSHIP_HPP
#define OPENMW_MWWORLD_OBLIVIONOWNERSHIP_HPP

#include <components/esm/formid.hpp>

namespace ESM4 { struct Npc; }

namespace MWWorld
{
    class ESMStore;
    // Winning native Player metadata; actor-value overrides keep their independent dynamic base.
    const ESM4::Npc& oblivionPlayerBase(const ESMStore& store);
    class World;
    class Ptr;
    class ConstPtr;
    // Check a single carried stack. Purchased and stolen copies of the
    // same base item retain separate ownership in the native inventory.
    bool oblivionItemIsStolen(const World& world, const ConstPtr& item);
    Ptr receiveOblivionItem(const Ptr& receiver, const Ptr& source, const Ptr& transferred, int count, bool autoEquip);
    bool isOblivionPeacefulNpc(World& world, const Ptr& actor);
    inline constexpr char CaughtPickpocketKey[] = "native.crime.caught_pickpocket";
    void recordOblivionPickpocketDetection(World& world, const Ptr& victim);
    bool caughtOblivionPickpocket(const World& world, const Ptr& victim);
    void recordOblivionProvocation(World& world, const Ptr& victim);
    void reportOblivionMurder(World& world, const ESM::FormKey& victim);
    float oblivionCrimeAlarmRadius(const World& world);
    void reportOblivionTrespass(World& world);
    bool oblivionTakingIsTheft(World& world, const ConstPtr& target);
    void recordOblivionHorseTheft(World& world, const Ptr& horse);
    void recordOblivionGrab(World& world, const Ptr& source, int unitValue);
    void recordOblivionTheft(World& world, const Ptr& source, const Ptr& item, int count);
    // Read-only native ARMO/CLOT REFR owner resolution, including direct teleport owner
    // and current-cell inheritance. Does not create actor inventory/custom data.
    ESM::FormId oblivionBipedReferenceOwner(World& world, const ConstPtr& reference);
    class CellStore;
    // Positive native CELL claim, not legality/access or permission-global
    // policy. Reads winning CELL/NPC_/FACT records and static base membership.
    // Native faction mutation/persistence is a separate pending authority;
    // do not route mutable faction commands through a parallel TES3 map.
    // Unknown/stale bindings reject rather than becoming unowned/no-claim.
    bool oblivionActorHasCellOwnershipClaim(World& world, const Ptr& actor, const CellStore& cell);
    bool oblivionPlayerHasDoorOwnershipClaim(World& world, const ConstPtr& door, const Ptr& actor);
}

#endif
