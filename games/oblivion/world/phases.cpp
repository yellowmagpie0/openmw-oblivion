#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include "oblivionprofileservices.hpp"
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>
#include <games/oblivion/world/runtimestorage.hpp>
#include <apps/openmw/mwworld/savedreference.hpp>
#include <games/oblivion/mechanics/oblivionai.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <components/debug/eventrecorder.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>

#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <games/oblivion/mechanics/obliviondoorstate.hpp>
#include <apps/openmw/mwmechanics/npcstats.hpp>
#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <apps/openmw/mwrender/renderingmanager.hpp>
#include <apps/openmw/mwworld/cellstore.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <games/oblivion/world/equipmentnotifications.hpp>
#include "oblivionlevelled.hpp"
#include <games/oblivion/world/oblivionweapondrop.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/scene.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm4/loadachr.hpp>
#include <games/oblivion/state/runtimestate.hpp>

namespace MWWorld
{
    World::RuntimeBindings::RuntimeBindings()
        : mStorage(new RuntimeStorage, [](RuntimeStorage* storage) { delete storage; })
        , mEventRecorder(mStorage->mEventRecorder)
        , mUpdateCollisionShape(&World::Game::updateAnimatedReference)
        , mBeginFrame([](World& world, float duration, bool paused) {
            if (!paused && duration > 0.f)
                MWWorld::Game::updateLevelledActors(world);
            if (!MWWorld::Game::dispatchEquipmentNotifications(world))
                return false;
            if (world.mRendering && world.mRendering->getWorkQueue())
                MWWorld::Game::updatePendingGetUpLoads(world, *world.mRendering->getWorkQueue());
            return true;
        })
        , mAfterMovement([](World& world, float duration) {
            synchronizeLooseWeaponPoses(world, *world.mPhysics);
            MWWorld::Game::synchronizeAnimatedReferencePoses(world);
            MWWorld::Game::processTrapContacts(world);
            MWWorld::Game::updateAccessionSummons(world, duration);
            MWWorld::Game::updateMagicProjectiles(world, duration);
            MWWorld::Game::updateArrowProjectiles(world, duration);
            MWWorld::Game::updateEnvironmentalFire(world, duration);
        })
        , mFastForward([](World& world, float duration) {
            MWWorld::Game::advanceBoundEquipment(world, duration);
            MWWorld::Game::updateAccessionSummons(world, duration);
        })
        , mBeforeInsertion([](World& world, const Ptr& reference) {
            // A script may have removed an NPC's outfit and supplied a replacement
            // before disabling them. Restored inventories skip initial apparel
            // selection, so dress an unequipped NPC before inserting the model.
            if (MWMechanics::combatService(world) && reference.getType() == ESM::REC_NPC_4)
            {
                const auto* life = MWMechanics::combatService(world)->findActorLife(reference.getCellRef().getFormKey());
                if (life && life->mPhase == ESM4::ActorLifePhase::Alive)
                {
                    auto& inventory = reference.getClass().getInventoryStore(reference);
                    int slot = 0;
                    while (slot < InventoryStore::Slot_CarriedRight && inventory.getSlot(slot) == inventory.end())
                        ++slot;
                    if (slot == InventoryStore::Slot_CarriedRight)
                        OblivionProfileServices::equipNativeApparel(inventory, world.mStore);
                }
            }
        })
        , mPlaced([](World& world, const Ptr& actor) {
            if (auto* ai = MWMechanics::packageService(world))
                ai->onExternalPlacement(actor);
        })
        , mRegisteredDoor([](World& world, const Ptr& door) {
            if (auto* ai = MWMechanics::packageService(world))
                ai->applyPendingDoorLockProjection(door);
        })
        , mLootedItem([](World& world, const Ptr& source, const Ptr& item) {
            auto* scripts = scriptHost(world);
            return scripts ? scripts->dispatchLootedItem(source, item) : item;
        })
        , mDetectActor([](World& world, const Ptr& observer, const Ptr& target) -> std::optional<bool> {
            if (auto* ai = MWMechanics::packageService(world); ai && ai->handles(observer))
                return ai->detection(observer, target).mDetected;
            return {};
        })
        , mAfterDisable([](World& world, const Ptr& reference) {
            if (MWMechanics::combatService(world) && reference.getClass().isActor())
            {
                const auto key = ESM4::runtimeReferenceKey(reference.getCellRef().getFormKey());
                MWMechanics::combatService(world)->stopCombat(key);
                MWMechanics::combatService(world)->cancelActorActions(key);
            }
        })
        , mEnabledChanged(&World::Game::propagateEnableChange)
        , mMerchantContainer(&World::Game::getMerchantContainer)
        , mInJail([](const World& world) {
            if (MWMechanics::combatService(world))
                return std::any_of(MWMechanics::combatService(world)->crimeContracts().mJails.begin(),
                    MWMechanics::combatService(world)->crimeContracts().mJails.end(), [&](const auto& jail) {
                        return jail.mPhase == ESM4::JailPhase::Serving
                            && (ESM4::runtimeReferenceKey(jail.mActor) == ESM::FormKey::dynamic("player", 1)
                                || (activeSnapshot(world) && ESM4::runtimeReferenceKey(jail.mActor)
                                    == ESM4::runtimeReferenceKey(activeSnapshot(world)->mPlayer.mReference)));
                    });
            return world.mPlayerInJail;
        })
    {
    }

