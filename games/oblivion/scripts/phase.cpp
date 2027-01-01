#include <games/oblivion/rules/playermurderstate.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/state/miscstats.hpp>
#include <games/oblivion/world/runtimestorage.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <games/oblivion/world/maintenance.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include "trespass.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/mechanicsmanager.hpp>
#include <apps/openmw/mwbase/soundmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <games/oblivion/world/oblivionownership.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/datetimemanager.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <games/oblivion/world/obliviongate.hpp>
#include <games/oblivion/world/oblivionlevelled.hpp>
#include <apps/openmw/mwworld/scene.hpp>
#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadmisc.hpp>
#include <components/esm4/loaddoor.hpp>
#include <components/esm4/loadspel.hpp>
#include <games/oblivion/rules/referenceflags.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm4/loadfact.hpp>

#include <algorithm>

namespace MWWorld
{
    void OblivionScriptManager::runPhase(double secondsPassed)
    {
        if (mPendingPrisonTravel)
            finishPrisonTravel();
        // MenuMode scripts still run while the world is paused. Keep death
        // cleanup live, but only spend a bound spell's lifetime in game time.
        MWWorld::Game::advanceBoundEquipment(mWorld, mWorld.getTimeManager()->isPaused() ? 0.0 : secondsPassed);
        update(secondsPassed);
        dispatchDeathEvents();
    }

    void OblivionScriptManager::dispatchBlockingMenu(int menu)
    {
        // A blocking window opens inside another action. Only run quest
        // entries subscribed to that number, never a second full update.
        if (menu > 0)
            dispatchQuestScripts("menumode", menu);
    }

    void OblivionScriptManager::dispatchQuestScripts(std::string_view event, int menuOnly)
    {
        for (const auto& [questKey, scriptKey] : mQuestScripts)
        {
            const auto quest = mQuests.find(questKey);
            const auto program = mScripts.find(scriptKey);
            if (quest != mQuests.end() && quest->second.mRunning && program != mScripts.end())
                execute(program->second, questKey, questKey, event, {}, {}, nullptr, menuOnly);
        }
    }

    void OblivionScriptManager::dispatchDeathEvents()
    {
        if (mWorld.runtimeStorage()->mDispatchingOblivionDeathEvents)
            return;
        mWorld.runtimeStorage()->mDispatchingOblivionDeathEvents = true;
        try
        {
            while (MWMechanics::combatService(mWorld))
            {
                MWWorld::Game::advanceBoundEquipment(mWorld, 0);
                const auto event = MWMechanics::combatService(mWorld)->takeNextDeathEvent();
                if (!event)
                    break;
                // Consumption precedes loot and callback execution. Callback-created
                // deaths append behind existing work; callback saves cannot
                // replay this event after a restart.
                const auto player = ESM::FormKey::dynamic("player", 1);
                const bool playerKill = event->mKiller == player && event->mActor != player;
                if (const auto* life = MWMechanics::combatService(mWorld)->findActorLife(event->mActor);
                    life && life->mPhase == ESM4::ActorLifePhase::Dead)
                {
                    if (playerKill)
                    {
                        if (mStore.search<ESM4::Npc>(life->mBase))
                            ESM4::incrementPlayerStat(activeSnapshot(mWorld), ESM4::MiscStat::PeopleKilled);
                        else if (mStore.search<ESM4::Creature>(life->mBase))
                            ESM4::incrementPlayerStat(activeSnapshot(mWorld), ESM4::MiscStat::CreaturesKilled);
                    }
                    if (event->mSoulTrapped)
                        captureSoul(mWorld, life->mBase);
                }
                addDeathItems(event->mActor);
                if (playerKill)
                    MWWorld::Game::recordPlayerFactionOffense(mWorld, event->mActor, ESM4::FactionFlag::PlayerMurder);
                if (isPlayerMurder(*event))
                {
                    notifyPlayerMurder();
                    reportOblivionMurder(mWorld, event->mActor);
                }
                const bool handled = dispatchObjectEvent(
                    event->mActor, "ondeath", event->mKiller);
                Log(Debug::Info) << "M15 native death callback: id=" << event->mId
                    << " actor=" << event->mActor.serialize() << " killer=" << event->mKiller.serialize()
                    << " handled=" << (handled ? "true" : "false");
            }
        }
        catch (...)
        {
            mWorld.runtimeStorage()->mDispatchingOblivionDeathEvents = false;
            throw;
        }
        mWorld.runtimeStorage()->mDispatchingOblivionDeathEvents = false;
    }

