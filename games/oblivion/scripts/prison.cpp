#include <games/oblivion/scripts/oblivionscriptmanager.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/mechanicsmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwworld/cellstore.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/datetimemanager.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/timestamp.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>

#include <components/esm4/gamehours.hpp>
#include <components/esm4/loadcell.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadinfo.hpp>
#include <components/esm4/loadrefr.hpp>
#include <components/misc/rng.hpp>

#include <games/oblivion/mechanics/oblivionai.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <games/oblivion/state/miscstats.hpp>
#include <games/oblivion/rules/actorclock.hpp>
#include <games/oblivion/rules/combatsettings.hpp>
#include <games/oblivion/rules/prisonproperty.hpp>
#include <games/oblivion/rules/sociallimits.hpp>
#include <games/oblivion/ui/windows.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <games/oblivion/world/obliviongate.hpp>
#include <games/oblivion/world/oblivionmaptravel.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <games/oblivion/world/runtimestorage.hpp>

#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>
#include <map>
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

        std::vector<const ESM4::GameSetting*> prisonSettings(const ESMStore& store)
        {
            const auto& gmsts = store.get<ESM4::GameSetting>();
            std::vector<const ESM4::GameSetting*> result;
            std::set<ESM::FormId> seen;
            for (const auto& record : gmsts)
                if (seen.insert(record.mId).second)
                    result.push_back(gmsts.search(record.mId));
            return result;
        }
    }

    bool OblivionScriptManager::resolveArrest(const ESM::FormKey& authority, bool jail)
    {
        const auto player = mWorld.getPlayerPtr();
        const auto key = ESM::FormKey::dynamic("player", 1);
        auto* combat = MWMechanics::combatService(mWorld);
        const auto* values = combat ? combat->findActorValues(key) : nullptr;
        const auto bounty = values ? combat->crimeBounty(key) : std::nullopt;
        if (!bounty || *bounty < 0 || double(*bounty) > std::numeric_limits<int>::max())
            return false;
        if (mPendingPrisonTravel || mWorld.isPlayerInJail())
            return false;
        if (!jail && *bounty == 0.f)
            return MWWorld::Game::setPlayerCrimeLevel(mWorld, 0);
        const auto prison = nearestPrison(mWorld, values->mPlayerInShiveringIsles);
        const auto base = MWWorld::Game::getReferenceBaseKey(mWorld, key);
        const auto gold = mStore.findEsm4FormKey("Gold001");
        const auto* origin = player.isInCell() ? mStore.get<ESM4::Cell>().search(player.getCell()->getCell()->getId()) : nullptr;
        if (!base || !prison || !gold || !origin)
            return false;
        const auto duration = jail
            ? ESM4::jailSentence(*bounty, ESM4::buildJailSettings(prisonSettings(mStore))) : ESM4::JailSentence{};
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
        auto next = ESM4::preparePrisonProperty(std::move(items),
            jail ? ESM4::PrisonTransfer::Admission : ESM4::PrisonTransfer::Fine,
            *base, protectedItems, *gold, amount, mStore.findEsm4FormKey("Lockpick").value_or(ESM::FormKey{}));
        if (!next)
            return false;
        std::optional<ESM4::CrimeStateContracts> custody;
        if (jail)
        {
            custody = combat->crimeContracts();
            ESM4::JailTransaction sentence;
            sentence.mPrison = prison->mInside->mFormKey;
            sentence.mEvidence = sentence.mBelongings = prison->mEvidence->mFormKey;
            sentence.mRelease = prison->mOutside->mFormKey;
            const auto time = mWorld.getTimeStamp();
            sentence.mSentenceStart = ESM4::elapsedGameHours(time.getDay(), time.getHour());
            sentence.mRemainingHours = static_cast<float>(duration.mHours);
            const auto action = combat->allocateAction();
            combat->consumeAction(action);
            custody->admitPlayer(action, authority, origin->mFormKey, prison->mInside->mParentKey,
                amount, std::move(sentence));
        }
        if (next->mRemovedEquipment)
            if (auto* mechanics = MWBase::Environment::get().getMechanicsManagerOrNull())
                mechanics->cancelCombatInput(player);
        publishInventoryTransfer(player, chest, next->mPlayer, next->mEvidence);
        MWWorld::Game::setPlayerCrimeLevel(mWorld, 0);
        if (custody)
        {
            combat->publishCrimeContracts(std::move(*custody));
            activeSnapshot(mWorld)->mVersion = ESM4::CurrentRuntimeStateVersion;
            if (const auto quest = mStore.findEsm4FormKey("Crime"))
                storeScriptLocal(*quest, "PCEscaped", std::int64_t(0));
        }
        mPendingPrisonTravel = PrisonTravel{ jail ? prison->mOutside->mId : prison->mInside->mId, {} };
        player.getClass().getInventoryStore(player).notifyPreparedEquipmentChange();
        if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
            windows->inventoryUpdated(player);
        trace((jail ? "gotojail hours=" + std::to_string(duration.mHours) : "payfine amount=" + std::to_string(amount))
            + " evidence=" + prison->mEvidence->mFormKey.serialize()
            + " release=" + prison->mOutside->mFormKey.serialize());
        return true;
    }

    void OblivionScriptManager::checkForArrest()
    {
        const auto* combat = MWMechanics::combatService(mWorld);
        const auto playerKey = ESM::FormKey::dynamic("player", 1);
        if (!combat || combat->crimeBounty(playerKey).value_or(0) < 1 || mPendingPrisonTravel
            || combat->isInCombat(playerKey) || mWorld.isPlayerInJail() || !mWorld.getScriptsEnabled())
            return;
        const auto& env = MWBase::Environment::get();
        auto* windows = env.getWindowManagerOrNull();
        auto* mechanics = env.getMechanicsManagerOrNull();
        const auto* ai = MWMechanics::packageService(mWorld);
        if (!windows || windows->isGuiMode() || !mechanics || !ai || mWorld.getTimeManager()->isPaused())
            return;
        const auto player = mWorld.getPlayerPtr();
        if (player.isEmpty() || !player.isInCell() || player.getClass().getCreatureStats(player).isDead())
            return;
        const auto origin = player.getRefData().getPosition().asVec3();
        std::vector<Ptr> nearby;
        mechanics->getActorsInRange(origin, mWorld.getMaxActivationDistance(), nearby);
        const auto greeting = mStore.findEsm4FormKey("GREETING");
        const auto crime = mStore.findEsm4FormKey(combat->playerInShiveringIsles().value_or(false) ? "SECrime" : "Crime");
        if (!greeting || !crime)
            return;
        std::ranges::sort(nearby, {}, [&](const Ptr& actor) {
            return (actor.getRefData().getPosition().asVec3() - origin).length2();
        });
        for (const auto& guard : nearby)
        {
            if (guard == player || !ai->isGuard(guard) || !guard.getRefData().isEnabled()
                || !guard.isInCell() || guard.getCellRef().getCount() <= 0)
                continue;
            const auto key = keyFor(guard);
            const auto& stats = guard.getClass().getCreatureStats(guard);
            if (stats.isDead() || stats.isParalyzed() || stats.getKnockedDown()
                || isActorAiDisabled(key) || isUnconscious(key) || combat->isInCombat(key)
                || !mWorld.getLOS(guard, player) || !mechanics->awarenessCheck(player, guard))
                continue;
            // A guard may have a higher priority quest greeting. Do not
            // interrupt the player with it or bypass the winning conditions.
            const auto selected = selectNativeDialogueInfo(*greeting, guard, player);
            const auto* info = selected ? mStore.search<ESM4::DialogInfo>(*selected) : nullptr;
            if (info && info->mQuestKey == *crime && openPlayerGreeting(guard))
                break;
        }
    }

    void OblivionScriptManager::usePrisonBed(const Ptr& bed)
    {
        requireMutableRuntime();
        auto* combat = MWMechanics::combatService(mWorld);
        const auto* active = combat ? combat->crimeContracts().playerSentence() : nullptr;
        if (!active || mPendingPrisonTravel || !bed.isInCell() || active->mRemainingHours <= 0
            || double(active->mRemainingHours) > std::numeric_limits<int>::max())
            return;
        const auto sentence = *active;
        const auto* inside = mStore.search<ESM4::Reference>(sentence.mPrison);
        if (!inside || inside->mParent != bed.getCell()->getCell()->getId()
            || inside->mDoor.destDoor.isZeroOrUnset() || mResolver.toFormKey(inside->mDoor.destDoor) != sentence.mRelease)
            return;
        const int hours = static_cast<int>(std::ceil(sentence.mRemainingHours));
        if (!Oblivion::confirmPrisonSentence(mStore, hours))
            return;
        // The blocking choice can pump frames. Recheck the transaction
        // before removing anything from the chest.
        combat = MWMechanics::combatService(mWorld);
        active = combat ? combat->crimeContracts().playerSentence() : nullptr;
        if (!active || active->mTransaction != sentence.mTransaction)
            return;
        const auto player = mWorld.getPlayerPtr();
        const auto base = MWWorld::Game::getReferenceBaseKey(mWorld, keyFor(player));
        const auto chest = ptrFor(sentence.mBelongings);
        if (!base || chest.isEmpty() || chest.getType() != ESM::REC_CONT4 || !referenceState(keyFor(chest)))
            return;
        chest.getClass().getContainerStore(chest);
        auto next = ESM4::preparePrisonProperty(
            { MWWorld::Game::captureInventory(mWorld, player), MWWorld::Game::captureInventory(mWorld, chest) },
            ESM4::PrisonTransfer::Release, *base, {}, {}, 0, {});
        if (!next)
            return;
        auto custody = combat->crimeContracts();
        custody.finishPlayerSentence(false);
        const auto settings = resolveOblivionPlayerDynamicBaseSettings(mStore);
        std::map<std::uint8_t, int> losses;
        const int checks = std::clamp(hours / ESM4::HoursPerGameDay, 1, ESM4::MaxJailSkillChecks);
        for (int i = 0; i < checks; ++i)
        {
            std::optional<std::uint8_t> skill;
            do
            {
                skill = ESM4::advanceJailSkillSelection(skill, Misc::Rng::rollDice(32768, mWorld.getPrng()));
            } while (*skill < ESM4::AV::Armorer);
            auto& loss = losses[*skill];
            const int before = combat->getPlayerBaseValue(*skill) - loss;
            if (before > 0 && ESM4::jailSkillBaseAfterPenalty(
                    static_cast<std::uint8_t>(before), combat->getPlayerValue(*skill) - loss))
                ++loss;
        }
        std::vector<ESM4::ActorBaseValueSet> changes;
        for (const auto& [skill, loss] : losses)
            if (loss)
                changes.push_back({ skill, combat->getPlayerBaseValue(skill) - loss });
        publishInventoryTransfer(chest, player, next->mEvidence, next->mPlayer);
        combat->publishCrimeContracts(std::move(custody));
        if (const auto quest = mStore.findEsm4FormKey("Crime"))
            storeScriptLocal(*quest, "PCEscaped", std::int64_t(0));
        mPendingPrisonTravel = PrisonTravel{ inside->mId, std::move(losses) };
        combat->setPlayerBaseValues(mWorld.getPlayer(), changes, settings);
        const float scale = mWorld.getTimeManager()->getGameTimeScale();
        mWorld.advanceTime(hours);
        ESM4::incrementPlayerStat(activeSnapshot(mWorld), ESM4::MiscStat::DaysJailed,
            std::max(1, hours / ESM4::HoursPerGameDay));
        combat->advancePlayerFortifyEffects(mWorld.getPlayer(),
            static_cast<float>(hours * ESM4::SecondsPerGameHour / (scale > 0 ? scale : 1.f)), settings);
        if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
            windows->inventoryUpdated(player);
        trace("served sentence hours=" + std::to_string(hours) + " penalties=" + std::to_string(changes.size()));
    }

    void OblivionScriptManager::usePrisonDoor(const Ptr& door)
    {
        requireMutableRuntime();
        auto* combat = MWMechanics::combatService(mWorld);
        const auto* sentence = combat ? combat->crimeContracts().playerSentence() : nullptr;
        if (!sentence || mPendingPrisonTravel)
            return;
        const auto decision = ESM4::jailDoorDecision(
            { true, sentence->mRemainingHours > 0 ? 1 : 0, door.getCellRef().getTeleport(),
                combat->playerInShiveringIsles().value_or(false) },
            ESM4::buildCrimeFineSettings(prisonSettings(mStore)));
        const auto quest = mStore.findEsm4FormKey("Crime");
        if (decision.mBountyIncrement)
        {
            if (quest && ObScript::asInteger(loadScriptLocal(*quest, "PCEscaped")) != 0)
                return;
            const auto bounty = combat->crimeBounty(ESM::FormKey::dynamic("player", 1)).value_or(0);
            const auto amount = std::min<double>(std::numeric_limits<int>::max(), bounty + *decision.mBountyIncrement);
            MWWorld::Game::setPlayerCrimeLevel(mWorld, static_cast<int>(amount));
        }
        if (decision.mSetEscaped && quest)
            storeScriptLocal(*quest, "PCEscaped", std::int64_t(*decision.mSetEscaped));
        if (decision.mClearSentence)
        {
            auto custody = combat->crimeContracts();
            custody.finishPlayerSentence(true);
            combat->publishCrimeContracts(std::move(custody));
        }
    }

    void OblivionScriptManager::finishPrisonTravel()
    {
        if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull(); windows && windows->isGuiMode())
            return;
        const auto travel = std::exchange(mPendingPrisonTravel, std::nullopt);
        if (!travel)
            return;
        const auto& refs = mStore.get<ESM4::Reference>();
        const auto* door = refs.search(travel->mDoor);
        const auto* marker = door ? refs.search(door->mDoor.destDoor) : nullptr;
        if (marker)
            teleportOblivionParty(mWorld, oblivionGateLandingCell(mWorld, *marker), door->mDoor.destPos);
        // A penalty dialog pauses the world and would block the transfer
        // above if opened while the player was still inside the cell.
        for (const auto& [skill, loss] : travel->mSkillLosses)
            if (loss)
                Oblivion::notifyPrisonPenalty(mStore, skill, loss);
    }
}