    void World::RuntimeStorage::swapCombat(
        World& world, std::unique_ptr<MWMechanics::OblivionCombatService>& service) noexcept
    {
        // Rebind the read-only flag on publication and rollback. LOS checks
        // read it directly without looking up the service or dispatching.
        auto& combat = world.mRuntime->mStorage->mOblivionCombat;
        combat.swap(service);
        world.mRuntime->mUnrestrictedSight = combat ? &combat->visibilityOverride() : nullptr;
    }

    bool World::Game::dispatchEquipmentNotifications(World& gameWorld)
    {
        auto* queue = gameWorld.runtimeStorage()->mOblivionEquipmentNotifications.get();
        if (!queue || queue->mDispatching) return true;
        const std::weak_ptr<const char> worldIdentity = gameWorld.mWorldLifetime;
        const std::weak_ptr<const char> queueIdentity = queue->mIdentity;
        const auto generation = gameWorld.mClearGeneration;
        const auto current = [&] {
            return !worldIdentity.expired() && !queueIdentity.expired()
                && gameWorld.mClearGeneration == generation && gameWorld.runtimeStorage()->mOblivionEquipmentNotifications.get() == queue;
        };
        struct ResetDispatch
        {
            OblivionEquipmentNotifications* mQueue;
            std::weak_ptr<const char> mIdentity;
            ~ResetDispatch() { if (!mIdentity.expired()) mQueue->mDispatching = false; }
        } reset{queue, queueIdentity};
        queue->mDispatching = true;
        std::list<std::function<void()>> work;
        work.splice(work.end(), queue->mPending);
        try
        {
            while (!work.empty())
            {
                {
                    auto callback = std::move(work.front());
                    work.pop_front(); // A throwing observer cannot replay &gameWorld event.
                    callback();
                } // Destroy captured payloads before checking World lifetime.
                if (!current())
                {
                    // A detached simulation can still own this queue. Keep
                    // its unfinished events for a later rollback/restore.
                    if (!queueIdentity.expired()) queue->mPending.splice(queue->mPending.begin(), work);
                    return false;
                }
            }
        }
        catch (...)
        {
            // Preserve older work with its original queue, including a live
            // archive. A cleared/destroyed queue instead discards its events.
            if (!queueIdentity.expired()) queue->mPending.splice(queue->mPending.begin(), work);
            throw;
        }
        return true;
    }