    void OblivionScriptManager::addDeathItems(const ESM::FormKey& actorKey)
    {
        if (actorKey == ESM::FormKey::dynamic("player", 1))
            return;
        const auto* life = MWMechanics::combatService(mWorld)->findActorLife(actorKey);
        if (!life || life->mPhase != ESM4::ActorLifePhase::Dead)
            return;
        ESM::FormId deathItem;
        if (const auto* npc = mStore.search<ESM4::Npc>(life->mBase))
            deathItem = npc->mDeathItem;
        else if (const auto* creature = mStore.search<ESM4::Creature>(life->mBase))
            deathItem = creature->mDeathItem;
        if (deathItem.isZeroOrUnset())
            return;

        auto actor = MWWorld::Game::actorQuerySubject(mWorld, actorKey).value_or(Ptr{});
        const ESM::FormKeyResolver resolver(mWorld.getContentFiles());
        if (actor.isEmpty() && actorKey.isContent())
        {
            // A pending event can be restored before the corpse's cell is resident.
            const auto* record = mStore.getFormKeyIndex().resolve(actorKey);
            if (record && record->mParent)
                if (const auto cell = resolver.toFormId(*record->mParent))
                    static_cast<void>(mWorld.getWorldModel().getCell(ESM::RefId(*cell)));
            actor = MWWorld::Game::actorQuerySubject(mWorld, actorKey).value_or(Ptr{});
        }
        if (actor.isEmpty())
            return;

        const int level = actor.getClass().getCreatureStats(actor).getLevel();
        // INAM rolls at the dying actor's level. Scripted AddItem rolls at the player's level.
        const auto items = expandOblivionLevelledItems(mStore, {{deathItem.toUint32(), 1}}, level, mWorld.getPrng());
        for (const auto& item : items)
            MWWorld::Game::addNativeInventoryItem(mWorld, actor, resolver.toFormKey(ESM::FormId::fromUint32(item.item)), item.count);
    }

    bool OblivionScriptManager::isPlayerMurder(const ESM4::RuntimeActorDeathEvent& event)
    {
        const auto player = ESM::FormKey::dynamic("player", 1);
        if (event.mKiller != player || event.mActor == player)
            return false;
        if (MWWorld::Game::isCombatTarget(mWorld, event.mActor, player).value_or(false))
        {
            const auto* defender = MWWorld::Game::findSavedReference(mWorld, event.mActor);
            if (!defender)
                return false;
            const auto cause = defender->mCustomState.find(ESM4::PlayerProvokedKey);
            if (cause == defender->mCustomState.end() || cause->second != ESM4::RuntimeValue(true))
                return false;
        }
        const auto victim = MWWorld::Game::actorQuerySubject(mWorld, event.mActor);
        return victim && isOblivionPeacefulNpc(mWorld, *victim);
    }

    void World::RuntimeSnapshots::recordScriptHit(ESM4::RuntimeReferenceState& victim, const ESM::FormKey& spell)
    {
        mScriptHitOwners.insert(victim.mKey);
        victim.mCustomState["obscript.hit." + spell.serialize()] = true;
    }

