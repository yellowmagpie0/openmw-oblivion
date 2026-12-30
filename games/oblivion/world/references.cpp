#include <games/oblivion/rules/inventorylimits.hpp>
#include <games/oblivion/rules/sociallimits.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include "runtimestorage.hpp"
#include <games/oblivion/world/equipmentnotifications.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/action.hpp>
#include <games/oblivion/state/legacydeathmarker.hpp>
#include "oblivionroles.hpp"
#include <games/oblivion/rules/referenceflags.hpp>
#include <games/oblivion/state/playerfencing.hpp>
#include <games/oblivion/rules/playermiscstats.hpp>
#include <games/oblivion/rules/playermurderstate.hpp>
#include <games/oblivion/rules/combatsettings.hpp>
#include <components/esm4/loadfact.hpp>
#include <games/oblivion/rules/factionrules.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadlvsp.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <games/oblivion/rules/weaponpoison.hpp>
#include <components/esm4/loadidle.hpp>
#include <games/oblivion/rules/nativeclampframe.hpp>
#include <games/oblivion/rules/nativesequencedeactivation.hpp>
#include "oblivionownership.hpp"
#include "oblivionlevelled.hpp"
#include "oblivionspawn.hpp"
#include <components/esm4/loadlvlc.hpp>
#include <components/esm4/loadclas.hpp>
#include "oblivioncombatdata.hpp"
#include <apps/openmw/mwworld/savedreference.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm4/loadcell.hpp>
#include <components/esm4/loadlvli.hpp>
#include <components/esm4/loadammo.hpp>
#include <components/esm4/loadalch.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadbook.hpp>
#include <components/esm4/loadclot.hpp>
#include <components/esm4/loadcont.hpp>
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loaddoor.hpp>
#include <components/esm4/loadglob.hpp>
#include <components/esm4/loadingr.hpp>
#include <components/esm4/loadkeym.hpp>
#include <components/esm4/loadligh.hpp>
#include <components/esm4/loadmisc.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadrace.hpp>
#include <components/esm4/loadstat.hpp>
#include <components/esm4/loadsoun.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/esm4/loadwrld.hpp>
#include <games/oblivion/rules/inventorymechanics.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <games/oblivion/rules/physicalcombat.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwmechanics/actorutil.hpp>
#include <games/oblivion/mechanics/oblivionmelee.hpp>
#include "oblivionactorstats.hpp"
#include "oblivionhealthability.hpp"
#include "oblivionspelloverrides.hpp"
#include <apps/openmw/mwmechanics/npcstats.hpp>
#include <games/oblivion/mechanics/oblivionai.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <games/oblivion/mechanics/obliviondoorstate.hpp>
#include <components/esm4/physicalframe.hpp>
#include <apps/openmw/mwworld/cellstore.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include "oblivionprofileservices.hpp"
#include "oblivioninventoryidentity.hpp"
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <apps/openmw/mwworld/player.hpp>

namespace MWWorld
{
    namespace
    {
        constexpr std::string_view lightUsageKey = "native.light.remaining_usage_time";
        constexpr char doorMotionKey[] = "native.door.motion";

        std::uint32_t getNativeEquippedSlots(const InventoryStore& inventory, const ConstPtr& item,
            const ESM4::InventoryItemDefinition& definition)
        {
            if (!definition.mChooseOneSlot)
                return definition.mSlots;
            const auto isItemInSlot = [&](int slot) {
                const ConstContainerStoreIterator equipped = inventory.getSlot(slot);
                return equipped != inventory.cend() && *equipped == item;
            };
            return isItemInSlot(InventoryStore::Slot_LeftRing)
                ? static_cast<std::uint32_t>(ESM4::Armor::TES4_LeftRing)
                : static_cast<std::uint32_t>(ESM4::Armor::TES4_RightRing);
        }

    }

    std::optional<DoorState> World::savedDoorMotion(const ESMStore& store, const ESM4::RuntimeReferenceState& reference)
    {
        const auto found = reference.mCustomState.find(doorMotionKey);
        if (found == reference.mCustomState.end())
            return std::nullopt;
        const auto* motion = std::get_if<std::int64_t>(&found->second);
        const auto* placement = store.search<ESM4::Reference>(reference.mKey);
        if (!motion || *motion < 0 || *motion > static_cast<int>(DoorState::Closing)
            || !store.search<ESM4::Door>(reference.mBase) || (placement && placement->mDoor.destDoor != ESM::FormId{}))
            throw std::invalid_argument("Invalid native physical door motion for " + reference.mKey.serialize());
        return static_cast<DoorState>(*motion);
    }

    std::optional<float> World::savedNativeLightUsageTime(
        const ESMStore& store, const ESM4::RuntimeReferenceState& reference)
    {
        const auto found = reference.mCustomState.find(lightUsageKey);
        if (found == reference.mCustomState.end()) return std::nullopt;
        const auto* value = std::get_if<double>(&found->second);
        const auto* light = store.get<ESM4::Light>().search(reference.mBase);
        constexpr int required = ESM4::Light::Carryable | ESM4::Light::OffDefault;
        if (!value || !light || (light->mData.flags & required) != required || light->mData.time <= 0
            || !std::isfinite(*value) || *value <= 0 || *value > double(light->mData.time)
            || static_cast<float>(*value) <= 0)
            throw std::invalid_argument("Native light lifetime disagrees with its winning base");
        return static_cast<float>(*value);
    }

    struct World::Game::PreparedOblivionEquipmentNotification::Data
    {
        World* mWorld;
        OblivionEquipmentNotifications* mQueue;
        std::weak_ptr<const char> mWorldIdentity, mQueueIdentity;
        std::uint64_t mClearGeneration;
        std::list<std::function<void()>> mNode;
    };