    void World::Game::updateLevelledActors(World& gameWorld)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || pendingSnapshot(gameWorld)
            || !gameWorld.mPlayer || !gameWorld.mWorldScene || !MWMechanics::combatService(gameWorld) || gameWorld.getPlayerPtr().isEmpty()) return;
        const int level = gameWorld.getPlayerPtr().getClass().getCreatureStats(gameWorld.getPlayerPtr()).getLevel();
        std::optional<MWMechanics::OblivionSavedReferenceIndex> enableStates;
        const auto placementEnabled = [&](const ESM4::Reference& placed) {
            // Unresolved leveled markers often have no save row. Share the
            // lookup across their enable-parent chains for this update.
            if (activeSnapshot(gameWorld) && (!enableStates || !enableStates->matches(activeSnapshot(gameWorld)->mReferences)))
                enableStates.emplace(activeSnapshot(gameWorld)->mReferences);
            return MWWorld::Game::getReferenceEnabled(gameWorld, placed.mFormKey, enableStates ? &*enableStates : nullptr).value_or(false);
        };
        for (CellStore* cell : gameWorld.mWorldScene->getActiveCells())
        {
            const auto* cellId = cell->getCell()->getId().getIf<ESM::FormId>();
            if (!cellId) continue;
            for (const auto* original : gameWorld.mStore.get<ESM4::Reference>().getByCell(*cellId))
            {
                const auto* list = gameWorld.mStore.get<ESM4::LevelledCreature>().search(original->mBaseObj);
                if (!list || (original->mFlags & ESM4::Rec_Deleted))
                    continue;
                const auto finishInventory = [&](ESM4::RuntimeReferenceState& saved, const Ptr& actor) {
                    // A fresh choice is already durable in the cache, but its
                    // inventory is not a saved empty store. Retry construction
                    // after a failure without rolling another actor or list.
                    actor.getClass().getInventoryStore(actor);
                    saved.mInventory = MWWorld::Game::captureInventory(gameWorld, actor);
                    saved.mCustomState.erase("native.levelled_actor.inventory_pending");
                };
                // Low-process updates append rows between captures. Binary search on the
                // whole vector can miss an already registered actor and reroll its list.
                if (auto* found = MWWorld::Game::findSavedReference(gameWorld, original->mFormKey);
                    found && found->mCustomState.contains("native.levelled_actor.level"))
                {
                    if (found->mCustomState.contains("native.levelled_actor.inventory_pending"))
                    {
                        const Ptr actor = gameWorld.mWorldModel.getPtr(original->mId);
                        finishInventory(*found, actor);
                        gameWorld.mWorldScene->addObjectToScene(actor);
                    }
                    continue;
                }
                if (!placementEnabled(*original))
                    continue;
                if (!supportsOblivionLevelledActor(gameWorld.mStore, original->mBaseKey, level, true, true))
                    continue;
                auto random = gameWorld.getPrng();
                const auto selected = selectOblivionLevelledActor(gameWorld.mStore, original->mBaseKey, level, random);
                ESM4::RuntimeReferenceState saved;
                saved.mKey = original->mFormKey;
                saved.mBase = original->mBaseKey;
                saved.mCell = original->mParentKey;
                saved.mPosition = original->mPos;
                saved.mEnabled = true;
                saved.mCustomState["native.levelled_actor.level"] = std::int64_t(level);
                saved.mCustomState["native.levelled_actor.empty"] = !selected;
                std::unique_ptr<PreparedSavedNativeReference> prepared;
                if (selected)
                {
                    ESM4::Reference placed = *original;
                    placed.mBaseObj = *selected;
                    placed.mBaseKey = ESM::FormKeyResolver(gameWorld.mContentFiles).toFormKey(*selected);
                    saved.mBase = placed.mBaseKey;
                    saved.mCustomState["native.levelled_actor.inventory_pending"] = true;
                    prepared = prepareSavedNativeReference(gameWorld.mStore, *cell, placed);
                    // The parent can have changed since the original cell was authored.
                    prepared->get().getRefData().enable();
                }
                if (!activeSnapshot(gameWorld)) gameWorld.runtimeStorage()->mSnapshots.mActive = std::make_unique<ESM4::RuntimeState>();
                activeSnapshot(gameWorld)->mReferences.reserve(activeSnapshot(gameWorld)->mReferences.size() + 1);
                if (prepared)
                {
                    const std::array<Ptr, 1> inserted{prepared->get()};
                    auto registry = gameWorld.mWorldModel.preparePtrReplacement({}, inserted);
                    if (!prepared->isValid() || !registry.isValid())
                        throw std::logic_error("stale native leveled placement preparation");
                    prepared->commit();
                    registry.commit();
                }
                auto& references = activeSnapshot(gameWorld)->mReferences;
                // Reserve above may have moved the row created by Enable or Disable.
                auto inserted = std::ranges::find(references, saved.mKey, &ESM4::RuntimeReferenceState::mKey);
                if (inserted == references.end())
                    inserted = references.insert(inserted, std::move(saved));
                else
                    *inserted = std::move(saved);
                gameWorld.getPrng() = random;
                if (prepared)
                {
                    const Ptr actor = prepared->get();
                    finishInventory(*inserted, actor);
                    gameWorld.mWorldScene->addObjectToScene(actor);
                    Log(Debug::Info) << "Native leveled placement " << original->mFormKey.serialize()
                        << " selected " << actor.getCellRef().getRefId() << " at Player level " << level;
                }
                else Log(Debug::Info) << "Native leveled placement " << original->mFormKey.serialize()
                    << " selected none at Player level " << level;
            }
        }
    }
}
