#include "oblivioninteraction.hpp"
#include "obliviongate.hpp"
#include "oblivionscriptmanager.hpp"
#include "oblivionownership.hpp"
#include "obliviontrespass.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <exception>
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
#include <components/esm4/inventorymechanics.hpp>
#include <components/esm4/loadkeym.hpp>
#include <components/esm4/loadligh.hpp>
#include <components/esm4/loadlvli.hpp>
#include <components/esm4/loadmisc.hpp>
#include <components/esm4/loadsgst.hpp>
#include <components/esm4/loadslgm.hpp>
#include <components/esm4/loadwatr.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/esm4/runtimestate.hpp>
#include <components/esm4/playerfencing.hpp>
#include <components/misc/rng.hpp>

#include "../mwbase/environment.hpp"
#include "../mwbase/mechanicsmanager.hpp"
#include "../mwbase/windowmanager.hpp"
#include "../mwbase/world.hpp"

#include "../mwmechanics/creaturestats.hpp"
#include "../mwmechanics/oblivioncombat.hpp"

#include "actionopen.hpp"
#include "class.hpp"
#include "tradevalue.hpp"
#include "datetimemanager.hpp"
#include "inventorystore.hpp"
#include "manualref.hpp"
#include "player.hpp"
#include "scene.hpp"
#include "oblivionprofileservices.hpp"
#include "oblivioninventoryidentity.hpp"
#include "oblivionlevelled.hpp"
#include "worldimp.hpp"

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
        if (auto* windows = env.getWindowManagerOrNull())
        {
            const std::string_view name = item.getClass().getName(item);
            windows->showHudEvent(delta > 0 ? MWGui::HudEventKind::Gain : MWGui::HudEventKind::Loss,
                (delta > 0 ? "+" : "") + std::to_string(delta) + "  " + std::string(name.empty() ? "Item" : name));
        }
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
        static_cast<MWWorld::World*>(static_cast<MWBase::World*>(MWBase::Environment::get().getWorld()))
            ->interactWithOblivionReference(getTarget(), mKind, actor);
    }

    bool World::oblivionPlayerHasItem(const ESM::RefId& id)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion)
            return false;
        const ESM::FormId* formId = id.getIf<ESM::FormId>();
        if (formId == nullptr)
            return false;
        const ESM::FormKey key = ESM::FormKeyResolver(mContentFiles).toFormKey(*formId);
        return oblivionPlayerItemCount(key) > 0;
    }

    int World::oblivionPlayerItemCount(const ESM::FormKey& key)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || key.isNull())
            return 0;
        const std::optional<ESM::FormId> id = ESM::FormKeyResolver(mContentFiles).toFormId(key);
        if (!id)
            return 0;
        const Ptr player = getPlayerPtr();
        const ESM::RefId sharedId = OblivionProfileServices::sharedItemId(mStore, ESM::RefId(*id));
        return oblivionInventoryItemCount(player.getClass().getContainerStore(player), sharedId);
    }

    int World::oblivionChangePlayerInventory(
        const ESM::FormKey& key, int delta, const ESM::FormKey& owner, bool dispatchAddEvent)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || key.isNull() || delta == 0)
            return 0;
        const std::optional<ESM::FormId> id = ESM::FormKeyResolver(mContentFiles).toFormId(key);
        if (!id)
            return 0;
        const ESM::RefId refId(*id);
        std::optional<ESM4::InventoryItemDefinition> definition
            = OblivionProfileServices::itemDefinition(mStore, refId);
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
            return oblivionAddPlayerInventoryItem(std::move(item), dispatchAddEvent);
        }
        const Ptr player = getPlayerPtr();
        const int requested = delta == std::numeric_limits<int>::min()
            ? std::numeric_limits<int>::max()
            : -delta;
        return oblivionRemoveNativeInventoryItem(player, key, requested);
    }

    int World::oblivionAddPlayerInventoryItem(ESM4::RuntimeInventoryItem item, bool dispatchAddEvent)
    {
        const auto canonical = [](const ESM::FormKey& key) {
            return ESM::FormKey::deserialize(key.serialize()) == key;
        };
        if (mGameProfile != ESM::GameProfile::Oblivion || item.mBase.isNull() || item.mCount <= 0
            || !std::isfinite(item.mCondition) || (item.mCondition < 0 && item.mCondition != -1)
            || item.mCondition > std::numeric_limits<float>::max()
            || !std::isfinite(item.mCharge) || item.mCharge < -1.f
            || !std::isfinite(item.mRemainingUsageTime) || item.mRemainingUsageTime < -1.f
            || !canonical(item.mBase) || !canonical(item.mOwner) || !canonical(item.mOwnershipGlobal))
            return 0;
        const ESM::FormKeyResolver resolver(mContentFiles);
        const auto id = resolver.toFormId(item.mBase);
        if (!id || !OblivionProfileServices::itemDefinition(mStore, ESM::RefId(*id)))
            return 0;
        if (!item.mOwner.isNull() && !resolver.toFormId(item.mOwner))
            return 0;
        item.mCondition = static_cast<float>(item.mCondition);
        item.mEquippedSlots = 0;
        item.mHotkey = -1;
        const bool newScriptOwner = dispatchAddEvent && item.mCount == 1 && item.mScriptOwner.isNull()
            && mOblivionScriptManager && mOblivionScriptManager->hasInventoryAddEvent(item.mBase);
        if (newScriptOwner)
        {
            if (!mNextOblivionDynamicSerial || mNextOblivionDynamicSerial == std::numeric_limits<std::uint64_t>::max())
                throw std::runtime_error("Native inventory script identity exhausted");
            item.mScriptOwner = ESM::FormKey::dynamic("inventory-script", mNextOblivionDynamicSerial);
        }
        // Resolve every field and allocate the projected item before publishing
        // either inventory counts or registry identity.
        auto sources = OblivionProfileServices::prepareActorInventory(mStore, resolver, {item});
        const Ptr player = getPlayerPtr();
        auto& inventory = player.getClass().getInventoryStore(player);
        auto addition = inventory.prepareItemAddition(sources.front().mReference.getPtr(), item.mCount);
        std::optional<WorldModel::PreparedPtrReplacement> registration;
        if (addition->needsRegistration())
        {
            const std::array inserted{addition->getItem()};
            registration.emplace(mWorldModel.preparePtrReplacement({}, inserted));
        }
        if (!addition->isValid() || (registration && !registration->isValid()))
            return 0;
        if (!mOblivionDynamicReferenceIdentity)
            mOblivionDynamicReferenceIdentity = std::make_shared<const char>(0);
        const std::weak_ptr<const char> worldIdentity = mOblivionDynamicReferenceIdentity;
        const Ptr published = addition->commit();
        if (published.isEmpty()) return 0;
        if (registration) registration->commit();
        if (newScriptOwner) ++mNextOblivionDynamicSerial;
        std::exception_ptr observerFailure;
        try { addition->notify(); }
        catch (...) { observerFailure = std::current_exception(); }
        // Observers may clear the World or replace its inventory/cache. The
        // committed transfer stays committed even if notification throws.
        // Reacquire the current Player's store while its World epoch survives.
        if (worldIdentity.expired() || getPlayerPtr() != player)
        {
            if (observerFailure) std::rethrow_exception(observerFailure);
            return item.mCount;
        }
        try
        {
            if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
                windows->inventoryUpdated(getPlayerPtr());
        }
        catch (...)
        {
            if (!observerFailure) observerFailure = std::current_exception();
        }
        if (worldIdentity.expired() || getPlayerPtr() != player)
        {
            if (observerFailure) std::rethrow_exception(observerFailure);
            return item.mCount;
        }
        if (mOblivionRuntimeState)
            mOblivionRuntimeState->mPlayer.mInventory = captureOblivionInventory(getPlayerPtr());
        if (dispatchAddEvent && item.mCount == 1 && !item.mScriptOwner.isNull() && mOblivionScriptManager)
        {
            // Notification may have replaced the inventory or removed the item.
            // Locate the committed owner again; keep no iterator across script.
            Ptr added;
            auto& current = player.getClass().getInventoryStore(player);
            for (auto it = current.begin(); it != current.end(); ++it)
                if (it->getCellRef().getNativeScriptOwner() == item.mScriptOwner)
                {
                    added = *it;
                    break;
                }
            try { if (!added.isEmpty()) mOblivionScriptManager->dispatchInventoryAdd(player, added); }
            catch (...) { if (!observerFailure) observerFailure = std::current_exception(); }
            if (!worldIdentity.expired() && getPlayerPtr() == player && mOblivionRuntimeState)
                mOblivionRuntimeState->mPlayer.mInventory = captureOblivionInventory(getPlayerPtr());
        }
        if (observerFailure) std::rethrow_exception(observerFailure);
        return item.mCount;
    }

    void World::notifyOblivionItemEquipped(const Ptr& actor, const Ptr& item)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !mOblivionScriptManager || actor != getPlayerPtr())
            return;
        const SafePtr equipped(item);
        // Restore the old item's scripted state before the new item's OnEquip.
        if (dispatchOblivionEquipmentNotifications())
            mOblivionScriptManager->dispatchInventoryEquip(getPlayerPtr(), equipped.ptrOrEmpty());
    }

    bool World::oblivionEquipPlayerItem(const ESM::FormKey& key, bool equip)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || key.isNull())
            return false;
        const std::optional<ESM::FormId> id = ESM::FormKeyResolver(mContentFiles).toFormId(key);
        if (!id)
            return false;
        std::optional<ESM4::InventoryItemDefinition> definition
            = OblivionProfileServices::itemDefinition(mStore, ESM::RefId(*id));
        if (!definition)
            return false;
        definition->mBase = key;
        if (!mOblivionRuntimeState)
            mOblivionRuntimeState = std::make_unique<ESM4::RuntimeState>(captureOblivionRuntimeState());
        InventoryStore& inventory = getPlayerPtr().getClass().getInventoryStore(getPlayerPtr());
        const ESM::RefId sharedId = OblivionProfileServices::sharedItemId(mStore, ESM::RefId(*id));
        ContainerStoreIterator found = inventory.end();
        for (auto iterator = inventory.begin(); iterator != inventory.end(); ++iterator)
            if ((*iterator).getCellRef().getRefId() == sharedId)
            {
                found = iterator;
                break;
            }
        if (found == inventory.end())
            return false;
        if (!equip)
        {
            if (!inventory.isEquipped(*found))
                return ESM4::unequipInventoryItem(mOblivionRuntimeState->mPlayer.mInventory, key);
            inventory.unequipItem(*found);
            oblivionPlayerEquipmentChanged();
            return true;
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
        oblivionPlayerEquipmentChanged();
        const std::uint32_t preferred = definition->mChooseOneSlot
            ? (selectedSlot == InventoryStore::Slot_LeftRing
                    ? static_cast<std::uint32_t>(ESM4::Armor::TES4_LeftRing)
                    : static_cast<std::uint32_t>(ESM4::Armor::TES4_RightRing))
            : 0;
        ESM4::equipInventoryItem(mOblivionRuntimeState->mPlayer.mInventory, *definition, preferred);
        if (!wasEquipped) notifyOblivionItemEquipped(getPlayerPtr(), equipped);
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

    bool World::oblivionActorItemEquipped(const Ptr& actor, const ESM::FormKey& key) const
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || actor.isEmpty() || key.isNull()
            || (actor != getPlayerConstPtr() && !nativeEquipmentActor(actor)))
            return false;
        const auto id = ESM::FormKeyResolver(mContentFiles).toFormId(key);
        if (!id)
            return false;
        const auto shared = OblivionProfileServices::sharedItemId(mStore, ESM::RefId(*id));
        auto& inventory = actor.getClass().getInventoryStore(actor);
        for (auto it = inventory.begin(); it != inventory.end(); ++it)
            if (it->getCellRef().getCount() > 0 && it->getCellRef().getRefId() == shared
                && inventory.isEquipped(*it))
                return true;
        return false;
    }

    template <class Record>
    bool isOblivionQuestInventoryItem(const World& world, const Record& record)
    {
        const auto& flags = world.oblivionQuestItemFlags();
        if (!flags.empty())
            if (const auto key = world.getStore().get<Record>().findFormKey(record.mId))
                if (const auto it = flags.find(*key); it != flags.end())
                    return it->second;
        return (record.mFlags & ESM4::Rec_Persistent) != 0;
    }

    template bool isOblivionQuestInventoryItem(const World&, const ESM4::Ammunition&);
    template bool isOblivionQuestInventoryItem(const World&, const ESM4::Armor&);
    template bool isOblivionQuestInventoryItem(const World&, const ESM4::Clothing&);
    template bool isOblivionQuestInventoryItem(const World&, const ESM4::Weapon&);
    template bool isOblivionQuestInventoryItem(const World&, const ESM4::MiscItem&);
    template bool isOblivionQuestInventoryItem(const World&, const ESM4::SoulGem&);

    bool hasOblivionQuestItemBase(const ESMStore& store, const ESM::FormKey& base)
    {
        const auto winning = [](const auto* record) { return record && !(record->mFlags & ESM4::Rec_Deleted); };
        // The original SetQuestObject also writes the form flag on NPC bases.
        return winning(store.search<ESM4::Npc>(base))
            || winning(store.search<ESM4::Book>(base)) || winning(store.search<ESM4::Key>(base))
            || winning(store.search<ESM4::Weapon>(base)) || winning(store.search<ESM4::MiscItem>(base))
            || winning(store.search<ESM4::Clothing>(base)) || winning(store.search<ESM4::Armor>(base))
            || winning(store.search<ESM4::SoulGem>(base)) || winning(store.search<ESM4::Ammunition>(base));
    }

    float oblivionQuestItemWeight(const World& world, const ESM::RefId& id, float projectedWeight)
    {
        if (world.oblivionQuestItemFlags().empty() || !id.getIf<ESM::FormId>())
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

    const std::map<ESM::FormKey, bool>& World::oblivionQuestItemFlags() const
    {
        static const std::map<ESM::FormKey, bool> empty;
        return mOblivionRuntimeState ? mOblivionRuntimeState->mQuestBookFlags : empty;
    }

    bool World::isOblivionQuestBook(const ESM4::Book& book) const
    {
        return isOblivionQuestInventoryItem(*this, book);
    }

    float World::oblivionBookWeight(const ESM::Book& projected) const
    {
        if (!oblivionQuestItemFlags().empty())
            if (const auto* native = mStore.get<ESM4::Book>().search(projected.mId))
                return isOblivionQuestBook(*native) ? 0.f : native->mData.weight;
        return projected.mData.mWeight;
    }

    bool World::isOblivionQuestKey(const ESM4::Key& key) const
    {
        return isOblivionQuestInventoryItem(*this, key);
    }

    float World::oblivionKeyWeight(const ESM::Miscellaneous& projected) const
    {
        if (!oblivionQuestItemFlags().empty())
            if (const auto* native = mStore.get<ESM4::Key>().search(projected.mId))
                return isOblivionQuestKey(*native) ? 0.f : native->mData.weight;
        return projected.mData.mWeight;
    }

    bool World::setOblivionQuestItem(const ESM::FormKey& base, bool flag)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !hasOblivionQuestItemBase(mStore, base))
            return false;
        if (!mOblivionRuntimeState)
            mOblivionRuntimeState = std::make_unique<ESM4::RuntimeState>(captureOblivionRuntimeState());
        mOblivionRuntimeState->mQuestBookFlags.insert_or_assign(base, flag);
        return true;
    }

    int World::oblivionAddNativeInventoryItem(const Ptr& actor, const ESM::FormKey& key, int count)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !nativeInventoryOwner(actor)
            || key.isNull() || count == 0)
            return 0;
        const auto id = ESM::FormKeyResolver(mContentFiles).toFormId(key);
        if (!id)
            return 0;
        const auto definition = OblivionProfileServices::itemDefinition(mStore, ESM::RefId(*id));
        if (!definition)
            return 0;
        const auto shared = OblivionProfileServices::sharedItemId(mStore, ESM::RefId(*id));
        auto& inventory = actor.getClass().getContainerStore(actor);
        // A negative AddItem on a new NPC stock entry stores the signed change
        // even though GetItemCount, barter and encumbrance see its magnitude.
        if (actor.getType() == ESM::REC_NPC_4
            && (shared == ContainerStore::sGoldId || mStore.get<ESM4::Book>().search(key)))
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
                        ManualRef source(mStore, shared, count);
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
        ManualRef source(mStore, shared, count);
        if (definition->mMaxCondition >= 0)
            source.getPtr().getCellRef().setNativeItemCondition(static_cast<float>(definition->mMaxCondition));
        if (definition->mMaxCharge >= 0.f)
            source.getPtr().getCellRef().setEnchantmentCharge(definition->mMaxCharge);
        if (definition->mMaxUsageTime >= 0.f)
            source.getPtr().getClass().setRemainingUsageTime(source.getPtr(), definition->mMaxUsageTime);
        inventory.add(source.getPtr(), count, false);
        return count;
    }

    int World::oblivionRemoveNativeInventoryItem(const Ptr& actor, const ESM::FormKey& key, int count)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || actor.isEmpty() || key.isNull() || count <= 0
            || ESM::FormKey::deserialize(key.serialize()) != key)
            return 0;
        const bool player = actor == getPlayerPtr();
        if (!player && !nativeInventoryOwner(actor)) return 0;
        const auto id = ESM::FormKeyResolver(mContentFiles).toFormId(key);
        if (!id) return 0;
        const auto definition = OblivionProfileServices::itemDefinition(mStore, ESM::RefId(*id));
        if (!definition) return 0;
        const auto shared = OblivionProfileServices::sharedItemId(mStore, ESM::RefId(*id));
        // A scripted singleton carries its instance through transfers. A
        // destructive removal retires only owners whose stacks actually left.
        auto& store = actor.getClass().getContainerStore(actor);
        std::vector<ESM::FormKey> scriptOwners;
        if (mOblivionScriptManager)
            for (auto it = store.begin(); it != store.end(); ++it)
                if (it->getCellRef().getRefId() == shared && !it->getCellRef().getNativeScriptOwner().isNull())
                    scriptOwners.push_back(it->getCellRef().getNativeScriptOwner());
        const auto retireRemovedOwners = [&] {
            for (const auto& owner : scriptOwners)
                if (std::none_of(store.begin(), store.end(), [&](const Ptr& stack) {
                    return stack.getCellRef().getNativeScriptOwner() == owner;
                }))
                    mOblivionScriptManager->retireConsumedInventoryOwner(owner);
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
        if (!mOblivionDynamicReferenceIdentity)
            mOblivionDynamicReferenceIdentity = std::make_shared<const char>(0);
        const std::weak_ptr<const char> worldIdentity = mOblivionDynamicReferenceIdentity;
        const auto actorRefNum = actor.getCellRef().getRefNum();
        const auto actorKey = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto current = [&] {
            // Native package callbacks can resolve an actor in an inactive
            // cell before the active-scene registry has an entry for it.
            return !worldIdentity.expired()
                && (player ? getPlayerPtr() == actor : mWorldModel.getResidentPtr(actorRefNum) == actor);
        };
        if (removal->depletesEquipment() && mOblivionCombat
            && (definition->mSlots & (ESM4::InventorySlotWeapon | ESM4::Armor::TES4_Shield
                | ESM4::InventorySlotLight)) != 0)
        {
            auto* mechanics = MWBase::Environment::get().getMechanicsManagerOrNull();
            if (!mechanics || !mechanics->cancelOblivionCombatInput(actor))
            {
                if (!current() || !removal->ownerIsCurrent()) return 0;
                if (const auto* state = mOblivionCombat->findMeleeState(actorKey); state && state->mStrike)
                    mOblivionCombat->cancelMeleeStrike(state->mStrike->mActionId, actorKey);
                mOblivionCombat->endBlocking(actorKey);
                mOblivionCombat->clearMeleeInput(actorKey);
            }
        }
        if (!current() || !removal->commit()) return 0;
        retireRemovedOwners();
        std::exception_ptr observerFailure;
        try { removal->notify(); }
        catch (...) { observerFailure = std::current_exception(); }
        if (current())
        {
            try
            {
                if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
                    windows->inventoryUpdated(actor);
            }
            catch (...) { if (!observerFailure) observerFailure = std::current_exception(); }
        }
        if (current() && mOblivionRuntimeState)
        {
            auto live = captureOblivionInventory(actor);
            if (player) mOblivionRuntimeState->mPlayer.mInventory = std::move(live);
            else
                for (auto& reference : mOblivionRuntimeState->mReferences)
                    if (reference.mKey == actorKey)
                    {
                        reference.mInventory = std::move(live);
                        break;
                    }
        }
        if (observerFailure) std::rethrow_exception(observerFailure);
        return removed;
    }

    bool World::oblivionEquipActorItem(const Ptr& actor, const ESM::FormKey& key, bool equip)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !nativeEquipmentActor(actor) || key.isNull())
            return false;
        const auto id = ESM::FormKeyResolver(mContentFiles).toFormId(key);
        if (!id)
            return false;
        const auto definition = OblivionProfileServices::itemDefinition(mStore, ESM::RefId(*id));
        if (!definition || definition->mSlots == 0)
            return false;
        const auto shared = OblivionProfileServices::sharedItemId(mStore, ESM::RefId(*id));
        auto& inventory = actor.getClass().getInventoryStore(actor);
        const auto matches = [&](const Ptr& item) {
            return item.getCellRef().getCount() > 0 && item.getCellRef().getRefId() == shared;
        };
        const auto cancel = [&] {
            if ((definition->mSlots & (ESM4::InventorySlotWeapon | ESM4::Armor::TES4_Shield
                    | ESM4::InventorySlotLight)) == 0 || !mOblivionCombat)
                return;
            if (auto* mechanics = MWBase::Environment::get().getMechanicsManagerOrNull();
                mechanics && mechanics->cancelOblivionCombatInput(actor))
                return;
            // A nonresident/headless view has no controller/animation observer.
            // Cancel the same authority fields without constructing a controller.
            const auto owner = actor.getCellRef().getFormKey();
            if (const auto* state = mOblivionCombat->findMeleeState(owner); state && state->mStrike)
                mOblivionCombat->cancelMeleeStrike(state->mStrike->mActionId, owner);
            mOblivionCombat->endBlocking(owner);
            mOblivionCombat->clearMeleeInput(owner);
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

    std::uint32_t World::oblivionEquipmentSlots(const Ptr& item, int sharedSlot) const
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || item.isEmpty())
            return 0;
        const ESM::RefId nativeId
            = OblivionProfileServices::nativeItemId(mStore, item.getCellRef().getRefId());
        const auto definition = OblivionProfileServices::itemDefinition(mStore, nativeId);
        if (!definition)
            return 0;
        if (!definition->mChooseOneSlot)
            return definition->mSlots;
        return sharedSlot == InventoryStore::Slot_LeftRing
            ? static_cast<std::uint32_t>(ESM4::Armor::TES4_LeftRing)
            : static_cast<std::uint32_t>(ESM4::Armor::TES4_RightRing);
    }

    void World::oblivionPlayerEquipmentChanged()
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !mOblivionRuntimeState)
            return;
        for (ESM4::RuntimeInventoryItem& item : mOblivionRuntimeState->mPlayer.mInventory)
            item.mEquippedSlots = 0;
        ESM4::normalizeInventory(mOblivionRuntimeState->mPlayer.mInventory);

        const ESM::FormKeyResolver resolver(mContentFiles);
        InventoryStore& inventory = getPlayerPtr().getClass().getInventoryStore(getPlayerPtr());
        for (auto iterator = inventory.begin(); iterator != inventory.end(); ++iterator)
        {
            const Ptr item = *iterator;
            if (!inventory.isEquipped(item))
                continue;
            const ESM::RefId nativeId = OblivionProfileServices::nativeItemId(mStore, item.getCellRef().getRefId());
            const ESM::FormId* formId = nativeId.getIf<ESM::FormId>();
            if (formId == nullptr)
                continue;
            auto definition = OblivionProfileServices::itemDefinition(mStore, nativeId);
            if (!definition)
                continue;
            definition->mBase = resolver.toFormKey(*formId);
            std::uint32_t preferredSlot = 0;
            if (definition->mChooseOneSlot)
            {
                const ContainerStoreIterator left = inventory.getSlot(InventoryStore::Slot_LeftRing);
                preferredSlot = left != inventory.end() && *left == item
                    ? static_cast<std::uint32_t>(ESM4::Armor::TES4_LeftRing)
                    : static_cast<std::uint32_t>(ESM4::Armor::TES4_RightRing);
            }
            ESM4::equipInventoryItem(mOblivionRuntimeState->mPlayer.mInventory, *definition, preferredSlot);
        }
        if (mOblivionCombat)
            mOblivionCombat->setPlayerApparelModifiers(mOblivionRuntimeState->mPlayer.mInventory, mStore, mPlayer.get());
    }

    std::optional<std::array<ESM::RefId, 8>> World::oblivionPlayerItemHotkeys() const
    {
        // Schemas before 4 have no native item hotkeys; their KEYS record is
        // still the migration source. Modern item slots belong to inventory.
        if (mGameProfile != ESM::GameProfile::Oblivion || !mOblivionRuntimeState
            || mOblivionRuntimeState->mVersion < 4)
            return std::nullopt;
        std::array<ESM::RefId, 8> result;
        const ESM::FormKeyResolver resolver(mContentFiles);
        for (const auto& item : captureOblivionInventory(mPlayer ? mPlayer->getPlayer() : Ptr{}))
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
                result.at(item.mHotkey) = OblivionProfileServices::sharedItemId(mStore, ESM::RefId(*native));
            }
        }
        return result;
    }

    bool World::oblivionSetPlayerHotkey(const ESM::RefId& sharedId, int hotkey)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || hotkey < -1 || hotkey > 7)
            return false;
        if (sharedId.empty() && hotkey < 0)
            return false;
        ESM::FormKey key;
        if (!sharedId.empty())
        {
            const ESM::RefId nativeId = OblivionProfileServices::nativeItemId(mStore, sharedId);
            const ESM::FormId* formId = nativeId.getIf<ESM::FormId>();
            const auto generatedKey = OblivionInventory::sharedKey(nativeId);
            if (formId == nullptr && !generatedKey)
                return false;
            key = generatedKey ? *generatedKey : ESM::FormKeyResolver(mContentFiles).toFormKey(*formId);
        }
        // Live inventory owns item presence and instance metadata. The cached
        // save DTO may precede a shared generated-item addition or removal.
        // Stage the assignment without creating authority for a missing item.
        auto inventory = captureOblivionInventory(getPlayerPtr());
        if (sharedId.empty())
        {
            // GUI removal/replacement owns a slot, not an item which may have
            // moved to another slot since this button was assigned.
            bool changed = false;
            for (auto& item : inventory)
                if (item.mHotkey == hotkey)
                {
                    item.mHotkey = -1;
                    changed = true;
                }
            if (!changed)
                return false;
            ESM4::normalizeInventory(inventory);
        }
        else if (!ESM4::setInventoryHotkey(inventory, key, hotkey))
            return false;
        if (!mOblivionRuntimeState)
            mOblivionRuntimeState = std::make_unique<ESM4::RuntimeState>(captureOblivionRuntimeState());
        mOblivionRuntimeState->mPlayer.mInventory.swap(inventory);
        return true;
    }

    std::optional<std::vector<std::pair<ESM::RefId, std::uint32_t>>>
    World::oblivionReferenceEquipment(const Ptr& actor) const
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !nativeEquipmentActor(actor))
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
                    masks |= oblivionEquipmentSlots(item, slot);
            if (masks != 0)
                result.emplace_back(OblivionProfileServices::nativeItemId(mStore, item.getCellRef().getRefId()), masks);
        }
        return result;
    }

    void World::takeOblivionReference(const Ptr& ptr)
    {
        if (ptr.isEmpty() || !ptr.isInCell() || ptr.getContainerStore() || ptr.getClass().isActor()
            || !ptr.getClass().isItem(ptr) || ptr.getClass().useAnim() || ptr.getCellRef().getCount() <= 0)
            return;
        if (ptr.getType() == ESM::REC_BOOK4
            && (ptr.get<ESM4::Book>()->mBase->mData.flags & ESM4::Book::Flag_NoTake))
            return;
        const auto canonical = [](const ESM::FormKey& value) {
            return ESM::FormKey::deserialize(value.serialize()) == value;
        };
        const ESM::FormKeyResolver resolver(mContentFiles);
        const ESM::FormKey key = ptr.getCellRef().getFormKey();
        const ESM::RefId sourceId = ptr.getCellRef().getRefId();
        const auto* id = sourceId.getIf<ESM::FormId>();
        if (!id || key.isNull() || !canonical(key)
            || mWorldModel.getPtr(ptr.getCellRef().getRefNum()) != ptr)
            throw std::invalid_argument("pickup source has no current native reference identity");
        const auto definition = OblivionProfileServices::itemDefinition(mStore, ESM::RefId(*id));
        if (!definition)
            throw std::invalid_argument("pickup source has no winning native item definition");
        ESM4::RuntimeInventoryItem item;
        item.mBase = resolver.toFormKey(*id);
        item.mCount = ptr.getCellRef().getCount();
        const auto condition = ptr.getCellRef().getNativeItemCondition();
        const float charge = ptr.getCellRef().getEnchantmentCharge();
        if ((condition && definition->mMaxCondition < 0) || (charge >= 0 && definition->mMaxCharge < 0))
            throw std::invalid_argument("pickup extras are unsupported by the native item definition");
        item.mCondition = condition.value_or(-1.f);
        item.mCharge = charge;
        item.mWeaponPoison = ptr.getCellRef().getNativeWeaponPoison();
        OblivionProfileServices::validateWeaponPoison(mStore, sourceId, item.mWeaponPoison);
        item.mRemainingUsageTime = definition->mMaxUsageTime < 0 ? -1
            : ptr.getClass().getRemainingUsageTime(ptr);
        ESM::RefId owner = ptr.getCellRef().getOwner();
        // Loose items authored in a shop or home can inherit the cell's
        // owner. Capture that claim while the item still belongs to the cell.
        if (owner.empty() && key.isContent() && ptr.getCell()->getCell()->isEsm4())
        {
            const auto& cell = ptr.getCell()->getCell()->getEsm4();
            const auto cellOwner = getOblivionCellOwner(cell);
            if (!cellOwner.isZeroOrUnset() && !oblivionActorHasCellOwnershipClaim(*this, getPlayerPtr(), *ptr.getCell()))
                owner = ESM::RefId(cellOwner);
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
        item.mOwnershipRank = ptr.getCellRef().getNativeOwnershipRank();
        item.mOwnershipGlobal = OblivionProfileServices::captureOwnershipGlobal(mStore, resolver, ptr.getCellRef());
        if (item.mBase.isNull() || !canonical(item.mBase) || !canonical(item.mOwner)
            || !std::isfinite(item.mCondition) || (item.mCondition < 0 && item.mCondition != -1)
            || item.mCondition > std::numeric_limits<float>::max()
            || !std::isfinite(item.mCharge) || item.mCharge < -1
            || !std::isfinite(item.mRemainingUsageTime) || item.mRemainingUsageTime < -1)
            throw std::invalid_argument("invalid native pickup metadata");
        if (!mOblivionRuntimeState)
            mOblivionRuntimeState = std::make_unique<ESM4::RuntimeState>(captureOblivionRuntimeState());
        const auto findSource = [&]() -> ESM4::RuntimeReferenceState* {
            if (!mOblivionRuntimeState) return nullptr;
            const auto found = std::find_if(mOblivionRuntimeState->mReferences.begin(), mOblivionRuntimeState->mReferences.end(),
                [&](const auto& reference) { return reference.mKey == key; });
            return found == mOblivionRuntimeState->mReferences.end() ? nullptr : &*found;
        };
        auto* cached = findSource();
        std::optional<ESM4::RuntimeReferenceState> newSource;
        if (!cached)
        {
            // Newly admitted references need not have existed when the save
            // cache was last refreshed. Import only this live reference; a
            // whole-state replacement would discard unrelated cached state.
            newSource.emplace(captureOblivionLiveReference(ptr, resolver));
            mOblivionRuntimeState->mReferences.reserve(mOblivionRuntimeState->mReferences.size() + 1);
            cached = &*newSource;
        }
        if (cached->mBase != item.mBase)
            throw std::invalid_argument("pickup source is absent from the current native state");
        const auto* cacheOwner = mOblivionRuntimeState.get();
        const auto cachedSize = mOblivionRuntimeState->mReferences.size();
#ifdef _MSC_VER
        // Map move construction can allocate on MSVC. Prepare every destination
        // before publication, then transfer the latest cache fields in place.
        std::vector<ESM4::RuntimeReferenceState> preparedReferences;
        if (newSource) preparedReferences.resize(cachedSize + 1);
#endif
        const auto cachedRelations = cached->mDropRelations;
        const auto sourceRelations = ptr.getCellRef().getNativeDropRelations();
        auto takenRelations = sourceRelations;
        auto custom = cached->mCustomState;
        custom["taken"] = true;
        if (!owner.empty()) custom["ownership_checked"] = true;
        const bool transferredNirnroot = item.mBase == ESM::FormKey::content("oblivion.esm", 0x4e940)
            && key.isDynamic() && mOblivionScriptManager;
        const bool transferredItem = (ptr.getType() == ESM::REC_ARMO4 || ptr.getType() == ESM::REC_WEAP4
                || ptr.getType() == ESM::REC_BOOK4)
            && key.isDynamic()
            && sourceRelations.mDropper && !sourceRelations.mDropper->isNull()
            && mOblivionScriptManager && mOblivionScriptManager->hasStatelessInventoryEvents(item.mBase);
        // Placed books and apparatus can first acquire an inventory script owner on pickup.
        const bool initializeInventoryScript = key.isContent()
            && (ptr.getType() == ESM::REC_APPA4 || (ptr.getType() == ESM::REC_BOOK4 && item.mCount == 1))
            && mOblivionScriptManager && mOblivionScriptManager->hasStatelessInventoryEvents(item.mBase);
        const bool droppedMiscScript = key.isDynamic() && ptr.getType() == ESM::REC_MISC4
            && sourceRelations.mDropper && !sourceRelations.mDropper->isNull();
        const bool transferPlacedScript = (key.isContent() || droppedMiscScript) && item.mCount == 1
            && !initializeInventoryScript
            && (ptr.getType() == ESM::REC_ARMO4 || ptr.getType() == ESM::REC_BOOK4
                || ptr.getType() == ESM::REC_MISC4 || ptr.getType() == ESM::REC_WEAP4)
            && mOblivionScriptManager && (mOblivionScriptManager->hasInventoryAddEvent(item.mBase)
                || mOblivionScriptManager->hasMiscInventoryFrameEvent(item.mBase));
        std::unique_ptr<OblivionScriptManager::PreparedItemScriptTransfer> scriptTransfer;
        const auto scriptSerial = mNextOblivionDynamicSerial;
        if (transferredNirnroot || transferredItem || initializeInventoryScript || transferPlacedScript)
        {
            if (item.mCount != 1 || !scriptSerial || scriptSerial == std::numeric_limits<std::uint64_t>::max())
                throw std::invalid_argument("scripted native pickup requires a singleton identity");
            item.mScriptOwner = ESM::FormKey::dynamic("inventory-script", scriptSerial);
            scriptTransfer = mOblivionScriptManager->prepareItemScriptTransfer(item.mBase,
                initializeInventoryScript ? ESM::FormKey{} : key, item.mScriptOwner, initializeInventoryScript);
        }
        auto sources = OblivionProfileServices::prepareActorInventory(mStore, resolver, {item});
        const Ptr player = getPlayerPtr();
        auto& inventory = player.getClass().getInventoryStore(player);
        auto addition = inventory.prepareItemAddition(sources.front().mReference.getPtr(), item.mCount);
        std::optional<WorldModel::PreparedPtrReplacement> registration;
        if (addition->needsRegistration())
        {
            const std::array inserted{addition->getItem()};
            registration.emplace(mWorldModel.preparePtrReplacement({}, inserted));
        }
        if (!mOblivionDynamicReferenceIdentity)
            mOblivionDynamicReferenceIdentity = std::make_shared<const char>(0);
        const std::weak_ptr<const char> worldIdentity = mOblivionDynamicReferenceIdentity;
        PreparedDropperListRemoval dropper(*this, *mOblivionRuntimeState, sourceRelations, key, resolver);
        std::unique_ptr<Scene::PreparedItemRemoval> scene;
        if (mWorldScene)
            scene = mWorldScene->prepareItemRemoval(ptr);
        else if (ptr.getRefData().getBaseNode())
            throw std::invalid_argument("pickup source model has no owning scene");
        if (worldIdentity.expired() || getPlayerPtr() != player || mOblivionRuntimeState.get() != cacheOwner
            || (newSource ? findSource() != nullptr
                    || mOblivionRuntimeState->mReferences.size() != cachedSize
                    || mOblivionRuntimeState->mReferences.capacity() <= cachedSize
                : findSource() != cached)
            || ptr.getCellRef().getCount() != item.mCount
            || ptr.getCellRef().getNativeDropRelations() != sourceRelations
            || cached->mDropRelations != cachedRelations || !dropper.isValid()
            || mWorldModel.getPtr(ptr.getCellRef().getRefNum()) != ptr
            || (scriptTransfer && (mNextOblivionDynamicSerial != scriptSerial || !scriptTransfer->isValid()))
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
            ++mNextOblivionDynamicSerial;
        }
        ptr.getCellRef().setCount(0);
        const Ptr published = addition->commit();
        if (published.isEmpty())
            throw std::logic_error("validated pickup inventory addition was rejected");
        if (registration) registration->commit();
        dropper.commit();
        std::swap(cached->mDropRelations, takenRelations);
        cached->mCustomState.swap(custom);
        if (newSource)
        {
#ifdef _MSC_VER
            const auto fields = [](ESM4::RuntimeReferenceState& reference) {
                return std::tie(reference.mKey, reference.mBase, reference.mCell,
                    reference.mEnabled, reference.mDeleted, reference.mPosition, reference.mOwner,
                    reference.mLockLevel, reference.mInventory, reference.mCustomState,
                    reference.mActorDrawState, reference.mItemCondition, reference.mItemCharge,
                    reference.mOwnershipRank, reference.mOwnershipGlobal, reference.mDropRelations);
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
                exchange(mOblivionRuntimeState->mReferences[i], preparedReferences[i]);
            exchange(*newSource, preparedReferences.back());
            mOblivionRuntimeState->mReferences.swap(preparedReferences);
#else
            // Capacity was reserved before resource preparation and guarded
            // above. Moving the reference cannot allocate or invoke observers.
            static_assert(std::is_nothrow_move_constructible_v<ESM4::RuntimeReferenceState>);
            mOblivionRuntimeState->mReferences.push_back(std::move(*newSource));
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
        if (!worldIdentity.expired() && getPlayerPtr() == player)
        {
            try { recordOblivionFactionTheft(ptr); } catch (...) { failure = std::current_exception(); }
        }
        try { addition->notify(); } catch (...) { if (!failure) failure = std::current_exception(); }
        if (!worldIdentity.expired() && getPlayerPtr() == player)
        {
            try
            {
                if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
                    windows->inventoryUpdated(getPlayerPtr());
            }
            catch (...) { if (!failure) failure = std::current_exception(); }
        }
        if (!worldIdentity.expired() && getPlayerPtr() == player)
        {
            try
            {
                if (mOblivionRuntimeState)
                    mOblivionRuntimeState->mPlayer.mInventory = captureOblivionInventory(getPlayerPtr());
            }
            catch (...) { if (!failure) failure = std::current_exception(); }
        }
        if (scriptTransfer && !worldIdentity.expired() && getPlayerPtr() == player)
        {
            // Re-find the owner after inventory observers before firing OnAdd.
            Ptr added;
            auto& current = player.getClass().getInventoryStore(player);
            for (auto it = current.begin(); it != current.end(); ++it)
                if (it->getCellRef().getNativeScriptOwner() == item.mScriptOwner)
                { added = *it; break; }
            try { if (!added.isEmpty()) mOblivionScriptManager->dispatchInventoryAdd(player, added); }
            catch (...) { if (!failure) failure = std::current_exception(); }
        }
        if (failure) std::rethrow_exception(failure);
        if (worldIdentity.expired() || getPlayerPtr() != player) return;
        Log(Debug::Info) << "M5 interaction: kind=take result=taken ref=" << key.serialize()
                         << " base=" << item.mBase.serialize();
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

    bool World::tradeOblivionMerchantItem(const Ptr& merchant, const Ptr& item, int count, int price, bool buying)
    {
        // One ordinary, unscripted unit at the displayed native offer.
        if (count != 1 || price <= 0 || item.isEmpty()) return false;
        const Ptr chest = getOblivionMerchantContainer(merchant);
        if (chest.isEmpty() || merchant.getClass().getCreatureStats(merchant).isDead()) return false;
        auto& stockStore = chest.getClass().getContainerStore(chest);
        const Ptr player = getPlayerPtr();
        auto& inventory = player.getClass().getInventoryStore(player);
        auto& sourceStore = buying ? stockStore : static_cast<ContainerStore&>(inventory);
        if (item.getContainerStore() != &sourceStore
            || !item.getClass().canSell(item, merchant.getClass().getServices(merchant))) return false;
        if (std::none_of(sourceStore.begin(), sourceStore.end(), [&](const Ptr& current) { return current == item; }))
            return false;
        const bool ownedSale = !buying && (!item.getCellRef().getOwner().empty() || !item.getCellRef().getFaction().empty()
            || item.getCellRef().getNativeOwnershipRank() || !item.getCellRef().getNativeOwnershipGlobal().empty());
        if (ownedSale)
        {
            const auto fences = mStore.findEsm4FormKey("Fences");
            if (!fences || getOblivionFactionRank(merchant.getCellRef().getFormKey(), *fences) < 0)
                return false;
        }
        const auto nativeId = OblivionProfileServices::nativeItemId(mStore, item.getCellRef().getRefId());
        const auto* form = nativeId.getIf<ESM::FormId>();
        if (!form) return false;
        const auto* potion = mStore.get<ESM4::Potion>().search(nativeId);
        const auto* misc = mStore.get<ESM4::MiscItem>().search(nativeId);
        const auto* ingredient = mStore.get<ESM4::Ingredient>().search(nativeId);
        const auto* weapon = mStore.get<ESM4::Weapon>().search(nativeId);
        const auto* armor = mStore.get<ESM4::Armor>().search(nativeId);
        const auto* clothing = mStore.get<ESM4::Clothing>().search(nativeId);
        const auto* book = mStore.get<ESM4::Book>().search(nativeId);
        const auto* soulGem = mStore.get<ESM4::SoulGem>().search(nativeId);
        if ((!potion && !misc && !ingredient && !weapon && !armor && !clothing && !book && !soulGem)
            || (ingredient && !ingredient->mScriptId.isZeroOrUnset())
            || (potion && !potion->mScriptId.isZeroOrUnset()) || (weapon && !weapon->mScriptId.isZeroOrUnset())
            || (misc && !misc->mScriptId.isZeroOrUnset()) || (armor && !armor->mScriptId.isZeroOrUnset())
            || (clothing && !clothing->mScriptId.isZeroOrUnset())
            || (book && !book->mScriptId.isZeroOrUnset()) || (soulGem && !soulGem->mScriptId.isZeroOrUnset()))
            return false;
        const ESM::FormKeyResolver resolver(mContentFiles);
        const auto key = resolver.toFormKey(*form);
        auto stack = OblivionInventory::captureStack(mStore, resolver, item);
        const auto definition = OblivionProfileServices::itemDefinition(mStore, nativeId, this);
        if (!stack || !definition || stack->mNegativeCount || (!buying && stack->mExtraScale)
            || !item.getClass().getScript(item).empty() || !stack->mScriptOwner.isNull()
            || stack->mBoundSource || !stack->mWeaponPoison.isNull()) return false;
        if (ownedSale && (stack->mOwner.isNull() || stack->mOwner == ESM::FormKey::dynamic("player", 1)
                || stack->mOwner == ESM::FormKey::content("Oblivion.esm", 7)
                || stack->mOwner == merchant.get<ESM4::Npc>()->mBase->mFormKey
                || stack->mOwner == merchant.getCellRef().getFormKey()))
            return false;
        if (!buying && definition->mQuestItem)
            return false;
        const int expectedPrice = MWBase::Environment::get().getMechanicsManager()->getBarterOffer(
            merchant, getEffectiveTradeValue(item, 1), buying);
        if (price != expectedPrice) return false;
        if (!buying && price > merchant.get<ESM4::Npc>()->mBase->mBaseConfig.tes4.barterGold) return false;
        auto debit = buying ? inventory.prepareItemRemoval(ContainerStore::sGoldId, price)
                            : inventory.prepareItemRemoval(item, 1);
        if (debit->getCount() != (buying ? price : 1)) return false;

        const auto before = captureOblivionInventory(chest);
        auto after = before;
        ESM4::RuntimeInventoryItem received;
        if (buying)
        {
            const auto selected = std::find_if(after.begin(), after.end(), [&](const auto& stock) {
                auto unit = stock;
                unit.mCount = stack->mCount;
                return unit == *stack;
            });
            if (selected == after.end()) return false;
            received = *selected;
            received.mCount = 1;
            received.mOwner = {};
            received.mOwnershipGlobal = {};
            received.mOwnershipRank.reset();
            if (--selected->mCount == 0) after.erase(selected);
        }
        else
        {
            stack->mCount = 1;
            stack->mOwner = merchant.get<ESM4::Npc>()->mBase->mFormKey;
            stack->mOwnershipGlobal = {};
            stack->mOwnershipRank.reset();
            if (!ESM4::addInventoryItem(after, *stack)) return false;
            const auto goldKey = mStore.findEsm4FormKey("Gold001");
            if (!goldKey) return false;
            received.mBase = *goldKey;
            received.mCount = price;
        }
        auto chestAfter = OblivionProfileServices::stageActorInventory(
            OblivionProfileServices::prepareActorInventory(mStore, resolver, after));
        auto prototypes = OblivionProfileServices::prepareActorInventory(mStore, resolver, {received});
        auto addition = inventory.prepareItemAddition(prototypes.front().mReference.getPtr(), received.mCount);
        std::vector<Ptr> removed, inserted;
        for (auto current : stockStore)
            if (current.mRef->mWorldModel == &mWorldModel) removed.push_back(current);
        for (auto current : *chestAfter)
        {
            current.setContainerStore(&stockStore);
            inserted.push_back(current);
        }
        if (addition->needsRegistration()) inserted.push_back(addition->getItem());
        auto registration = mWorldModel.preparePtrReplacement(removed, inserted);
        // Allocate the new ledger entry before publishing any inventory changes.
        decltype(ESM4::RuntimePlayerState::mActorValues) fencedAmount;
        if (ownedSale)
        {
            const auto previous = ESM4::playerAmountSoldStolen(mOblivionRuntimeState.get());
            fencedAmount.emplace(ESM4::PlayerAmountSoldStolenKey, ESM4::addPlayerAmountSoldStolen(previous, price));
            if (!mOblivionRuntimeState)
                mOblivionRuntimeState = std::make_unique<ESM4::RuntimeState>(captureOblivionRuntimeState());
        }
        if (!registration.isValid() || !debit->isValid() || !addition->isValid()
            || getPlayerPtr() != player || getOblivionMerchantContainer(merchant) != chest
            || captureOblivionInventory(chest) != before) return false;
        if (!mOblivionDynamicReferenceIdentity)
            mOblivionDynamicReferenceIdentity = std::make_shared<const char>(0);
        const std::weak_ptr<const char> worldIdentity = mOblivionDynamicReferenceIdentity;
        // No callbacks occur between these prepared publications. Gold and
        // the purchased stack are different item bases in the same store.
        if (!debit->commit()) return false;
        const Ptr published = addition->commit();
        if (published.isEmpty()) throw std::logic_error("Prepared native purchase addition changed during commit");
        stockStore.swapPreparedContents(*chestAfter);
        registration.commit();
        if (ownedSale)
        {
            auto& counters = mOblivionRuntimeState->mPlayer.mActorValues;
            auto amount = fencedAmount.extract(fencedAmount.begin());
            if (const auto existing = counters.find(amount.key()); existing != counters.end())
                existing->second = amount.mapped();
            else
                counters.insert(std::move(amount));
        }
        if (mOblivionRuntimeState)
            for (auto& reference : mOblivionRuntimeState->mReferences)
                if (reference.mKey == chest.getCellRef().getFormKey()) reference.mInventory.swap(after);
        Log(Debug::Info) << "TES4 merchant trade committed: merchant=" << merchant.getCellRef().getFormKey().serialize()
            << " chest=" << chest.getCellRef().getFormKey().serialize() << " item=" << key.serialize()
            << " count=1 gold=" << price << " buying=" << (buying ? "true" : "false");
        std::exception_ptr failure;
        // Native Mercantile usage0 awards one transaction, independently of
        // its price. Buying and cancelled/rejected offers award nothing.
        if (!buying)
        {
            try { useOblivionPlayerSkill(29, 0); }
            catch (...) { failure = std::current_exception(); }
        }
        try { debit->notify(); } catch (...) { if (!failure) failure = std::current_exception(); }
        try { addition->notify(); } catch (...) { if (!failure) failure = std::current_exception(); }
        if (!worldIdentity.expired() && getPlayerPtr() == player)
        {
            if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull()) windows->inventoryUpdated(player);
        }
        if (failure) std::rethrow_exception(failure);
        return true;
    }

    bool World::requestOblivionInteriorReset(const ESM::FormKey& key)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion)
            return false;
        const auto* cell = mStore.search<ESM4::Cell>(key);
        if (!cell || cell->isExterior() || (cell->mFlags & ESM4::Rec_Deleted))
            return false;
        if (mPendingOblivionRuntimeState)
            throw std::logic_error("Cannot request an interior reset during runtime restoration");
        if (!mOblivionRuntimeState)
            mOblivionRuntimeState = std::make_unique<ESM4::RuntimeState>(captureOblivionRuntimeState());
        auto& resets = mOblivionRuntimeState->mPendingInteriorResets;
        if (resets.size() >= 1'000'000 && !resets.contains(key))
            throw std::length_error("Native interior resets exceed the collection limit");
        resets.insert(key);
        return true;
    }

    void World::applyOblivionInteriorReset(CellStore& cell)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !mOblivionRuntimeState || mPendingOblivionRuntimeState
            || !cell.getCell()->isEsm4() || cell.getCell()->isExterior())
            return;
        const auto& key = cell.getCell()->getEsm4().mFormKey;
        auto& resets = mOblivionRuntimeState->mPendingInteriorResets;
        if (!resets.contains(key))
            return;

        struct ContainerReset
        {
            Ptr mContainer;
            ESM4::RuntimeReferenceState* mSaved;
            std::vector<ESM4::RuntimeInventoryItem> mStock;
        };
        std::vector<ContainerReset> containers;
        std::vector<Ptr> removed;
        std::set<ESM::FormKey> discardedScripts;
        const ESM::FormKeyResolver resolver(mContentFiles);
        cell.forEach([&](const Ptr& ptr) {
            if (ptr.getType() != ESM::REC_CONT4 || !ptr.getCellRef().getFormKey().isContent())
                return true;
            const auto* base = ptr.get<ESM4::Container>()->mBase;
            constexpr unsigned respawn = 0x02;
            if (!(base->mDataFlags & respawn))
                return true;
            auto* saved = findOblivionSavedReference(ptr.getCellRef().getFormKey());
            if (!saved)
                return true;
            containers.push_back({ptr, saved,
                OblivionProfileServices::authoredInventory(mStore, resolver, base->mInventory, false)});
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

        auto registry = mWorldModel.preparePtrReplacement(removed, {});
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
        if (mOblivionScriptManager)
            for (const auto& owner : discardedScripts)
                mOblivionScriptManager->retireConsumedInventoryOwner(owner);
        Log(Debug::Info) << "M7 ObScript: interior reset applied cell=" << key.serialize()
                         << " containers=" << containers.size();
    }

    std::unique_ptr<InventoryStore> World::prepareOblivionContainerInventory(const Ptr& container)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || container.isEmpty() || container.getType() != ESM::REC_CONT4)
            throw std::invalid_argument("Invalid native container inventory owner");
        if (!mOblivionRuntimeState)
            mOblivionRuntimeState = std::make_unique<ESM4::RuntimeState>(captureOblivionRuntimeState());
        const auto key = container.getCellRef().getFormKey();
        auto& references = mOblivionRuntimeState->mReferences;
        const auto saved = std::find_if(references.begin(), references.end(),
            [&](const auto& reference) { return reference.mKey == key; });
        if (saved == references.end() || mStore.search<ESM4::Container>(saved->mBase) != container.get<ESM4::Container>()->mBase)
            throw std::invalid_argument("Native container inventory has an invalid reference/base binding");

        const ESM::FormKeyResolver resolver(mContentFiles);
        const Ptr player = getPlayerPtr();
        const int level = player.getClass().getCreatureStats(player).getLevel();
        auto random = mPrng;
        auto expanded = resolveContainerLists(mStore, resolver, saved->mInventory, level, random);
        auto stock = expanded ? std::move(*expanded) : saved->mInventory;
        for (auto& item : stock)
        {
            if (item.mCount <= 0 || item.mEquippedSlots != 0 || item.mHotkey >= 0 || item.mBoundSource)
                throw std::invalid_argument("Invalid native container stack metadata");
            if (item.mOwner.isNull() && saved->mOwner && !saved->mCustomState.contains("opened"))
                item.mOwner = *saved->mOwner;
        }

        auto staged = OblivionProfileServices::stageActorInventory(
            OblivionProfileServices::prepareActorInventory(mStore, resolver, stock));
        if (expanded)
        {
            mPrng = random;
            Log(Debug::Info) << "M13 container lists resolved: ref=" << key.serialize()
                             << " entries=" << stock.size();
        }
        saved->mInventory = std::move(stock);
        return staged;
    }

    void World::interactWithOblivionReference(const Ptr& ptr, OblivionInteractionKind kind, const Ptr& actor)
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || ptr.isEmpty())
            return;

        // The reader has already activated the book. Taking it must not
        // dispatch its activation script a second time.
        if (kind == OblivionInteractionKind::TakeBook)
        {
            if (ptr.getType() == ESM::REC_BOOK4)
                takeOblivionReference(ptr);
            return;
        }

        if (kind == OblivionInteractionKind::Take && ptr.getCellRef().getCount() <= 0)
            return;

        if (kind == OblivionInteractionKind::Door && ptr.getType() == ESM::REC_DOOR4
            && (ptr.get<ESM4::Door>()->mBase->mDoorFlags & ESM4::Door::Flag_OblivionGate))
        {
            const auto* saved = findOblivionSavedReference(ptr.getCellRef().getFormKey());
            if (saved && isDestroyedOblivionGate(*saved)) return;
        }
        if (dispatchOblivionActivation(ptr, actor))
            return;

        const bool isDoor = kind == OblivionInteractionKind::Door;
        const auto* doorReference = isDoor ? ptr.getCellRef().getNativeReference() : nullptr;
        const ESM::RefId doorKey = doorReference ? oblivionDoorLockKey(mStore, *doorReference) : ESM::RefId{};
        // Keep the door's existing key, NPC and permitted-exit paths. A Player
        // without a key can use the same explicit lock choice as a container.
        const bool pickDoor = isDoor && actor == getPlayerPtr() && ptr.getCellRef().isLocked()
            && ptr.getCellRef().getLockLevel() != 100
            && (doorKey.empty() || !oblivionPlayerHasItem(doorKey))
            && !oblivionPlayerHasDoorOwnershipClaim(*this, ptr, actor)
            && !oblivionPlayerHasDoorExitPermission(*this, ptr, actor);
        if ((isDoor && !pickDoor) || kind == OblivionInteractionKind::Actor
            || kind == OblivionInteractionKind::Furniture)
        {
            activateOblivionReferenceDefault(ptr, actor);
            return;
        }

        if (kind == OblivionInteractionKind::Take)
        {
            takeOblivionReference(ptr);
            return;
        }

        if (!mOblivionRuntimeState)
            mOblivionRuntimeState = std::make_unique<ESM4::RuntimeState>(captureOblivionRuntimeState());

        const ESM::FormKey key = ptr.getCellRef().getFormKey();
        auto* saved = findOblivionSavedReference(key);
        if (!saved)
            saved = &mOblivionRuntimeState->mReferences.emplace_back(
                captureOblivionLiveReference(ptr, ESM::FormKeyResolver(mContentFiles)));
        ESM4::RuntimeReferenceState& state = *saved;
        const auto base = state.mBase;
        auto report = [&](std::string_view result) {
            const Ptr player = getPlayerPtr();
            const ESM::Position& playerPosition = player.getRefData().getPosition();
            Log(Debug::Info) << "M5 interaction: kind=" << kindName(kind) << " result=" << result
                             << " ref=" << key.serialize() << " base=" << base.serialize()
                             << " grounded=" << (isOnGround(player) ? "true" : "false")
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
            if (!lockKey.empty() && oblivionPlayerHasItem(lockKey))
            {
                ptr.getCellRef().setLocked(false);
                ptr.getCellRef().setLockLevel(0);
                state.mLockLevel = 0;
                state.mCustomState["locked"] = false;
                state.mCustomState["unlocked_with_key"] = true;
                message("Unlocked with key");
            }
            else
            {
                unsigned setTumblers = 0;
                while (ptr.getCellRef().isLocked())
                {
                    const std::optional<ESM::FormKey> lockpick = mStore.findEsm4FormKey("Lockpick");
                    if (ptr.getCellRef().getLockLevel() >= 100 || !lockpick || oblivionPlayerItemCount(*lockpick) <= 0)
                    {
                        message("Locked (level " + std::to_string(std::max(0, ptr.getCellRef().getLockLevel())) + ")");
                        report("locked");
                        return;
                    }
                    // Activation offers a choice before any random draw or inventory debit.
                    // The blocking modal renders and handles input without advancing the
                    // world, including breath and damage while picking submerged locks.
                    auto windows = MWBase::Environment::get().getWindowManager();
                    if (!mOblivionDynamicReferenceIdentity)
                        mOblivionDynamicReferenceIdentity = std::make_shared<const char>(0);
                    const std::weak_ptr<const char> worldIdentity = mOblivionDynamicReferenceIdentity;
                    const auto* cacheOwner = mOblivionRuntimeState.get();
                    const auto* referenceOwner = &state;
                    const Ptr player = getPlayerPtr();
                    const auto setting = [this]<class T>(std::string_view editorId, T fallback) {
                        const auto settingKey = mStore.findEsm4FormKey(editorId);
                        const auto* gmst = settingKey ? mStore.search<ESM4::GameSetting>(*settingKey) : nullptr;
                        const auto* value = gmst ? std::get_if<T>(&gmst->mData) : nullptr;
                        return value ? *value : fallback;
                    };
                    constexpr std::array<std::pair<std::string_view, std::int32_t>, 4> lockThresholds{{
                        { "iLockLevelMaxVeryEasy", 7 }, { "iLockLevelMaxEasy", 20 },
                        { "iLockLevelMaxAverage", 40 }, { "iLockLevelMaxHard", 80 },
                    }};
                    const auto category = std::ranges::find_if(lockThresholds, [&](const auto& threshold) {
                        return ptr.getCellRef().getLockLevel() <= setting(threshold.first, threshold.second);
                    });
                    const auto tumblers = static_cast<std::int32_t>(category - lockThresholds.begin() + 1);
                    const auto security = static_cast<int>(player.getClass().getSkill(player, ESM::Skill::Security));
                    report("lockpick_prompt");
                    const auto choice = windows->pickOblivionLock(ptr.getClass().getName(ptr),
                        std::max(0, ptr.getCellRef().getLockLevel()), tumblers, security,
                        oblivionPlayerItemCount(*lockpick), setTumblers);

                    // Input callbacks may replace the world while the lock is open.
                    if (worldIdentity.expired() || getPlayerPtr() != player
                        || mOblivionRuntimeState.get() != cacheOwner)
                        return;
                    const auto current = std::find_if(mOblivionRuntimeState->mReferences.begin(),
                        mOblivionRuntimeState->mReferences.end(),
                        [&](const auto& value) { return value.mKey == key; });
                    if (current == mOblivionRuntimeState->mReferences.end() || &*current != referenceOwner)
                        return;

                    using LockpickAction = MWBase::WindowManager::OblivionLockpickAction;
                    if (choice.mAction == LockpickAction::Cancel)
                    {
                        report("lockpick_cancelled");
                        return;
                    }
                    if (oblivionPlayerItemCount(*lockpick) <= 0 || !ptr.getCellRef().isLocked())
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
                        failed = Misc::Rng::rollProbability(mPrng) * 100.f >= chance;
                    }
                    useOblivionPlayerSkill(30, 0);
                    if (failed)
                    {
                        oblivionChangePlayerInventory(*lockpick, -1);
                        if (autoAttempt)
                            setTumblers = 0;
                        state.mCustomState["lockpick_broken"] = true;
                        message("Lockpick broke");
                        report("lockpick_failed");
                        continue;
                    }
                    ptr.getCellRef().setLocked(false);
                    ptr.getCellRef().setLockLevel(0);
                    state.mLockLevel = 0;
                    state.mCustomState["locked"] = false;
                    state.mCustomState["unlocked_with_lockpick"] = true;
                    report(autoAttempt ? "lockpick_auto_opened" : "lockpick_manual_opened");
                    message("Lock opened");
                    break;
                }
            }
        }

        const ESM::FormKeyResolver resolver(mContentFiles);
        switch (kind)
        {
            case OblivionInteractionKind::Take:
            case OblivionInteractionKind::TakeBook:
                break; // Handled before any borrowed cached reference state.
            case OblivionInteractionKind::Container:
            {
                const Ptr player = getPlayerPtr();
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
                if (auto expanded = resolveContainerLists(mStore, resolver, state.mInventory, level, mPrng))
                {
                    state.mInventory = std::move(*expanded);
                    state.mCustomState["opened"] = true;
                    Log(Debug::Info) << "M13 container lists resolved: ref=" << key.serialize()
                                     << " entries=" << state.mInventory.size();
                }
                if (state.mInventory.empty())
                {
                    message("Empty");
                    report("empty");
                    break;
                }
                for (const ESM4::RuntimeInventoryItem& item : state.mInventory)
                {
                    ESM4::RuntimeInventoryItem transferred = item;
                    transferred.mOwner = !item.mOwner.isNull() ? item.mOwner
                        : state.mOwner.value_or(ESM::FormKey{});
                    transferred.mEquippedSlots = 0;
                    transferred.mHotkey = -1;
                    oblivionAddPlayerInventoryItem(std::move(transferred));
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
                activateOblivionReferenceDefault(ptr, actor);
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
                readOblivionSkillBook(ptr);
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
                    message("Nothing to harvest");
                    report("empty");
                    break;
                }
                const ESM4::Flora* flora = ptr.get<ESM4::Flora>()->mBase;
                const ESM::FormKey ingredient = resolver.toFormKey(flora->mIngredient);
                if (ingredient.isNull())
                {
                    message("Nothing to harvest");
                    report("empty");
                    break;
                }
                state.mCustomState["harvested"] = true;
                const int month = std::clamp(mTimeManager->getEpochTimeStamp().mMonth, 0, 11);
                const std::uint8_t chance = month >= 2 && month <= 4 ? flora->mPercentHarvest.spring
                    : month >= 5 && month <= 7 ? flora->mPercentHarvest.summer
                    : month >= 8 && month <= 10 ? flora->mPercentHarvest.autumn
                                                : flora->mPercentHarvest.winter;
                state.mCustomState["harvest_chance"] = static_cast<std::int64_t>(chance);
                if (Misc::Rng::rollDice(100, mPrng) < chance)
                {
                    oblivionChangePlayerInventory(ingredient, 1, {}, true);
                    report("harvested");
                }
                else
                {
                    message("Nothing to harvest");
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
                message("Activated: " + std::string(ptr.getClass().getName(ptr)));
                report("activated");
                break;
            }
        }
    }
}
