#include <games/oblivion/state/miscstats.hpp>
#include <games/oblivion/audio/menusound.hpp>
#include <games/oblivion/rules/books.hpp>
#include <games/oblivion/ui/windows.hpp>
#include <games/oblivion/rules/sociallimits.hpp>
#include <games/oblivion/rules/locklevels.hpp>
#include <components/esm4/randomdraw.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <components/esm4/runtimelimits.hpp>
#include <games/oblivion/rules/inventorylimits.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include "oblivionroles.hpp"
#include "oblivioninteraction.hpp"
#include "obliviongate.hpp"
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include "oblivionownership.hpp"
#include "obliviontrespass.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <exception>
#include <format>
#include <limits>
#include <stdexcept>
#include <tuple>
#include <type_traits>

#include <components/debug/debuglog.hpp>
#include <components/esm/formkey.hpp>
#include <components/esm4/loadammo.hpp>
#include <components/esm4/loadalch.hpp>
#include <components/esm4/loadappa.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadbook.hpp>
#include <components/esm4/loadclot.hpp>
#include <components/esm4/loadcont.hpp>
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loaddoor.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadflor.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadingr.hpp>
#include <games/oblivion/rules/inventorymechanics.hpp>
#include <components/esm4/loadkeym.hpp>
#include <components/esm4/loadligh.hpp>
#include <components/esm4/loadlvli.hpp>
#include <components/esm4/loadmisc.hpp>
#include <components/esm4/loadsgst.hpp>
#include <components/esm4/loadslgm.hpp>
#include <components/esm4/loadwatr.hpp>
#include <components/esm4/loadweap.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <games/oblivion/state/playerfencing.hpp>
#include <components/misc/rng.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/mechanicsmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwbase/world.hpp>

#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <games/oblivion/mechanics/spellrules.hpp>

#include <apps/openmw/mwworld/actionopen.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/datetimemanager.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <apps/openmw/mwworld/manualref.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/scene.hpp>
#include "oblivionprofileservices.hpp"
#include "merchantterms.hpp"
#include "oblivioninventoryidentity.hpp"
#include "oblivionlevelled.hpp"
#include <apps/openmw/mwworld/worldimp.hpp>

namespace MWWorld
{
    namespace
    {
        bool nativeEquipmentActor(const Ptr& actor)
        {
            if (actor.isEmpty())
                return false;
            if (actor.getType() == ESM::REC_NPC_4)
                return actor.get<ESM4::Npc>()->mBase && actor.get<ESM4::Npc>()->mBase->mIsTES4;
            if (actor.getType() == ESM::REC_CREA4)
                return actor.get<ESM4::Creature>()->mBase && actor.get<ESM4::Creature>()->mBase->mAttackReach.has_value();
            return false;
        }

        class PreparedDropperListRemoval
        {
            World& mWorld;
            ESM4::RuntimeState& mCache;
            std::optional<ESM::FormKey> mKey;
            std::optional<ESM::FormId> mContentId;
            bool mPlayer = false;
            Ptr mLive;
            std::optional<ESM4::DropRelations> mLiveBefore;
            std::optional<CellRef> mLiveAfter;
            std::optional<std::size_t> mCachedIndex;
            ESM::FormKey mCachedBase;
            ESM4::DropRelations mCachedBefore, mCachedAfter;
            std::size_t mRegistryRevision;

            Ptr live() const
            {
                if (!mKey) return {};
                if (mPlayer) return mWorld.getPlayerPtr();
                return mContentId ? mWorld.getWorldModel().getResidentPtr(*mContentId)
                    : mWorld.getWorldModel().getDynamicNativePtr(*mKey);
            }

            std::optional<std::size_t> cachedIndex() const
            {
                if (mKey)
                    for (std::size_t i = 0; i < mCache.mReferences.size(); ++i)
                        if (mCache.mReferences[i].mKey == *mKey) return i;
                return std::nullopt;
            }

        public:
            PreparedDropperListRemoval(World& world, ESM4::RuntimeState& cache,
                const ESM4::DropRelations& source, const ESM::FormKey& item,
                const ESM::FormKeyResolver& resolver)
                : mWorld(world), mCache(cache), mKey(source.mDropper),
                  mRegistryRevision(world.getWorldModel().getPtrRegistryRevision())
            {
                if (!mKey) return;
                // The compatibility Player CellRef has no native FormKey.
                // Its accepted runtime reference identifies the actual Player.
                mPlayer = *mKey == cache.mPlayer.mReference;
                if (mKey->isContent())
                {
                    mContentId = resolver.toFormId(*mKey);
                    if (!mContentId) throw std::invalid_argument("pickup dropper has no native content identity");
                }
                mLive = live();
                mCachedIndex = cachedIndex();
                const auto& store = world.getStore();
                if (!mLive.isEmpty())
                {
                    if (!mPlayer && (mLive.getCellRef().getFormKey() != *mKey
                        || (mLive.getType() != ESM::REC_NPC_4 && mLive.getType() != ESM::REC_CREA4)))
                        throw std::invalid_argument("pickup dropper is not its native actor reference");
                    mLiveBefore = mLive.getCellRef().getNativeDropRelations();
                    auto after = *mLiveBefore;
                    after.removeItem(item);
                    if (after != *mLiveBefore)
                    {
                        mLiveAfter.emplace(mLive.getCellRef());
                        mLiveAfter->setNativeDropRelations(std::move(after));
                    }
                }
                if (mCachedIndex)
                {
                    const auto& actor = cache.mReferences[*mCachedIndex];
                    if (!mPlayer && !store.get<ESM4::Npc>().search(actor.mBase)
                        && !store.get<ESM4::Creature>().search(actor.mBase))
                        throw std::invalid_argument("pickup cached dropper has no native actor base");
                    mCachedBase = actor.mBase;
                    mCachedBefore = actor.mDropRelations;
                    // Loaded extras are authoritative over a possibly older
                    // cache. Unloaded actors need only the cached field changed.
                    mCachedAfter = mLiveBefore.value_or(mCachedBefore);
                    mCachedAfter.removeItem(item);
                }
                else if (mLive.isEmpty() && !store.get<ESM4::ActorCharacter>().search(*mKey)
                    && !store.get<ESM4::ActorCreature>().search(*mKey))
                    throw std::invalid_argument("pickup dropper reference is unresolved");
                // An authored actor without live/cached extras has no list.
                // Do not instantiate it, its inventory or its cell to erase one.
            }

            bool isValid() const
            {
                if (!mKey) return true;
                if (mWorld.getWorldModel().getPtrRegistryRevision() != mRegistryRevision
                    || live() != mLive || cachedIndex() != mCachedIndex)
                    return false;
                if (mLiveBefore && mLive.getCellRef().getNativeDropRelations() != *mLiveBefore) return false;
                return !mCachedIndex || (mCache.mReferences[*mCachedIndex].mBase == mCachedBase
                    && mCache.mReferences[*mCachedIndex].mDropRelations == mCachedBefore);
            }

            void commit() noexcept
            {
                if (mLiveAfter && !mLive.getCellRef().swapNativeDropRelations(*mLiveAfter)) std::terminate();
                static_assert(std::is_nothrow_swappable_v<ESM4::DropRelations>);
                if (mCachedIndex) std::swap(mCache.mReferences[*mCachedIndex].mDropRelations, mCachedAfter);
            }
        };

        const char* kindName(OblivionInteractionKind kind)
        {
            switch (kind)
            {
                case OblivionInteractionKind::Actor:
                case OblivionInteractionKind::Activator:
                case OblivionInteractionKind::Furniture:
                    return "activate";
                case OblivionInteractionKind::Book:
                    return "read";
                case OblivionInteractionKind::Container:
                    return "loot";
                case OblivionInteractionKind::Door:
                    return "door";
                case OblivionInteractionKind::Flora:
                    return "harvest";
                case OblivionInteractionKind::Take:
                case OblivionInteractionKind::TakeBook:
                    return "take";
            }
            return "unknown";
        }
    }

    void notifyOblivionInventoryChange(const ContainerStore& store, const ConstPtr& item, int delta)
    {
        if (!delta || store.getPtr().isEmpty())
            return;
        auto& env = MWBase::Environment::get();
        auto* world = env.getWorldOrNull();
        if (!world || world->getGameProfile() != ESM::GameProfile::Oblivion || store.getPtr() != world->getPlayerPtr())
            return;
        Oblivion::notifyItemChange(item, delta);
    }

    std::int32_t oblivionInventoryItemCount(const ContainerStore& inventory, const ESM::RefId& item)
    {
        std::uint32_t total = 0;
        for (const auto& entry : inventory)
            if (entry.getCellRef().getRefId() == item)
            {
                const auto raw = entry.getCellRef().getCount(false);
                const auto count = static_cast<std::uint32_t>(raw);
                total += raw < 0 ? 0u - count : count;
            }
        // The physical view supplies an already composed wrapped total.
        // Original base/change-entry composition is a separate native rule.
        return ESM4::nativeInventoryCountMagnitude(std::bit_cast<std::int32_t>(total));
    }

    ESM::RefId oblivionDoorLockKey(const ESMStore& store, const ESM4::Reference& door)
    {
        if (!door.mKey.isZeroOrUnset())
            return ESM::RefId(door.mKey);
        if (door.mDoor.destDoor.isZeroOrUnset())
            return {};

        const auto* authored = store.get<ESM4::Reference>().search(door.mId);
        if (!authored || authored->mIsLocked || authored->mLockLevel != 0)
            return {};
        const auto* exterior = store.get<ESM4::Cell>().search(authored->mParent);
        if (!exterior || (exterior->mCellFlags & ESM4::CELL_Interior))
            return {};

        // The interior half can supply the lock and key for a building entrance.
        const auto* inside = store.get<ESM4::Reference>().search(door.mDoor.destDoor);
        if (!inside || (inside->mFlags & ESM4::Rec_Deleted) || inside->mDoor.destDoor != door.mId
            || !inside->mIsLocked || inside->mKey.isZeroOrUnset())
            return {};
        const auto* interior = store.get<ESM4::Cell>().search(inside->mParent);
        return interior && (interior->mCellFlags & ESM4::CELL_Interior) ? ESM::RefId(inside->mKey) : ESM::RefId{};
    }

    OblivionInteractionAction::OblivionInteractionAction(const Ptr& target, OblivionInteractionKind kind)
        : Action(false, target)
        , mKind(kind)
    {
    }

    void OblivionInteractionAction::executeImp(const Ptr& actor)
    {
        // Scripted doors can receive Activate from an NPC's package. Keep that
        // actor through the door's normal lock, key and motion handling.
        if (actor != MWBase::Environment::get().getWorld()->getPlayerPtr()
            && mKind != OblivionInteractionKind::Actor
            && (mKind != OblivionInteractionKind::Door || actor.isEmpty() || !actor.getClass().isActor()))
            return;

        // World is the sole MWBase::World implementation in the game executable.
        // Keeping the profile API off MWBase::World avoids exposing a temporary
        // M5 interaction vocabulary to unrelated tools and test doubles.
        MWWorld::Game::interactWithReference(*static_cast<MWWorld::World*>(static_cast<MWBase::World*>(MWBase::Environment::get().getWorld())), getTarget(), mKind, actor);
    }

