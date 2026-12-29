#include <games/oblivion/rules/actorclock.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <games/oblivion/world/magicitems.hpp>
#include <games/oblivion/world/oblivionownership.hpp>
#include <apps/openmw/mwworld/travelrules.hpp>
#include <apps/openmw/mwworld/worldspaceutils.hpp>
#include "oblivionmaptravel.hpp"

#include <algorithm>
#include <cmath>
#include <set>

#include <components/debug/debuglog.hpp>
#include <components/esm/util.hpp>
#include <components/esm4/loadcell.hpp>
#include <components/esm4/loadrefr.hpp>
#include <components/esm4/loadwrld.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/mechanicsmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <games/oblivion/mechanics/oblivionai.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>

#include <apps/openmw/mwworld/actionteleport.hpp>
#include <apps/openmw/mwworld/cellstore.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/datetimemanager.hpp>
#include "oblivionactorstats.hpp"
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>

namespace MWWorld
{
    namespace
    {
        const ESM4::Reference* findStable(World& world, const ESM4::Reference& marker, const ESM::RefId& province)
        {
            if (marker.mMapMarker != ESM4::Map_City)
                return nullptr;
            const auto& store = world.getStore();
            const auto base = store.findEsm4FormKey("HorseMarker");
            if (!base)
                return nullptr;

            // City markers include locations on the main map (Anvil
            // Lighthouse) and in child worlds (the gates). Bound the
            // search to the surroundings, so a city without stables
            // such as Kvatch cannot borrow those of the next city.
            const float radius = 8.f * ESM::getCellSize(province);
            float nearest = radius * radius;
            const ESM4::Reference* result = nullptr;
            for (const auto& ref : store.get<ESM4::Reference>())
            {
                if (ref.mBaseKey != *base || (ref.mFlags & ESM4::Rec_Deleted))
                    continue;
                const auto* cell = store.get<ESM4::Cell>().search(ref.mParent);
                if (!cell || cell->mParent != province || !cell->isExterior()
                    || !Game::getReferenceEnabled(world, ref.mFormKey).value_or(!(ref.mFlags & ESM4::Rec_Disabled)))
                    continue;
                const float dx = ref.mPos.pos[0] - marker.mPos.pos[0];
                const float dy = ref.mPos.pos[1] - marker.mPos.pos[1];
                const float distance = dx * dx + dy * dy;
                if (distance < nearest)
                {
                    nearest = distance;
                    result = &ref;
                }
            }
            return result;
        }

        struct HorseArrival
        {
            ESM::FormKey mHorse;
            bool mRiding = false;
            bool mStabled = false;
        };

        HorseArrival moveTravelHorse(World& world, const ESM4::Reference& marker, const ESM::RefId& destination,
            const ESM::RefId& province)
        {
            auto* ai = MWMechanics::packageService(world);
            if (!ai)
                return {};
            const auto player = world.getPlayerPtr();
            const auto* rider = ai->state(player);
            const bool mounted = rider && !rider->mMount.isNull();
            const auto key = mounted ? rider->mMount : ai->playersLastRiddenHorse();
            if (key.isNull())
                return {};
            auto horse = ai->resolveReference(key);
            if (horse.isEmpty() || !horse.isInCell() || !horse.getCell()->isExterior() || horse.mRef->isDeleted()
                || !ai->isHorse(horse)
                || !horse.getRefData().isEnabled() || horse.getClass().getCreatureStats(horse).isDead())
                return {};
            if (!mounted)
            {
                const auto* state = ai->state(horse);
                if ((state && !state->mRider.isNull()) || oblivionTakingIsTheft(world, horse))
                    return {};
            }
            if (resolveWorldspaceInheritance(world.getStore().get<ESM4::World>(),
                    horse.getCell()->getCell()->getWorldSpace(), ESM4::World::UseFlag_Map) != province)
                return {};

            const auto* stable = findStable(world, marker, province);
            if (mounted && (stable || destination != province))
                ai->dismountHorse(player);
            if (!stable && destination != province)
                return {};

            ESM::Position landing = stable ? stable->mPos : marker.mPos;
            if (!mounted && !stable)
            {
                // Leave space behind a pedestrian on the same road.
                landing.pos[0] -= 192.f * std::sin(landing.rot[2]);
                landing.pos[1] -= 192.f * std::cos(landing.rot[2]);
            }
            const auto location = ESM::positionToExteriorCellLocation(landing.pos[0], landing.pos[1], province);
            auto& cell = world.getWorldModel().getExterior(location);
            horse = world.moveObject(horse, &cell, landing.asVec3());
            world.rotateObject(horse, landing.asRotationVec3());
            ai->evaluatePackage(horse);
            return { key, mounted && !stable, stable != nullptr };
        }
    }