    World::Game::PreparedOblivionEquipmentNotification::PreparedOblivionEquipmentNotification(std::unique_ptr<Data> data)
        : mData(std::move(data)) {}
    World::Game::PreparedOblivionEquipmentNotification::~PreparedOblivionEquipmentNotification() = default;

    bool World::Game::PreparedOblivionEquipmentNotification::isValid() const noexcept
    {
        return mData && !mData->mNode.empty() && !mData->mWorldIdentity.expired()
            && !mData->mQueueIdentity.expired()
            && mData->mWorld->mClearGeneration == mData->mClearGeneration
            && mData->mWorld->runtimeStorage()->mOblivionEquipmentNotifications.get() == mData->mQueue;
    }

    bool World::Game::PreparedOblivionEquipmentNotification::commit() noexcept
    {
        if (!isValid()) return false;
        mData->mQueue->mPending.splice(mData->mQueue->mPending.end(), mData->mNode);
        return true;
    }

    std::unique_ptr<World::Game::PreparedOblivionEquipmentNotification> World::Game::prepareEquipmentNotification(World& gameWorld,
        std::function<void()> notification)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !notification)
            throw std::invalid_argument("native equipment notification requires native World and callback");
        if (!gameWorld.runtimeStorage()->mOblivionEquipmentNotifications)
            gameWorld.runtimeStorage()->mOblivionEquipmentNotifications = std::make_unique<OblivionEquipmentNotifications>();
        auto data = std::make_unique<PreparedOblivionEquipmentNotification::Data>();
        data->mWorld = &gameWorld;
        data->mQueue = gameWorld.runtimeStorage()->mOblivionEquipmentNotifications.get();
        data->mWorldIdentity = gameWorld.mWorldLifetime;
        data->mQueueIdentity = gameWorld.runtimeStorage()->mOblivionEquipmentNotifications->mIdentity;
        data->mClearGeneration = gameWorld.mClearGeneration;
        data->mNode.emplace_back(std::move(notification));
        return std::unique_ptr<PreparedOblivionEquipmentNotification>(
            new PreparedOblivionEquipmentNotification(std::move(data)));
    }

    ESM::FormKey nativeActorBase(const Ptr& actor)
    {
        if (!actor.isEmpty() && actor.getType() == ESM::REC_NPC_4)
        {
            const auto* base = actor.get<ESM4::Npc>()->mBase;
            if (base && base->mIsTES4)
                return base->mFormKey;
        }
        else if (!actor.isEmpty() && actor.getType() == ESM::REC_CREA4)
        {
            const auto* base = actor.get<ESM4::Creature>()->mBase;
            if (base && base->mAttackReach)
                return base->mFormKey;
        }
        return {};
    }

    std::optional<ESM4::ActorDrawState> World::Game::captureActorDrawState(const World& gameWorld, const Ptr& actor)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !MWMechanics::combatService(gameWorld))
            return std::nullopt;
        const auto base = nativeActorBase(actor);
        if (base.isNull())
            return std::nullopt;
        const auto key = actor.getCellRef().getFormKey();
        const auto* values = MWMechanics::combatService(gameWorld)->findActorValues(key);
        const auto* life = MWMechanics::combatService(gameWorld)->findActorLife(key);
        if (!values || !life)
            return std::nullopt; // Do not create resource authority during a pose read.
        if (values->mOwner != ESM4::ActorValueOwner::NonPlayer || values->mBase != base || life->mBase != base)
            throw std::invalid_argument("native actor draw capture has conflicting ownership");
        const auto* npc = gameWorld.mStore.search<ESM4::Npc>(base);
        const auto* creature = gameWorld.mStore.search<ESM4::Creature>(base);
        if ((npc != nullptr) == (creature != nullptr)
            || (npc && (!npc->mIsTES4 || actor.getType() != ESM::REC_NPC_4))
            || (creature && (!creature->mAttackReach || actor.getType() != ESM::REC_CREA4)))
            throw std::invalid_argument("native actor draw capture has an invalid winning class/base");
        switch (actor.getClass().getCreatureStats(actor).getDrawState())
        {
            case MWMechanics::DrawState::Nothing: return ESM4::ActorDrawState::Nothing;
            case MWMechanics::DrawState::Weapon: return ESM4::ActorDrawState::Weapon;
            case MWMechanics::DrawState::Spell: return ESM4::ActorDrawState::Spell;
        }
        throw std::invalid_argument("native actor draw capture has an invalid view state");
    }

    std::optional<ESM4::RuntimeInventoryItem> OblivionInventory::captureStack(const ESMStore& store,
        const ESM::FormKeyResolver& resolver, const Ptr& itemPtr, InventoryStore* equipment)
    {
        if (itemPtr.isEmpty())
            return std::nullopt;
        const ESM::RefId nativeId
            = OblivionProfileServices::inventoryItemId(store, itemPtr.getCellRef().getRefId());
        const ESM::FormId* formId = nativeId.getIf<ESM::FormId>();
        const auto generatedKey = OblivionInventory::sharedKey(nativeId);
        if ((!formId && !generatedKey) || itemPtr.getCellRef().getCount() <= 0)
            return std::nullopt;
        ESM4::RuntimeInventoryItem item;
        item.mBase = generatedKey ? *generatedKey : resolver.toFormKey(*formId);
        item.mCount = itemPtr.getCellRef().getCount();
        item.mNegativeCount = itemPtr.getCellRef().getCount(false) < 0;
        if (const auto definition = OblivionProfileServices::itemDefinition(store, nativeId))
        {
            item.mCondition = definition->mMaxCondition < 0 ? Oblivion::NoItemCondition
                : itemPtr.getCellRef().getItemCondition(static_cast<float>(definition->mMaxCondition));
            item.mCharge = definition->mMaxCharge < 0.f ? Oblivion::NoItemCharge
                : itemPtr.getCellRef().getEnchantmentCharge() < 0.f ? definition->mMaxCharge
                                                                   : itemPtr.getCellRef().getEnchantmentCharge();
            try
            {
                item.mRemainingUsageTime = definition->mMaxUsageTime < 0.f ? Oblivion::NoUsageTime
                    : itemPtr.getClass().getRemainingUsageTime(itemPtr);
            }
            catch (const std::exception& error)
            {
                throw std::runtime_error("remaining usage time for item " + item.mBase.serialize()
                    + ": " + std::string(error.what()));
            }
            if (equipment && equipment->isEquipped(itemPtr))
                item.mEquippedSlots = getNativeEquippedSlots(*equipment, itemPtr, *definition);
        }
        if (generatedKey)
        {
            const auto& itemClass = itemPtr.getClass();
            ContainerStore::getType(itemPtr);
            item.mCondition = itemClass.hasItemHealth(itemPtr)
                ? itemPtr.getCellRef().getItemCondition(static_cast<float>(itemClass.getItemMaxHealth(itemPtr)))
                : Oblivion::NoItemCondition;
            item.mCharge = itemPtr.getCellRef().getEnchantmentCharge();
            item.mRemainingUsageTime = itemClass.getRemainingUsageTime(itemPtr);
            if (equipment && equipment->isEquipped(itemPtr))
                for (int slot = 0; slot != InventoryStore::Slots; ++slot)
                {
                    const auto equipped = equipment->getSlot(slot);
                    if (equipped != equipment->end() && *equipped == itemPtr)
                    {
                        item.mEquippedSlots = OblivionInventory::slotMask(
                            slot, itemPtr.getType() == ESM::REC_LIGH);
                        break;
                    }
                }
        }
        const ESM::RefId itemOwner = itemPtr.getCellRef().getOwner();
        if (const ESM::FormId* ownerId = itemOwner.getIf<ESM::FormId>())
            item.mOwner = resolver.toFormKey(*ownerId);
        item.mExtraScale = itemPtr.getCellRef().getNativeItemScale();
        item.mBoundSource = itemPtr.getCellRef().getNativeBoundSource();
        item.mScriptOwner = itemPtr.getCellRef().getNativeScriptOwner();
        item.mWeaponPoison = itemPtr.getCellRef().getNativeWeaponPoison();
        item.mSoulLevel = itemPtr.getCellRef().getNativeSoulLevel();
        OblivionProfileServices::validateCapturedSoul(store, itemPtr.getCellRef().getRefId(), item.mSoulLevel);
        item.mOwnershipRank = itemPtr.getCellRef().getNativeOwnershipRank();
        item.mOwnershipGlobal = OblivionProfileServices::captureOwnershipGlobal(
            store, resolver, itemPtr.getCellRef());
        return item;
    }

    std::vector<ESM4::RuntimeInventoryItem> World::Game::captureInventory(const World& gameWorld, const Ptr& owner)
    {
        std::vector<ESM4::RuntimeInventoryItem> result;
        const ESM::FormKey ownerKey = owner.isEmpty() ? ESM::FormKey{} : owner.getCellRef().getFormKey();
        try
        {
            if (owner.isEmpty())
                return result;
            if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion)
                return result;
            const bool player = gameWorld.mPlayer && owner == gameWorld.mPlayer->getPlayer();
            const unsigned ownerType = owner.getClass().getType();
            const bool container = ownerType == ESM::REC_CONT4;
            if (container ? !owner.getRefData().getCustomData()
                          : (!player && ownerType != ESM::REC_NPC_4 && ownerType != ESM::REC_CREA4))
                return result;
            // Hotkeys have no shared-store field. Join the existing Player
            // assignment once per base, just as full world capture does.
            std::map<ESM::FormKey, std::int8_t> previousHotkeys;
            if (player && activeSnapshot(gameWorld))
                for (const auto& item : activeSnapshot(gameWorld)->mPlayer.mInventory)
                    if (item.mHotkey >= 0)
                        previousHotkeys.emplace(item.mBase, item.mHotkey);
            const ESM::FormKeyResolver inventoryResolver(gameWorld.mContentFiles);
            ContainerStore& inventory = owner.getClass().getContainerStore(owner);
            auto* equipment = container ? nullptr : &owner.getClass().getInventoryStore(owner);
            for (ContainerStoreIterator iterator = inventory.begin(); iterator != inventory.end(); ++iterator)
            {
                const Ptr itemPtr = *iterator;
                auto stack = OblivionInventory::captureStack(gameWorld.mStore, inventoryResolver, itemPtr, equipment);
                if (!stack)
                    continue;
                auto& item = *stack;
                if (const auto previous = previousHotkeys.find(item.mBase);
                    !item.mBoundSource && previous != previousHotkeys.end())
                {
                    item.mHotkey = previous->second;
                    previousHotkeys.erase(previous);
                }
                if (!ESM4::addInventoryItem(result, std::move(item)))
                    throw std::runtime_error("Invalid native inventory metadata during capture");
            }
            return result;
        }
        catch (const std::exception& error)
        {
            throw std::runtime_error("TES4 runtime-state inventory " + ownerKey.serialize()
                + " capture failed: " + std::string(error.what()));
        }
    }

    ESM4::RuntimeReferenceState World::Game::captureLiveReference(const World& gameWorld, const ConstPtr& ptr,
        const ESM::FormKeyResolver& resolver, const ESM4::RuntimeReferenceState* previous)
    {
        if (ptr.isEmpty() || !ptr.isInCell())
            throw std::invalid_argument("Native TES4 reference capture requires a placed object");
        const ESM::FormKey key = ptr.getCellRef().getFormKey();
        const Ptr mutablePtr(const_cast<LiveCellRefBase*>(ptr.mRef),
            const_cast<CellStore*>(ptr.mCell));
        const ESM::RefId baseRefId = ptr.getCellRef().getRefId();
        const ESM::FormId* baseId = baseRefId.getIf<ESM::FormId>();
        const ESM::FormId* cellId = ptr.getCell()->getCell()->getId().getIf<ESM::FormId>();
        if (baseId == nullptr || cellId == nullptr)
            throw std::runtime_error("Native TES4 reference has no FormId base or cell identity");

        ESM4::RuntimeReferenceState reference;
        reference.mKey = key;
        reference.mBase = resolver.toFormKey(*baseId);
        reference.mCell = resolver.toFormKey(*cellId);
        reference.mEnabled = ptr.getRefData().isEnabled();
        reference.mDeleted = ptr.mRef->isDeleted();
        reference.mPosition = ptr.getRefData().getPosition();
        const ESM::RefId ownerId = ptr.getCellRef().getOwner();
        if (const ESM::FormId* owner = ownerId.getIf<ESM::FormId>())
            reference.mOwner = resolver.toFormKey(*owner);
        reference.mDropRelations = ptr.getCellRef().getNativeDropRelations();
        reference.mOwnershipRank = ptr.getCellRef().getNativeOwnershipRank();
        reference.mOwnershipGlobal = OblivionProfileServices::captureOwnershipGlobal(
            gameWorld.mStore, resolver, ptr.getCellRef());
        const unsigned type = ptr.getClass().getType();
        const bool actorReference = type == ESM::REC_NPC_4 || type == ESM::REC_CREA4;
        if (!actorReference)
        {
            reference.mWeaponPoison = ptr.getCellRef().getNativeWeaponPoison();
            reference.mSoulLevel = ptr.getCellRef().getNativeSoulLevel();
            reference.mItemCondition = ptr.getCellRef().getNativeItemCondition();
            const float charge = ptr.getCellRef().getEnchantmentCharge();
            if (charge >= 0.f) reference.mItemCharge = charge;
            try
            {
                reference.mLockLevel = ptr.getCellRef().getLockLevel();
            }
            catch (const std::logic_error&)
            {
                reference.mLockLevel = 0;
            }
        }

        // ONAM supplies an initial final pose, not an activation or unlock.
        // Persist it through the same owner as subsequent script animations.
        const auto seedDoorPose = [&] {
            if (type != ESM::REC_DOOR4
                || reference.mCustomState.contains("obscript.animation_group")) return;
            const auto& poses = ptr.getRefData().getAnimationState().mScriptedAnims;
            if (poses.empty()) return;
            const auto& pose = poses.front();
            reference.mCustomState["obscript.animation_group"] = pose.mGroup;
            reference.mCustomState["obscript.animation_mode"] = std::int64_t(1);
            reference.mCustomState["obscript.animation_playing"] = false;
            reference.mCustomState["obscript.animation_scripted"] = true;
            reference.mCustomState["obscript.animation_progress"] = double(pose.mTime);
            reference.mCustomState["obscript.animation_loop_count"] = std::int64_t(pose.mLoopCount);
            reference.mCustomState["obscript.animation_absolute"] = pose.mAbsolute;
        };
        seedDoorPose();
        if (previous)
        {
            reference.mInventory = previous->mInventory;
            reference.mCustomState = previous->mCustomState;
            seedDoorPose();
            reference.mActorDrawState = previous->mActorDrawState;

            // Scripted non-looping animations retain their final
            // visual pose after playback, but the renderer's live
            // controller is rebuilt when a TES4 save is loaded.
            // Mirror its persisted queue position into the native
            // FormKey-keyed state so that embedded-NIF animations
            // restore through the ordinary object path as well.
            const auto group = reference.mCustomState.find("obscript.animation_group");
            const auto scripted = reference.mCustomState.find("obscript.animation_scripted");
            bool isScripted = true;
            if (scripted != reference.mCustomState.end())
            {
                const auto* value = std::get_if<bool>(&scripted->second);
                if (value == nullptr)
                    throw std::runtime_error("TES4 runtime-state animation scripted flag has the wrong type: "
                        + reference.mKey.serialize());
                isScripted = *value;
            }
            if (group != reference.mCustomState.end() && isScripted)
            {
                if (const auto* name = std::get_if<std::string>(&group->second))
                {
                    const ESM::AnimationState& animationState
                        = ptr.getRefData().getAnimationState();
                    const auto animation = std::find_if(animationState.mScriptedAnims.begin(),
                        animationState.mScriptedAnims.end(), [&](const auto& value) {
                            return Misc::StringUtils::ciEqual(value.mGroup, *name);
                        });
                    if (animation != animationState.mScriptedAnims.end())
                    {
                        reference.mCustomState["obscript.animation_progress"]
                            = static_cast<double>(animation->mTime);
                        reference.mCustomState["obscript.animation_loop_count"]
                            = static_cast<std::int64_t>(std::min<std::uint64_t>(animation->mLoopCount,
                                std::numeric_limits<std::int64_t>::max()));
                        reference.mCustomState["obscript.animation_absolute"] = animation->mAbsolute;
                    }
                    else if (const auto playing
                        = reference.mCustomState.find("obscript.animation_playing");
                        playing != reference.mCustomState.end()
                        && std::get_if<bool>(&playing->second) != nullptr
                        && *std::get_if<bool>(&playing->second))
                    {
                        // A completed scripted non-looping group
                        // stays posed at its stop key even though
                        // there is no longer a live playback clock.
                        reference.mCustomState["obscript.animation_progress"] = 1.0;
                        reference.mCustomState["obscript.animation_playing"] = false;
                    }
                }
            }
        }
        else
        {
            switch (type)
            {
                case ESM::REC_CONT4:
                    reference.mInventory = OblivionProfileServices::authoredInventory(
                        gameWorld.mStore, resolver, ptr.get<ESM4::Container>()->mBase->mInventory, false);
                    break;
                case ESM::REC_CREA4:
                    reference.mInventory = OblivionProfileServices::authoredInventory(
                        gameWorld.mStore, resolver, ptr.get<ESM4::Creature>()->mBase->mInventory, true);
                    break;
                case ESM::REC_NPC_4:
                    reference.mInventory = OblivionProfileServices::authoredInventory(
                        gameWorld.mStore, resolver, ptr.get<ESM4::Npc>()->mBase->mInventory, true);
                    break;
                default:
                    break;
            }
        }
        if (actorReference)
        {
            reference.mInventory = MWWorld::Game::captureInventory(gameWorld, mutablePtr);
            reference.mActorDrawState = MWWorld::Game::captureActorDrawState(gameWorld, mutablePtr);
        }
        else if (ptr.getType() == ESM::REC_CONT4 && ptr.getRefData().getCustomData())
            reference.mInventory = MWWorld::Game::captureInventory(gameWorld, mutablePtr);
        reference.mCustomState["count"]
            = static_cast<std::int64_t>(ptr.getCellRef().getCount(false));
        reference.mCustomState["scale"] = static_cast<double>(ptr.getCellRef().getScale());
        reference.mCustomState["record_type"]
            = static_cast<std::int64_t>(ptr.getClass().getType());
        if (type == ESM::REC_DOOR4 && !ptr.getCellRef().getTeleport())
        {
            const auto motion = ptr.getClass().getDoorState(ptr);
            // An explicit idle distinguishes a changed default from a pending transition.
            if (motion != DoorState::Idle || reference.mCustomState.contains("obscript.door_default_open"))
                reference.mCustomState[doorMotionKey] = static_cast<std::int64_t>(motion);
            else
                reference.mCustomState.erase(doorMotionKey);
        }
        if (type == ESM::REC_LIGH4)
        {
            reference.mCustomState.erase(std::string(lightUsageKey));
            const auto& light = ptr.get<ESM4::Light>()->mBase->mData;
            const float remaining = ptr.getClass().getRemainingUsageTime(ptr);
            if (remaining >= 0 && remaining != float(light.time))
            {
                reference.mCustomState[std::string(lightUsageKey)] = double(remaining);
                savedNativeLightUsageTime(gameWorld.mStore, reference);
            }
        }
        const auto pendingDoorLock = reference.mCustomState.find("native.package.lock_projection_pending");
        if (type == ESM::REC_DOOR4 && previous && pendingDoorLock != reference.mCustomState.end()
            && std::get<bool>(pendingDoorLock->second))
        {
            // Save capture can visit a CellStore before its door is registered and receives the pending lock.
            reference.mLockLevel = previous->mLockLevel;
        }
        else if (!actorReference)
        {
            try
            {
                reference.mCustomState["locked"] = ptr.getCellRef().isLocked();
            }
            catch (const std::logic_error&)
            {
                // Some projected references do not have lock state.
            }
        }
        return reference;
    }

    ESM4::RuntimeState World::Game::captureRuntimeState(const World& gameWorld)
    {
        if (!gameWorld.mRuntime)
            throw std::runtime_error("No native runtime to capture");
        return gameWorld.captureSessionState();
    }

    void World::ensureActiveSnapshot()
    {
        if (!activeSnapshot(*this))
        {
            auto snapshot = std::make_unique<ESM4::RuntimeState>(MWWorld::Game::captureRuntimeState(*this));
            runtimeStorage()->mSnapshots.mActive = std::move(snapshot);
        }
    }

    const ESM4::RuntimeReferenceState* World::Game::findSavedReference(const World& gameWorld, const ESM::FormKey& key)
    {
        if (!activeSnapshot(gameWorld)) return nullptr;
        const auto& references = activeSnapshot(gameWorld)->mReferences;
        if (const auto* packages = MWMechanics::packageService(gameWorld))
            if (const auto* index = packages->lowProcessReferenceIndex(); index && index->matches(references))
                return index->find(key);
        return gameWorld.mRuntime->mStorage->mReferenceLookup.find(references, key);
    }

    ESM4::RuntimeReferenceState* World::Game::findSavedReference(World& gameWorld, const ESM::FormKey& key)
    {
        return const_cast<ESM4::RuntimeReferenceState*>(MWWorld::Game::findSavedReference(std::as_const(gameWorld), key));
    }

    std::optional<ESM::FormKey> World::Game::getReferenceBaseKey(const World& gameWorld, const ESM::FormKey& reference)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion)
            return std::nullopt;
        const auto key = ESM4::runtimeReferenceKey(reference);
        if (key.isNull())
            return std::nullopt;
        if (key == ESM::FormKey::dynamic("player", 1))
        {
            if (!gameWorld.mPlayer || gameWorld.getPlayerConstPtr().isEmpty())
                return std::nullopt;
            // Use the authored NPC that supplies profile construction (000007
            // in Oblivion.esm), not the mutable mechanics proxy's save key.
            const auto authored = gameWorld.mStore.findEsm4FormKey("Player");
            return authored && gameWorld.mStore.search<ESM4::Npc>(*authored) ? authored : std::nullopt;
        }
        const auto base = [&gameWorld](const auto& placed) {
            return placed.mBaseKey.isNull()
                ? ESM::FormKeyResolver(gameWorld.mContentFiles).toFormKey(placed.mBaseObj) : placed.mBaseKey;
        };
        Ptr resident;
        if (key.isDynamic())
            resident = gameWorld.mWorldModel.getDynamicNativePtr(key);
        else if (const auto id = ESM::FormKeyResolver(gameWorld.mContentFiles).toFormId(key))
            resident = gameWorld.mWorldModel.getPtr(*id);
        if (!resident.isEmpty())
        {
            if (const auto* actor = resident.getCellRef().getNativeActor())
                return base(*actor);
            if (const auto* object = resident.getCellRef().getNativeReference())
                return base(*object);
        }
        if (const auto* saved = MWWorld::Game::findSavedReference(gameWorld, key)) return saved->mBase;
        if (const auto* actor = gameWorld.mStore.search<ESM4::ActorCharacter>(key))
            return base(*actor);
        if (const auto* creature = gameWorld.mStore.search<ESM4::ActorCreature>(key))
            return base(*creature);
        if (const auto* object = gameWorld.mStore.search<ESM4::Reference>(key))
            return base(*object);
        return std::nullopt;
    }

    std::optional<bool> World::Game::hasBaseCombatPackage(const World& gameWorld, const ESM::FormKey& actor)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion) return std::nullopt;
        const auto key = ESM4::runtimeReferenceKey(actor);
        if (key != ESM::FormKey::dynamic("player", 1))
        {
            const auto base = MWWorld::Game::getReferenceBaseKey(gameWorld, key);
            if (!base || (!gameWorld.mStore.search<ESM4::Npc>(*base) && !gameWorld.mStore.search<ESM4::Creature>(*base))) return false;
        }
        return activeSnapshot(gameWorld) && activeSnapshot(gameWorld)->mCombatControllers.contains(key);
    }

    std::optional<bool> World::Game::hasCombatController(const World& gameWorld, const ESM::FormKey& actor)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion) return std::nullopt;
        if (ESM4::runtimeReferenceKey(actor) == ESM::FormKey::dynamic("player", 1))
            return false; // The player never exposes a hidden base package here.
        return MWWorld::Game::hasBaseCombatPackage(gameWorld, actor);
    }

    std::vector<ESM4::ActorFaction> World::Game::getActorFactions(const World& gameWorld, const ESM::FormKey& base)
    {
        std::vector<ESM4::ActorFaction> result;
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion) return result;
        const std::vector<ESM4::RuntimeActorFaction>* factions = nullptr;
        if (pendingSnapshot(gameWorld))
        {
            const auto& bases = pendingSnapshot(gameWorld)->mNativeActorBases;
            const auto found = std::ranges::find(bases, base, &ESM4::RuntimeActorBaseOverride::mBase);
            if (found != bases.end() && found->mFactions) factions = &*found->mFactions;
        }
        else if (MWMechanics::combatService(gameWorld)) factions = MWMechanics::combatService(gameWorld)->getBaseFactions(base);
        if (factions)
        {
            ESM::FormKeyResolver resolver(gameWorld.mContentFiles);
            for (const auto& membership : *factions)
            {
                const auto id = resolver.toFormId(membership.mFaction);
                if (!id) throw std::runtime_error("Saved native faction has no content identity");
                result.push_back({id->toUint32(), membership.mRank, 0, 0, 0});
            }
            return result;
        }
        const auto* npc = gameWorld.mStore.search<ESM4::Npc>(base);
        const auto* creature = gameWorld.mStore.search<ESM4::Creature>(base);
        const auto authored = npc ? std::span<const ESM4::ActorFaction>(npc->mFactions)
            : creature ? std::span<const ESM4::ActorFaction>(creature->mFactions)
                       : std::span<const ESM4::ActorFaction>{};
        // Native SNAM construction uses the same list setter as the command:
        // insert at head, update in place, remove existing entries at rank -1.
        for (const auto& entry : authored)
        {
            if (ESM::FormId::fromUint32(entry.faction).isZeroOrUnset()) continue;
            const auto found = std::ranges::find(result, entry.faction, &ESM4::ActorFaction::faction);
            if (found == result.end()) result.insert(result.begin(), entry);
            else if (entry.rank == ESM4::NoFactionRank) result.erase(found);
            else found->rank = entry.rank;
        }
        return result;
    }

    std::int8_t World::Game::getFactionRank(const World& gameWorld, const ESM::FormKey& actor, const ESM::FormKey& faction)
    {
        const auto base = MWWorld::Game::getReferenceBaseKey(gameWorld, actor);
        const auto id = ESM::FormKeyResolver(gameWorld.mContentFiles).toFormId(faction);
        if (!base || !id || !gameWorld.mStore.search<ESM4::Faction>(faction)) return ESM4::NoFactionRank;
        if (ESM4::runtimeReferenceKey(actor) == ESM::FormKey::dynamic("player", 1)
            && (MWWorld::Game::getPlayerFactionFlags(gameWorld, faction).value_or(0)
                & static_cast<std::uint8_t>(ESM4::FactionFlag::PlayerExpelled)))
            return ESM4::NoFactionRank;
        const auto entries = MWWorld::Game::getReferenceFactions(gameWorld, actor);
        const auto found = std::ranges::find(entries, id->toUint32(), &ESM4::ActorFaction::faction);
        return found == entries.end() ? ESM4::NoFactionRank : found->rank;
    }

    bool World::Game::isInFaction(const World& gameWorld, const ESM::FormKey& actor, const ESM::FormKey& faction)
    {
        const auto* definition = gameWorld.mStore.search<ESM4::Faction>(faction);
        const auto member = ESM4::runtimeReferenceKey(actor);
        const auto id = ESM::FormKeyResolver(gameWorld.mContentFiles).toFormId(faction);
        if (!definition || !id || !MWWorld::Game::getReferenceBaseKey(gameWorld, member))
            return false;
        const auto entries = MWWorld::Game::getReferenceFactions(gameWorld, member);
        const bool player = member == ESM::FormKey::dynamic("player", 1);
        const auto flags = player ? MWWorld::Game::getPlayerFactionFlags(gameWorld, faction) : definition->mFactionFlags;
        return ESM4::factionMembership(entries, {}, id->toUint32(), player, flags.value_or(0));
    }

    std::optional<bool> World::Game::getEssentialOverride(const World& gameWorld, const ESM::FormKey& base)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion) return std::nullopt;
        // During load, absent incoming flags must fall back to content rather
        // than leaking a flag from the outgoing simulation.
        if (pendingSnapshot(gameWorld))
        {
            const auto& bases = pendingSnapshot(gameWorld)->mNativeActorBases;
            const auto found = std::ranges::find(bases, base, &ESM4::RuntimeActorBaseOverride::mBase);
            return found == bases.end() ? std::nullopt : found->mEssential;
        }
        return MWMechanics::combatService(gameWorld) ? MWMechanics::combatService(gameWorld)->getBaseEssential(base) : std::nullopt;
    }

    std::vector<ESM::FormKey> World::Game::getPlayerKnownSpells(const World& gameWorld)
    {
        const auto player = gameWorld.getPlayerConstPtr();
        if (player.isEmpty())
            return {};
        auto spells = resolveOblivionPlayerSpellInputs(gameWorld.mStore, player.get<ESM::NPC>()->mBase->mRace,
            gameWorld.mPlayer->getBirthSign()).mDeclaredSpells;
        if (activeSnapshot(gameWorld))
            for (const auto& [spell, known] : activeSnapshot(gameWorld)->mPlayerSpellOverrides)
            {
                if (!known)
                    std::erase(spells, spell);
                else if (std::ranges::find(spells, spell) == spells.end())
                    spells.push_back(spell);
            }
        return spells;
    }

    ESM4::RuntimeReferenceState* World::Game::adoptActorLife(World& gameWorld, const Ptr& actor)
    {
        const bool player = actor == gameWorld.getPlayerPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto* values = MWMechanics::combatService(gameWorld)->findActorValues(key);
        if (!values)
            throw std::invalid_argument("native lifecycle requires registered actor values");
        // Adopt a legacy marker only when this actor first enters a native
        // writer. Older saves without lifecycle state remain loadable.
        ESM4::RuntimeReferenceState* reference = nullptr;
        if (activeSnapshot(gameWorld))
            for (auto& saved : activeSnapshot(gameWorld)->mReferences)
                if (saved.mKey == key)
                {
                    reference = &saved;
                    break;
                }
        if (!MWMechanics::combatService(gameWorld)->findActorLife(key))
        {
            ESM4::RuntimeActorLife life;
            life.mActor = key;
            life.mBase = values->mBase;
            life.mPhase = actor.getClass().getCreatureStats(actor).isDead()
                ? ESM4::ActorLifePhase::Dead : ESM4::ActorLifePhase::Alive;
            if (reference)
                if (const auto marker = reference->mCustomState.find("obscript.dead");
                    marker != reference->mCustomState.end())
                {
                    const auto* dead = std::get_if<bool>(&marker->second);
                    if (!dead)
                        throw std::invalid_argument("invalid legacy native death marker");
                    life.mPhase = *dead ? ESM4::ActorLifePhase::Dead : ESM4::ActorLifePhase::Alive;
                }
            if (player)
                MWMechanics::combatService(gameWorld)->publishPlayerLife(*gameWorld.mPlayer, std::move(life));
            else
                MWMechanics::combatService(gameWorld)->publishNonPlayerLife(actor, std::move(life));
        }
        return reference;
    }

    bool World::Game::executeActorValueCommand(World& gameWorld, const Ptr& actor, std::uint8_t value,
        ESM4::ActorValueCommand command, ESM4::ActorValueCommandSource source, std::int32_t requested)
    {
        if (!MWMechanics::combatService(gameWorld) || actor.isEmpty())
            return false;
        const bool player = actor == gameWorld.getPlayerPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto* values = MWMechanics::combatService(gameWorld)->findActorValues(key);
        if (!values)
            return false;
        const auto playerSettings = resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore);
        const bool essential = actor.getClass().isEssential(actor);
        const auto recoverySettings = value == ESM4::AV::Health && essential
            ? resolveOblivionEssentialRecoverySettings(gameWorld.mStore) : ESM4::EssentialRecoverySettings{};
        std::vector<Ptr> residents;
        if (!player && command == ESM4::ActorValueCommand::Set)
        {
            for (const auto& resident : gameWorld.mWorldModel.getResidentPtrs())
            {
                if (resident.isEmpty() || resident == gameWorld.getPlayerPtr())
                    continue;
                const auto* native = MWMechanics::combatService(gameWorld)->findActorValues(resident.getCellRef().getFormKey());
                if (native && native->mBase == values->mBase)
                    residents.push_back(resident);
            }
            if (std::find(residents.begin(), residents.end(), actor) == residents.end())
                residents.push_back(actor);
        }
        auto adoption = MWMechanics::combatService(gameWorld)->guardLifeAdoption(actor, player ? gameWorld.mPlayer.get() : nullptr);
        auto* reference = MWWorld::Game::adoptActorLife(gameWorld, actor);
        const auto deadMarker = findLegacyDeathMarker(reference);
        const ESM4::ActorValueCommandPolicy policy{
            player && gameWorld.getGodModeState(), MWMechanics::OblivionCombatService::canSpendFatigue(actor)};
        if (player)
            MWMechanics::combatService(gameWorld)->executePlayerValueCommand(*gameWorld.mPlayer, value, command, source, requested, policy,
                playerSettings, essential, recoverySettings);
        else
            MWMechanics::combatService(gameWorld)->executeNonPlayerValueCommand(actor, value, command, source, requested, policy,
                residents, essential, recoverySettings);
        if (deadMarker)
            reference->mCustomState.erase(*deadMarker);
        adoption.commit();
        return true;
    }

    std::optional<bool> World::Game::isInCombatWith(const World& gameWorld, const Ptr& actor, const Ptr& opponent)
    {
        if (!MWMechanics::combatService(gameWorld))
            return std::nullopt;
        if (actor.isEmpty() || opponent.isEmpty())
            return false;
        const auto key = [&](const Ptr& ptr) {
            return ptr == gameWorld.mPlayer->getPlayer() ? ESM::FormKey::dynamic("player", 1)
                : ESM4::runtimeReferenceKey(ptr.getCellRef().getFormKey());
        };
        return MWMechanics::combatService(gameWorld)->isInCombatWith(key(actor), key(opponent));
    }

    bool World::Game::dispatchActivation(World& gameWorld, const Ptr& ptr, const Ptr& actor)
    {
        return gameWorld.mGameProfile == ESM::GameProfile::Oblivion && MWWorld::scriptHost(gameWorld)
            && MWWorld::scriptHost(gameWorld)->dispatchActivation(ptr, actor);
    }

    void World::Game::activateReferenceDefault(World& gameWorld, const Ptr& ptr, const Ptr& actor)
    {
        const bool previous = gameWorld.runtimeStorage()->mOblivionDefaultActivation;
        gameWorld.runtimeStorage()->mOblivionDefaultActivation = true;
        try
        {
            std::unique_ptr<Action> action = ptr.getClass().activate(ptr, actor);
            gameWorld.runtimeStorage()->mOblivionDefaultActivation = previous;
            if (action)
                action->execute(actor, true);
        }
        catch (...)
        {
            gameWorld.runtimeStorage()->mOblivionDefaultActivation = previous;
            throw;
        }
    }

    void World::Game::getMerchantContainers(World& world, const ConstPtr& merchant, std::vector<Ptr>& out)
    {
        const Ptr chest = getMerchantContainer(world, merchant);
        if (chest.isEmpty())
            return;
        // XMRC remains the destination for player sales. Additional stock can
        // be authored as a vendor chest or enabled and assigned by a script.
        out.push_back(chest);
        if (chest.isInCell())
            chest.getCell()->forEachType<ESM4::Container>([&](const Ptr& other) {
                if (other == chest || !other.getRefData().isEnabled() || other.mRef->isDeleted()
                    || other.getCellRef().getOwner() != merchant.getCellRef().getRefId())
                    return true;
                const auto* placed = world.mStore.search<ESM4::Reference>(other.getCellRef().getFormKey());
                if (!placed)
                    return true;
                const auto& editorId = other.get<ESM4::Container>()->mBase->mEditorId;
                const bool authoredStock = (placed->mFlags & ESM4::Rec_Persistent)
                    && (Misc::StringUtils::ciStartsWith(editorId, "Vendor")
                        || Misc::StringUtils::ciStartsWith(editorId, "ChestVendor"));
                if (authoredStock || placed->mOwner != merchant.get<ESM4::Npc>()->mBase->mId)
                    out.push_back(other);
                return true;
            });
    }

    Ptr World::Game::getMerchantContainer(World& gameWorld, const ConstPtr& merchant)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || merchant.isEmpty()
            || merchant.getType() != ESM::REC_NPC_4)
            return {};
        const auto* placement = gameWorld.mStore.get<ESM4::ActorCharacter>().search(merchant.getCellRef().getFormKey());
        if (!placement || placement->mBaseKey != merchant.get<ESM4::Npc>()->mBase->mFormKey
            || placement->mMerchantContainerKey.isNull())
            return {};
        const auto id = ESM::FormKeyResolver(gameWorld.mContentFiles).toFormId(placement->mMerchantContainerKey);
        if (!id) return {};
        Ptr chest = gameWorld.mWorldModel.getResidentPtr(*id);
        if (chest.isEmpty())
        {
            // A merchant can work in another cell. Load the linked chest's
            // cell store without activating the scene. For persistent
            // exteriors the reference store has resolved the physical cell
            // in mParent, which can differ from the original group.
            const auto* stock = gameWorld.mStore.search<ESM4::Reference>(placement->mMerchantContainerKey);
            if (!stock || (stock->mFlags & ESM4::Rec_Deleted) || !gameWorld.mStore.search<ESM4::Container>(stock->mBaseKey)
                || !gameWorld.mWorldModel.findCell(stock->mParent))
                return {};
            chest = gameWorld.mWorldModel.getResidentPtr(*id);
        }
        if (chest.isEmpty() || chest.getType() != ESM::REC_CONT4 || chest.mRef->isDeleted()
            || chest.getCellRef().getFormKey() != placement->mMerchantContainerKey)
            return {};
        // An explicit XMRC can point to a chest with no XOWN. Never use a
        // different owner's stock, or an owned chest whose owner was cleared.
        const auto owner = chest.getCellRef().getOwner();
        if (owner != merchant.getCellRef().getRefId())
        {
            const auto* placed = gameWorld.mStore.search<ESM4::Reference>(placement->mMerchantContainerKey);
            if (!owner.empty() || !placed || !placed->mOwner.isZeroOrUnset())
                return {};
        }
        return chest;
    }
}