    bool World::Game::playerHasItem(World& gameWorld, const ESM::RefId& id)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion)
            return false;
        const ESM::FormId* formId = id.getIf<ESM::FormId>();
        if (formId == nullptr)
            return false;
        const ESM::FormKey key = ESM::FormKeyResolver(gameWorld.mContentFiles).toFormKey(*formId);
        return MWWorld::Game::playerItemCount(gameWorld, key) > 0;
    }

    int World::Game::playerItemCount(World& gameWorld, const ESM::FormKey& key)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || key.isNull())
            return 0;
        const std::optional<ESM::FormId> id = ESM::FormKeyResolver(gameWorld.mContentFiles).toFormId(key);
        if (!id)
            return 0;
        const Ptr player = gameWorld.getPlayerPtr();
        const ESM::RefId sharedId = OblivionProfileServices::sharedItemId(gameWorld.mStore, ESM::RefId(*id));
        return oblivionInventoryItemCount(player.getClass().getContainerStore(player), sharedId);
    }

    int World::Game::changePlayerInventory(World& gameWorld,
        const ESM::FormKey& key, int delta, const ESM::FormKey& owner, bool dispatchAddEvent)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || key.isNull() || delta == 0)
            return 0;
        const std::optional<ESM::FormId> id = ESM::FormKeyResolver(gameWorld.mContentFiles).toFormId(key);
        if (!id)
            return 0;
        const ESM::RefId refId(*id);
        std::optional<ESM4::InventoryItemDefinition> definition
            = OblivionProfileServices::itemDefinition(gameWorld.mStore, refId);
        if (!definition)
            return 0;
        if (delta > 0)
        {
            ESM4::RuntimeInventoryItem item;
            item.mBase = key;
            item.mCount = delta;
            item.mCondition = definition->mMaxCondition;
            item.mCharge = definition->mMaxCharge;
            item.mRemainingUsageTime = definition->mMaxUsageTime;
            item.mOwner = owner;
            return MWWorld::Game::addPlayerInventoryItem(gameWorld, std::move(item), dispatchAddEvent);
        }
        const Ptr player = gameWorld.getPlayerPtr();
        const int requested = delta == std::numeric_limits<int>::min()
            ? std::numeric_limits<int>::max()
            : -delta;
        return MWWorld::Game::removeNativeInventoryItem(gameWorld, player, key, requested);
    }

    static void dispatchInventoryAdd(World& world, const Ptr& actor, const ESM::FormKey& owner)
    {
        // Observers may have replaced the inventory or removed the item.
        // Locate the committed owner again and keep no iterator across script.
        Ptr added;
        for (const auto& item : actor.getClass().getInventoryStore(actor))
            if (item.getCellRef().getNativeScriptOwner() == owner)
            {
                added = item;
                break;
            }
        if (auto* scripts = MWWorld::scriptHost(world); scripts && !added.isEmpty())
            scripts->dispatchInventoryAdd(actor, added);
    }

    int World::Game::addPlayerInventoryItem(World& gameWorld, ESM4::RuntimeInventoryItem item, bool dispatchAddEvent)
    {
        const auto canonical = [](const ESM::FormKey& key) {
            return ESM::FormKey::deserialize(key.serialize()) == key;
        };
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || item.mBase.isNull() || item.mCount <= 0
            || !std::isfinite(item.mCondition) || (item.mCondition < 0 && item.mCondition != Oblivion::NoItemCondition)
            || item.mCondition > std::numeric_limits<float>::max()
            || !std::isfinite(item.mCharge) || item.mCharge < Oblivion::NoItemCharge
            || !std::isfinite(item.mRemainingUsageTime) || item.mRemainingUsageTime < Oblivion::NoUsageTime
            || !canonical(item.mBase) || !canonical(item.mOwner) || !canonical(item.mOwnershipGlobal))
            return 0;
        const ESM::FormKeyResolver resolver(gameWorld.mContentFiles);
        const auto id = resolver.toFormId(item.mBase);
        if (!id || !OblivionProfileServices::itemDefinition(gameWorld.mStore, ESM::RefId(*id)))
            return 0;
        if (!item.mOwner.isNull() && !resolver.toFormId(item.mOwner))
            return 0;
        item.mCondition = static_cast<float>(item.mCondition);
        item.mEquippedSlots = 0;
        item.mHotkey = Oblivion::UnassignedHotkey;
        const bool newScriptOwner = dispatchAddEvent && item.mCount == 1 && item.mScriptOwner.isNull()
            && MWWorld::scriptHost(gameWorld) && MWWorld::scriptHost(gameWorld)->hasInventoryAddEvent(item.mBase);
        if (newScriptOwner)
        {
            if (!gameWorld.runtimeStorage()->mNextOblivionDynamicSerial || gameWorld.runtimeStorage()->mNextOblivionDynamicSerial == std::numeric_limits<std::uint64_t>::max())
                throw std::runtime_error("Native inventory script identity exhausted");
            item.mScriptOwner = ESM::FormKey::dynamic("inventory-script", gameWorld.runtimeStorage()->mNextOblivionDynamicSerial);
        }
        // Resolve every field and allocate the projected item before publishing
        // either inventory counts or registry identity.
        auto sources = OblivionProfileServices::prepareActorInventory(gameWorld.mStore, resolver, {item});
        const Ptr player = gameWorld.getPlayerPtr();
        auto& inventory = player.getClass().getInventoryStore(player);
        auto addition = inventory.prepareItemAddition(sources.front().mReference.getPtr(), item.mCount);
        std::optional<WorldModel::PreparedPtrReplacement> registration;
        if (addition->needsRegistration())
        {
            const std::array inserted{addition->getItem()};
            registration.emplace(gameWorld.mWorldModel.preparePtrReplacement({}, inserted));
        }
        if (!addition->isValid() || (registration && !registration->isValid()))
            return 0;
        if (!gameWorld.runtimeStorage()->mOblivionDynamicReferenceIdentity)
            gameWorld.runtimeStorage()->mOblivionDynamicReferenceIdentity = std::make_shared<const char>(0);
        const std::weak_ptr<const char> worldIdentity = gameWorld.runtimeStorage()->mOblivionDynamicReferenceIdentity;
        const Ptr published = addition->commit();
        if (published.isEmpty()) return 0;
        if (registration) registration->commit();
        if (newScriptOwner) ++gameWorld.runtimeStorage()->mNextOblivionDynamicSerial;
        std::exception_ptr observerFailure;
        try { addition->notify(); }
        catch (...) { observerFailure = std::current_exception(); }
        // Observers may clear the World or replace its inventory/cache. The
        // committed transfer stays committed even if notification throws.
        // Reacquire the current Player's store while its World epoch survives.
        if (worldIdentity.expired() || gameWorld.getPlayerPtr() != player)
        {
            if (observerFailure) std::rethrow_exception(observerFailure);
            return item.mCount;
        }
        try
        {
            if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
                windows->inventoryUpdated(gameWorld.getPlayerPtr());
        }
        catch (...)
        {
            if (!observerFailure) observerFailure = std::current_exception();
        }
        if (worldIdentity.expired() || gameWorld.getPlayerPtr() != player)
        {
            if (observerFailure) std::rethrow_exception(observerFailure);
            return item.mCount;
        }
        if (activeSnapshot(gameWorld))
            activeSnapshot(gameWorld)->mPlayer.mInventory = MWWorld::Game::captureInventory(gameWorld, gameWorld.getPlayerPtr());
        if (dispatchAddEvent && item.mCount == 1 && !item.mScriptOwner.isNull() && MWWorld::scriptHost(gameWorld))
        {
            try { dispatchInventoryAdd(gameWorld, player, item.mScriptOwner); }
            catch (...) { if (!observerFailure) observerFailure = std::current_exception(); }
            if (!worldIdentity.expired() && gameWorld.getPlayerPtr() == player && activeSnapshot(gameWorld))
                activeSnapshot(gameWorld)->mPlayer.mInventory = MWWorld::Game::captureInventory(gameWorld, gameWorld.getPlayerPtr());
        }
        if (observerFailure) std::rethrow_exception(observerFailure);
        return item.mCount;
    }

    void World::Game::notifyItemEquipped(World& gameWorld, const Ptr& actor, const Ptr& item)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !MWWorld::scriptHost(gameWorld) || actor != gameWorld.getPlayerPtr())
            return;
        MWWorld::scriptHost(gameWorld)->notifyPlayerEquip(item);
    }

    std::string_view oblivionAmmoEquipWarning(const World& world, const ESM::RefId& id)
    {
        // The pressure plate in The Ultimate Heist switches the flag at
        // runtime. Only a new selection is blocked. Keep the current quiver
        // intact, even when the flag is restored while the arrow is worn.
        const auto* ammo = world.getStore().get<ESM4::Ammunition>().search(id);
        if (ammo && isOblivionQuestInventoryItem(world, *ammo))
            return "#{sCanNotEquipQuestArrows}";
        return {};
    }

    bool World::Game::equipPlayerItem(World& gameWorld, const ESM::FormKey& key, bool equip)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || key.isNull())
            return false;
        const std::optional<ESM::FormId> id = ESM::FormKeyResolver(gameWorld.mContentFiles).toFormId(key);
        if (!id)
            return false;
        std::optional<ESM4::InventoryItemDefinition> definition
            = OblivionProfileServices::itemDefinition(gameWorld.mStore, ESM::RefId(*id));
        if (!definition)
            return false;
        definition->mBase = key;
        gameWorld.ensureActiveSnapshot();
        InventoryStore& inventory = gameWorld.getPlayerPtr().getClass().getInventoryStore(gameWorld.getPlayerPtr());
        const ESM::RefId sharedId = OblivionProfileServices::sharedItemId(gameWorld.mStore, ESM::RefId(*id));
        ContainerStoreIterator found = inventory.end();
        for (auto iterator = inventory.begin(); iterator != inventory.end(); ++iterator)
            if ((*iterator).getCellRef().getRefId() == sharedId)
            {
                found = iterator;
                break;
            }
        if (found == inventory.end())
            return false;
        // Scripted EquipItem and UnequipItem issue a text-only notice.
        // Take the name before a stack can merge or an OnEquip handler
        // can take the item away (e.g. the Amulet of Kings).
        const auto announce = [equip, name = std::string(found->getClass().getName(*found))] {
            auto* windows = MWBase::Environment::get().getWindowManagerOrNull();
            if (!windows || name.empty())
                return;
            const auto suffix = windows->getGameSettingString(
                equip ? "Interface:EquipItemOnPlayer" : "Interface:UnequipItemOnPlayer", {});
            if (!suffix.empty())
                windows->messageBox(std::format("{} {}.", name, suffix));
        };
        if (!equip)
        {
            if (!inventory.isEquipped(*found))
                return ESM4::unequipInventoryItem(activeSnapshot(gameWorld)->mPlayer.mInventory, key);
            inventory.unequipItem(*found);
            MWWorld::Game::playerEquipmentChanged(gameWorld);
            announce();
            return true;
        }
        if (const auto warning = oblivionAmmoEquipWarning(gameWorld, ESM::RefId(*id)); !warning.empty())
        {
            if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
                windows->messageBox(warning);
            return false;
        }
        const auto slots = (*found).getClass().getEquipmentSlots(*found).first;
        if (slots.empty())
            return false;
        int selectedSlot = slots.front();
        if (definition->mChooseOneSlot && slots.size() > 1)
            selectedSlot = inventory.getSlot(slots.front()) == inventory.end() ? slots.front() : slots.back();
        const Ptr equipped = *found;
        const bool wasEquipped = inventory.isEquipped(equipped);
        inventory.equip(selectedSlot, found);
        MWWorld::Game::playerEquipmentChanged(gameWorld);
        const std::uint32_t preferred = definition->mChooseOneSlot
            ? (selectedSlot == InventoryStore::Slot_LeftRing
                    ? static_cast<std::uint32_t>(ESM4::Armor::TES4_LeftRing)
                    : static_cast<std::uint32_t>(ESM4::Armor::TES4_RightRing))
            : 0;
        ESM4::equipInventoryItem(activeSnapshot(gameWorld)->mPlayer.mInventory, *definition, preferred);
        if (!wasEquipped)
        {
            announce();
            MWWorld::Game::notifyItemEquipped(gameWorld, gameWorld.getPlayerPtr(), equipped);
        }
        return true;
    }

    bool oblivionActorInDangerousWater(const World& world, const Ptr& actor)
    {
        if (actor.isEmpty() || !actor.getClass().isActor() || !actor.isInCell())
            return false;
        const CellStore* cell = actor.getCell();
        if (!world.isUnderwater(cell, actor.getRefData().getPosition().asVec3()))
            return false;
        const auto* water = world.getStore().get<ESM4::Water>().search(cell->getCell()->getWaterType());
        return water && (water->mWaterFlags & ESM4::Water::Flag_CausesDamage);
    }

    bool World::Game::actorItemEquipped(const World& gameWorld, const Ptr& actor, const ESM::FormKey& key)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || actor.isEmpty() || key.isNull()
            || (actor != gameWorld.getPlayerConstPtr() && !nativeEquipmentActor(actor)))
            return false;
        const auto id = ESM::FormKeyResolver(gameWorld.mContentFiles).toFormId(key);
        if (!id)
            return false;
        const auto shared = OblivionProfileServices::sharedItemId(gameWorld.mStore, ESM::RefId(*id));
        auto& inventory = actor.getClass().getInventoryStore(actor);
        for (auto it = inventory.begin(); it != inventory.end(); ++it)
            if (it->getCellRef().getCount() > 0 && it->getCellRef().getRefId() == shared
                && inventory.isEquipped(*it))
                return true;
        return false;
    }

    static bool commonItemBase(const ESMStore& store, const ESM::FormKey& base)
    {
        const auto winning = [](const auto* record) { return record && !(record->mFlags & ESM4::Rec_Deleted); };
        return winning(store.search<ESM4::Book>(base)) || winning(store.search<ESM4::Key>(base))
            || winning(store.search<ESM4::Weapon>(base)) || winning(store.search<ESM4::MiscItem>(base))
            || winning(store.search<ESM4::Clothing>(base)) || winning(store.search<ESM4::Armor>(base))
            || winning(store.search<ESM4::SoulGem>(base)) || winning(store.search<ESM4::Ammunition>(base));
    }

    bool hasOblivionQuestItemBase(const ESMStore& store, const ESM::FormKey& base)
    {
        // The original SetQuestObject also writes the form flag on NPC bases.
        const auto* npc = store.search<ESM4::Npc>(base);
        return (npc && !(npc->mFlags & ESM4::Rec_Deleted)) || commonItemBase(store, base);
    }

    bool hasOblivionItemValueBase(const ESMStore& store, const ESM::FormKey& base)
    {
        const auto winning = [](const auto* record) { return record && !(record->mFlags & ESM4::Rec_Deleted); };
        return commonItemBase(store, base) || winning(store.search<ESM4::Apparatus>(base))
            || winning(store.search<ESM4::Light>(base)) || winning(store.search<ESM4::SigilStone>(base));
    }

    int oblivionBaseItemValue(const World& world, const ESM::RefId& id, int projected)
    {
        const auto* state = activeSnapshot(world);
        if (state && !state->mItemValues.empty())
        {
            const auto native = OblivionProfileServices::inventoryItemId(world.getStore(), id);
            if (const auto* form = native.getIf<ESM::FormId>())
            {
                const auto base = ESM::FormKeyResolver(world.getContentFiles()).toFormKey(*form);
                if (const auto it = state->mItemValues.find(base); it != state->mItemValues.end())
                    return it->second;
            }
        }
        return projected;
    }

    float oblivionQuestItemWeight(const World& world, const ESM::RefId& id, float projectedWeight)
    {
        if (MWWorld::Game::questItemFlags(world).empty() || !id.getIf<ESM::FormId>())
            return projectedWeight;
        if (const auto* ammunition = world.getStore().get<ESM4::Ammunition>().search(id))
            return isOblivionQuestInventoryItem(world, *ammunition) ? 0.f : ammunition->mData.mWeight;
        if (const auto* armor = world.getStore().get<ESM4::Armor>().search(id))
            return isOblivionQuestInventoryItem(world, *armor) ? 0.f : armor->mData.weight;
        if (const auto* clothing = world.getStore().get<ESM4::Clothing>().search(id))
            return isOblivionQuestInventoryItem(world, *clothing) ? 0.f : clothing->mData.weight;
        if (const auto* weapon = world.getStore().get<ESM4::Weapon>().search(id))
            return isOblivionQuestInventoryItem(world, *weapon) ? 0.f : weapon->mData.weight;
        if (const auto* misc = world.getStore().get<ESM4::MiscItem>().search(id))
            return isOblivionQuestInventoryItem(world, *misc) ? 0.f : misc->mData.weight;
        if (const auto* gem = world.getStore().get<ESM4::SoulGem>().search(id))
            return isOblivionQuestInventoryItem(world, *gem) ? 0.f : gem->mData.weight;
        return projectedWeight;
    }

    namespace
    {
        bool nativeInventoryOwner(const Ptr& owner)
        {
            return nativeEquipmentActor(owner)
                || (!owner.isEmpty() && owner.getType() == ESM::REC_CONT4 && owner.getRefData().getCustomData());
        }
    }

    bool World::Game::isQuestBook(const World& gameWorld, const ESM4::Book& book)
    {
        return isOblivionQuestInventoryItem(gameWorld, book);
    }

    float World::Game::bookWeight(const World& gameWorld, const ESM::Book& projected)
    {
        if (!MWWorld::Game::questItemFlags(gameWorld).empty())
            if (const auto* native = gameWorld.mStore.get<ESM4::Book>().search(projected.mId))
                return MWWorld::Game::isQuestBook(gameWorld, *native) ? 0.f : native->mData.weight;
        return projected.mData.mWeight;
    }

    bool World::Game::isQuestKey(const World& gameWorld, const ESM4::Key& key)
    {
        return isOblivionQuestInventoryItem(gameWorld, key);
    }

    float World::Game::keyWeight(const World& gameWorld, const ESM::Miscellaneous& projected)
    {
        if (!MWWorld::Game::questItemFlags(gameWorld).empty())
            if (const auto* native = gameWorld.mStore.get<ESM4::Key>().search(projected.mId))
                return MWWorld::Game::isQuestKey(gameWorld, *native) ? 0.f : native->mData.weight;
        return projected.mData.mWeight;
    }

    bool World::Game::setQuestItem(World& gameWorld, const ESM::FormKey& base, bool flag)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !hasOblivionQuestItemBase(gameWorld.mStore, base))
            return false;
        gameWorld.ensureActiveSnapshot();
        activeSnapshot(gameWorld)->mQuestBookFlags.insert_or_assign(base, flag);
        return true;
    }

    bool World::Game::questItemsHidden(const World& gameWorld)
    {
        const auto* snapshot = activeSnapshot(gameWorld);
        return snapshot && snapshot->mHidePlayerQuestItems;
    }

    void World::Game::setQuestItemsHidden(World& gameWorld, bool hidden)
    {
        if (questItemsHidden(gameWorld) == hidden)
            return;
        gameWorld.ensureActiveSnapshot();
        activeSnapshot(gameWorld)->mHidePlayerQuestItems = hidden;
        const auto player = gameWorld.getPlayerPtr();
        if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
            windows->inventoryUpdated(player);
    }

    int World::Game::addNativeInventoryItem(World& gameWorld, const Ptr& actor, const ESM::FormKey& key, int count)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !nativeInventoryOwner(actor)
            || key.isNull() || count == 0)
            return 0;
        const auto id = ESM::FormKeyResolver(gameWorld.mContentFiles).toFormId(key);
        if (!id)
            return 0;
        const auto definition = OblivionProfileServices::itemDefinition(gameWorld.mStore, ESM::RefId(*id));
        if (!definition)
            return 0;
        const auto shared = OblivionProfileServices::sharedItemId(gameWorld.mStore, ESM::RefId(*id));
        auto& inventory = actor.getClass().getContainerStore(actor);
        // A negative AddItem on a new NPC stock entry stores the signed change
        // even though GetItemCount, barter and encumbrance see its magnitude.
        if (actor.getType() == ESM::REC_NPC_4
            && (shared == ContainerStore::sGoldId || gameWorld.mStore.get<ESM4::Book>().search(key)))
        {
            Ptr stock;
            unsigned stacks = 0;
            for (const auto& item : inventory)
                if (item.getCellRef().getRefId() == shared)
                {
                    ++stacks;
                    if (item.getCellRef().getCount(false) < 0)
                        stock = item;
                }
            if (count < 0 || !stock.isEmpty())
            {
                const auto& baseItems = actor.get<ESM4::Npc>()->mBase->mInventory;
                const bool baseStock = std::ranges::any_of(baseItems,
                    [&](const auto& entry) { return entry.item == id->toUint32(); });
                if (!baseStock && (stacks == 0 || (stacks == 1 && !stock.isEmpty())))
                {
                    if (count == std::numeric_limits<int>::min())
                        throw std::invalid_argument("Native stock quantity exceeds int32");
                    if (stock.isEmpty())
                    {
                        ManualRef source(gameWorld.mStore, shared, count);
                        inventory.add(source.getPtr(), count, false);
                    }
                    else
                    {
                        const int previous = stock.getCellRef().getCount();
                        const int delta = ESM4::nativeAddItemChangeDelta(0, -previous, count);
                        inventory.replaceStockCount(stock, delta);
                    }
                    return ESM4::nativeInventoryCountMagnitude(count);
                }
            }
        }
        if (count < 0)
            throw std::invalid_argument("Native AddItem cannot compose this signed inventory change");
        std::uint32_t existing = 0;
        const auto capacity = static_cast<std::uint32_t>(std::numeric_limits<int>::max() - count);
        for (auto it = inventory.begin(); it != inventory.end(); ++it)
            if (it->getCellRef().getRefId() == shared)
            {
                const std::int32_t raw = it->getCellRef().getCount(false);
                const std::uint32_t quantity = raw < 0 ? 0u - static_cast<std::uint32_t>(raw)
                                                     : static_cast<std::uint32_t>(raw);
                if (quantity > capacity - existing)
                    throw std::invalid_argument("Native AddItem exceeds the supported physical int32 quantity");
                existing += quantity;
            }
        ManualRef source(gameWorld.mStore, shared, count);
        if (definition->mMaxCondition >= 0)
            source.getPtr().getCellRef().setNativeItemCondition(static_cast<float>(definition->mMaxCondition));
        if (definition->mMaxCharge >= 0.f)
            source.getPtr().getCellRef().setEnchantmentCharge(definition->mMaxCharge);
        if (definition->mMaxUsageTime >= 0.f)
            source.getPtr().getClass().setRemainingUsageTime(source.getPtr(), definition->mMaxUsageTime);
        inventory.add(source.getPtr(), count, false);
        return count;
    }

    void equipUnclothedOblivionNpc(World& world, const Ptr& actor)
    {
        const auto* combat = MWMechanics::combatService(world);
        if (!combat || actor.getType() != ESM::REC_NPC_4)
            return;
        const auto* life = combat->findActorLife(actor.getCellRef().getFormKey());
        if (!life || life->mPhase != ESM4::ActorLifePhase::Alive)
            return;
        auto& inventory = actor.getClass().getInventoryStore(actor);
        for (int slot = 0; slot < InventoryStore::Slot_CarriedRight; ++slot)
            if (inventory.getSlot(slot) != inventory.end())
                return;
        OblivionProfileServices::equipNativeApparel(inventory, world.getStore());
    }

    int World::Game::removeNativeInventoryItem(World& gameWorld, const Ptr& actor, const ESM::FormKey& key, int count)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || actor.isEmpty() || key.isNull() || count <= 0
            || ESM::FormKey::deserialize(key.serialize()) != key)
            return 0;
        const bool player = actor == gameWorld.getPlayerPtr();
        if (!player && !nativeInventoryOwner(actor)) return 0;
        const auto id = ESM::FormKeyResolver(gameWorld.mContentFiles).toFormId(key);
        if (!id) return 0;
        const auto definition = OblivionProfileServices::itemDefinition(gameWorld.mStore, ESM::RefId(*id));
        if (!definition) return 0;
        const auto shared = OblivionProfileServices::sharedItemId(gameWorld.mStore, ESM::RefId(*id));
        // A scripted singleton carries its instance through transfers. A
        // destructive removal retires only owners whose stacks actually left.
        auto& store = actor.getClass().getContainerStore(actor);
        std::vector<ESM::FormKey> scriptOwners;
        if (MWWorld::scriptHost(gameWorld))
            for (auto it = store.begin(); it != store.end(); ++it)
                if (it->getCellRef().getRefId() == shared && !it->getCellRef().getNativeScriptOwner().isNull())
                    scriptOwners.push_back(it->getCellRef().getNativeScriptOwner());
        const auto retireRemovedOwners = [&] {
            for (const auto& owner : scriptOwners)
                if (std::none_of(store.begin(), store.end(), [&](const Ptr& stack) {
                    return stack.getCellRef().getNativeScriptOwner() == owner;
                }))
                    MWWorld::scriptHost(gameWorld)->retireConsumedInventoryOwner(owner);
        };
        if (actor.getType() == ESM::REC_CONT4)
        {
            const int removed = store.remove(shared, count);
            retireRemovedOwners();
            return removed;
        }
        auto& inventory = actor.getClass().getInventoryStore(actor);
        auto removal = inventory.prepareItemRemoval(shared, count);
        const int removed = removal->getCount();
        if (!removed) return 0;
        if (!gameWorld.runtimeStorage()->mOblivionDynamicReferenceIdentity)
            gameWorld.runtimeStorage()->mOblivionDynamicReferenceIdentity = std::make_shared<const char>(0);
        const std::weak_ptr<const char> worldIdentity = gameWorld.runtimeStorage()->mOblivionDynamicReferenceIdentity;
        const auto actorRefNum = actor.getCellRef().getRefNum();
        const auto actorKey = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto current = [&] {
            // Native package callbacks can resolve an actor in an inactive
            // cell before the active-scene registry has an entry for it.
            return !worldIdentity.expired()
                && (player ? gameWorld.getPlayerPtr() == actor : gameWorld.mWorldModel.getResidentPtr(actorRefNum) == actor);
        };
        if (removal->depletesEquipment() && MWMechanics::combatService(gameWorld)
            && (definition->mSlots & (ESM4::InventorySlotWeapon | ESM4::Armor::TES4_Shield
                | ESM4::InventorySlotLight)) != 0)
        {
            auto* mechanics = MWBase::Environment::get().getMechanicsManagerOrNull();
            if (!mechanics || !mechanics->cancelCombatInput(actor))
            {
                if (!current() || !removal->ownerIsCurrent()) return 0;
                if (const auto* state = MWMechanics::combatService(gameWorld)->findMeleeState(actorKey); state && state->mStrike)
                    MWMechanics::combatService(gameWorld)->cancelMeleeStrike(state->mStrike->mActionId, actorKey);
                MWMechanics::combatService(gameWorld)->endBlocking(actorKey);
                MWMechanics::combatService(gameWorld)->clearMeleeInput(actorKey);
            }
        }
        // A quest can strip an already enabled NPC's uniform before moving them
        // to another cell. In that case there is no Enable to select civilian clothes.
        const bool replaceOutfit = !player && removal->depletesEquipment()
            && (definition->mType == ESM4::InventoryItemType::Armor
                || definition->mType == ESM4::InventoryItemType::Clothing);
        if (!current() || !removal->commit()) return 0;
        retireRemovedOwners();
        std::exception_ptr observerFailure;
        try { removal->notify(); }
        catch (...) { observerFailure = std::current_exception(); }
        if (replaceOutfit && current() && !observerFailure)
            equipUnclothedOblivionNpc(gameWorld, actor);
        if (current())
        {
            try
            {
                if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
                    windows->inventoryUpdated(actor);
            }
            catch (...) { if (!observerFailure) observerFailure = std::current_exception(); }
        }
        if (current() && activeSnapshot(gameWorld))
        {
            auto live = MWWorld::Game::captureInventory(gameWorld, actor);
            if (player) activeSnapshot(gameWorld)->mPlayer.mInventory = std::move(live);
            else
                for (auto& reference : activeSnapshot(gameWorld)->mReferences)
                    if (reference.mKey == actorKey)
                    {
                        reference.mInventory = std::move(live);
                        break;
                    }
        }
        if (observerFailure) std::rethrow_exception(observerFailure);
        return removed;
    }

    bool World::Game::equipActorItem(World& gameWorld, const Ptr& actor, const ESM::FormKey& key, bool equip)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !nativeEquipmentActor(actor) || key.isNull())
            return false;
        const auto id = ESM::FormKeyResolver(gameWorld.mContentFiles).toFormId(key);
        if (!id)
            return false;
        const auto definition = OblivionProfileServices::itemDefinition(gameWorld.mStore, ESM::RefId(*id));
        if (!definition || definition->mSlots == 0)
            return false;
        const auto shared = OblivionProfileServices::sharedItemId(gameWorld.mStore, ESM::RefId(*id));
        auto& inventory = actor.getClass().getInventoryStore(actor);
        const auto matches = [&](const Ptr& item) {
            return item.getCellRef().getCount() > 0 && item.getCellRef().getRefId() == shared;
        };
        const auto cancel = [&] {
            if ((definition->mSlots & (ESM4::InventorySlotWeapon | ESM4::Armor::TES4_Shield
                    | ESM4::InventorySlotLight)) == 0 || !MWMechanics::combatService(gameWorld))
                return;
            if (auto* mechanics = MWBase::Environment::get().getMechanicsManagerOrNull();
                mechanics && mechanics->cancelCombatInput(actor))
                return;
            // A nonresident/headless view has no controller/animation observer.
            // Cancel the same authority fields without constructing a controller.
            const auto owner = actor.getCellRef().getFormKey();
            if (const auto* state = MWMechanics::combatService(gameWorld)->findMeleeState(owner); state && state->mStrike)
                MWMechanics::combatService(gameWorld)->cancelMeleeStrike(state->mStrike->mActionId, owner);
            MWMechanics::combatService(gameWorld)->endBlocking(owner);
            MWMechanics::combatService(gameWorld)->clearMeleeInput(owner);
        };
        if (!equip)
        {
            bool changed = false;
            // Re-find after restacking/cancellation callbacks. Visit each slot
            // once: an equipment observer can issue a new equip request, and
            // this outer request must not repeatedly undo it or loop forever.
            for (int slot = 0; slot < InventoryStore::Slots; ++slot)
            {
                auto found = inventory.getSlot(slot);
                if (found == inventory.end() || !matches(*found))
                    continue;
                if (!changed)
                {
                    cancel(); // Before equipment/animation-end observers.
                    changed = true;
                    found = inventory.getSlot(slot);
                    if (found == inventory.end() || !matches(*found))
                        continue; // A cancellation observer completed this slot.
                }
                inventory.unequipSlot(slot);
            }
            return changed;
        }
        auto found = inventory.end();
        auto alreadyEquipped = inventory.end();
        for (auto it = inventory.begin(); it != inventory.end(); ++it)
        {
            if (!matches(*it))
                continue;
            if (!inventory.isEquipped(*it))
            {
                found = it;
                break;
            }
            if (alreadyEquipped == inventory.end())
                alreadyEquipped = it;
        }
        if (found == inventory.end())
            found = alreadyEquipped;
        if (found == inventory.end())
            return false;
        const auto slots = found->getClass().getEquipmentSlots(*found).first;
        if (slots.empty())
            return false;
        int selected = slots.front();
        if (definition->mChooseOneSlot)
        {
            // Follow the typed inventory's native RightRing/LeftRing order,
            // rather than the shared facade's opposite slot enumeration.
            if (std::ranges::find(slots, InventoryStore::Slot_RightRing) == slots.end()
                || std::ranges::find(slots, InventoryStore::Slot_LeftRing) == slots.end())
                return false;
            selected = InventoryStore::Slot_RightRing;
            if (inventory.getSlot(selected) != inventory.end()
                && inventory.getSlot(InventoryStore::Slot_LeftRing) == inventory.end())
                selected = InventoryStore::Slot_LeftRing;
            if (inventory.isEquipped(*found) && inventory.getSlot(selected) != found)
                return false; // One physical ring cannot occupy both slots.
        }
        if (inventory.getSlot(selected) == found)
            return true; // Idempotent: retain playback and the physical instance.
        const Ptr requested = *found;
        cancel();
        // Animation-end observers can change inventory. Re-find the physical
        // instance rather than equipping a removed/restacked iterator.
        found = std::find(inventory.begin(), inventory.end(), requested);
        if (found == inventory.end() || !matches(*found))
            return false;
        if (inventory.getSlot(selected) == found)
            return true;
        inventory.equip(selected, found);
        return true;
    }

    std::uint32_t World::Game::equipmentSlots(const World& gameWorld, const Ptr& item, int sharedSlot)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || item.isEmpty())
            return 0;
        const ESM::RefId nativeId
            = OblivionProfileServices::nativeItemId(gameWorld.mStore, item.getCellRef().getRefId());
        const auto definition = OblivionProfileServices::itemDefinition(gameWorld.mStore, nativeId);
        if (!definition)
            return 0;
        if (!definition->mChooseOneSlot)
            return definition->mSlots;
        return sharedSlot == InventoryStore::Slot_LeftRing
            ? static_cast<std::uint32_t>(ESM4::Armor::TES4_LeftRing)
            : static_cast<std::uint32_t>(ESM4::Armor::TES4_RightRing);
    }

    void World::Game::playerEquipmentChanged(World& gameWorld)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !activeSnapshot(gameWorld))
            return;
        // Equipment changes can replace a base with a generated item. The live
        // inventory owns the selected stack, charge and slot, including rings.
        activeSnapshot(gameWorld)->mPlayer.mInventory = captureInventory(gameWorld, gameWorld.getPlayerPtr());
        if (MWMechanics::combatService(gameWorld))
            MWMechanics::combatService(gameWorld)->setPlayerApparelModifiers(activeSnapshot(gameWorld)->mPlayer.mInventory, gameWorld.mStore, gameWorld.mPlayer.get());
    }

    std::optional<std::array<ESM::RefId, Oblivion::InventoryHotkeyCount>> World::Game::playerItemHotkeys(const World& gameWorld)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !activeSnapshot(gameWorld))
            return std::nullopt;
        std::array<ESM::RefId, Oblivion::InventoryHotkeyCount> result;
        const ESM::FormKeyResolver resolver(gameWorld.mContentFiles);
        for (const auto& item : MWWorld::Game::captureInventory(gameWorld, gameWorld.mPlayer ? gameWorld.mPlayer->getPlayer() : Ptr{}))
        {
            if (item.mCount <= 0 || item.mHotkey < 0)
                continue;
            if (const auto generated = OblivionInventory::sharedId(item.mBase))
                result.at(item.mHotkey) = *generated;
            else
            {
                const auto native = resolver.toFormId(item.mBase);
                if (!native)
                    throw std::runtime_error("Native item hotkey identity cannot be resolved");
                result.at(item.mHotkey) = OblivionProfileServices::sharedItemId(gameWorld.mStore, ESM::RefId(*native));
            }
        }
        return result;
    }

    bool World::Game::setPlayerHotkey(World& gameWorld, const ESM::RefId& sharedId, int hotkey)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !Oblivion::validHotkey(hotkey))
            return false;
        if (sharedId.empty() && hotkey < 0)
            return false;
        ESM::FormKey key;
        if (!sharedId.empty())
        {
            const ESM::RefId nativeId = OblivionProfileServices::inventoryItemId(gameWorld.mStore, sharedId);
            const ESM::FormId* formId = nativeId.getIf<ESM::FormId>();
            const auto generatedKey = OblivionInventory::sharedKey(nativeId);
            if (formId == nullptr && !generatedKey)
                return false;
            key = generatedKey ? *generatedKey : ESM::FormKeyResolver(gameWorld.mContentFiles).toFormKey(*formId);
        }
        // Live inventory owns item presence and instance metadata. The cached
        // save DTO may precede a shared generated-item addition or removal.
        // Stage the assignment without creating authority for a missing item.
        auto inventory = MWWorld::Game::captureInventory(gameWorld, gameWorld.getPlayerPtr());
        if (sharedId.empty())
        {
            // GUI removal/replacement owns a slot, not an item which may have
            // moved to another slot since this button was assigned.
            bool changed = false;
            for (auto& item : inventory)
                if (item.mHotkey == hotkey)
                {
                    item.mHotkey = Oblivion::UnassignedHotkey;
                    changed = true;
                }
            if (!changed)
                return false;
            ESM4::normalizeInventory(inventory);
        }
        else if (!ESM4::setInventoryHotkey(inventory, key, hotkey))
            return false;
        gameWorld.ensureActiveSnapshot();
        activeSnapshot(gameWorld)->mPlayer.mInventory.swap(inventory);
        return true;
    }

    std::optional<std::vector<std::pair<ESM::RefId, std::uint32_t>>>
    World::Game::referenceEquipment(const World& gameWorld, const Ptr& actor)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !nativeEquipmentActor(actor))
            return std::nullopt;
        auto& inventory = actor.getClass().getInventoryStore(actor);
        std::vector<std::pair<ESM::RefId, std::uint32_t>> result;
        for (auto it = inventory.begin(); it != inventory.end(); ++it)
        {
            const Ptr item = *it;
            if (item.getCellRef().getCount() <= 0 || !inventory.isEquipped(item))
                continue;
            std::uint32_t masks = 0;
            for (int slot = 0; slot < InventoryStore::Slots; ++slot)
                if (inventory.getSlot(slot) == it)
                    masks |= MWWorld::Game::equipmentSlots(gameWorld, item, slot);
            if (masks != 0)
                result.emplace_back(OblivionProfileServices::nativeItemId(gameWorld.mStore, item.getCellRef().getRefId()), masks);
        }
        return result;
    }

    void World::Game::takeReference(World& gameWorld, const Ptr& ptr)
    {
        takeReference(gameWorld, ptr, gameWorld.getPlayerPtr());
    }

    void World::Game::takeReference(World& gameWorld, const Ptr& ptr, const Ptr& recipient)
    {
        if (recipient.isEmpty() || ptr.isEmpty() || !ptr.isInCell() || ptr.getContainerStore() || ptr.getClass().isActor()
            || !ptr.getClass().isItem(ptr) || ptr.getClass().useAnim() || ptr.getCellRef().getCount() <= 0)
            return;
        const Ptr player = gameWorld.getPlayerPtr();
        const bool playerPickup = recipient == player;
        const auto recipientRef = recipient.getCellRef().getRefNum();
        const auto recipientAvailable = [&] {
            return playerPickup ? gameWorld.getPlayerPtr() == player
                                : recipientRef.isSet() && gameWorld.mWorldModel.getPtr(recipientRef) == recipient
                    && recipient.isInCell() && recipient.getCell() == ptr.getCell() && !recipient.mRef->isDeleted();
        };
        if (!playerPickup && (ptr.getType() != ESM::REC_WEAP4 || !recipientAvailable()))
            return;
        if (ptr.getType() == ESM::REC_BOOK4 || ptr.getType() == ESM::REC_BOOK)
        {
            const auto* book = gameWorld.mStore.get<ESM4::Book>().search(ptr.getCellRef().getRefId());
            if (!book || (book->mData.flags & ESM4::Book::Flag_NoTake))
                return;
        }
        const auto canonical = [](const ESM::FormKey& value) {
            return ESM::FormKey::deserialize(value.serialize()) == value;
        };
        const ESM::FormKeyResolver resolver(gameWorld.mContentFiles);
        const ESM::FormKey key = ptr.getCellRef().getFormKey();
        const auto refNum = ptr.getCellRef().getRefNum();
        if (!refNum.isSet() || gameWorld.mWorldModel.getPtr(refNum) != ptr)
            throw std::invalid_argument("pickup source is not the registered world item");

        // Inventory drops without a native loose-body definition are shared
        // cell references. Their generated refnum already owns persistence.
        // Do not invent a second reference in the TES4 save snapshot.
        const bool projected = !ptr.getCellRef().getNativeReference() && !refNum.hasContentFile();
        ESM4::RuntimeInventoryItem item;
        if (projected)
        {
            const auto stack = OblivionInventory::captureStack(gameWorld.mStore, resolver, ptr);
            if (!stack || stack->mNegativeCount || stack->mBoundSource || !stack->mScriptOwner.isNull())
                throw std::invalid_argument("invalid dropped inventory stack");
            item = *stack;
        }
        else
        {
            const ESM::RefId sourceId = ptr.getCellRef().getRefId();
            const auto* id = sourceId.getIf<ESM::FormId>();
            if (!id || key.isNull() || !canonical(key))
                throw std::invalid_argument("pickup source has no current native reference identity");
            const auto definition = OblivionProfileServices::itemDefinition(gameWorld.mStore, ESM::RefId(*id));
            if (!definition)
                throw std::invalid_argument("pickup source has no winning native item definition");
            item.mBase = resolver.toFormKey(*id);
            item.mCount = ptr.getCellRef().getCount();
            const auto condition = ptr.getCellRef().getNativeItemCondition();
            const float charge = ptr.getCellRef().getEnchantmentCharge();
            if ((condition && definition->mMaxCondition < 0) || (charge >= 0 && definition->mMaxCharge < 0))
                throw std::invalid_argument("pickup extras are unsupported by the native item definition");
            item.mCondition = condition.value_or(Oblivion::NoItemCondition);
            item.mCharge = charge;
            item.mWeaponPoison = ptr.getCellRef().getNativeWeaponPoison();
            item.mSoulLevel = ptr.getCellRef().getNativeSoulLevel();
            OblivionProfileServices::validateCapturedSoul(gameWorld.mStore, sourceId, item.mSoulLevel);
            OblivionProfileServices::validateWeaponPoison(gameWorld.mStore, sourceId, item.mWeaponPoison);
            item.mRemainingUsageTime = definition->mMaxUsageTime < 0 ? Oblivion::NoUsageTime
                : ptr.getClass().getRemainingUsageTime(ptr);
            ESM::RefId owner = ptr.getCellRef().getOwner();
            item.mOwnershipRank = ptr.getCellRef().getNativeOwnershipRank();
            item.mOwnershipGlobal = OblivionProfileServices::captureOwnershipGlobal(gameWorld.mStore, resolver, ptr.getCellRef());
            // Loose items authored in a shop or home can inherit the cell's
            // owner. Capture that claim while the item still belongs to the cell.
            if (owner.empty() && key.isContent() && ptr.getCell()->getCell()->isEsm4())
            {
                const auto& cell = ptr.getCell()->getCell()->getEsm4();
                const auto cellOwner = MWWorld::Game::getCellOwner(gameWorld, cell);
                if (!cellOwner.isZeroOrUnset() && !oblivionActorHasCellOwnershipClaim(gameWorld, recipient, *ptr.getCell()))
                {
                    owner = ESM::RefId(cellOwner);
                    item.mOwnershipRank = cell.mOwnershipRank;
                    item.mOwnershipGlobal = resolver.toFormKey(cell.mGlobal);
                }
            }
            if (!owner.empty())
            {
                const auto* ownerId = owner.getIf<ESM::FormId>();
                if (!ownerId)
                    throw std::invalid_argument("pickup source ownership is not a native identity");
                item.mOwner = resolver.toFormKey(*ownerId);
                if (item.mOwner.isNull() || !resolver.toFormId(item.mOwner))
                    throw std::invalid_argument("pickup owner cannot be resolved to native content");
            }
        }
        if (item.mBase.isNull() || !canonical(item.mBase) || !canonical(item.mOwner)
            || !std::isfinite(item.mCondition) || (item.mCondition < 0 && item.mCondition != Oblivion::NoItemCondition)
            || item.mCondition > std::numeric_limits<float>::max()
            || !std::isfinite(item.mCharge) || item.mCharge < Oblivion::NoItemCharge
            || !std::isfinite(item.mRemainingUsageTime) || item.mRemainingUsageTime < Oblivion::NoUsageTime)
            throw std::invalid_argument("invalid native pickup metadata");
        if (!playerPickup)
        {
            const auto& dropper = ptr.getCellRef().getNativeDropRelations().mDropper;
            if (projected || !item.mOwner.isNull() || item.mCount != 1 || !dropper || dropper->isNull())
                return;
        }
        gameWorld.ensureActiveSnapshot();
        const auto findSource = [&]() -> ESM4::RuntimeReferenceState* {
            if (projected || !activeSnapshot(gameWorld)) return nullptr;
            const auto found = std::find_if(activeSnapshot(gameWorld)->mReferences.begin(), activeSnapshot(gameWorld)->mReferences.end(),
                [&](const auto& reference) { return reference.mKey == key; });
            return found == activeSnapshot(gameWorld)->mReferences.end() ? nullptr : &*found;
        };
        auto* cached = findSource();
        std::optional<ESM4::RuntimeReferenceState> newSource;
        if (!projected && !cached)
        {
            // Newly admitted references need not have existed when the save
            // cache was last refreshed. Import only this live reference; a
            // whole-state replacement would discard unrelated cached state.
            newSource.emplace(MWWorld::Game::captureLiveReference(gameWorld, ptr, resolver));
            activeSnapshot(gameWorld)->mReferences.reserve(activeSnapshot(gameWorld)->mReferences.size() + 1);
            cached = &*newSource;
        }
        if (cached && cached->mBase != item.mBase)
            throw std::invalid_argument("pickup source is absent from the current native state");
        const auto* cacheOwner = activeSnapshot(gameWorld);
        const auto cachedSize = activeSnapshot(gameWorld)->mReferences.size();
#ifdef _MSC_VER
        // Map move construction can allocate on MSVC. Prepare every destination
        // before publication, then transfer the latest cache fields in place.
        std::vector<ESM4::RuntimeReferenceState> preparedReferences;
        if (newSource) preparedReferences.resize(cachedSize + 1);
#endif
        const auto cachedRelations = cached ? cached->mDropRelations : ESM4::DropRelations{};
        const auto sourceRelations = ptr.getCellRef().getNativeDropRelations();
        auto takenRelations = sourceRelations;
        decltype(cached->mCustomState) custom;
        if (cached)
        {
            custom = cached->mCustomState;
            custom["taken"] = true;
            if (!item.mOwner.isNull()) custom["ownership_checked"] = true;
        }
        const bool transferredIngredient = ptr.getType() == ESM::REC_INGR4
            && !ptr.get<ESM4::Ingredient>()->mBase->mScriptId.isZeroOrUnset()
            && key.isDynamic() && MWWorld::scriptHost(gameWorld);
        const bool transferredItem = (ptr.getType() == ESM::REC_ARMO4 || ptr.getType() == ESM::REC_CLOT4
                || ptr.getType() == ESM::REC_WEAP4 || ptr.getType() == ESM::REC_BOOK4)
            && key.isDynamic()
            && sourceRelations.mDropper && !sourceRelations.mDropper->isNull()
            && MWWorld::scriptHost(gameWorld) && MWWorld::scriptHost(gameWorld)->hasStatelessInventoryEvents(item.mBase);
        // Placed books and apparatus can first acquire an inventory script owner on pickup.
        const bool initializeInventoryScript = key.isContent()
            && (ptr.getType() == ESM::REC_APPA4 || (ptr.getType() == ESM::REC_BOOK4 && item.mCount == 1))
            && MWWorld::scriptHost(gameWorld) && MWWorld::scriptHost(gameWorld)->hasStatelessInventoryEvents(item.mBase);
        const bool droppedMiscScript = key.isDynamic() && ptr.getType() == ESM::REC_MISC4
            && sourceRelations.mDropper && !sourceRelations.mDropper->isNull();
        // Reading can start a timer in OnActivate before Take publishes the
        // book to the inventory. Its GameMode must resume with those locals.
        const bool transferPlacedScript = (key.isContent() || droppedMiscScript) && item.mCount == 1
            && !initializeInventoryScript
            && (ptr.getType() == ESM::REC_ARMO4 || ptr.getType() == ESM::REC_CLOT4 || ptr.getType() == ESM::REC_BOOK4
                || ptr.getType() == ESM::REC_MISC4 || ptr.getType() == ESM::REC_WEAP4
                || (ptr.getType() == ESM::REC_ALCH4 && MWWorld::scriptHost(gameWorld)
                    && MWWorld::scriptHost(gameWorld)->hasPotionPickupScript(item.mBase)))
            && MWWorld::scriptHost(gameWorld) && (MWWorld::scriptHost(gameWorld)->hasInventoryAddEvent(item.mBase)
                || MWWorld::scriptHost(gameWorld)->hasInventoryFrameEvent(item.mBase));
        std::unique_ptr<OblivionScriptManager::PreparedItemScriptTransfer> scriptTransfer;
        const auto scriptSerial = gameWorld.runtimeStorage()->mNextOblivionDynamicSerial;
        if (transferredIngredient || transferredItem || initializeInventoryScript || transferPlacedScript)
        {
            if (item.mCount != 1 || !scriptSerial || scriptSerial == std::numeric_limits<std::uint64_t>::max())
                throw std::invalid_argument("scripted native pickup requires a singleton identity");
            item.mScriptOwner = ESM::FormKey::dynamic("inventory-script", scriptSerial);
            scriptTransfer = MWWorld::scriptHost(gameWorld)->prepareItemScriptTransfer(item.mBase,
                initializeInventoryScript ? ESM::FormKey{} : key, item.mScriptOwner, initializeInventoryScript);
        }
        auto sources = OblivionProfileServices::prepareActorInventory(gameWorld.mStore, resolver, {item});
        auto& inventory = recipient.getClass().getInventoryStore(recipient);
        auto addition = inventory.prepareItemAddition(sources.front().mReference.getPtr(), item.mCount);
        std::optional<WorldModel::PreparedPtrReplacement> registration;
        if (addition->needsRegistration())
        {
            const std::array inserted{addition->getItem()};
            registration.emplace(gameWorld.mWorldModel.preparePtrReplacement({}, inserted));
        }
        if (!gameWorld.runtimeStorage()->mOblivionDynamicReferenceIdentity)
            gameWorld.runtimeStorage()->mOblivionDynamicReferenceIdentity = std::make_shared<const char>(0);
        const std::weak_ptr<const char> worldIdentity = gameWorld.runtimeStorage()->mOblivionDynamicReferenceIdentity;
        PreparedDropperListRemoval dropper(gameWorld, *activeSnapshot(gameWorld), sourceRelations, key, resolver);
        std::unique_ptr<Scene::PreparedItemRemoval> scene;
        if (gameWorld.mWorldScene)
            scene = gameWorld.mWorldScene->prepareItemRemoval(ptr);
        else if (ptr.getRefData().getBaseNode())
            throw std::invalid_argument("pickup source model has no owning scene");
        if (worldIdentity.expired() || !recipientAvailable() || activeSnapshot(gameWorld) != cacheOwner
            || (newSource ? findSource() != nullptr
                    || activeSnapshot(gameWorld)->mReferences.size() != cachedSize
                    || activeSnapshot(gameWorld)->mReferences.capacity() <= cachedSize
                : findSource() != cached)
            || ptr.getCellRef().getCount() != item.mCount
            || ptr.getCellRef().getNativeDropRelations() != sourceRelations
            || (cached && cached->mDropRelations != cachedRelations) || !dropper.isValid()
            || gameWorld.mWorldModel.getPtr(ptr.getCellRef().getRefNum()) != ptr
            || (scriptTransfer && (gameWorld.runtimeStorage()->mNextOblivionDynamicSerial != scriptSerial || !scriptTransfer->isValid()))
            || !addition->isValid() || (registration && !registration->isValid())
            || (scene && !scene->isValid()))
            throw std::invalid_argument("native pickup preparation became stale");
        // No allocation or external observer in this publication interval.
        if (scene && !scene->commitResources())
            throw std::logic_error("validated pickup scene removal was rejected");
        if (scriptTransfer)
        {
            if (!scriptTransfer->commit())
                throw std::logic_error("validated native item script transfer rejected");
            ++gameWorld.runtimeStorage()->mNextOblivionDynamicSerial;
        }
        ptr.getCellRef().setCount(0);
        const Ptr published = addition->commit();
        if (published.isEmpty())
            throw std::logic_error("validated pickup inventory addition was rejected");
        if (registration) registration->commit();
        dropper.commit();
        if (cached)
        {
            std::swap(cached->mDropRelations, takenRelations);
            cached->mCustomState.swap(custom);
        }
        if (newSource)
        {
#ifdef _MSC_VER
            const auto fields = [](ESM4::RuntimeReferenceState& reference) {
                return std::tie(reference.mKey, reference.mBase, reference.mCell,
                    reference.mEnabled, reference.mDeleted, reference.mPosition, reference.mOwner,
                    reference.mLockLevel, reference.mInventory, reference.mCustomState,
                    reference.mActorDrawState, reference.mItemCondition, reference.mItemCharge,
                    reference.mWeaponPoison, reference.mSoulLevel, reference.mOwnershipRank, reference.mOwnershipGlobal, reference.mDropRelations);
            };
            static_assert(std::is_nothrow_swappable_v<decltype(fields(*newSource))>);
            const auto exchange = [&fields](ESM4::RuntimeReferenceState& left,
                                      ESM4::RuntimeReferenceState& right) noexcept {
                auto current = fields(left);
                auto incoming = fields(right);
                current.swap(incoming);
            };
            // Include any dropper-list edits committed just above; a snapshot
            // taken during preparation would overwrite those live changes.
            for (std::size_t i = 0; i < cachedSize; ++i)
                exchange(activeSnapshot(gameWorld)->mReferences[i], preparedReferences[i]);
            exchange(*newSource, preparedReferences.back());
            activeSnapshot(gameWorld)->mReferences.swap(preparedReferences);
#else
            // Capacity was reserved before resource preparation and guarded
            // above. Moving the reference cannot allocate or invoke observers.
            static_assert(std::is_nothrow_move_constructible_v<ESM4::RuntimeReferenceState>);
            activeSnapshot(gameWorld)->mReferences.push_back(std::move(*newSource));
#endif
        }
        if (scene)
        {
            if (!scene->commitInactiveEvent())
                throw std::logic_error("validated pickup inactive event was rejected");
        }
        // Release navigation/collision locks before any inventory/UI observer.
        scene.reset();
        std::exception_ptr failure;
        if (!item.mOwner.isNull() && !worldIdentity.expired() && recipientAvailable())
        {
            try { recordOblivionTheft(gameWorld, ptr, addition->getItem(), item.mCount); }
            catch (...) { failure = std::current_exception(); }
        }
        try { addition->notify(); } catch (...) { if (!failure) failure = std::current_exception(); }
        if (playerPickup && !worldIdentity.expired() && recipientAvailable())
        {
            try
            {
                if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
                    windows->inventoryUpdated(gameWorld.getPlayerPtr());
            }
            catch (...) { if (!failure) failure = std::current_exception(); }
        }
        if (playerPickup && !worldIdentity.expired() && recipientAvailable())
        {
            try
            {
                if (activeSnapshot(gameWorld))
                    activeSnapshot(gameWorld)->mPlayer.mInventory = MWWorld::Game::captureInventory(gameWorld, gameWorld.getPlayerPtr());
            }
            catch (...) { if (!failure) failure = std::current_exception(); }
        }
        if (scriptTransfer && !worldIdentity.expired() && recipientAvailable())
        {
            try { dispatchInventoryAdd(gameWorld, recipient, item.mScriptOwner); }
            catch (...) { if (!failure) failure = std::current_exception(); }
        }
        if (failure) std::rethrow_exception(failure);
        if (worldIdentity.expired() || !recipientAvailable()) return;
        Log(Debug::Info) << "M5 interaction: kind=take result=taken ref=" << key.serialize()
                         << " base=" << item.mBase.serialize()
                         << " actor=" << (playerPickup ? ESM::FormKey::dynamic("player", 1)
                                                       : recipient.getCellRef().getFormKey()).serialize();
    }

    namespace
    {
        std::optional<std::vector<ESM4::RuntimeInventoryItem>> resolveContainerLists(const ESMStore& store,
            const ESM::FormKeyResolver& resolver, const std::vector<ESM4::RuntimeInventoryItem>& stock,
            int level, Misc::Rng::Generator& random)
        {
            const auto levelledForm = [&](const ESM4::RuntimeInventoryItem& item) -> std::optional<ESM::FormId> {
                const auto id = resolver.toFormId(item.mBase);
                if (item.mCount > 0 && id && store.get<ESM4::LevelledItem>().search(ESM::RefId(*id)))
                    return id;
                return std::nullopt;
            };
            if (std::none_of(stock.begin(), stock.end(), [&](const auto& item) { return levelledForm(item).has_value(); }))
                return std::nullopt;

            std::vector<ESM4::RuntimeInventoryItem> expanded;
            for (const auto& item : stock)
            {
                const auto form = levelledForm(item);
                if (!form)
                {
                    expanded.push_back(item);
                    continue;
                }
                for (const auto& generated :
                    expandOblivionLevelledItems(store, {{form->toUint32(), item.mCount}}, level, random))
                {
                    auto concrete = item;
                    concrete.mBase = resolver.toFormKey(ESM::FormId::fromUint32(generated.item));
                    concrete.mCount = generated.count;
                    expanded.push_back(std::move(concrete));
                }
            }
            return expanded;
        }
    }

    bool startsPurchaseScript(World& world, const Ptr& item)
    {
        if (item.isEmpty() || !item.getCellRef().getNativeScriptOwner().isNull())
            return false;
        const auto* scripts = MWWorld::scriptHost(world);
        const auto native = item.getCellRef().getRefId();
        const auto* id = native.getIf<ESM::FormId>();
        if (!scripts || !id)
            return false;
        const auto base = ESM::FormKeyResolver(world.getContentFiles()).toFormKey(*id);
        return scripts->hasInventoryAddEvent(base)
            && (scripts->hasOnlyInventoryEvents(base) || scripts->supportsInventoryTrade(base));
    }

    // Build only offers the stock ledger can actually represent. Re-evaluate
    // at confirmation, including ownership and changes made by scripts.
    static std::optional<ESM4::RuntimeInventoryItem> merchantStack(
        World& gameWorld, const Ptr& merchant, const Ptr& item, bool buying, bool& ownedSale)
    {
        if (merchant.isEmpty() || merchant.getType() != ESM::REC_NPC_4 || item.isEmpty()
            || item.getCellRef().getRefId() == ContainerStore::sGoldId
            || !item.getClass().canSell(item, merchant.getClass().getServices(merchant)))
            return std::nullopt;
        const auto& store = gameWorld.getStore();
        ownedSale = !buying && oblivionItemIsStolen(gameWorld, item);
        if (ownedSale)
        {
            const auto fences = store.findEsm4FormKey("Fences");
            if (!fences || MWWorld::Game::getFactionRank(gameWorld, merchant.getCellRef().getFormKey(), *fences) < 0)
                return std::nullopt;
        }
        // Enchanted equipment inherits the template's script restrictions,
        // but stock, price and charge must keep the player's generated item.
        // A brewed potion has no template. itemDefinition only recognizes
        // generated potions carrying the mixture or poison flag.
        const auto& id = item.getCellRef().getRefId();
        const auto definition = OblivionProfileServices::itemDefinition(store, id, &gameWorld);
        if (!definition)
            return std::nullopt;
        const auto nativeId = OblivionProfileServices::nativeItemId(store, id);
        const bool brewed = id.is<ESM::GeneratedRefId>() && definition->mType == ESM4::InventoryItemType::Potion;
        const auto* potion = store.get<ESM4::Potion>().search(nativeId);
        const auto* misc = store.get<ESM4::MiscItem>().search(nativeId);
        const auto* ingredient = store.get<ESM4::Ingredient>().search(nativeId);
        const auto* weapon = store.get<ESM4::Weapon>().search(nativeId);
        const auto* armor = store.get<ESM4::Armor>().search(nativeId);
        const auto* clothing = store.get<ESM4::Clothing>().search(nativeId);
        const auto* book = store.get<ESM4::Book>().search(nativeId);
        const auto* soulGem = store.get<ESM4::SoulGem>().search(nativeId);
        const auto* ammo = store.get<ESM4::Ammunition>().search(nativeId);
        const auto* apparatus = store.get<ESM4::Apparatus>().search(nativeId);
        const auto* light = store.get<ESM4::Light>().search(nativeId);
        if (!brewed && !ammo && !apparatus && !light && !potion && !misc && !ingredient && !weapon && !armor
            && !clothing && !book && !soulGem)
            return std::nullopt;
        const bool scripted = (ammo && !ammo->mScript.isZeroOrUnset())
            || (apparatus && !apparatus->mScriptId.isZeroOrUnset())
            || (light && !light->mScriptId.isZeroOrUnset())
            || (ingredient && !ingredient->mScriptId.isZeroOrUnset())
            || (potion && !potion->mScriptId.isZeroOrUnset()) || (weapon && !weapon->mScriptId.isZeroOrUnset())
            || (misc && !misc->mScriptId.isZeroOrUnset()) || (armor && !armor->mScriptId.isZeroOrUnset())
            || (clothing && !clothing->mScriptId.isZeroOrUnset())
            || (book && !book->mScriptId.isZeroOrUnset()) || (soulGem && !soulGem->mScriptId.isZeroOrUnset());
        const ESM::FormKeyResolver resolver(gameWorld.getContentFiles());
        auto stack = OblivionInventory::captureStack(store, resolver, item);
        // A negative count on the merchant denotes restocking goods. Keep
        // ordinary possessions, worn gear and quest items out of that stock.
        const bool carried = buying && item.getContainerStore() && item.getContainerStore()->getPtr() == merchant;
        if (!stack || stack->mCount <= 0 || stack->mNegativeCount != carried || (!buying && stack->mExtraScale)
            || (carried && (definition->mQuestItem || scripted
                || merchant.getClass().getInventoryStore(merchant).isEquipped(item)))
            || !item.getClass().getScript(item).empty()
            || stack->mBoundSource || !stack->mWeaponPoison.isNull()) return std::nullopt;
        if (!stack->mScriptOwner.isNull())
        {
            // Keep the same singleton identity and locals in the merchant
            // chest. Never split, merge, or invent a script owner in barter.
            const auto* scripts = MWWorld::scriptHost(gameWorld);
            if (!scripted || stack->mCount != 1 || !stack->mBase.isContent() || !scripts
                || !scripts->supportsInventoryTrade(stack->mBase))
                return std::nullopt;
        }
        else if (scripted && (!buying || !startsPurchaseScript(gameWorld, item)))
            return std::nullopt;
        if (ownedSale && (stack->mOwner.isNull() || stack->mOwner == ESM::FormKey::dynamic("player", 1)
                || stack->mOwner == MWWorld::OblivionRole::PlayerBase
                || stack->mOwner == merchant.get<ESM4::Npc>()->mBase->mFormKey
                || stack->mOwner == merchant.getCellRef().getFormKey()))
            return std::nullopt;
        if (!buying && definition->mQuestItem)
            return std::nullopt;
        return stack;
    }

    bool canOfferMerchantItem(World& world, const Ptr& merchant, const Ptr& item, bool buying)
    {
        bool ownedSale = false;
        return merchantStack(world, merchant, item, buying, ownedSale).has_value();
    }

    bool World::Game::tradeMerchantItem(World& gameWorld, const Ptr& merchant, const Ptr& item, int count,
        int price, bool buying, int haggle)
    {
        if (count <= 0 || price <= 0 || item.isEmpty() || item.getCellRef().getRefId() == ContainerStore::sGoldId)
            return false;
        const auto findStock = [&]() -> Ptr {
            std::vector<Ptr> chests;
            gameWorld.getContainersOwnedBy(merchant, chests);
            if (chests.empty())
                return {};
            if (!buying)
                return chests.front();
            if (item.getContainerStore() == &merchant.getClass().getContainerStore(merchant))
                return merchant;
            for (const auto& chest : chests)
                if (item.getContainerStore() == &chest.getClass().getContainerStore(chest))
                    return chest;
            return {};
        };
        const Ptr stock = findStock();
        if (stock.isEmpty() || merchant.getClass().getCreatureStats(merchant).isDead()) return false;
        const bool carried = stock == merchant;
        auto& stockStore = stock.getClass().getContainerStore(stock);
        const Ptr player = gameWorld.getPlayerPtr();
        auto& inventory = player.getClass().getInventoryStore(player);
        auto& sourceStore = buying ? stockStore : static_cast<ContainerStore&>(inventory);
        if (item.getContainerStore() != &sourceStore) return false;
        if (std::none_of(sourceStore.begin(), sourceStore.end(), [&](const Ptr& current) { return current == item; }))
            return false;
        bool ownedSale = false;
        auto stack = merchantStack(gameWorld, merchant, item, buying, ownedSale);
        // A merchant row can combine several identical leveled drops. Its
        // representative may hold only part of the order. Check the full
        // amount against the matching captured stock below. Player sales
        // debit the specific live item selected in the inventory.
        if (!stack || (!buying && count > stack->mCount))
            return false;
        const auto key = stack->mBase;
        const ESM::FormKeyResolver resolver(gameWorld.mContentFiles);
        const auto terms = merchantTerms(gameWorld, merchant);
        if (!terms || !terms->accepts(haggle)
            || price != terms->totalPrice(oblivionTradeValue(gameWorld, item, buying), count, buying, haggle))
            return false;
        auto debit = buying ? inventory.prepareItemRemoval(ContainerStore::sGoldId, price)
                            : inventory.prepareItemRemoval(item, count);
        if (debit->getCount() != (buying ? price : count)) return false;

        const auto before = MWWorld::Game::captureInventory(gameWorld, stock);
        auto after = before;
        ESM4::RuntimeInventoryItem received;
        if (buying)
        {
            const auto selected = std::find_if(after.begin(), after.end(), [&](const auto& entry) {
                auto unit = entry;
                unit.mCount = stack->mCount;
                return unit == *stack;
            });
            if (selected == after.end() || selected->mCount < count) return false;
            received = *selected;
            received.mNegativeCount = false;
            received.mCount = count;
            received.mEquippedSlots = 0;
            received.mHotkey = Oblivion::UnassignedHotkey;
            received.mOwner = {};
            received.mOwnershipGlobal = {};
            received.mOwnershipRank.reset();
            selected->mCount -= count;
            if (selected->mCount == 0) after.erase(selected);
        }
        else
        {
            stack->mCount = count;
            stack->mEquippedSlots = 0;
            stack->mHotkey = Oblivion::UnassignedHotkey;
            stack->mOwner = merchant.get<ESM4::Npc>()->mBase->mFormKey;
            stack->mOwnershipGlobal = {};
            stack->mOwnershipRank.reset();
            if (!ESM4::addInventoryItem(after, *stack)) return false;
            const auto goldKey = gameWorld.mStore.findEsm4FormKey("Gold001");
            if (!goldKey) return false;
            received.mBase = *goldKey;
            received.mCount = price;
        }
        // New merchant stock has no script owner. Keep the original stock
        // key for the ledger check, and assign the purchased singleton an
        // identity before preparing its addition so it cannot merge.
        const bool fresh = buying && startsPurchaseScript(gameWorld, item);
        const auto serial = gameWorld.runtimeStorage()->mNextOblivionDynamicSerial;
        if (fresh)
        {
            if (count != 1 || !serial || serial == std::numeric_limits<std::uint64_t>::max())
                return false;
            received.mScriptOwner = ESM::FormKey::dynamic("inventory-script", serial);
        }
        // The live merchant also owns equipment and readied items. Debit
        // only the selected stack instead of reconstructing that inventory.
        std::unique_ptr<InventoryStore::PreparedItemRemoval> carriedDebit;
        std::unique_ptr<InventoryStore> chestAfter;
        if (carried)
        {
            carriedDebit = merchant.getClass().getInventoryStore(merchant).prepareItemRemoval(item, count);
            if (carriedDebit->getCount() != count || carriedDebit->depletesEquipment())
                return false;
        }
        else
            chestAfter = OblivionProfileServices::stageActorInventory(
                OblivionProfileServices::prepareActorInventory(gameWorld.mStore, resolver, after));
        auto prototypes = OblivionProfileServices::prepareActorInventory(gameWorld.mStore, resolver, {received});
        auto addition = inventory.prepareItemAddition(prototypes.front().mReference.getPtr(), received.mCount);
        std::vector<Ptr> removed, inserted;
        if (chestAfter)
        {
            for (auto current : stockStore)
                if (current.mRef->mWorldModel == &gameWorld.mWorldModel) removed.push_back(current);
            for (auto current : *chestAfter)
            {
                current.setContainerStore(&stockStore);
                inserted.push_back(current);
            }
        }
        if (addition->needsRegistration()) inserted.push_back(addition->getItem());
        auto registration = gameWorld.mWorldModel.preparePtrReplacement(removed, inserted);
        // Allocate the new ledger entry before publishing any inventory changes.
        decltype(ESM4::RuntimePlayerState::mActorValues) fencedAmount;
        if (ownedSale)
        {
            const auto previous = ESM4::playerAmountSoldStolen(activeSnapshot(gameWorld));
            fencedAmount.emplace(ESM4::PlayerAmountSoldStolenKey, ESM4::addPlayerAmountSoldStolen(previous, price));
            gameWorld.ensureActiveSnapshot();
        }
        const auto& owner = buying ? received.mScriptOwner : stack->mScriptOwner;
        const auto stockKey = stock.getCellRef().getFormKey();
        ESM4::RuntimeReferenceState* savedStock = nullptr;
        std::optional<ESM4::RuntimeReferenceState> newStock;
        if (!owner.isNull())
            gameWorld.ensureActiveSnapshot();
        if (activeSnapshot(gameWorld))
        {
            savedStock = MWWorld::Game::findSavedReference(gameWorld, stockKey);
            if (!savedStock && !buying && !owner.isNull())
            {
                newStock.emplace(MWWorld::Game::captureLiveReference(gameWorld, stock, resolver));
                activeSnapshot(gameWorld)->mReferences.reserve(activeSnapshot(gameWorld)->mReferences.size() + 1);
                savedStock = &*newStock;
            }
        }
        if (!registration.isValid() || !debit->isValid() || !addition->isValid()
            || gameWorld.getPlayerPtr() != player || findStock() != stock
            || (fresh && serial != gameWorld.runtimeStorage()->mNextOblivionDynamicSerial)
            || (carriedDebit && !carriedDebit->isValid())
            || MWWorld::Game::captureInventory(gameWorld, stock) != before) return false;
        if (!gameWorld.runtimeStorage()->mOblivionDynamicReferenceIdentity)
            gameWorld.runtimeStorage()->mOblivionDynamicReferenceIdentity = std::make_shared<const char>(0);
        const std::weak_ptr<const char> worldIdentity = gameWorld.runtimeStorage()->mOblivionDynamicReferenceIdentity;
        // No callbacks occur between these prepared publications. Gold and
        // the purchased stack are different item bases in the same store.
        if (!debit->commit()) return false;
        const Ptr published = addition->commit();
        if (published.isEmpty()) throw std::logic_error("Prepared native purchase addition changed during commit");
        if (chestAfter)
            stockStore.swapPreparedContents(*chestAfter);
        else if (!carriedDebit->commit())
            throw std::logic_error("Prepared merchant inventory changed during commit");
        registration.commit();
        if (fresh)
            ++gameWorld.runtimeStorage()->mNextOblivionDynamicSerial;
        if (ownedSale)
        {
            auto& counters = activeSnapshot(gameWorld)->mPlayer.mActorValues;
            auto amount = fencedAmount.extract(fencedAmount.begin());
            if (const auto existing = counters.find(amount.key()); existing != counters.end())
                existing->second = amount.mapped();
            else
                counters.insert(std::move(amount));
        }
        if (savedStock)
            savedStock->mInventory.swap(after);
        if (newStock)
            activeSnapshot(gameWorld)->mReferences.push_back(std::move(*newStock));
        Log(Debug::Info) << "TES4 merchant trade committed: merchant=" << merchant.getCellRef().getFormKey().serialize()
            << (carried ? " carried=" : " chest=") << stock.getCellRef().getFormKey().serialize()
            << " item=" << key.serialize()
            << " count=" << count << " gold=" << price << " buying=" << (buying ? "true" : "false");
        std::exception_ptr failure;
        // Native Mercantile usage0 awards one transaction, independently of
        // its price. Buying and cancelled/rejected offers award nothing.
        if (!buying)
        {
            try { MWWorld::Game::usePlayerSkill(gameWorld, ESM4::AV::Mercantile, 0); }
            catch (...) { failure = std::current_exception(); }
        }
        if (carriedDebit)
        {
            try { carriedDebit->notify(); } catch (...) { if (!failure) failure = std::current_exception(); }
        }
        try { debit->notify(); } catch (...) { if (!failure) failure = std::current_exception(); }
        try { addition->notify(); } catch (...) { if (!failure) failure = std::current_exception(); }
        if (!owner.isNull() && !worldIdentity.expired() && gameWorld.getPlayerPtr() == player)
        {
            try
            {
                if (auto* scripts = MWWorld::scriptHost(gameWorld))
                    scripts->dispatchInventorySell(buying ? player : stock, owner, buying ? merchant : player);
                if (buying && !worldIdentity.expired() && gameWorld.getPlayerPtr() == player)
                    dispatchInventoryAdd(gameWorld, player, owner);
                if (!worldIdentity.expired() && gameWorld.getPlayerPtr() == player && activeSnapshot(gameWorld))
                    activeSnapshot(gameWorld)->mPlayer.mInventory = captureInventory(gameWorld, player);
            }
            catch (...) { if (!failure) failure = std::current_exception(); }
        }
        if (!worldIdentity.expired() && gameWorld.getPlayerPtr() == player)
        {
            if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull()) windows->inventoryUpdated(player);
        }
        if (failure) std::rethrow_exception(failure);
        return true;
    }

    bool World::Game::requestInteriorReset(World& gameWorld, const ESM::FormKey& key)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion)
            return false;
        const auto* cell = gameWorld.mStore.search<ESM4::Cell>(key);
        if (!cell || cell->isExterior() || (cell->mFlags & ESM4::Rec_Deleted))
            return false;
        if (pendingSnapshot(gameWorld))
            throw std::logic_error("Cannot request an interior reset during runtime restoration");
        gameWorld.ensureActiveSnapshot();
        auto& resets = activeSnapshot(gameWorld)->mPendingInteriorResets;
        if (resets.size() >= ESM4::sMaximumCollectionSize && !resets.contains(key))
            throw std::length_error("Native interior resets exceed the collection limit");
        resets.insert(key);
        return true;
    }

    void World::Game::applyInteriorReset(World& gameWorld, CellStore& cell)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !activeSnapshot(gameWorld) || pendingSnapshot(gameWorld)
            || !cell.getCell()->isEsm4() || cell.getCell()->isExterior())
            return;
        const auto& key = cell.getCell()->getEsm4().mFormKey;
        auto& resets = activeSnapshot(gameWorld)->mPendingInteriorResets;
        const bool scripted = resets.contains(key);
        const auto departure = cell.getOblivionInteriorDeparture();
        bool elapsed = false;
        if (departure)
        {
            const auto setting = gameWorld.mStore.findEsm4FormKey("iHoursToRespawnCell");
            const auto* record = setting ? gameWorld.mStore.search<ESM4::GameSetting>(*setting) : nullptr;
            const auto* hours = record ? std::get_if<std::int32_t>(&record->mData) : nullptr;
            constexpr int defaultHours = 72;
            elapsed = gameWorld.getTimeStamp() - *departure > (hours && *hours > 0 ? *hours : defaultHours);
        }
        if (!scripted && !elapsed)
        {
            cell.setOblivionInteriorDeparture(std::nullopt);
            return;
        }

        struct ContainerReset
        {
            Ptr mContainer;
            ESM4::RuntimeReferenceState* mSaved;
            std::vector<ESM4::RuntimeInventoryItem> mStock;
        };
        std::vector<ContainerReset> containers;
        std::vector<Ptr> removed;
        std::set<ESM::FormKey> discardedScripts;
        const ESM::FormKeyResolver resolver(gameWorld.mContentFiles);
        cell.forEach([&](const Ptr& ptr) {
            if (ptr.getType() != ESM::REC_CONT4 || !ptr.getCellRef().getFormKey().isContent())
                return true;
            const auto* base = ptr.get<ESM4::Container>()->mBase;
            constexpr unsigned respawn = 0x02;
            if (!(base->mDataFlags & respawn))
                return true;
            auto* saved = MWWorld::Game::findSavedReference(gameWorld, ptr.getCellRef().getFormKey());
            if (!saved)
                return true;
            containers.push_back({ptr, saved,
                OblivionProfileServices::authoredInventory(gameWorld.mStore, resolver, base->mInventory, false)});
            if (ptr.getRefData().getCustomData())
            {
                for (const auto& item : ptr.getClass().getContainerStore(ptr))
                {
                    if (item.mRef->mWorldModel)
                        removed.push_back(item);
                    if (!item.getCellRef().getNativeScriptOwner().isNull())
                        discardedScripts.insert(item.getCellRef().getNativeScriptOwner());
                }
            }
            else
            {
                for (const auto& item : saved->mInventory)
                    if (!item.mScriptOwner.isNull())
                        discardedScripts.insert(item.mScriptOwner);
            }
            return true;
        });

        auto registry = gameWorld.mWorldModel.preparePtrReplacement(removed, {});
        if (!registry.isValid())
            throw std::logic_error("Native interior reset inventory preparation is stale");
        registry.commit();
        for (auto& change : containers)
        {
            change.mContainer.getRefData().setCustomData({});
            change.mSaved->mInventory.swap(change.mStock);
            change.mSaved->mCustomState.erase("opened");
        }
        resets.erase(key);
        cell.setOblivionInteriorDeparture(std::nullopt);
        if (MWWorld::scriptHost(gameWorld))
            for (const auto& owner : discardedScripts)
                MWWorld::scriptHost(gameWorld)->retireConsumedInventoryOwner(owner);
        Log(Debug::Info) << "M7 ObScript: interior reset applied cell=" << key.serialize()
                         << " containers=" << containers.size() << " reason=" << (scripted ? "script" : "elapsed");
    }

    std::unique_ptr<InventoryStore> World::Game::prepareContainerInventory(World& gameWorld, const Ptr& container)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || container.isEmpty() || container.getType() != ESM::REC_CONT4)
            throw std::invalid_argument("Invalid native container inventory owner");
        gameWorld.ensureActiveSnapshot();
        const auto key = container.getCellRef().getFormKey();
        const ESM::FormKeyResolver resolver(gameWorld.mContentFiles);
        auto* saved = MWWorld::Game::findSavedReference(gameWorld, key);
        std::optional<ESM4::RuntimeReferenceState> firstUse;
        if (!saved)
        {
            // Barter reads a merchant's stock without activating the chest.
            // Its cell may have loaded after the last snapshot. Stage the
            // placed stock until all leveled items have resolved successfully.
            const auto id = resolver.toFormId(key);
            if (!key.isContent() || !id || gameWorld.mWorldModel.getResidentPtr(*id) != container)
                throw std::invalid_argument("Native container inventory requires a resident placement");
            firstUse.emplace(MWWorld::Game::captureLiveReference(gameWorld, container, resolver));
            saved = &*firstUse;
        }
        if (gameWorld.mStore.search<ESM4::Container>(saved->mBase) != container.get<ESM4::Container>()->mBase)
            throw std::invalid_argument("Native container inventory has an invalid reference/base binding");

        const Ptr player = gameWorld.getPlayerPtr();
        const int level = player.getClass().getCreatureStats(player).getLevel();
        auto random = gameWorld.mPrng;
        auto expanded = resolveContainerLists(gameWorld.mStore, resolver, saved->mInventory, level, random);
        auto stock = expanded ? std::move(*expanded) : saved->mInventory;
        // Evidence contains confiscated stacks from different owners. The
        // chest's faction controls access to it. Reapplying that faction to
        // unowned deposits on load makes the prisoner's own property stolen.
        const bool inheritOwner = saved->mOwner && !saved->mCustomState.contains("opened")
            && saved->mBase != gameWorld.mStore.findEsm4FormKey("StolenGoods");
        for (auto& item : stock)
        {
            if (item.mCount <= 0 || item.mEquippedSlots != 0 || item.mHotkey >= 0 || item.mBoundSource)
                throw std::invalid_argument("Invalid native container stack metadata");
            if (item.mOwner.isNull() && inheritOwner)
            {
                item.mOwner = *saved->mOwner;
                item.mOwnershipRank = saved->mOwnershipRank;
                item.mOwnershipGlobal = saved->mOwnershipGlobal;
            }
        }

        auto staged = OblivionProfileServices::stageActorInventory(
            OblivionProfileServices::prepareActorInventory(gameWorld.mStore, resolver, stock));
        saved->mInventory = std::move(stock);
        if (firstUse)
            saved = &activeSnapshot(gameWorld)->mReferences.emplace_back(std::move(*firstUse));
        if (expanded)
        {
            gameWorld.mPrng = random;
            Log(Debug::Info) << "M13 container lists resolved: ref=" << key.serialize()
                             << " entries=" << saved->mInventory.size();
        }
        return staged;
    }

    void World::Game::interactWithReference(World& gameWorld, const Ptr& ptr, OblivionInteractionKind kind, const Ptr& actor)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || ptr.isEmpty())
            return;

        // The reader has already activated the book. Taking it must not
        // dispatch its activation script a second time.
        if (kind == OblivionInteractionKind::TakeBook)
        {
            if (ptr.getType() == ESM::REC_BOOK4 || ptr.getType() == ESM::REC_BOOK)
                MWWorld::Game::takeReference(gameWorld, ptr);
            return;
        }

        if (kind == OblivionInteractionKind::Take && ptr.getCellRef().getCount() <= 0)
            return;

        if (kind == OblivionInteractionKind::Door && ptr.getType() == ESM::REC_DOOR4
            && (ptr.get<ESM4::Door>()->mBase->mDoorFlags & ESM4::Door::Flag_OblivionGate))
        {
            const auto* saved = MWWorld::Game::findSavedReference(gameWorld, ptr.getCellRef().getFormKey());
            if (saved && isDestroyedOblivionGate(*saved)) return;
        }
        // The actor has committed an activation even when a script
        // handles it. The script's default action is part of the same use.
        if (!gameWorld.runtimeStorage()->mOblivionDefaultActivation)
            SpellRules::breakTimedInvisibility(gameWorld, actor);
        if (MWWorld::Game::dispatchActivation(gameWorld, ptr, actor))
            return;

        if (kind == OblivionInteractionKind::Actor && actor == gameWorld.getPlayerPtr())
        {
            auto* scripts = MWWorld::scriptHost(gameWorld);
            if (scripts && scripts->playerCanFeedOn(ptr))
            {
                const auto& stats = actor.getClass().getCreatureStats(actor);
                const bool sneak = stats.getStance(MWMechanics::CreatureStats::Stance_Sneak)
                    && !gameWorld.isSwimming(actor);
                switch (Oblivion::chooseSleepingActorAction(gameWorld.mStore, sneak))
                {
                    case Oblivion::SleepingActorChoice::Feed:
                        scripts->playerFeedOn(ptr);
                        return;
                    case Oblivion::SleepingActorChoice::Cancel:
                        return;
                    case Oblivion::SleepingActorChoice::Activate:
                        break;
                }
            }
        }

        const bool isDoor = kind == OblivionInteractionKind::Door;
        const auto* doorReference = isDoor ? ptr.getCellRef().getNativeReference() : nullptr;
        const ESM::RefId doorKey = doorReference ? oblivionDoorLockKey(gameWorld.mStore, *doorReference) : ESM::RefId{};
        // Keep the door's existing key, NPC and permitted-exit paths. A Player
        // without a key can use the same explicit lock choice as a container.
        const bool pickDoor = isDoor && actor == gameWorld.getPlayerPtr() && ptr.getCellRef().isLocked()
            && ptr.getCellRef().getLockLevel() != ESM4::KeyOnlyLockLevel
            && (doorKey.empty() || !MWWorld::Game::playerHasItem(gameWorld, doorKey))
            && !oblivionPlayerHasDoorOwnershipClaim(gameWorld, ptr, actor)
            && !oblivionPlayerHasDoorExitPermission(gameWorld, ptr, actor);
        if ((isDoor && !pickDoor) || kind == OblivionInteractionKind::Actor
            || kind == OblivionInteractionKind::Furniture)
        {
            MWWorld::Game::activateReferenceDefault(gameWorld, ptr, actor);
            return;
        }

        if (kind == OblivionInteractionKind::Take
            || (kind == OblivionInteractionKind::Book && ptr.getType() == ESM::REC_BOOK4
                && Oblivion::takeSpellScrollDirectly(*ptr.get<ESM4::Book>()->mBase)
                && MWBase::Environment::get().getWindowManager()->isAllowed(MWGui::GW_Inventory)))
        {
            MWWorld::Game::takeReference(gameWorld, ptr);
            return;
        }

        gameWorld.ensureActiveSnapshot();

        const ESM::FormKey key = ptr.getCellRef().getFormKey();
        auto* saved = MWWorld::Game::findSavedReference(gameWorld, key);
        if (!saved)
            saved = &activeSnapshot(gameWorld)->mReferences.emplace_back(
                MWWorld::Game::captureLiveReference(gameWorld, ptr, ESM::FormKeyResolver(gameWorld.mContentFiles)));
        ESM4::RuntimeReferenceState& state = *saved;
        const auto base = state.mBase;
        auto report = [&](std::string_view result) {
            const Ptr player = gameWorld.getPlayerPtr();
            const ESM::Position& playerPosition = player.getRefData().getPosition();
            Log(Debug::Info) << "M5 interaction: kind=" << kindName(kind) << " result=" << result
                             << " ref=" << key.serialize() << " base=" << base.serialize()
                             << " grounded=" << (gameWorld.isOnGround(player) ? "true" : "false")
                             << " player_z=" << playerPosition.pos[2];
        };
        auto message = [&](std::string value) {
            MWBase::Environment::get().getWindowManager()->messageBox(value);
        };

        const bool isPlaceholderCreature = ptr.getClass().getType() == ESM::REC_CREA4;
        const bool isOwned = !isPlaceholderCreature && !ptr.getCellRef().getOwner().empty();
        if (isOwned)
            state.mCustomState["ownership_checked"] = true;

        if ((kind == OblivionInteractionKind::Container || pickDoor)
            && !isPlaceholderCreature && ptr.getCellRef().isLocked())
        {
            state.mCustomState["lock_checked"] = true;
            const ESM::RefId lockKey = ptr.getCellRef().getKey();
            if (!lockKey.empty() && MWWorld::Game::playerHasItem(gameWorld, lockKey))
            {
                ptr.getCellRef().setLocked(false);
                ptr.getCellRef().setLockLevel(0);
                state.mLockLevel = 0;
                state.mCustomState["locked"] = false;
                state.mCustomState["unlocked_with_key"] = true;
                Oblivion::playMenuSound(gameWorld.mStore, "DRSLockOpen");
                Oblivion::notifyUsedKey(gameWorld.mStore, lockKey, isDoor);
            }
            else
            {
                const auto setting = [&gameWorld]<class T>(std::string_view editorId, T fallback) {
                    const auto settingKey = gameWorld.mStore.findEsm4FormKey(editorId);
                    const auto* gmst = settingKey ? gameWorld.mStore.search<ESM4::GameSetting>(*settingKey) : nullptr;
                    const auto* value = gmst ? std::get_if<T>(&gmst->mData) : nullptr;
                    return value ? *value : fallback;
                };
                const auto lockpick = gameWorld.mStore.findEsm4FormKey("Lockpick");
                const auto skeletonKey = gameWorld.mStore.findEsm4FormKey("DASkeletonKey");
                const auto hasSkeletonKey = [&] {
                    return skeletonKey && MWWorld::Game::playerItemCount(gameWorld, *skeletonKey) > 0;
                };
                const auto countPicks = [&] { return lockpick ? MWWorld::Game::playerItemCount(gameWorld, *lockpick) : 0; };
                unsigned setTumblers = 0;
                while (ptr.getCellRef().isLocked())
                {
                    const bool canPick = ESM4::belowKeyOnlyLevel(ptr.getCellRef().getLockLevel());
                    const bool unbreakable = hasSkeletonKey();
                    if (!canPick || (!unbreakable && countPicks() <= 0))
                    {
                        Oblivion::playMenuSound(gameWorld.mStore, "DRSLockOpenFail");
                        const auto text = setting(!canPick ? "sImpossibleLock" : lockKey.empty() ? "sNoLockPick" : "sNoLockPickKey",
                            std::string{});
                        if (!text.empty())
                            message(text);
                        report("locked");
                        return;
                    }
                    // Activation offers a choice before any random draw or inventory debit.
                    // The blocking modal renders and handles input without advancing the
                    // world, including breath and damage while picking submerged locks.
                    if (!gameWorld.runtimeStorage()->mLockpickPrompt)
                        throw std::logic_error("No lockpick dialog configured");
                    if (!gameWorld.runtimeStorage()->mOblivionDynamicReferenceIdentity)
                        gameWorld.runtimeStorage()->mOblivionDynamicReferenceIdentity = std::make_shared<const char>(0);
                    const std::weak_ptr<const char> worldIdentity = gameWorld.runtimeStorage()->mOblivionDynamicReferenceIdentity;
                    const auto* cacheOwner = activeSnapshot(gameWorld);
                    const auto* referenceOwner = &state;
                    const Ptr player = gameWorld.getPlayerPtr();
                    const auto category = Oblivion::Lockpick::difficulty(ptr.getCellRef().getLockLevel(), setting);
                    const auto tumblers = std::min(category + 1, 5);
                    const auto security = static_cast<int>(player.getClass().getSkill(player, ESM::Skill::Security));
                    report("lockpick_prompt");
                    const auto choice = gameWorld.runtimeStorage()->mLockpickPrompt({ ptr.getClass().getName(ptr),
                        std::max(0, ptr.getCellRef().getLockLevel()), tumblers, security,
                        unbreakable ? 1 : countPicks(), setTumblers, unbreakable });

                    // Input callbacks may replace the world while the lock is open.
                    if (worldIdentity.expired() || gameWorld.getPlayerPtr() != player
                        || activeSnapshot(gameWorld) != cacheOwner)
                        return;
                    const auto current = std::find_if(activeSnapshot(gameWorld)->mReferences.begin(),
                        activeSnapshot(gameWorld)->mReferences.end(),
                        [&](const auto& value) { return value.mKey == key; });
                    if (current == activeSnapshot(gameWorld)->mReferences.end() || &*current != referenceOwner)
                        return;

                    if (choice.mAction == LockpickAction::Cancel)
                    {
                        report("lockpick_cancelled");
                        return;
                    }
                    if (!ptr.getCellRef().isLocked() || (unbreakable ? !hasSkeletonKey() : countPicks() <= 0))
                        return;

                    setTumblers = choice.mSetTumblers;
                    const bool autoAttempt = choice.mAction == LockpickAction::AutoAttempt;
                    bool failed = choice.mAction == LockpickAction::Broken;
                    if (autoAttempt)
                    {
                        const float chance = ESM4::lockpickAutoChance(security, tumblers - std::popcount(setTumblers),
                            setting("fLockPickAutoBase", 50.7f), setting("fLockPickAutoDifficulty", 0.45f),
                            setting("fLockPickAutoOffset", -4.f));
                        state.mCustomState["lockpick_auto_chance"] = static_cast<double>(chance);
                        std::int64_t attempts = 0;
                        if (const auto previous = state.mCustomState.find("lockpick_auto_attempts");
                            previous != state.mCustomState.end())
                            if (const auto* value = std::get_if<std::int64_t>(&previous->second))
                                attempts = *value;
                        state.mCustomState["lockpick_auto_attempts"] = attempts + 1;
                        failed = Misc::Rng::rollProbability(gameWorld.mPrng) * ESM4::FullPercent >= chance;
                    }
                    MWWorld::Game::usePlayerSkill(gameWorld, ESM4::AV::Security, 0);
                    if (failed)
                    {
                        if (!unbreakable)
                        {
                            MWWorld::Game::changePlayerInventory(gameWorld, *lockpick, -1);
                            ESM4::incrementPlayerStat(activeSnapshot(gameWorld), ESM4::MiscStat::PicksBroken);
                            state.mCustomState["lockpick_broken"] = true;
                        }
                        // The manual pick plays its break cue on the first frame
                        // of the animation, before returning this result.
                        if (autoAttempt || unbreakable)
                            Oblivion::playMenuSound(gameWorld.mStore, unbreakable ? "UILockTumblerFall" : "UILockPickBreak");
                        if (autoAttempt)
                            setTumblers = 0;
                        report("lockpick_failed");
                        continue;
                    }
                    ptr.getCellRef().setLocked(false);
                    ptr.getCellRef().setLockLevel(0);
                    state.mLockLevel = 0;
                    state.mCustomState["locked"] = false;
                    state.mCustomState["unlocked_with_lockpick"] = true;
                    ESM4::incrementPlayerStat(activeSnapshot(gameWorld), ESM4::MiscStat::LocksPicked);
                    report(autoAttempt ? "lockpick_auto_opened" : "lockpick_manual_opened");
                    Oblivion::playMenuSound(gameWorld.mStore, "UILockSuccess");
                    break;
                }
            }
        }

        const ESM::FormKeyResolver resolver(gameWorld.mContentFiles);
        switch (kind)
        {
            case OblivionInteractionKind::Take:
            case OblivionInteractionKind::TakeBook:
                break; // Handled before any borrowed cached reference state.
            case OblivionInteractionKind::Container:
            {
                const Ptr player = gameWorld.getPlayerPtr();
                if (ptr.getType() == ESM::REC_CONT4)
                {
                    auto windows = MWBase::Environment::get().getWindowManager();
                    if ((!actor.isEmpty() && actor != player) || !windows->isAllowed(MWGui::GW_Inventory))
                        break;
                    ptr.getClass().getContainerStore(ptr);
                    state.mCustomState["opened"] = true;
                    ActionOpen(ptr).execute(player);
                    if (windows->getMode() == MWGui::GM_Container)
                        report("opened");
                    break;
                }
                const int level = player.getClass().getCreatureStats(player).getLevel();
                if (auto expanded = resolveContainerLists(gameWorld.mStore, resolver, state.mInventory, level, gameWorld.mPrng))
                {
                    state.mInventory = std::move(*expanded);
                    state.mCustomState["opened"] = true;
                    Log(Debug::Info) << "M13 container lists resolved: ref=" << key.serialize()
                                     << " entries=" << state.mInventory.size();
                }
                if (state.mInventory.empty())
                {
                    Oblivion::notifyEmpty(gameWorld.mStore, ptr.getClass().getName(ptr), false);
                    report("empty");
                    break;
                }
                for (const ESM4::RuntimeInventoryItem& item : state.mInventory)
                {
                    ESM4::RuntimeInventoryItem transferred = item;
                    transferred.mOwner = !item.mOwner.isNull() ? item.mOwner
                        : state.mOwner.value_or(ESM::FormKey{});
                    transferred.mEquippedSlots = 0;
                    transferred.mHotkey = Oblivion::UnassignedHotkey;
                    MWWorld::Game::addPlayerInventoryItem(gameWorld, std::move(transferred));
                }
                state.mInventory.clear();
                state.mCustomState["opened"] = true;
                report("looted");
                break;
            }
            case OblivionInteractionKind::Actor:
            case OblivionInteractionKind::Furniture:
                break;
            case OblivionInteractionKind::Door:
                MWWorld::Game::activateReferenceDefault(gameWorld, ptr, actor);
                break;
            case OblivionInteractionKind::Book:
            {
                const ESM4::Book* book = ptr.get<ESM4::Book>()->mBase;
                const bool scroll = (book->mData.flags & ESM4::Book::Flag_Scroll) != 0;
                const auto mode = scroll ? MWGui::GM_Scroll : MWGui::GM_Book;
                auto windows = MWBase::Environment::get().getWindowManager();
                windows->pushGuiMode(mode, ptr);
                if (windows->getMode() != mode)
                    break;
                MWWorld::Game::readSkillBook(gameWorld, ptr);
                state.mCustomState["read"] = true;
                report("read");
                break;
            }
            case OblivionInteractionKind::Flora:
            {
                if (const auto harvested = state.mCustomState.find("harvested");
                    harvested != state.mCustomState.end() && std::get_if<bool>(&harvested->second)
                    && *std::get_if<bool>(&harvested->second))
                {
                    Oblivion::notifyEmpty(gameWorld.mStore, ptr.getClass().getName(ptr), true);
                    report("empty");
                    break;
                }
                const ESM4::Flora* flora = ptr.get<ESM4::Flora>()->mBase;
                const ESM::FormKey ingredient = resolver.toFormKey(flora->mIngredient);
                if (ingredient.isNull())
                {
                    Oblivion::notifyEmpty(gameWorld.mStore, ptr.getClass().getName(ptr), true);
                    report("empty");
                    break;
                }
                state.mCustomState["harvested"] = true;
                const int month = std::clamp(gameWorld.mTimeManager->getEpochTimeStamp().mMonth, 0, 11);
                const std::uint8_t chance = month >= 2 && month <= 4 ? flora->mPercentHarvest.spring
                    : month >= 5 && month <= 7 ? flora->mPercentHarvest.summer
                    : month >= 8 && month <= 10 ? flora->mPercentHarvest.autumn
                                                : flora->mPercentHarvest.winter;
                state.mCustomState["harvest_chance"] = static_cast<std::int64_t>(chance);
                if (Misc::Rng::rollDice(ESM4::RandomDraw::PercentileCount, gameWorld.mPrng) < chance)
                {
                    MWWorld::Game::changePlayerInventory(gameWorld, ingredient, 1, {}, true);
                    report("harvested");
                }
                else
                {
                    Oblivion::notifyEmpty(gameWorld.mStore, ptr.getClass().getName(ptr), true);
                    report("harvest_failed");
                }
                break;
            }
            case OblivionInteractionKind::Activator:
            {
                std::int64_t count = 0;
                if (const auto existing = state.mCustomState.find("activation_count");
                    existing != state.mCustomState.end())
                    if (const auto* value = std::get_if<std::int64_t>(&existing->second))
                        count = *value;
                state.mCustomState["activation_count"] = count + 1;
                report("activated");
                break;
            }
        }
    }
}