    std::uint8_t oblivionMapMarkerFlags(const ESM4::Reference& marker, const MapMarkerReveals& reveals)
    {
        const auto it = reveals.find(marker.mFormKey);
        return it == reveals.end() ? marker.mMapMarkerFlags : marker.mMapMarkerFlags | it->second;
    }

    std::string_view travelToOblivionMapMarker(World& world, const ESM4::Reference& marker)
    {
        const auto& store = world.getStore();
        const auto* scripts = MWWorld::scriptHost(world);
        const auto flags = scripts ? oblivionMapMarkerFlags(marker, scripts->revealedMapMarkers()) : marker.mMapMarkerFlags;
        if (!marker.mIsMapMarker || (flags & MapMarker::Discovered) != MapMarker::Discovered
            || (marker.mFlags & ESM4::Rec_Deleted)
            || !MWWorld::Game::getReferenceEnabled(world, marker.mFormKey).value_or(!(marker.mFlags & ESM4::Rec_Disabled)))
            return "#{sNoFastTravelScriptBlock}";
        const auto player = world.getPlayerPtr();
        const auto* cell = store.get<ESM4::Cell>().search(marker.mParent);
        const auto& worlds = store.get<ESM4::World>();
        if (!player.isInCell() || !player.getCell()->isExterior())
            return "#{sNoFastTravelScriptBlock}";
        const auto* source = worlds.search(player.getCell()->getCell()->getWorldSpace());
        const auto* destination = cell ? worlds.search(cell->mParent) : nullptr;
        if (!world.isTeleportingEnabled() || !source || !destination
            || ((source->mWorldFlags | destination->mWorldFlags) & ESM4::World::WLD_NoFastTravel))
            return "#{sNoFastTravelScriptBlock}";
        const auto province = resolveWorldspaceInheritance(worlds, cell->mParent, ESM4::World::UseFlag_Map);
        if (resolveWorldspaceInheritance(worlds, ESM::RefId(source->mId), ESM4::World::UseFlag_Map) != province)
            return "#{sNoFastTravelScriptBlock}";
        if (world.getPlayer().enemiesNearby())
            return "#{sNoFastTravelCombat}";
        if (player.getClass().getEncumbrance(player) > player.getClass().getCapacity(player))
            return "#{sOverEncumbered}";

        const auto pos = player.getRefData().getPosition().asVec3();
        // Estimate elapsed game time from travel distance and the player's movement speed.
        const float distance = (pos - marker.mPos.asVec3()).length();
        const float travelSeconds = distance / std::max(1.f, player.getClass().getMaxSpeed(player));
        const double hours = travelSeconds * world.getTimeManager()->getGameTimeScale() / ESM4::SecondsPerGameHour;
        // Persistent map markers share their world's dummy cell, irrespective of their coordinates.
        const auto location = ESM::positionToExteriorCellLocation(marker.mPos.pos[0], marker.mPos.pos[1], cell->mParent);
        auto& arrival = world.getWorldModel().getExterior(location);
        const auto horse = moveTravelHorse(world, marker, cell->mParent, province);
        teleportOblivionParty(world, arrival.getCell()->getId(), marker.mPos);
        if (!horse.mHorse.isNull())
        {
            auto* ai = MWMechanics::packageService(world);
            if (horse.mRiding)
                ai->updatePlayerMountedAttachment();
            else if (!horse.mStabled)
            {
                const auto companion = ai->resolveReference(horse.mHorse);
                if (!companion.isEmpty() && companion.isInCell())
                    world.adjustPosition(companion, true);
            }
        }
        world.advanceTime(hours);
        if (auto* combat = MWMechanics::combatService(world); combat && hours > 0.0)
            combat->advancePlayerFortifyEffects(world.getPlayer(), travelSeconds,
                resolveOblivionPlayerDynamicBaseSettings(store));
        Log(Debug::Info) << "Fast travelled to " << marker.mFullName << " (" << hours << " hours)";
        if (horse.mStabled)
            if (const auto windows = MWBase::Environment::get().getWindowManagerOrNull())
            {
                const auto message = windows->getGameSettingString("Interface:HorseStabled", {});
                if (!message.empty())
                    windows->messageBox(std::string(message));
            }
        return {};
    }