    void World::RuntimeSnapshots::clearScriptHits(World& world)
    {
        constexpr std::string_view prefix = "obscript.hit.";
        if (mScriptHitState != mActive.get())
        {
            // A save can be taken between the impact and the next GameMode
            // pass. Adopt those markers from the restored reference states.
            if (mActive)
                for (const auto& reference : mActive->mReferences)
                    if (const auto marker = reference.mCustomState.lower_bound(prefix);
                        marker != reference.mCustomState.end() && marker->first.starts_with(prefix))
                        mScriptHitOwners.insert(reference.mKey);
            mScriptHitState = mActive.get();
        }
        for (const auto& owner : mScriptHitOwners)
            if (auto* reference = World::Game::findSavedReference(world, owner))
            {
                auto& state = reference->mCustomState;
                for (auto marker = state.lower_bound(prefix); marker != state.end() && marker->first.starts_with(prefix);)
                    marker = state.erase(marker);
            }
        mScriptHitOwners.clear();
    }

    const std::vector<std::size_t>& World::RuntimeSnapshots::inventoryContainers(const ESMStore& store)
    {
        const auto& references = mActive->mReferences;
        if (mContainerState != mActive.get() || mContainerSource.data() != references.data()
            || mContainerSource.size() != references.size())
        {
            // Container type is fixed for a placed identity. Include empty
            // containers so subsequent stock changes remain visible.
            std::vector<std::size_t> containers;
            std::unordered_map<ESM::FormKey, bool> containerBases;
            for (std::size_t i = 0; i < references.size(); ++i)
            {
                const auto& base = references[i].mBase;
                const auto [entry, inserted] = containerBases.try_emplace(base, false);
                if (inserted) entry->second = store.search<ESM4::Container>(base) != nullptr;
                if (entry->second) containers.push_back(i);
            }
            mContainers.swap(containers);
            mContainerState = mActive.get();
            mContainerSource = references;
        }
        return mContainers;
    }

