#include <games/oblivion/scripts/oblivionscriptmanager.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/mechanicsmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwworld/cellstore.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>

#include <components/esm4/loadcell.hpp>
#include <components/esm4/loadrefr.hpp>

#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <games/oblivion/rules/prisonproperty.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/obliviongate.hpp>
#include <games/oblivion/world/oblivionmaptravel.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <games/oblivion/world/runtimestorage.hpp>

#include <deque>
#include <limits>
#include <set>
#include <utility>

namespace MWWorld
{
    namespace
    {
        struct Prison
        {
            const ESM4::Reference* mInside;
            const ESM4::Reference* mOutside;
            const ESM4::Reference* mEvidence;
        };

        struct Location
        {
            ESM::RefId mWorldspace;
            osg::Vec3f mPosition;
        };

        // Interior coordinates are local to a building. Follow the nearest
        // ordinary exit, without loading its rooms or walking through the jail
        // markers themselves.
        Location exteriorOf(World& world, const ESM4::Cell& start, const ESM::FormKey& marker)
        {
            if (start.isExterior())
                return { start.mParent, world.getPlayerPtr().getRefData().getPosition().asVec3() };
            const auto& store = world.getStore();
            const auto& refs = store.get<ESM4::Reference>();
            std::deque<const ESM4::Cell*> cells{ &start };
            std::set<ESM::RefId> seen{ start.mId };
            while (!cells.empty())
            {
                const auto* cell = cells.front();
                cells.pop_front();
                for (const auto* door : refs.getByCell(cell->mId))
                {
                    if (door->mBaseKey == marker || door->mDoor.destDoor.isZeroOrUnset()
                        || (door->mFlags & ESM4::Rec_Deleted))
                        continue;
                    const auto* other = refs.search(door->mDoor.destDoor);
                    if (!other || (other->mFlags & ESM4::Rec_Deleted))
                        continue;
                    const auto* room = store.get<ESM4::Cell>().search(other->mParent);
                    if (!room || !seen.insert(room->mId).second)
                        continue;
                    if (room->isExterior())
                        return { room->mParent, door->mDoor.destPos.asVec3() };
                    cells.push_back(room);
                }
            }
            return { {}, world.getPlayer().getLastKnownExteriorPosition() };
        }

        std::optional<Prison> nearestPrison(World& world, bool isles)
        {
            const auto& store = world.getStore();
            const auto marker = store.findEsm4FormKey("PrisonMarker");
            const auto evidence = store.findEsm4FormKey("StolenGoods");
            const auto player = world.getPlayerPtr();
            if (!marker || !evidence || !player.isInCell())
                return {};
            const auto* origin = store.get<ESM4::Cell>().search(player.getCell()->getCell()->getId());
            if (!origin)
                return {};
            const auto location = exteriorOf(world, *origin, *marker);
            const auto& refs = store.get<ESM4::Reference>();
            std::optional<Prison> result;
            float best = std::numeric_limits<float>::max();
            for (const auto& inside : refs)
            {
                if (inside.mBaseKey != *marker || inside.mDoor.destDoor.isZeroOrUnset()
                    || (inside.mFlags & ESM4::Rec_Deleted))
                    continue;
                const auto* outside = refs.search(inside.mDoor.destDoor);
                if (!outside || outside->mBaseKey != *marker || (outside->mFlags & ESM4::Rec_Deleted)
                    || outside->mDoor.destDoor != inside.mId)
                    continue;
                const auto* room = store.get<ESM4::Cell>().search(inside.mParent);
                const auto* exit = store.get<ESM4::Cell>().search(outside->mParent);
                if (!room || room->isExterior() || !exit || !exit->isExterior())
                    continue;
                // Cyrodiil's city markers share an enable parent. Unlinked
                // test worlds also contain reciprocal prison doors.
                const bool sameRoom = room == origin;
                const bool sameWorld = exit->mParent == location.mWorldspace;
                if (!sameRoom && !sameWorld && (isles || outside->mEsp.parent.isZeroOrUnset()))
                    continue;
                const float distance = sameRoom ? -1.f : (outside->mPos.asVec3() - location.mPosition).length2();
                if (distance >= best)
                    continue;
                for (const auto* chest : refs.getByCell(room->mId))
                    if (chest->mBaseKey == *evidence && !(chest->mFlags & ESM4::Rec_Deleted))
                    {
                        result = Prison{ &inside, outside, chest };
                        best = distance;
                        break;
                    }
            }
            return result;
        }
    }