    void teleportOblivionParty(
        World& world, const ESM::RefId& cellId, const ESM::Position& position, ESM::FormId destinationDoor)
    {
        const auto player = world.getPlayerPtr();
        auto* ai = MWMechanics::packageService(world);
        // Resolve the whole party before moving its leaders out of the source
        // scene. Follow distance is measured to the actor each package follows.
        using PartyMember = std::pair<ESM::FormKey, MWWorld::Ptr>;
        std::vector<PartyMember> party{ { ESM::FormKey::dynamic("player", 1), player } };
        std::set<ESM::FormKey> visited{ party.front().first };
        for (std::size_t i = 0; ai && i < party.size(); ++i)
        {
            const auto [leaderKey, leader] = party[i];
            std::vector<MWWorld::Ptr> nearby;
            MWBase::Environment::get().getMechanicsManager()->getActorsInRange(
                leader.getRefData().getPosition().asVec3(), 800.f, nearby);
            for (const auto& actor : nearby)
            {
                const auto* state = ai->state(actor);
                const auto key = ESM4::runtimeReferenceKey(actor.getCellRef().getFormKey());
                const bool magicFollower = leader == player && MWWorld::isPlayerMagicFollower(world, actor);
                const bool follows = state && (state->mPackageType == ESM4::AIPackageType::Follow
                        || state->mPackageType == ESM4::AIPackageType::Accompany)
                    && ESM4::runtimeReferenceKey(state->mTarget) == leaderKey
                    && !ai->isPackageWaiting(state->mPackage);
                const auto& member = follows ? state->mActor : key;
                if (actor.isInCell() && (actor.getCell() == player.getCell()
                    || (player.getCell()->isExterior() && actor.getCell()->isExterior()
                        && actor.getCell()->getCell()->getWorldSpace() == player.getCell()->getCell()->getWorldSpace()))
                    && (magicFollower || follows) && !actor.getClass().getCreatureStats(actor).isDead()
                    && visited.insert(member).second)
                    party.emplace_back(member, actor);
            }
        }
        ActionTeleport travel(cellId, position, false, destinationDoor);
        for (std::size_t i = 1; i < party.size(); ++i)
            travel.execute(party[i].second);
        travel.execute(player);
        // The NPC was moved while the destination scene was inactive. Publish its new
        // resident identity before scripts or an immediate save read the AI snapshot.
        for (std::size_t i = 1; i < party.size(); ++i)
        {
            auto actor = ai->resolveReference(party[i].first);
            if (actor.isEmpty())
                continue;
            const auto feet = actor.getRefData().getPosition().asVec3();
            if (const auto clear = world.findClearDoorArrival(actor, feet, destinationDoor); clear && *clear != feet)
                actor = world.moveObject(actor, *clear);
            ai->evaluatePackage(actor);
        }
    }
}