    void OblivionScriptManager::update(double secondsPassed)
    {
        requireMutableRuntime();
        if (!mWorld.runtimeStorage()->mSnapshots.mActive)
        {
            try
            {
                mWorld.runtimeStorage()->mSnapshots.mActive
                    = std::make_unique<ESM4::RuntimeState>(MWWorld::Game::captureRuntimeState(mWorld));
            }
            catch (const std::exception& error)
            {
                Log(Debug::Error) << "TES4 runtime-state capture failed during script update: " << error.what();
                throw;
            }
        }
        // Script commands keep reference identities immutable; insertion and
        // save/restore can replace their vector. Every consumer validates the
        // borrowed view before use, just like the low-process AI batch.
        ScopedReferenceQueries queries(*this);
        updateEffectVisuals(std::max(0.0, secondsPassed));
        mWorld.runtimeStorage()->mLastOblivionScriptSeconds = secondsPassed;
        if (secondsPassed > 0 && (mElapsed == 0 || std::floor(mElapsed * 4) != std::floor((mElapsed + secondsPassed) * 4)))
        {
            discoverMapMarkers();
            const double ticks = std::floor((mElapsed + secondsPassed) * 4) - std::floor(mElapsed * 4);
            updateTrespassWarnings(mWorld, static_cast<float>(ticks > 0 ? ticks / 4 : secondsPassed));
            checkForArrest();
        }
        mElapsed += secondsPassed;
        for (auto speech = mNativeSpeech.begin(); speech != mNativeSpeech.end();)
        {
            NativeSpeech& current = speech->second;
            current.mRemaining -= std::max(0.0, secondsPassed);
            if (current.mRemaining > 0)
            {
                ++speech;
                continue;
            }
            const Ptr speaker = ptrFor(speech->first);
            if (++current.mIndex >= current.mResponses.size() || speaker.isEmpty())
            {
                speech = mNativeSpeech.erase(speech);
                continue;
            }
            const auto& [file, duration] = current.mResponses[current.mIndex];
            current.mRemaining = duration;
            MWBase::Environment::get().getSoundManager()->say(speaker, VFS::Path::Normalized(file));
            showSpeechSubtitle(current.mInfo, current.mIndex, speaker, duration);
            ++speech;
        }
        ++mObjectUpdate;
        updateConversations();
        runScheduledEvents();

        const auto* windows = MWBase::Environment::get().getWindowManagerOrNull();
        const bool gameMode = !windows || !windows->isGuiMode();
        const auto* scene = MWWorld::Game::scene(mWorld);
        if (gameMode && secondsPassed > 0)
        {
            const auto abilities = playerScriptedAbilities();
            for (const auto& key : abilities)
            {
                const auto* ability = mStore.search<ESM4::Spell>(key);
                if (!ability)
                    continue;
                for (const auto& effect : ability->mEffects)
                    if (effect.mScriptEffect && playerScriptedAbilities().contains(key)
                        && supportsUpdatingEffect(effect.mScriptEffect->mScript))
                        dispatchAbilityEffect(effect.mScriptEffect->mScript, sScriptEffectUpdate);
            }
            updateTimedEffects(secondsPassed);
            if (scene)
                updateInactiveQuestActors();
        }
        const auto frameEvent = gameMode ? "gamemode" : "menumode";
        const auto persistentReference = [](const Ptr& ptr) {
            const auto& ref = ptr.getCellRef();
            const auto* placed = ref.getNativeReference();
            const auto* actor = ref.getNativeActor();
            const auto flags = placed ? placed->mFlags : actor ? actor->mFlags : 0;
            return (flags & ESM4::Rec_Persistent) && !(flags & ESM4::Rec_Deleted);
        };
        std::vector<Ptr> objects;
        if (scene)
            for (CellStore* cell : scene->getActiveCells())
                cell->forEach([&](const Ptr& ptr) {
                    if (ptr.isEmpty() || ptr.mRef->isDeleted())
                        return true;
                    if ((ptr.getRefData().isEnabled() || (gameMode && persistentReference(ptr)))
                        && (scriptFor(ptr) || (ptr.getClass().isActor() && levelledPlacementScript(keyFor(ptr)))))
                        objects.push_back(ptr);
                    return true;
                });
        std::sort(objects.begin(), objects.end(), [&](const Ptr& left, const Ptr& right) {
            return keyFor(left) < keyFor(right);
        });
        for (const Ptr& ptr : objects)
        {
            if (ptr.mRef->isDeleted())
                continue;
            if (!ptr.getRefData().isEnabled())
            {
                // Persistent references can enable themselves from GameMode before joining the scene.
                if (gameMode && persistentReference(ptr))
                    dispatchObjectEvent(ptr, frameEvent);
                continue;
            }
            if (ptr.getType() == ESM::REC_DOOR4
                && (ptr.get<ESM4::Door>()->mBase->mDoorFlags & ESM4::Door::Flag_OblivionGate))
            {
                const auto gate = keyFor(ptr);
                const auto* state = std::as_const(*this).referenceState(gate);
                if (state && needsOblivionGateCollapse(*state))
                {
                    // The gate's Unequip sequence owns the collapse and its sound key.
                    const bool played = MWBase::Environment::get().getMechanicsManager()->playAnimationGroup(
                        ptr, "unequip", 1, 1, true);
                    persistAnimationState(gate, "unequip", 1, played, true);
                    trace("gate-collapse ref=" + gate.serialize() + " played=" + (played ? "true" : "false"));
                }
            }
            dispatchObjectEvent(ptr, "onload");
            if (!ptr.getRefData().isEnabled() || ptr.mRef->isDeleted())
                continue;
            dispatchObjectEvent(ptr, frameEvent);
            if (!ptr.getRefData().isEnabled() || ptr.mRef->isDeleted())
                continue;
            const auto program = scriptFor(ptr);
            if (!program)
                continue;
            for (std::string_view event : { "ontrigger", "ontriggeractor" })
            {
                if (!ptr.getRefData().isEnabled() || ptr.mRef->isDeleted())
                    break;
                if (std::none_of(program->mEntryPoints.begin(), program->mEntryPoints.end(),
                        [&](const auto& entry) { return Misc::StringUtils::ciEqual(entry.mEvent, event); }))
                    continue;
                // Snapshot actor contacts per event. A handler can move the actor
                // or disable the volume before a second handler runs.
                auto overlapping = MWWorld::Game::physics(mWorld)->getTriggerActors(ptr);
                std::sort(overlapping.begin(), overlapping.end(), [&](const Ptr& left, const Ptr& right) {
                    return keyFor(left) < keyFor(right);
                });
                for (const Ptr& actor : overlapping)
                {
                    if (!ptr.getRefData().isEnabled() || ptr.mRef->isDeleted())
                        break;
                    if (!actor.isEmpty() && actor.isInCell() && actor.getRefData().isEnabled() && !actor.mRef->isDeleted())
                        dispatchObjectEvent(ptr, event, actor);
                }
            }
        }
        // Object scripts publish their targets before quest scripts inspect them.
        dispatchQuestScripts(frameEvent);

        const Ptr player = mWorld.getPlayerPtr();
        if (!player.isEmpty())
        {
            // Inventory scripts run under the same physical item's identity
            // after pickup. A callback may remove a later item in this list.
            std::vector<ESM::FormKey> owners;
            for (const auto& item : player.getClass().getInventoryStore(player))
            {
                const auto& ref = item.getCellRef();
                if (const auto& owner = ref.getNativeScriptOwner(); !owner.isNull())
                    owners.push_back(owner);
                else if (item.getType() == ESM::REC_MISC && ref.getCount() == 1)
                {
                    // Loot and older saves can supply a singleton with no OnAdd or
                    // OnDrop entry. Start its frame script without replaying pickup.
                    const auto* base = mStore.get<ESM4::MiscItem>().search(ref.getRefId());
                    if (base && !base->mScriptId.isZeroOrUnset() && hasInventoryFrameEvent(mResolver.toFormKey(base->mId)))
                        owners.push_back(ensureInventoryScriptOwner(item));
                }
            }
            std::sort(owners.begin(), owners.end());
            for (const auto& owner : owners)
                dispatchInventoryEvent(player, ptrFor(owner), frameEvent, {});
        }
        auto& snapshots = mWorld.runtimeStorage()->mSnapshots;
        if (gameMode && snapshots.mActive)
        {
            // The stock chest can be outside the active scene. Its saved
            // inventory also allows a committed sale to resume after loading.
            std::vector<std::pair<ESM::FormKey, ESM::FormKey>> stockScripts;
            for (const auto offset : snapshots.inventoryContainers(mStore))
            {
                const auto& reference = snapshots.mActive->mReferences[offset];
                for (const auto& item : reference.mInventory)
                {
                    if (item.mScriptOwner.isNull())
                        continue;
                    const auto program = mBaseScripts.find(item.mBase);
                    if (program != mBaseScripts.end() && std::ranges::any_of(program->second->mEntryPoints,
                            [](const auto& entry) { return Misc::StringUtils::ciEqual(entry.mEvent, "gamemode"); })
                        && supportsInventoryTrade(item.mBase))
                        stockScripts.emplace_back(reference.mKey, item.mScriptOwner);
                }
            }
            std::sort(stockScripts.begin(), stockScripts.end());
            for (const auto& [containerKey, owner] : stockScripts)
            {
                const auto id = mResolver.toFormId(containerKey);
                Ptr container = id ? mWorld.getWorldModel().getResidentPtr(*id) : Ptr{};
                if (container.isEmpty())
                    container = ptrFor(containerKey);
                if (container.isEmpty() || container.getType() != ESM::REC_CONT4 || container.mRef->isDeleted())
                    continue;
                Ptr carried;
                for (const auto& item : container.getClass().getContainerStore(container))
                    if (item.getCellRef().getNativeScriptOwner() == owner)
                    {
                        carried = item;
                        break;
                    }
                dispatchInventoryEvent(container, carried, frameEvent, {});
            }
        }
        // Instantaneous hits are observable through this script frame only.
        if (gameMode)
            snapshots.clearScriptHits(mWorld);
        writeRuntimeReport();
    }
}
