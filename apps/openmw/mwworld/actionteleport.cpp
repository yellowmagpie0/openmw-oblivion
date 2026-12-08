#include "actionteleport.hpp"

#include <components/debug/debuglog.hpp>
#include <components/esm3/loadcell.hpp>
#include <components/esm3/loadmgef.hpp>

#include "../mwbase/environment.hpp"
#include "../mwbase/luamanager.hpp"
#include "../mwbase/mechanicsmanager.hpp"
#include "../mwbase/world.hpp"

#include "../mwmechanics/actorutil.hpp"
#include "../mwmechanics/creaturestats.hpp"

#include "../mwworld/cellstore.hpp"
#include "../mwworld/class.hpp"
#include "../mwworld/worldmodel.hpp"

#include "player.hpp"
#include "oblivionmaptravel.hpp"
#include "worldimp.hpp"

namespace MWWorld
{
    ActionTeleport::ActionTeleport(ESM::RefId cellId, const ESM::Position& position, bool teleportFollowers,
        ESM::FormId destinationDoor, bool teleportOblivionParty)
        : Action(true)
        , mCellId(cellId)
        , mPosition(position)
        , mTeleportFollowers(teleportFollowers)
        , mDestinationDoor(destinationDoor)
        , mTeleportOblivionParty(teleportOblivionParty)
    {
    }

    void ActionTeleport::executeImp(const Ptr& actor)
    {
        if (mTeleportOblivionParty)
        {
            auto& world = static_cast<World&>(*MWBase::Environment::get().getWorld());
            if (actor == world.getPlayerPtr())
            {
                teleportOblivionParty(world, mCellId, mPosition, mDestinationDoor);
                return;
            }
        }
        if (mTeleportFollowers)
        {
            // Find any NPCs that are following the actor and teleport them with him
            std::set<MWWorld::Ptr> followers;

            bool toExterior = MWBase::Environment::get().getWorldModel()->getCell(mCellId).isExterior();
            getFollowers(actor, followers, toExterior, true);

            for (std::set<MWWorld::Ptr>::iterator it = followers.begin(); it != followers.end(); ++it)
                teleport(*it);
        }

        teleport(actor);
    }

    void ActionTeleport::teleport(const Ptr& actor)
    {
        MWBase::World* world = MWBase::Environment::get().getWorld();
        MWWorld::WorldModel* worldModel = MWBase::Environment::get().getWorldModel();
        auto& stats = actor.getClass().getCreatureStats(actor);
        stats.land(actor == world->getPlayerPtr());
        stats.setTeleported(true);

        Ptr teleported;
        if (actor == world->getPlayerPtr())
        {
            world->getPlayer().setTeleported(true);
            // A native interior can have multiple landings sharing the same
            // horizontal coordinates. Keep the authored height for same-cell
            // teleports instead of tracing down through the entire tower.
            const bool sameOblivionInterior = world->getGameProfile() == ESM::GameProfile::Oblivion
                && actor.isInCell() && !actor.getCell()->isExterior() && actor.getCell()->getCell()->getId() == mCellId;
            world->changeToCell(mCellId, mPosition, !sameOblivionInterior);
            teleported = world->getPlayerPtr();
            if (world->getGameProfile() == ESM::GameProfile::Oblivion)
            {
                auto& nativeWorld = static_cast<World&>(*world);
                const auto feet = teleported.getRefData().getPosition().asVec3();
                const auto clear = nativeWorld.findClearDoorArrival(teleported, feet, mDestinationDoor);
                if (clear && *clear != feet)
                {
                    teleported = world->moveObject(teleported, *clear);
                    Log(Debug::Verbose) << "Placed player beside occupied door arrival in " << mCellId;
                }
            }
        }
        else
        {
            if (actor.getClass().getCreatureStats(actor).getAiSequence().isInCombat(world->getPlayerPtr()))
            {
                actor.getClass().getCreatureStats(actor).getAiSequence().stopCombat();
                return;
            }
            else
                teleported = world->moveObject(actor, &worldModel->getCell(mCellId), mPosition.asVec3(), true, true);
        }

        if (!world->isWaterWalkingCastableOnTarget(teleported) && MWMechanics::hasWaterWalking(teleported))
            teleported.getClass()
                .getCreatureStats(teleported)
                .getActiveSpells()
                .purgeEffect(actor, ESM::MagicEffect::WaterWalking);

        MWBase::Environment::get().getLuaManager()->objectTeleported(teleported);
    }

    void ActionTeleport::getFollowers(
        const MWWorld::Ptr& actor, std::set<MWWorld::Ptr>& out, bool toExterior, bool includeHostiles)
    {
        std::set<MWWorld::Ptr> followers;
        MWBase::Environment::get().getMechanicsManager()->getActorsFollowing(actor, followers);

        for (std::set<MWWorld::Ptr>::iterator it = followers.begin(); it != followers.end(); ++it)
        {
            MWWorld::Ptr follower = *it;

            const ESM::RefId& script = follower.getClass().getScript(follower);

            if (!includeHostiles && follower.getClass().getCreatureStats(follower).getAiSequence().isInCombat(actor))
                continue;

            if (!toExterior && !script.empty()
                && follower.getRefData().getLocals().getIntVar(script, "stayoutside") == 1
                && follower.getCell()->getCell()->isExterior())
                continue;

            if ((follower.getRefData().getPosition().asVec3() - actor.getRefData().getPosition().asVec3()).length2()
                > 800 * 800)
                continue;

            out.emplace(follower);
        }
    }
}