namespace MWWorld
{
    static std::vector<TravelMarker> listMarkers(MWBase::World& base, const ESM::RefId& mapWorldspace)
    {
        std::vector<TravelMarker> result;
        const MWWorld::ESMStore& store = *MWBase::Environment::get().getESMStore();

        if (!ESM::isEsm4Ext(mapWorldspace))
            return {};

        auto& world = static_cast<World&>(base);
        const auto* scripts = MWWorld::scriptHost(world);
        const auto reveals = scripts ? scripts->revealedMapMarkers() : MWWorld::MapMarkerReveals{};
        for (const ESM4::Reference& ref : store.get<ESM4::Reference>())
        {
            if (!ref.mIsMapMarker)
                continue;
            const auto flags = MWWorld::oblivionMapMarkerFlags(ref, reveals);
            if (!(flags & MWWorld::MapMarker::Visible)
                || (ref.mFlags & ESM4::Rec_Deleted) || ref.mFullName.empty()
                || !MWWorld::Game::getReferenceEnabled(world, ref.mFormKey).value_or(!(ref.mFlags & ESM4::Rec_Disabled)))
                continue;

            const ESM4::Cell* cell = store.get<ESM4::Cell>().search(ref.mParent);
            if (cell == nullptr || !cell->isExterior())
                continue;
            const ESM::RefId markerWorldspace = MWWorld::resolveWorldspaceInheritance(
                store.get<ESM4::World>(), cell->mParent, ESM4::World::UseFlag_Map);
            if (markerWorldspace != mapWorldspace)
                continue;

            constexpr std::string_view icons[] = { "door", "camp", "cave", "city", "elven_ruin", "fort_ruin",
                "mine", "mountain_peak", "tavern", "settlement", "daedric_shrine", "door" };
            const auto icon = ref.mMapMarker < std::size(icons) ? icons[ref.mMapMarker] : icons[0];
            result.push_back({ ref.mId, ref.mPos.pos[0], ref.mPos.pos[1], ref.mFullName,
                "textures/menus/map/world/world_map_icon_" + std::string(icon)
                    + (flags & MWWorld::MapMarker::TravelEnabled ? ".dds" : "_inactive.dds"),
                bool(flags & MWWorld::MapMarker::TravelEnabled) });
        }
        return result;
    }

    static Ptr placePlayer(MWBase::World& base, const Ptr& actor, const ESM::RefId& cellId,
        const ESM::Position& position, ESM::FormId door)
    {
        auto* world = &base;
        // A native interior can have multiple landings sharing the same
        // horizontal coordinates. Keep the authored height for same-cell
        // teleports instead of tracing down through the entire tower.
        const bool sameOblivionInterior = actor.isInCell() && !actor.getCell()->isExterior() && actor.getCell()->getCell()->getId() == cellId;
        world->changeToCell(cellId, position, !sameOblivionInterior);
        auto teleported = world->getPlayerPtr();
        {
            auto& nativeWorld = static_cast<World&>(*world);
            const auto feet = teleported.getRefData().getPosition().asVec3();
            const auto clear = nativeWorld.findClearDoorArrival(teleported, feet, door);
            if (clear && *clear != feet)
            {
                teleported = world->moveObject(teleported, *clear);
                Log(Debug::Verbose) << "Placed player beside occupied door arrival in " << cellId;
            }
        }
        return teleported;
    }

    const TravelRules& partyTravelRules()
    {
        static const TravelRules rules{
            &listMarkers,
            [](MWBase::World& base, ESM::FormId id) -> std::optional<std::string_view> {
                const auto* marker = base.getStore().get<ESM4::Reference>().search(id);
                if (!marker)
                    return {};
                return travelToOblivionMapMarker(static_cast<World&>(base), *marker);
            },
            [](MWBase::World& base, const ESM::RefId& cell, const ESM::Position& pos, ESM::FormId door) {
                teleportOblivionParty(static_cast<World&>(base), cell, pos, door);
            },
            [](const MWBase::World& base) -> std::optional<ESM::RefId> {
                const auto& world = static_cast<const World&>(base);
                const auto* combat = MWMechanics::combatService(world);
                if (combat && combat->playerInShiveringIsles().value_or(false))
                {
                    const auto& store = world.getStore();
                    if (const auto key = store.findEsm4FormKey("SEWorld"))
                        if (const auto* isles = store.search<ESM4::World>(*key))
                            return ESM::RefId(isles->mId);
                }
                return {};
            },
            &placePlayer,
            [](const MWBase::World& base, const ESM::RefId& cell, const ESM::RefId& atlas) -> std::optional<osg::Vec3f> {
                const auto& world = static_cast<const World&>(base);
                const auto* ai = MWMechanics::packageService(world);
                const auto* room = world.getStore().get<ESM4::Cell>().search(cell);
                if (ai && room && !room->isExterior())
                    return ai->interiorMapPosition(room->mFormKey, atlas);
                return {};
            },
        };
        return rules;
    }
}