    bool OblivionScriptManager::payFine(bool waived)
    {
        const auto player = mWorld.getPlayerPtr();
        const auto key = ESM::FormKey::dynamic("player", 1);
        const auto* combat = MWMechanics::combatService(mWorld);
        const auto* values = combat ? combat->findActorValues(key) : nullptr;
        const auto bounty = values ? combat->crimeBounty(key) : std::nullopt;
        if (!bounty || *bounty < 0 || double(*bounty) > std::numeric_limits<int>::max())
            return false;
        if (waived || *bounty == 0.f)
            return MWWorld::Game::setPlayerCrimeLevel(mWorld, 0);
        const auto prison = nearestPrison(mWorld, values->mPlayerInShiveringIsles);
        const auto base = MWWorld::Game::getReferenceBaseKey(mWorld, key);
        const auto gold = mStore.findEsm4FormKey("Gold001");
        if (!base || !prison || !gold)
            return false;
        const auto chest = ptrFor(prison->mEvidence->mFormKey);
        if (chest.isEmpty() || chest.getType() != ESM::REC_CONT4)
            return false;
        chest.getClass().getContainerStore(chest);
        if (!activeSnapshot(mWorld))
            mWorld.runtimeStorage()->mSnapshots.mActive
                = std::make_unique<ESM4::RuntimeState>(MWWorld::Game::captureRuntimeState(mWorld));
        if (!referenceState(keyFor(chest)))
            return false;
        ESM4::PrisonProperty items{
            MWWorld::Game::captureInventory(mWorld, player), MWWorld::Game::captureInventory(mWorld, chest) };
        std::set<ESM::FormKey> protectedItems;
        for (const auto& item : items.mPlayer)
            if (const auto id = mResolver.toFormId(item.mBase))
                if (const auto def = OblivionProfileServices::itemDefinition(mStore, ESM::RefId(*id), &mWorld);
                    def && def->mQuestItem)
                    protectedItems.insert(item.mBase);
        const auto amount = static_cast<int>(*bounty);
        auto next = ESM4::preparePrisonProperty(
            std::move(items), ESM4::PrisonTransfer::Fine, *base, protectedItems, *gold, amount, {});
        if (!next)
            return false;
        if (next->mRemovedEquipment)
            if (auto* mechanics = MWBase::Environment::get().getMechanicsManagerOrNull())
                mechanics->cancelCombatInput(player);
        publishInventoryTransfer(player, chest, next->mPlayer, next->mEvidence);
        MWWorld::Game::setPlayerCrimeLevel(mWorld, 0);
        mPendingPrisonDoor = prison->mInside->mId;
        player.getClass().getInventoryStore(player).notifyPreparedEquipmentChange();
        if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
            windows->inventoryUpdated(player);
        trace("payfine amount=" + std::to_string(amount) + " evidence=" + prison->mEvidence->mFormKey.serialize()
            + " release=" + prison->mOutside->mFormKey.serialize());
        return true;
    }

    void OblivionScriptManager::finishPrisonTravel()
    {
        if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull(); windows && windows->isGuiMode())
            return;
        const auto doorId = std::exchange(mPendingPrisonDoor, std::nullopt);
        const auto& refs = mStore.get<ESM4::Reference>();
        const auto* door = doorId ? refs.search(*doorId) : nullptr;
        const auto* marker = door ? refs.search(door->mDoor.destDoor) : nullptr;
        if (marker)
            teleportOblivionParty(mWorld, oblivionGateLandingCell(mWorld, *marker), door->mDoor.destPos);
    }
}
