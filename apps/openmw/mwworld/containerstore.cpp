#include "containerstore.hpp"
#include "inventorystore.hpp"

#include <cassert>
#include <limits>
#include <stdexcept>
#include <type_traits>

#include <components/debug/debuglog.hpp>
#include <components/esm3/inventorystate.hpp>
#include <components/esm3/loadench.hpp>
#include <components/esm3/loadlevlist.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <components/misc/strings/lower.hpp>
#include <components/sceneutil/positionattitudetransform.hpp>

#include "../mwbase/environment.hpp"
#include "../mwbase/windowmanager.hpp"
#include "../mwbase/world.hpp"

#include "../mwmechanics/levelledlist.hpp"
#include "../mwmechanics/recharge.hpp"
#include "../mwmechanics/spellutil.hpp"

#include "class.hpp"
#include "esmstore.hpp"
#include "localscripts.hpp"
#include "manualref.hpp"
#include "oblivioninteraction.hpp"
#include "oblivionprofileservices.hpp"
#include "player.hpp"
#include "preparedinitialinventory.hpp"
#include "refdata.hpp"
#include "worldmodel.hpp"
#include "worldimp.hpp"

namespace
{
    void addScripts(MWWorld::ContainerStore& store, MWWorld::CellStore* cell)
    {
        auto& scripts = MWBase::Environment::get().getWorld()->getLocalScripts();
        for (const auto&& ptr : store)
        {
            const auto& script = ptr.getClass().getScript(ptr);
            if (!script.empty())
            {
                MWWorld::Ptr item = ptr;
                item.mCell = cell;
                scripts.add(script, item);
            }
        }
    }

    template <typename T>
    float getTotalWeight(const MWWorld::CellRefList<T>& cellRefList)
    {
        float sum = 0;

        for (const MWWorld::LiveCellRef<T>& liveCellRef : cellRefList.mList)
        {
            if (const int count = liveCellRef.mRef.getCount(); count > 0)
                sum += count * liveCellRef.mBase->mData.mWeight;
        }

        return sum;
    }

    template <typename T>
    MWWorld::Ptr searchId(MWWorld::CellRefList<T>& list, const ESM::RefId& id, MWWorld::ContainerStore* store)
    {
        store->resolve();

        for (MWWorld::LiveCellRef<T>& liveCellRef : list.mList)
        {
            if ((liveCellRef.mBase->mId == id) && liveCellRef.mRef.getCount())
            {
                MWWorld::Ptr ptr(&liveCellRef, nullptr);
                ptr.setContainerStore(store);
                return ptr;
            }
        }

        return MWWorld::Ptr();
    }
}

MWWorld::ResolutionListener::~ResolutionListener()
{
    try
    {
        mStore.unresolve();
    }
    catch (const std::exception& e)
    {
        Log(Debug::Error) << "Failed to clear temporary container contents: " << e.what();
    }
}

template <typename T>
MWWorld::ContainerStoreIterator MWWorld::ContainerStore::getState(
    CellRefList<T>& collection, const ESM::ObjectState& state,
    const ESMStore& content, const ESMStore* incoming)
{
    if (!LiveCellRef<T>::checkState(state))
        return ContainerStoreIterator(this); // not valid anymore with current content files -> skip

    const T* record = incoming ? content.searchForRestore<T>(state.mRef.mRefID, *incoming)
                               : content.get<T>().search(state.mRef.mRefID);

    if (!record)
        return ContainerStoreIterator(this);

    LiveCellRef<T> ref(ESM::makeBlankCellRef(), record);
    ref.load(state);
    collection.mList.push_back(std::move(ref));
    auto it = ContainerStoreIterator(this, --collection.mList.end());
    if (incoming)
        mPreparedReadItems[mPreparedReadIndex] = *it;
    else
        MWBase::Environment::get().getWorldModel()->registerPtr(*it);

    return it;
}

void MWWorld::ContainerStore::storeEquipmentState(
    const MWWorld::LiveCellRefBase& ref, size_t index, ESM::InventoryState& inventory) const
{
    if (mSelectedEnchantItem.getType() != -1 && mSelectedEnchantItem->getBase() == &ref)
        inventory.mSelectedEnchantItem = static_cast<uint32_t>(index);
}

void MWWorld::ContainerStore::readEquipmentState(
    const MWWorld::ContainerStoreIterator& iter, size_t index, const ESM::InventoryState& inventory)
{
    if (index == inventory.mSelectedEnchantItem)
        mSelectedEnchantItem = iter;
}

std::ptrdiff_t MWWorld::ContainerStore::index(const ContainerStoreIterator& iter) const
{
    // A count of 0 means the item is being removed/teleported by Lua
    if (iter.getType() == -1 || !iter->getCellRef().getCount())
        return -1;
    return std::distance(cbegin(), ConstContainerStoreIterator(iter));
}

template <typename T>
void MWWorld::ContainerStore::storeState(const LiveCellRef<T>& ref, ESM::ObjectState& state) const
{
    ref.save(state);
}

template <typename T>
void MWWorld::ContainerStore::storeStates(
    const CellRefList<T>& collection, ESM::InventoryState& inventory, size_t& index, bool equipable) const
{
    for (const LiveCellRef<T>& liveCellRef : collection.mList)
    {
        if (liveCellRef.mRef.getCount() == 0)
            continue;
        ESM::ObjectState state;
        storeState(liveCellRef, state);
        if (equipable)
            storeEquipmentState(liveCellRef, index, inventory);
        inventory.mItems.push_back(std::move(state));
        ++index;
    }
}

const ESM::RefId MWWorld::ContainerStore::sGoldId = ESM::RefId::stringRefId("gold_001");

MWWorld::ContainerStore::ContainerStore()
    : mSelectedEnchantItem(end())
{
}

MWWorld::ContainerStore::~ContainerStore() = default;

MWWorld::ContainerStore::ContainerStore(const MWWorld::ContainerStore& store)
    : mListener(store.mListener)
    , mSelectedEnchantItem(end())
    , mLists(store.mLists)
    , mPreparedInitialInventory(store.mPreparedInitialInventory
          ? std::make_unique<PreparedInitialInventory>(*store.mPreparedInitialInventory) : nullptr)
    , mPreparedInitialAutoEquip(store.mPreparedInitialAutoEquip
          ? std::make_unique<PreparedInitialInventory>(*store.mPreparedInitialAutoEquip) : nullptr)
    , mCachedWeight(store.mCachedWeight)
    , mSeed(store.mSeed)
    , mPtr(store.mPtr)
    , mResolutionListener(store.mResolutionListener)
    , mWeightUpToDate(store.mWeightUpToDate)
    , mModified(store.mModified)
    , mResolved(store.mResolved)
    , mRechargingItemsUpToDate(false)
{
    const std::ptrdiff_t distance = store.index(store.mSelectedEnchantItem);
    if (distance != -1)
    {
        mSelectedEnchantItem = begin();
        std::advance(mSelectedEnchantItem, distance);
    }
}

MWWorld::ContainerStore::ContainerStore(MWWorld::ContainerStore&& store)
    : mListener(store.mListener)
    , mSelectedEnchantItem(end())
    , mCachedWeight(store.mCachedWeight)
    , mSeed(store.mSeed)
    , mPtr(store.mPtr)
    , mResolutionListener(std::move(store.mResolutionListener))
    , mWeightUpToDate(store.mWeightUpToDate)
    , mModified(store.mModified)
    , mResolved(store.mResolved)
    , mRechargingItemsUpToDate(false)
{
    const std::ptrdiff_t distance = store.index(store.mSelectedEnchantItem);
    store.mPreparedAdditionIdentity.reset();
    mLists = std::move(store.mLists);
    mPreparedInitialInventory = std::move(store.mPreparedInitialInventory);
    mPreparedInitialAutoEquip = std::move(store.mPreparedInitialAutoEquip);
    if (distance != -1)
    {
        mSelectedEnchantItem = begin();
        std::advance(mSelectedEnchantItem, distance);
    }
}

MWWorld::ContainerStore& MWWorld::ContainerStore::operator=(const ContainerStore& store)
{
    if (this == &store)
        return *this;
    mPreparedAdditionIdentity.reset();
    mListener = store.mListener;
    mLists = store.mLists;
    mPreparedInitialInventory = store.mPreparedInitialInventory
        ? std::make_unique<PreparedInitialInventory>(*store.mPreparedInitialInventory) : nullptr;
    mPreparedInitialAutoEquip = store.mPreparedInitialAutoEquip
        ? std::make_unique<PreparedInitialInventory>(*store.mPreparedInitialAutoEquip) : nullptr;
    mCachedWeight = store.mCachedWeight;
    mSeed = store.mSeed;
    mPtr = store.mPtr;
    mResolutionListener = store.mResolutionListener;
    mWeightUpToDate = store.mWeightUpToDate;
    mModified = store.mModified;
    mResolved = store.mResolved;
    mRechargingItemsUpToDate = false;
    const std::ptrdiff_t distance = store.index(store.mSelectedEnchantItem);
    if (distance != -1)
    {
        mSelectedEnchantItem = begin();
        std::advance(mSelectedEnchantItem, distance);
    }
    else
        mSelectedEnchantItem = end();
    return *this;
}

MWWorld::ContainerStore& MWWorld::ContainerStore::operator=(ContainerStore&& store)
{
    if (this == &store) return *this;
    mPreparedAdditionIdentity.reset();
    store.mPreparedAdditionIdentity.reset();
    const std::ptrdiff_t distance = store.index(store.mSelectedEnchantItem);
    mListener = store.mListener;
    mLists = std::move(store.mLists);
    mPreparedInitialInventory = std::move(store.mPreparedInitialInventory);
    mPreparedInitialAutoEquip = std::move(store.mPreparedInitialAutoEquip);
    mCachedWeight = store.mCachedWeight;
    mSeed = store.mSeed;
    mPtr = store.mPtr;
    mResolutionListener = std::move(store.mResolutionListener);
    mWeightUpToDate = store.mWeightUpToDate;
    mModified = store.mModified;
    mResolved = store.mResolved;
    mRechargingItemsUpToDate = false;
    if (distance != -1)
    {
        mSelectedEnchantItem = begin();
        std::advance(mSelectedEnchantItem, distance);
    }
    else
        mSelectedEnchantItem = end();
    return *this;
}

void MWWorld::ContainerStore::rebindPreparedIterator(ContainerStoreIterator& iterator) noexcept
{
    iterator.mContainer = this;
    iterator.mPtr = {};
}

void MWWorld::ContainerStore::swapPreparedContents(ContainerStore& other) noexcept
{
    if (this == &other)
        return;
    mPreparedAdditionIdentity.reset();
    other.mPreparedAdditionIdentity.reset();
    mPreparedInitialInventory.reset();
    mPreparedInitialAutoEquip.reset();
    other.mPreparedInitialInventory.reset();
    other.mPreparedInitialAutoEquip.reset();
    static_assert(std::is_nothrow_swappable_v<Lists>);
    using std::swap;
    swap(mLists, other.mLists);
    swap(mSelectedEnchantItem, other.mSelectedEnchantItem);
    rebindPreparedIterator(mSelectedEnchantItem);
    other.rebindPreparedIterator(other.mSelectedEnchantItem);
    swap(mCachedWeight, other.mCachedWeight);
    swap(mWeightUpToDate, other.mWeightUpToDate);
    swap(mSeed, other.mSeed);
    swap(mModified, other.mModified);
    swap(mResolved, other.mResolved);
    // Cached recharge iterators refer to the former store. Rebuild them on
    // demand; owner/listener and temporary-resolution bindings stay in place.
    mRechargingItems.clear();
    other.mRechargingItems.clear();
    mRechargingItemsUpToDate = false;
    other.mRechargingItemsUpToDate = false;
}

MWWorld::ConstContainerStoreIterator MWWorld::ContainerStore::cbegin(int mask) const
{
    return ConstContainerStoreIterator(mask, this);
}

MWWorld::ConstContainerStoreIterator MWWorld::ContainerStore::cend() const
{
    return ConstContainerStoreIterator(this);
}

MWWorld::ConstContainerStoreIterator MWWorld::ContainerStore::begin(int mask) const
{
    return cbegin(mask);
}

MWWorld::ConstContainerStoreIterator MWWorld::ContainerStore::end() const
{
    return cend();
}

MWWorld::ContainerStoreIterator MWWorld::ContainerStore::begin(int mask)
{
    return ContainerStoreIterator(mask, this);
}

MWWorld::ContainerStoreIterator MWWorld::ContainerStore::end()
{
    return ContainerStoreIterator(this);
}

int MWWorld::ContainerStore::count(const ESM::RefId& id) const
{
    int total = 0;
    for (const auto&& iter : *this)
        if (iter.getCellRef().getRefId() == id)
            total += iter.getCellRef().getCount();
    return total;
}

void MWWorld::ContainerStore::updateRefNums()
{
    for (const auto& iter : *this)
    {
        iter.getCellRef().unsetRefNum();
        iter.getRefData().setLuaScripts(nullptr);
        MWBase::Environment::get().getWorldModel()->registerPtr(iter);
    }
}

MWWorld::ContainerStoreListener* MWWorld::ContainerStore::getContListener() const
{
    return mListener;
}

void MWWorld::ContainerStore::setContListener(MWWorld::ContainerStoreListener* listener)
{
    mListener = listener;
}

MWWorld::ContainerStoreIterator MWWorld::ContainerStore::unstack(
    const Ptr& ptr, int count, PreparedInitialInventory* prepared)
{
    resolve();
    if (ptr.getCellRef().getCount() <= count)
        return end();
    const int remainder = subtractItems(ptr.getCellRef().getCount(false), count);
    MWWorld::ContainerStoreIterator it = prepared
        ? prepared->takeSplitStack(*this, ptr, remainder) : addNewStack(ptr, remainder);

    MWWorld::Ptr newPtr = *it;
    newPtr.getCellRef().unsetRefNum();
    newPtr.getRefData().setLuaScripts(nullptr);
    if (prepared)
        MWBase::Environment::get().getWorldModel()->registerPreparedPtr(newPtr, prepared->mRegistrations);
    else
        MWBase::Environment::get().getWorldModel()->registerPtr(newPtr);

    const ESM::RefId& script = it->getClass().getScript(*it);
    if (prepared)
        prepared->addSplitScript(*it);
    else if (!script.empty())
        MWBase::Environment::get().getWorld()->getLocalScripts().add(script, *it);

    remove(ptr, ptr.getCellRef().getCount() - count);

    return it;
}

MWWorld::ContainerStoreIterator MWWorld::ContainerStore::restack(const MWWorld::Ptr& item)
{
    resolve();
    MWWorld::ContainerStoreIterator retval = end();
    for (MWWorld::ContainerStoreIterator iter(begin()); iter != end(); ++iter)
    {
        if (item == *iter)
        {
            retval = iter;
            break;
        }
    }

    if (retval == end())
        throw std::runtime_error("item is not from this container");

    for (MWWorld::ContainerStoreIterator iter(begin()); iter != end(); ++iter)
    {
        if (stacks(*iter, item))
        {
            iter->getCellRef().setCount(
                addItems(iter->getCellRef().getCount(false), item.getCellRef().getCount(false)));
            item.getCellRef().setCount(0);
            retval = iter;
            break;
        }
    }
    return retval;
}

bool MWWorld::ContainerStore::stacks(const ConstPtr& ptr1, const ConstPtr& ptr2,
    const std::function<float()>* preparedCharge) const
{
    const MWWorld::Class& cls1 = ptr1.getClass();
    const MWWorld::Class& cls2 = ptr2.getClass();

    if (!(ptr1.getCellRef().getRefId() == ptr2.getCellRef().getRefId()))
        return false;

    // If it has an enchantment, don't stack when some of the charge is already used
    if (!ptr1.getClass().getEnchantment(ptr1).empty())
    {
        const float maxCharge = preparedCharge ? (*preparedCharge)()
            : static_cast<float>(MWMechanics::getEnchantmentCharge(
                *MWBase::Environment::get().getESMStore()->get<ESM::Enchantment>().find(
                    ptr1.getClass().getEnchantment(ptr1))));
        float enchantCharge1
            = ptr1.getCellRef().getEnchantmentCharge() == -1 ? maxCharge : ptr1.getCellRef().getEnchantmentCharge();
        float enchantCharge2
            = ptr2.getCellRef().getEnchantmentCharge() == -1 ? maxCharge : ptr2.getCellRef().getEnchantmentCharge();
        if (enchantCharge1 != maxCharge || enchantCharge2 != maxCharge)
            return false;
    }

    return ptr1 != ptr2 // an item never stacks onto itself
        // TES4 ownership belongs to the item instance and survives transfer.
        // Morrowind deliberately discards ownership when an item enters a
        // container, so keep that historical behavior profile-gated.
        && (MWBase::Environment::get().getWorld()->getGameProfile() != ESM::GameProfile::Oblivion
            || (ptr1.getCellRef().getOwner() == ptr2.getCellRef().getOwner()
                && ptr1.getCellRef().getNativeOwnershipRank() == ptr2.getCellRef().getNativeOwnershipRank()
                && !ptr1.getCellRef().getNativeBoundSource() && !ptr2.getCellRef().getNativeBoundSource()
                && ptr1.getCellRef().getNativeScriptOwner().isNull()
                && ptr2.getCellRef().getNativeScriptOwner().isNull()
                && ptr1.getCellRef().getNativeWeaponPoison().isNull()
                && ptr2.getCellRef().getNativeWeaponPoison().isNull()
                && ptr1.getCellRef().getNativeOwnershipGlobal() == ptr2.getCellRef().getNativeOwnershipGlobal()
                && ptr1.getCellRef().getNativeItemScale() == ptr2.getCellRef().getNativeItemScale()))
        && ptr1.getCellRef().getSoul() == ptr2.getCellRef().getSoul()

        && ptr1.getClass().getRemainingUsageTime(ptr1) == ptr2.getClass().getRemainingUsageTime(ptr2)

        // Items with scripts never stack
        && cls1.getScript(ptr1).empty()
        && cls2.getScript(ptr2).empty()

        // item that is already partly used up never stacks
        && (!cls1.hasItemHealth(ptr1)
            || ((ptr1.getCellRef().getNativeItemCondition()
                    ? *ptr1.getCellRef().getNativeItemCondition() == cls1.getItemMaxHealth(ptr1)
                    : cls1.getItemHealth(ptr1) == cls1.getItemMaxHealth(ptr1))
                && (ptr2.getCellRef().getNativeItemCondition()
                    ? *ptr2.getCellRef().getNativeItemCondition() == cls2.getItemMaxHealth(ptr2)
                    : cls2.getItemHealth(ptr2) == cls2.getItemMaxHealth(ptr2))));
}

MWWorld::ContainerStoreIterator MWWorld::ContainerStore::add(const ESM::RefId& id, int count, bool allowAutoEquip)
{
    MWWorld::ManualRef ref(*MWBase::Environment::get().getESMStore(), id, count);
    return add(ref.getPtr(), count, allowAutoEquip);
}


std::weak_ptr<const char> MWWorld::ContainerStore::prepareStorageIdentity()
{
    if (!mPreparedAdditionIdentity) mPreparedAdditionIdentity = std::make_shared<const char>(0);
    return mPreparedAdditionIdentity;
}

struct MWWorld::ContainerStore::PreparedItemAddition::Impl
{
    ContainerStore* mOwner = nullptr;
    std::weak_ptr<const char> mIdentity;
    std::unique_ptr<ContainerStore> mStaged;
    Ptr mItem;
    Ptr mExisting;
    std::optional<CellRef> mExpected;
    float mUsage = -1.f;
    int mCount = 0;
    int mExistingCount = 0;
    bool mCommitted = false;
    bool mNotified = false;

    bool matches(const Ptr& ptr) const
    {
        const auto& actual = ptr.getCellRef();
        const auto& expected = *mExpected;
        return actual.getRefId() == expected.getRefId()
            && actual.getOwner() == expected.getOwner()
            && actual.getNativeOwnershipRank() == expected.getNativeOwnershipRank()
            && actual.getNativeBoundSource() == expected.getNativeBoundSource()
            && actual.getNativeScriptOwner() == expected.getNativeScriptOwner()
            && actual.getNativeWeaponPoison() == expected.getNativeWeaponPoison()
            && actual.getNativeOwnershipGlobal() == expected.getNativeOwnershipGlobal()
            && actual.getFaction() == expected.getFaction()
            && actual.getFactionRank() == expected.getFactionRank()
            && actual.getSoul() == expected.getSoul()
            && actual.getCharge() == expected.getCharge()
            && actual.getNativeItemCondition() == expected.getNativeItemCondition()
            && actual.hasNativeItemScale(expected.getNativeItemScale())
            && actual.getEnchantmentCharge() == expected.getEnchantmentCharge()
            && ptr.getClass().getRemainingUsageTime(ptr) == mUsage;
    }
};

MWWorld::ContainerStore::PreparedItemAddition::PreparedItemAddition(std::unique_ptr<Impl> impl)
    : mImpl(std::move(impl))
{
}
MWWorld::ContainerStore::PreparedItemAddition::~PreparedItemAddition() = default;

bool MWWorld::ContainerStore::PreparedItemAddition::ownerIsCurrent() const noexcept
{
    return mImpl && !mImpl->mIdentity.expired();
}

MWWorld::Ptr MWWorld::ContainerStore::PreparedItemAddition::getItem() const
{
    if (!ownerIsCurrent()) return {};
    return mImpl->mExisting.isEmpty() ? mImpl->mItem : mImpl->mExisting;
}

bool MWWorld::ContainerStore::PreparedItemAddition::needsRegistration() const
{
    return mImpl && mImpl->mExisting.isEmpty();
}

std::unique_ptr<MWWorld::ContainerStore::PreparedItemAddition>
MWWorld::ContainerStore::prepareItemAddition(const ConstPtr& source, int count)
{
    if (source.isEmpty() || count <= 0 || !isStorableType(source.getType()))
        throw std::invalid_argument("Prepared inventory addition requires a positive storable item");
    if (source.mRef->mWorldModel || source.getCellRef().getRefNum().isSet()
        || source.getRefData().getBaseNode() || source.getRefData().getLuaScripts())
        throw std::invalid_argument("Prepared inventory addition requires a detached source");
    // TES4 projection does not run TES3 item scripts. Their registration and
    // onpcadd handling belongs to the legacy add path.
    if (!source.getClass().getScript(source).empty())
        throw std::invalid_argument("Prepared inventory addition cannot register a TES3 item script");
    if (!mResolved && !getPtr().isEmpty() && getPtr().getType() == ESM::REC_CONT)
        throw std::invalid_argument("Prepared inventory addition requires a resolved container");
    auto value = std::make_unique<PreparedItemAddition::Impl>();
    value->mOwner = this;
    value->mStaged = std::make_unique<ContainerStore>();
    value->mItem = *value->mStaged->addNewStack(source, count);
    // Never copy scene, registry or script ownership from a loose reference.
    value->mItem.getRefData().setBaseNode(nullptr);
    value->mItem.getCellRef().unsetRefNum();
    value->mItem.getCellRef().setPosition(ESM::Position{});
    value->mItem.mRef->mWorldModel = nullptr;
    value->mItem.setContainerStore(this);
    value->mExpected = value->mItem.getCellRef();
    value->mUsage = value->mItem.getClass().getRemainingUsageTime(value->mItem);
    value->mCount = count;
    for (auto item : *this)
    {
        if (auto* inventory = dynamic_cast<InventoryStore*>(this); inventory && inventory->isEquipped(item))
            continue;
        if (!stacks(item, value->mItem)) continue;
        const int previous = item.getCellRef().getCount(false);
        if (previous <= 0 || previous > std::numeric_limits<int>::max() - count)
            throw std::overflow_error("Prepared inventory addition would overflow its target stack");
        value->mExisting = item;
        value->mExistingCount = previous;
        break;
    }
    value->mIdentity = prepareStorageIdentity();
    return std::unique_ptr<PreparedItemAddition>(new PreparedItemAddition(std::move(value)));
}

bool MWWorld::ContainerStore::PreparedItemAddition::isValid() const
{
    if (!ownerIsCurrent() || mImpl->mCommitted
        || mImpl->mItem.getCellRef().getCount(false) != mImpl->mCount || !mImpl->matches(mImpl->mItem))
        return false;
    auto& owner = *mImpl->mOwner;
    if (mImpl->mExisting.isEmpty()) return true;
    for (auto item : owner)
    {
        if (item != mImpl->mExisting) continue;
        if (auto* inventory = dynamic_cast<InventoryStore*>(&owner); inventory && inventory->isEquipped(item))
            return false;
        return item.getCellRef().getCount(false) == mImpl->mExistingCount
            && owner.stacks(item, mImpl->mItem);
    }
    return false;
}

MWWorld::Ptr MWWorld::ContainerStore::PreparedItemAddition::commit()
{
    if (!isValid()) return {};
    auto& owner = *mImpl->mOwner;
    if (!mImpl->mExisting.isEmpty())
        mImpl->mExisting.getCellRef().setCount(mImpl->mExistingCount + mImpl->mCount);
    else
    {
#define OPENMW_SPLICE_PREPARED_ITEM(Member) \
        owner.mLists.Member.mList.splice(owner.mLists.Member.mList.end(), mImpl->mStaged->mLists.Member.mList)
        OPENMW_SPLICE_PREPARED_ITEM(mPotions);
        OPENMW_SPLICE_PREPARED_ITEM(mAppas);
        OPENMW_SPLICE_PREPARED_ITEM(mArmors);
        OPENMW_SPLICE_PREPARED_ITEM(mBooks);
        OPENMW_SPLICE_PREPARED_ITEM(mClothes);
        OPENMW_SPLICE_PREPARED_ITEM(mIngreds);
        OPENMW_SPLICE_PREPARED_ITEM(mLights);
        OPENMW_SPLICE_PREPARED_ITEM(mLockpicks);
        OPENMW_SPLICE_PREPARED_ITEM(mMiscItems);
        OPENMW_SPLICE_PREPARED_ITEM(mProbes);
        OPENMW_SPLICE_PREPARED_ITEM(mRepairs);
        OPENMW_SPLICE_PREPARED_ITEM(mWeapons);
#undef OPENMW_SPLICE_PREPARED_ITEM
    }
    owner.mModified = true;
    owner.ContainerStore::flagAsModified();
    mImpl->mCommitted = true;
    return getItem();
}

bool MWWorld::ContainerStore::PreparedItemAddition::notify()
{
    if (!ownerIsCurrent() || !mImpl->mCommitted || mImpl->mNotified) return false;
    mImpl->mNotified = true;
    notifyOblivionInventoryChange(*mImpl->mOwner, getItem(), mImpl->mCount);
    if (auto* listener = mImpl->mOwner->mListener)
        listener->itemAdded(getItem(), mImpl->mCount);
    // Do not access the owner after observers: they may have destroyed it.
    return true;
}

MWWorld::ContainerStoreIterator MWWorld::ContainerStore::add(
    const ConstPtr& itemPtr, int count, bool /*allowAutoEquip*/, bool resolve)
{
    Ptr player = MWBase::Environment::get().getWorld()->getPlayerPtr();

    MWWorld::ContainerStoreIterator it = addImp(itemPtr, count, resolve);

    // The copy of the original item we just made
    MWWorld::Ptr item = *it;
    MWBase::Environment::get().getWorldModel()->registerPtr(item);

    // we may have copied an item from the world, so reset a few things first
    item.getRefData().setBaseNode(
        nullptr); // Especially important, otherwise scripts on the item could think that it's actually in a cell
    ESM::Position pos;
    pos.rot[0] = 0;
    pos.rot[1] = 0;
    pos.rot[2] = 0;
    pos.pos[0] = 0;
    pos.pos[1] = 0;
    pos.pos[2] = 0;
    item.getCellRef().setPosition(pos);

    // TES4 retains ownership on stolen items through inventory transfers.
    // TES3 container ownership remains intentionally actor/container based.
    if (MWBase::Environment::get().getWorld()->getGameProfile() != ESM::GameProfile::Oblivion)
    {
        item.getCellRef().setOwner(ESM::RefId());
        item.getCellRef().resetGlobalVariable();
        item.getCellRef().setFaction(ESM::RefId());
        item.getCellRef().setFactionRank(-2);
    }

    const ESM::RefId& script = item.getClass().getScript(item);
    const Ptr& contPtr = getPtr();
    if (!script.empty())
    {
        if (contPtr == player)
        {
            // Items in player's inventory have cell set to 0, so their scripts will never be removed
            item.mCell = nullptr;
        }
        else
        {
            // Set mCell to the cell of the container/actor, so that the scripts are removed properly when
            // the cell of the container/actor goes inactive
            if (!contPtr.isEmpty())
                item.mCell = contPtr.getCell();
        }

        item.mContainerStore = this;

        MWBase::Environment::get().getWorld()->getLocalScripts().add(script, item);

        // Set OnPCAdd special variable, if it is declared
        // Make sure to do this *after* we have added the script to LocalScripts
        if (contPtr == player)
            item.getRefData().getLocals().setVarByInt(script, "onpcadd", 1);
    }

    notifyOblivionInventoryChange(*this, item, count);
    // we should not fire event for InventoryStore yet - it has some custom logic
    if (mListener && typeid(*this) == typeid(ContainerStore))
        mListener->itemAdded(item, count);
    if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
        windows->inventoryUpdated(contPtr);

    return it;
}

MWWorld::ContainerStoreIterator MWWorld::ContainerStore::addImp(
    const ConstPtr& ptr, int count, bool markModified, const Ptr* preparedGold,
    const std::function<float()>* preparedCharge, ContainerStore* preparedStacks)
{
    if (markModified)
        resolve();
    int type = getType(ptr);
    const auto newStack = [&](const ConstPtr& prototype) {
        return preparedStacks ? movePreparedStack(prototype, count, *preparedStacks) : addNewStack(prototype, count);
    };

    const MWWorld::ESMStore& esmStore = *MWBase::Environment::get().getESMStore();

    // gold needs special handling: when it is inserted into a container, the base object automatically becomes Gold_001
    // this ensures that gold piles of different sizes stack with each other (also, several scripts rely on Gold_001 for
    // detecting player gold)
    // Note that adding 1 gold_100 is equivalent to adding 1 gold_001. Morrowind.exe resolves gold in leveled lists to
    // gold_001 and TESCS disallows adding gold other than gold_001 to inventories. If a content file defines a
    // container containing gold_100 anyway, the item is not turned to gold_001 until the player puts it down in the
    // world and picks it up again. We just turn it into gold_001 here and ignore that oddity.
    if (ptr.getClass().isGold(ptr))
    {
        for (MWWorld::ContainerStoreIterator iter(begin(type)); iter != end(); ++iter)
        {
            if (iter->getCellRef().getRefId() == MWWorld::ContainerStore::sGoldId)
            {
                iter->getCellRef().setCount(addItems(iter->getCellRef().getCount(false), count));
                flagAsModified();
                return iter;
            }
        }

        if (preparedGold)
        {
            if (preparedGold->isEmpty())
                throw std::logic_error("Prepared initial inventory gold definition is unavailable");
            return newStack(*preparedGold);
        }
        MWWorld::ManualRef ref(esmStore, MWWorld::ContainerStore::sGoldId, count);
        return newStack(ref.getPtr());
    }

    // determine whether to stack or not
    for (MWWorld::ContainerStoreIterator iter(begin(type)); iter != end(); ++iter)
    {
        // Don't stack with equipped items
        if (auto* inventoryStore = dynamic_cast<InventoryStore*>(this))
            if (inventoryStore->isEquipped(*iter))
                continue;

        if (stacks(*iter, ptr, preparedCharge))
        {
            // stack
            iter->getCellRef().setCount(addItems(iter->getCellRef().getCount(false), count));

            flagAsModified();
            return iter;
        }
    }
    // if we got here, this means no stacking
    return newStack(ptr);
}

MWWorld::ContainerStoreIterator MWWorld::ContainerStore::addNewStack(const ConstPtr& ptr, int count)
{
    // As with MWWorld::CellStore::insert, the caller is expected to deal with LiveCellRefBase's copy constructor
    // copying RefData and CellRef, thereby creating another instance with the same ESM::RefNum and MWLua::LocalScripts.
    // In practice this means the caller MUST ensure the object that gets copied into this inventory is removed from the
    // world.
    ContainerStoreIterator it = begin();

    switch (getType(ptr))
    {
        case Type_Potion:
            mLists.mPotions.mList.push_back(*ptr.get<ESM::Potion>());
            it = ContainerStoreIterator(this, --mLists.mPotions.mList.end());
            break;
        case Type_Apparatus:
            mLists.mAppas.mList.push_back(*ptr.get<ESM::Apparatus>());
            it = ContainerStoreIterator(this, --mLists.mAppas.mList.end());
            break;
        case Type_Armor:
            mLists.mArmors.mList.push_back(*ptr.get<ESM::Armor>());
            it = ContainerStoreIterator(this, --mLists.mArmors.mList.end());
            break;
        case Type_Book:
            mLists.mBooks.mList.push_back(*ptr.get<ESM::Book>());
            it = ContainerStoreIterator(this, --mLists.mBooks.mList.end());
            break;
        case Type_Clothing:
            mLists.mClothes.mList.push_back(*ptr.get<ESM::Clothing>());
            it = ContainerStoreIterator(this, --mLists.mClothes.mList.end());
            break;
        case Type_Ingredient:
            mLists.mIngreds.mList.push_back(*ptr.get<ESM::Ingredient>());
            it = ContainerStoreIterator(this, --mLists.mIngreds.mList.end());
            break;
        case Type_Light:
            mLists.mLights.mList.push_back(*ptr.get<ESM::Light>());
            it = ContainerStoreIterator(this, --mLists.mLights.mList.end());
            break;
        case Type_Lockpick:
            mLists.mLockpicks.mList.push_back(*ptr.get<ESM::Lockpick>());
            it = ContainerStoreIterator(this, --mLists.mLockpicks.mList.end());
            break;
        case Type_Miscellaneous:
            mLists.mMiscItems.mList.push_back(*ptr.get<ESM::Miscellaneous>());
            it = ContainerStoreIterator(this, --mLists.mMiscItems.mList.end());
            break;
        case Type_Probe:
            mLists.mProbes.mList.push_back(*ptr.get<ESM::Probe>());
            it = ContainerStoreIterator(this, --mLists.mProbes.mList.end());
            break;
        case Type_Repair:
            mLists.mRepairs.mList.push_back(*ptr.get<ESM::Repair>());
            it = ContainerStoreIterator(this, --mLists.mRepairs.mList.end());
            break;
        case Type_Weapon:
            mLists.mWeapons.mList.push_back(*ptr.get<ESM::Weapon>());
            it = ContainerStoreIterator(this, --mLists.mWeapons.mList.end());
            break;
    }

    it->getCellRef().setCount(count);

    flagAsModified();
    return it;
}

MWWorld::ContainerStoreIterator MWWorld::ContainerStore::movePreparedStack(
    const ConstPtr& prototype, int count, ContainerStore& source)
{
    if (&source == this)
        throw std::logic_error("Prepared stack storage cannot be its own destination");
    ContainerStoreIterator result = end();
#define OPENMW_MOVE_INITIAL_STACK(Type, Member) \
    case Type: \
    { \
        auto& pending = source.mLists.Member.mList; \
        if (pending.empty() || pending.front().mRef.getRefId() != prototype.getCellRef().getRefId()) \
            throw std::logic_error("Prepared initial inventory stack storage is unavailable"); \
        auto it = pending.begin(); \
        mLists.Member.mList.splice(mLists.Member.mList.end(), pending, it); \
        result = ContainerStoreIterator(this, it); \
        break; \
    }
    switch (getType(prototype))
    {
        OPENMW_MOVE_INITIAL_STACK(Type_Potion, mPotions)
        OPENMW_MOVE_INITIAL_STACK(Type_Apparatus, mAppas)
        OPENMW_MOVE_INITIAL_STACK(Type_Armor, mArmors)
        OPENMW_MOVE_INITIAL_STACK(Type_Book, mBooks)
        OPENMW_MOVE_INITIAL_STACK(Type_Clothing, mClothes)
        OPENMW_MOVE_INITIAL_STACK(Type_Ingredient, mIngreds)
        OPENMW_MOVE_INITIAL_STACK(Type_Light, mLights)
        OPENMW_MOVE_INITIAL_STACK(Type_Lockpick, mLockpicks)
        OPENMW_MOVE_INITIAL_STACK(Type_Miscellaneous, mMiscItems)
        OPENMW_MOVE_INITIAL_STACK(Type_Probe, mProbes)
        OPENMW_MOVE_INITIAL_STACK(Type_Repair, mRepairs)
        OPENMW_MOVE_INITIAL_STACK(Type_Weapon, mWeapons)
    }
#undef OPENMW_MOVE_INITIAL_STACK
    result->getCellRef().setCount(count);
    flagAsModified();
    return result;
}

void MWWorld::ContainerStore::setSelectedEnchantItem(const ContainerStoreIterator& iterator)
{
    mSelectedEnchantItem = iterator;
}

MWWorld::ContainerStoreIterator MWWorld::ContainerStore::getSelectedEnchantItem()
{
    return mSelectedEnchantItem;
}

MWWorld::ConstContainerStoreIterator MWWorld::ContainerStore::getSelectedEnchantItem() const
{
    return mSelectedEnchantItem;
}

void MWWorld::ContainerStore::rechargeItems(float duration)
{
    if (!mRechargingItemsUpToDate)
    {
        updateRechargingItems();
        mRechargingItemsUpToDate = true;
    }
    for (auto& it : mRechargingItems)
    {
        if (!MWMechanics::rechargeItem(*it.first, it.second, duration))
            continue;

        // attempt to restack when fully recharged
        if (it.first->getCellRef().getEnchantmentCharge() == it.second)
            it.first = restack(*it.first);
    }
}

void MWWorld::ContainerStore::updateRechargingItems()
{
    mRechargingItems.clear();
    for (ContainerStoreIterator it = begin(); it != end(); ++it)
    {
        const auto& enchantmentId = it->getClass().getEnchantment(*it);
        if (!enchantmentId.empty())
        {
            const ESM::Enchantment* enchantment
                = MWBase::Environment::get().getESMStore()->get<ESM::Enchantment>().search(enchantmentId);
            if (!enchantment)
            {
                Log(Debug::Warning) << "Warning: Can't find enchantment '" << enchantmentId << "' on item "
                                    << it->getCellRef().getRefId();
                continue;
            }

            if (enchantment->mData.mType == ESM::Enchantment::WhenUsed
                || enchantment->mData.mType == ESM::Enchantment::WhenStrikes)
                mRechargingItems.emplace_back(it, static_cast<float>(MWMechanics::getEnchantmentCharge(*enchantment)));
        }
    }
}

int MWWorld::ContainerStore::remove(const ESM::RefId& itemId, int count, bool equipReplacement, bool resolveFirst)
{
    if (resolveFirst)
        resolve();
    // Generic transfers/removals have no associated-effect ownership
    // transaction. Reject before consuming any ordinary stacks of this base.
    for (auto it = begin(); it != end() && count > 0; ++it)
        if (it->getCellRef().getRefId() == itemId && it->getCellRef().getNativeBoundSource())
            throw std::invalid_argument("bound equipment removal requires its owning effect lifecycle");
    int toRemove = count;

    for (ContainerStoreIterator iter(begin()); iter != end() && toRemove > 0; ++iter)
        if (iter->getCellRef().getRefId() == itemId)
            toRemove -= remove(*iter, toRemove, equipReplacement, resolveFirst);

    flagAsModified();

    // number of removed items
    return count - toRemove;
}

bool MWWorld::ContainerStore::hasVisibleItems() const
{
    for (const auto&& iter : *this)
    {
        if (iter.getClass().showsInInventory(iter))
            return true;
    }

    return false;
}

int MWWorld::ContainerStore::remove(const Ptr& item, int count, bool equipReplacement, bool resolveFirst)
{
    assert(this == item.getContainerStore());
    if (count > 0 && item.getCellRef().getNativeBoundSource())
        throw std::invalid_argument("bound equipment removal requires its owning effect lifecycle");
    if (resolveFirst)
        resolve();

    int toRemove = count;
    CellRef& itemRef = item.getCellRef();

    if (itemRef.getCount() <= toRemove)
    {
        toRemove -= itemRef.getCount();
        itemRef.setCount(0);

        if (mSelectedEnchantItem != end() && *mSelectedEnchantItem == item)
            mSelectedEnchantItem = end();
    }
    else
    {
        itemRef.setCount(subtractItems(itemRef.getCount(false), toRemove));
        toRemove = 0;
    }

    flagAsModified();
    notifyOblivionInventoryChange(*this, item, -(count - toRemove));

    // we should not fire event for InventoryStore yet - it has some custom logic
    if (mListener && typeid(*this) == typeid(ContainerStore))
        mListener->itemRemoved(item, count - toRemove);
    MWBase::Environment::get().getWindowManager()->inventoryUpdated(getPtr());

    // number of removed items
    return count - toRemove;
}

void MWWorld::ContainerStore::prepareInitialInventory(const ESM::InventoryList& items, const ESM::RefId& owner,
    const ESMStore& content, const ESMStore& incoming, const ESM::RefId* race)
{
    mPreparedInitialAutoEquip.reset();
    mPreparedInitialInventory = std::make_unique<PreparedInitialInventory>(
        items, owner, content, incoming, dynamic_cast<InventoryStore*>(this) != nullptr, race);
}

std::unique_ptr<MWWorld::PreparedInitialInventory> MWWorld::ContainerStore::takePreparedInitialAutoEquip()
{
    return std::move(mPreparedInitialAutoEquip);
}

void MWWorld::ContainerStore::fill(const ESM::InventoryList& items, const ESM::RefId& owner, Misc::Rng::Generator& prng)
{
    if (mPreparedInitialInventory)
    {
        auto prepared = std::move(mPreparedInitialInventory);
        prepared->fill(*this, owner, prng);
        if (dynamic_cast<InventoryStore*>(this)) mPreparedInitialAutoEquip = std::move(prepared);
    }
    else
        for (const ESM::ContItem& iter : items.mList)
            addInitialItem(iter.mItem, owner, iter.mCount, &prng);

    flagAsModified();
    mResolved = true;
}

void MWWorld::ContainerStore::fillNonRandom(const ESM::InventoryList& items, const ESM::RefId& owner, unsigned int seed)
{
    mSeed = seed;
    for (const ESM::ContItem& iter : items.mList)
    {
        addInitialItem(iter.mItem, owner, iter.mCount, nullptr);
    }

    flagAsModified();
    mResolved = false;
}

void MWWorld::ContainerStore::addInitialItem(
    const ESM::RefId& id, const ESM::RefId& owner, int count, Misc::Rng::Generator* prng, bool topLevel)
{
    if (count == 0)
        return; // Don't restock with nothing.
    try
    {
        ManualRef ref(*MWBase::Environment::get().getESMStore(), id, count);
        if (ref.getPtr().getClass().getScript(ref.getPtr()).empty())
        {
            addInitialItemImp(ref.getPtr(), owner, count, prng, topLevel);
        }
        else
        {
            // Adding just one item per time to make sure there isn't a stack of scripted items
            for (int i = 0; i < std::abs(count); i++)
                addInitialItemImp(ref.getPtr(), owner, count < 0 ? -1 : 1, prng, topLevel);
        }
    }
    catch (const std::exception& e)
    {
        Log(Debug::Warning) << "Warning: MWWorld::ContainerStore::addInitialItem: " << e.what();
    }
}

void MWWorld::ContainerStore::addInitialItemImp(
    const MWWorld::Ptr& ptr, const ESM::RefId& owner, int count, Misc::Rng::Generator* prng, bool topLevel)
{
    if (ptr.getType() == ESM::ItemLevList::sRecordId)
    {
        if (!prng)
            return;
        const ESM::ItemLevList* levItemList = ptr.get<ESM::ItemLevList>()->mBase;

        if (topLevel && std::abs(count) > 1 && levItemList->mFlags & ESM::ItemLevList::Each)
        {
            for (int i = 0; i < std::abs(count); ++i)
                addInitialItem(ptr.getCellRef().getRefId(), owner, count > 0 ? 1 : -1, prng, true);
            return;
        }
        else
        {
            const auto& itemId = MWMechanics::getLevelledItem(ptr.get<ESM::ItemLevList>()->mBase, false, *prng);
            if (itemId.empty())
                return;
            addInitialItem(itemId, owner, count, prng, false);
        }
    }
    else
    {
        ptr.getCellRef().setOwner(owner);
        MWWorld::ContainerStoreIterator it = addImp(ptr, count, false);
        MWBase::Environment::get().getWorldModel()->registerPtr(*it);
    }
}

void MWWorld::ContainerStore::clear()
{
    mPreparedInitialInventory.reset();
    mPreparedInitialAutoEquip.reset();
    mPreparedAdditionIdentity.reset();
    for (auto&& iter : *this)
        iter.getCellRef().setCount(0);

    flagAsModified();
    mModified = true;
}

void MWWorld::ContainerStore::replaceStockCount(const Ptr& stack, int signedCount)
{
    if (stack.getContainerStore() != this || signedCount == 0 || signedCount == std::numeric_limits<int>::min())
        throw std::invalid_argument("Invalid native stock replacement");
    resolve();
    stack.getCellRef().setCount(signedCount);
    flagAsModified();
    if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
        windows->inventoryUpdated(getPtr());
}

void MWWorld::ContainerStore::flagAsModified()
{
    mWeightUpToDate = false;
    mRechargingItemsUpToDate = false;
}

bool MWWorld::ContainerStore::isResolved() const
{
    return mResolved;
}

void MWWorld::ContainerStore::resolve()
{
    const Ptr& container = getPtr();
    if (!mResolved && !container.isEmpty() && container.getType() == ESM::REC_CONT)
    {
        for (const auto&& ptr : *this)
            ptr.getCellRef().setCount(0);
        Misc::Rng::Generator prng{ mSeed };
        fill(container.get<ESM::Container>()->mBase->mInventory, ESM::RefId(), prng);
        addScripts(*this, container.mCell);
    }
    mModified = true;
}

MWWorld::ResolutionHandle MWWorld::ContainerStore::resolveTemporarily()
{
    if (mModified)
        return {};
    std::shared_ptr<ResolutionListener> listener = mResolutionListener.lock();
    if (!listener)
    {
        listener = std::make_shared<ResolutionListener>(*this);
        mResolutionListener = listener;
    }
    const Ptr& container = getPtr();
    if (!mResolved && !container.isEmpty() && container.getType() == ESM::REC_CONT)
    {
        for (const auto&& ptr : *this)
            ptr.getCellRef().setCount(0);
        Misc::Rng::Generator prng{ mSeed };
        fill(container.get<ESM::Container>()->mBase->mInventory, ESM::RefId(), prng);
        addScripts(*this, container.mCell);
    }
    return { std::move(listener) };
}

void MWWorld::ContainerStore::unresolve()
{
    if (mModified)
        return;

    const Ptr& container = getPtr();
    if (mResolved && !container.isEmpty() && container.getType() == ESM::REC_CONT)
    {
        for (const auto&& ptr : *this)
            ptr.getCellRef().setCount(0);
        fillNonRandom(container.get<ESM::Container>()->mBase->mInventory, ESM::RefId(), mSeed);
        addScripts(*this, container.mCell);
        mResolved = false;
    }
}

float MWWorld::ContainerStore::getWeight() const
{
    if (!mWeightUpToDate)
    {
        mCachedWeight = 0;

        mCachedWeight += getTotalWeight(mLists.mPotions);
        mCachedWeight += getTotalWeight(mLists.mAppas);
        mCachedWeight += getTotalWeight(mLists.mArmors);
        mCachedWeight += getTotalWeight(mLists.mBooks);
        mCachedWeight += getTotalWeight(mLists.mClothes);
        mCachedWeight += getTotalWeight(mLists.mIngreds);
        mCachedWeight += getTotalWeight(mLists.mLights);
        mCachedWeight += getTotalWeight(mLists.mLockpicks);
        mCachedWeight += getTotalWeight(mLists.mMiscItems);
        mCachedWeight += getTotalWeight(mLists.mProbes);
        mCachedWeight += getTotalWeight(mLists.mRepairs);
        mCachedWeight += getTotalWeight(mLists.mWeapons);

        mWeightUpToDate = true;
    }

    // The cached sum uses projected base weights. A script may later change a
    // quest flag across all inventories, including an already resolved store.
    float weight = mCachedWeight;
    if ((!mLists.mArmors.mList.empty() || !mLists.mBooks.mList.empty() || !mLists.mClothes.mList.empty()
            || !mLists.mMiscItems.mList.empty() || !mLists.mWeapons.mList.empty()) && !getPtr().isEmpty())
        if (const auto* world = dynamic_cast<const World*>(MWBase::Environment::get().getWorldOrNull());
            world && !world->oblivionQuestItemFlags().empty())
        {
            for (const auto& armor : mLists.mArmors.mList)
            {
                const float projected = armor.mBase->mData.mWeight;
                weight += armor.mRef.getCount() * (oblivionQuestItemWeight(*world, armor.mBase->mId, projected) - projected);
            }
            for (const auto& book : mLists.mBooks.mList)
                weight += book.mRef.getCount() * (world->oblivionBookWeight(*book.mBase) - book.mBase->mData.mWeight);
            for (const auto& clothing : mLists.mClothes.mList)
            {
                const float projected = clothing.mBase->mData.mWeight;
                weight += clothing.mRef.getCount()
                    * (oblivionQuestItemWeight(*world, clothing.mBase->mId, projected) - projected);
            }
            for (const auto& item : mLists.mMiscItems.mList)
            {
                const float projected = item.mBase->mData.mWeight;
                const float current = item.mBase->mData.mFlags & ESM::Miscellaneous::Key
                    ? world->oblivionKeyWeight(*item.mBase) : oblivionQuestItemWeight(*world, item.mBase->mId, projected);
                weight += item.mRef.getCount() * (current - projected);
            }
            for (const auto& weapon : mLists.mWeapons.mList)
            {
                const float projected = weapon.mBase->mData.mWeight;
                weight += weapon.mRef.getCount() * (oblivionQuestItemWeight(*world, weapon.mBase->mId, projected) - projected);
            }
        }
    return weight;
}

int MWWorld::ContainerStore::getType(const ConstPtr& ptr)
{
    if (ptr.isEmpty())
        throw std::runtime_error("can't put a non-existent object into a container");

    if (ptr.getType() == ESM::Potion::sRecordId)
        return Type_Potion;

    if (ptr.getType() == ESM::Apparatus::sRecordId)
        return Type_Apparatus;

    if (ptr.getType() == ESM::Armor::sRecordId)
        return Type_Armor;

    if (ptr.getType() == ESM::Book::sRecordId)
        return Type_Book;

    if (ptr.getType() == ESM::Clothing::sRecordId)
        return Type_Clothing;

    if (ptr.getType() == ESM::Ingredient::sRecordId)
        return Type_Ingredient;

    if (ptr.getType() == ESM::Light::sRecordId)
        return Type_Light;

    if (ptr.getType() == ESM::Lockpick::sRecordId)
        return Type_Lockpick;

    if (ptr.getType() == ESM::Miscellaneous::sRecordId)
        return Type_Miscellaneous;

    if (ptr.getType() == ESM::Probe::sRecordId)
        return Type_Probe;

    if (ptr.getType() == ESM::Repair::sRecordId)
        return Type_Repair;

    if (ptr.getType() == ESM::Weapon::sRecordId)
        return Type_Weapon;

    throw std::runtime_error("Object " + ptr.getCellRef().getRefId().toDebugString() + " of type "
        + std::string(ptr.getTypeDescription()) + " can not be placed into a container");
}

MWWorld::Ptr MWWorld::ContainerStore::findReplacement(const ESM::RefId& id)
{
    MWWorld::Ptr item;
    int itemHealth = 1;
    for (auto&& iter : *this)
    {
        int iterHealth = iter.getClass().hasItemHealth(iter) ? iter.getClass().getItemHealth(iter) : 1;
        if (iter.getCellRef().getRefId() == id)
        {
            // Prefer the stack with the lowest remaining uses
            // Try to get item with zero durability only if there are no other items found
            if (item.isEmpty() || (iterHealth > 0 && iterHealth < itemHealth) || (itemHealth <= 0 && iterHealth > 0))
            {
                item = iter;
                itemHealth = iterHealth;
            }
        }
    }

    return item;
}

MWWorld::Ptr MWWorld::ContainerStore::search(const ESM::RefId& id)
{
    resolve();
    {
        Ptr ptr = searchId(mLists.mPotions, id, this);
        if (!ptr.isEmpty())
            return ptr;
    }

    {
        Ptr ptr = searchId(mLists.mAppas, id, this);
        if (!ptr.isEmpty())
            return ptr;
    }

    {
        Ptr ptr = searchId(mLists.mArmors, id, this);
        if (!ptr.isEmpty())
            return ptr;
    }

    {
        Ptr ptr = searchId(mLists.mBooks, id, this);
        if (!ptr.isEmpty())
            return ptr;
    }

    {
        Ptr ptr = searchId(mLists.mClothes, id, this);
        if (!ptr.isEmpty())
            return ptr;
    }

    {
        Ptr ptr = searchId(mLists.mIngreds, id, this);
        if (!ptr.isEmpty())
            return ptr;
    }

    {
        Ptr ptr = searchId(mLists.mLights, id, this);
        if (!ptr.isEmpty())
            return ptr;
    }

    {
        Ptr ptr = searchId(mLists.mLockpicks, id, this);
        if (!ptr.isEmpty())
            return ptr;
    }

    {
        Ptr ptr = searchId(mLists.mMiscItems, id, this);
        if (!ptr.isEmpty())
            return ptr;
    }

    {
        Ptr ptr = searchId(mLists.mProbes, id, this);
        if (!ptr.isEmpty())
            return ptr;
    }

    {
        Ptr ptr = searchId(mLists.mRepairs, id, this);
        if (!ptr.isEmpty())
            return ptr;
    }

    {
        Ptr ptr = searchId(mLists.mWeapons, id, this);
        if (!ptr.isEmpty())
            return ptr;
    }

    return Ptr();
}

int MWWorld::ContainerStore::addItems(int count1, int count2)
{
    // Negative counts mark restocking stacks. Their magnitude must still fit
    // in int: CellRef::getCount() exposes that magnitude to inventory callers.
    if (count1 == std::numeric_limits<int>::min() || count2 == std::numeric_limits<int>::min())
        throw std::overflow_error("Inventory stack count has no representable magnitude");
    const int magnitude1 = std::abs(count1);
    const int magnitude2 = std::abs(count2);
    if (magnitude1 > std::numeric_limits<int>::max() - magnitude2)
        throw std::overflow_error("Inventory stack count addition overflow");
    const int sum = magnitude1 + magnitude2;
    if (count1 < 0 || count2 < 0)
        return -sum;
    return sum;
}

int MWWorld::ContainerStore::subtractItems(int count1, int count2)
{
    if (count1 == std::numeric_limits<int>::min() || count2 == std::numeric_limits<int>::min())
        throw std::overflow_error("Inventory stack count has no representable magnitude");
    int sum = std::abs(count1) - std::abs(count2);
    if (count1 < 0 || count2 < 0)
        return -sum;
    return sum;
}

void MWWorld::ContainerStore::writeState(ESM::InventoryState& state) const
{
    state.mItems.clear();

    size_t index = 0;
    storeStates(mLists.mPotions, state, index);
    storeStates(mLists.mAppas, state, index);
    storeStates(mLists.mArmors, state, index, true);
    storeStates(mLists.mBooks, state, index, true); // not equipable as such, but for selectedEnchantItem
    storeStates(mLists.mClothes, state, index, true);
    storeStates(mLists.mIngreds, state, index);
    storeStates(mLists.mLockpicks, state, index, true);
    storeStates(mLists.mMiscItems, state, index);
    storeStates(mLists.mProbes, state, index, true);
    storeStates(mLists.mRepairs, state, index);
    storeStates(mLists.mWeapons, state, index, true);
    storeStates(mLists.mLights, state, index, true);
}

void MWWorld::ContainerStore::readState(const ESM::InventoryState& inventory)
{
    // Detached native class construction also uses this empty path before
    // Environment has a World. Match the old reader's lookup-free empty loop.
    if (inventory.mItems.empty())
    {
        clear();
        mModified = true;
        mResolved = true;
        return;
    }
    readStateImpl(inventory, *MWBase::Environment::get().getESMStore(), nullptr,
        MWBase::Environment::get().getWorld()->getGameProfile() == ESM::GameProfile::Oblivion);
}

std::unique_ptr<MWWorld::ContainerStore> MWWorld::ContainerStore::prepareReadState(
    const ESM::InventoryState& state, const ESMStore& content, const ESMStore& incoming, bool equipment)
{
    std::unique_ptr<ContainerStore> result = equipment
        ? std::make_unique<InventoryStore>() : std::make_unique<ContainerStore>();
    result->mPreparedReadItems.resize(state.mItems.size());
    result->mDetachedRestoreRead = true;
    result->readStateImpl(state, content, &incoming, true);
    // Includes original save entries (even zero-count references) and any
    // additional equipment splits. Duplicate registrations reuse their node.
    const auto count = state.mItems.size() + std::size_t(std::distance(result->begin(), result->end()));
    result->mPreparedReadRegistrations = MWBase::Environment::get().getWorldModel()->preparePtrInsertions(count);
    return result; // Remains a detached, unconsumed plan until installation.
}

void MWWorld::ContainerStore::installPreparedContents(ContainerStore& prepared, const ESM::InventoryState& restored)
{
    if (!prepared.mDetachedRestoreRead || prepared.mPreparedReadItems.size() != restored.mItems.size())
        throw std::logic_error("Prepared shared inventory no longer matches its admitted item count");
    auto* equipment = dynamic_cast<InventoryStore*>(this);
    auto* incoming = dynamic_cast<InventoryStore*>(&prepared);
    if (bool(equipment) != bool(incoming))
        throw std::logic_error("Prepared shared inventory has a different store kind");
    // Legacy active-spell conversion may assign save-file RefNums between
    // admission and class restoration. Keep those exact identities on the
    // already constructed items, without reading their payloads again.
    for (std::size_t i = 0; i < restored.mItems.size(); ++i)
        if (!prepared.mPreparedReadItems[i].isEmpty())
            prepared.mPreparedReadItems[i].getCellRef().setRefNum(restored.mItems[i].mRef.mRefNum);
    prepared.mDetachedRestoreRead = false; // Empty and failed publications cannot replay.
    if (equipment)
        equipment->swapPreparedContents(*incoming);
    else
        swapPreparedContents(prepared);
    auto& model = *MWBase::Environment::get().getWorldModel();
    for (const auto& item : prepared.mPreparedReadItems)
        if (!item.isEmpty())
        {
            Ptr bound(item.mRef);
            bound.setContainerStore(this);
            model.registerPreparedPtr(bound, prepared.mPreparedReadRegistrations);
        }
    for (const auto& item : *this)
        if (!item.mRef->mWorldModel)
            model.registerPreparedPtr(item, prepared.mPreparedReadRegistrations); // Newly split equipment stacks.
    prepared.mPreparedReadItems.clear();
    prepared.mPreparedReadRegistrations = {};
}

void MWWorld::ContainerStore::readStateImpl(const ESM::InventoryState& inventory,
    const ESMStore& store, const ESMStore* incoming, bool oblivion)
{
    clear();
    mModified = true;
    mResolved = true;

    size_t index = 0;
    for (const ESM::ObjectState& state : inventory.mItems)
    {
        ESM::ObjectState projectedState;
        const ESM::ObjectState* itemState = &state;
        int type = incoming ? store.findForRestore(state.mRef.mRefID, *incoming) : store.find(state.mRef.mRefID);
        if (oblivion)
        {
            const ESM::RefId sharedId = OblivionProfileServices::sharedItemId(store, state.mRef.mRefID);
            // Match live projected-facade precedence, excluding outgoing
            // overrides during preparation (including lockpick/repair facades).
            const auto has = [&]<class T>() {
                return incoming ? store.searchForRestore<T>(sharedId, *incoming) != nullptr
                                : store.get<T>().search(sharedId) != nullptr;
            };
            const int sharedType = has.template operator()<ESM::Potion>() ? ESM::REC_ALCH
                : has.template operator()<ESM::Apparatus>() ? ESM::REC_APPA
                : has.template operator()<ESM::Armor>() ? ESM::REC_ARMO
                : has.template operator()<ESM::Book>() ? ESM::REC_BOOK
                : has.template operator()<ESM::Clothing>() ? ESM::REC_CLOT
                : has.template operator()<ESM::Ingredient>() ? ESM::REC_INGR
                : has.template operator()<ESM::Lockpick>() ? ESM::REC_LOCK
                : has.template operator()<ESM::Repair>() ? ESM::REC_REPA
                : has.template operator()<ESM::Light>() ? ESM::REC_LIGH
                : has.template operator()<ESM::Weapon>() ? ESM::REC_WEAP
                : has.template operator()<ESM::Miscellaneous>() ? ESM::REC_MISC : 0;
            if (sharedType != 0)
            {
                projectedState = state;
                projectedState.mRef.mRefID = sharedId;
                itemState = &projectedState;
                type = sharedType;
            }
        }

        size_t thisIndex = index++;
        mPreparedReadIndex = thisIndex;

        switch (type)
        {
            case ESM::REC_ALCH:
                getState(mLists.mPotions, *itemState, store, incoming);
                break;
            case ESM::REC_APPA:
                getState(mLists.mAppas, *itemState, store, incoming);
                break;
            case ESM::REC_ARMO:
                readEquipmentState(getState(mLists.mArmors, *itemState, store, incoming), thisIndex, inventory);
                break;
            case ESM::REC_BOOK:
                readEquipmentState(getState(mLists.mBooks, *itemState, store, incoming), thisIndex, inventory);
                break; // not equipable as such, but for selectedEnchantItem
            case ESM::REC_CLOT:
                readEquipmentState(getState(mLists.mClothes, *itemState, store, incoming), thisIndex, inventory);
                break;
            case ESM::REC_INGR:
                getState(mLists.mIngreds, *itemState, store, incoming);
                break;
            case ESM::REC_LOCK:
                readEquipmentState(getState(mLists.mLockpicks, *itemState, store, incoming), thisIndex, inventory);
                break;
            case ESM::REC_MISC:
                getState(mLists.mMiscItems, *itemState, store, incoming);
                break;
            case ESM::REC_PROB:
                readEquipmentState(getState(mLists.mProbes, *itemState, store, incoming), thisIndex, inventory);
                break;
            case ESM::REC_REPA:
                getState(mLists.mRepairs, *itemState, store, incoming);
                break;
            case ESM::REC_WEAP:
                readEquipmentState(getState(mLists.mWeapons, *itemState, store, incoming), thisIndex, inventory);
                break;
            case ESM::REC_LIGH:
                readEquipmentState(getState(mLists.mLights, *itemState, store, incoming), thisIndex, inventory);
                break;
            case 0:
                Log(Debug::Warning) << "Dropping inventory reference to '" << state.mRef.mRefID
                                    << "' (object no longer exists)";
                break;
            default:
                Log(Debug::Warning) << "Warning: Invalid item type in inventory state, refid " << state.mRef.mRefID;
                break;
        }
    }
}

template <class PtrType>
template <class T>
void MWWorld::ContainerStoreIteratorBase<PtrType>::copy(const ContainerStoreIteratorBase<T>& src)
{
    mType = src.mType;
    mMask = src.mMask;
    mContainer = src.mContainer;
    mPtr = src.mPtr;

    switch (src.mType)
    {
        case MWWorld::ContainerStore::Type_Potion:
            mPotion = src.mPotion;
            break;
        case MWWorld::ContainerStore::Type_Apparatus:
            mApparatus = src.mApparatus;
            break;
        case MWWorld::ContainerStore::Type_Armor:
            mArmor = src.mArmor;
            break;
        case MWWorld::ContainerStore::Type_Book:
            mBook = src.mBook;
            break;
        case MWWorld::ContainerStore::Type_Clothing:
            mClothing = src.mClothing;
            break;
        case MWWorld::ContainerStore::Type_Ingredient:
            mIngredient = src.mIngredient;
            break;
        case MWWorld::ContainerStore::Type_Light:
            mLight = src.mLight;
            break;
        case MWWorld::ContainerStore::Type_Lockpick:
            mLockpick = src.mLockpick;
            break;
        case MWWorld::ContainerStore::Type_Miscellaneous:
            mMiscellaneous = src.mMiscellaneous;
            break;
        case MWWorld::ContainerStore::Type_Probe:
            mProbe = src.mProbe;
            break;
        case MWWorld::ContainerStore::Type_Repair:
            mRepair = src.mRepair;
            break;
        case MWWorld::ContainerStore::Type_Weapon:
            mWeapon = src.mWeapon;
            break;
        case -1:
            break;
        default:
            assert(0);
    }
}

template <class PtrType>
void MWWorld::ContainerStoreIteratorBase<PtrType>::incType()
{
    if (mType == 0)
        mType = 1;
    else if (mType != -1)
    {
        mType <<= 1;

        if (mType > ContainerStore::Type_Last)
            mType = -1;
    }
}

template <class PtrType>
void MWWorld::ContainerStoreIteratorBase<PtrType>::nextType()
{
    while (mType != -1)
    {
        incType();

        if ((mType & mMask) && mType > 0)
            if (resetIterator())
                break;
    }
}

template <class PtrType>
bool MWWorld::ContainerStoreIteratorBase<PtrType>::resetIterator()
{
    switch (mType)
    {
        case ContainerStore::Type_Potion:

            mPotion = mContainer->mLists.mPotions.mList.begin();
            return mPotion != mContainer->mLists.mPotions.mList.end();

        case ContainerStore::Type_Apparatus:

            mApparatus = mContainer->mLists.mAppas.mList.begin();
            return mApparatus != mContainer->mLists.mAppas.mList.end();

        case ContainerStore::Type_Armor:

            mArmor = mContainer->mLists.mArmors.mList.begin();
            return mArmor != mContainer->mLists.mArmors.mList.end();

        case ContainerStore::Type_Book:

            mBook = mContainer->mLists.mBooks.mList.begin();
            return mBook != mContainer->mLists.mBooks.mList.end();

        case ContainerStore::Type_Clothing:

            mClothing = mContainer->mLists.mClothes.mList.begin();
            return mClothing != mContainer->mLists.mClothes.mList.end();

        case ContainerStore::Type_Ingredient:

            mIngredient = mContainer->mLists.mIngreds.mList.begin();
            return mIngredient != mContainer->mLists.mIngreds.mList.end();

        case ContainerStore::Type_Light:

            mLight = mContainer->mLists.mLights.mList.begin();
            return mLight != mContainer->mLists.mLights.mList.end();

        case ContainerStore::Type_Lockpick:

            mLockpick = mContainer->mLists.mLockpicks.mList.begin();
            return mLockpick != mContainer->mLists.mLockpicks.mList.end();

        case ContainerStore::Type_Miscellaneous:

            mMiscellaneous = mContainer->mLists.mMiscItems.mList.begin();
            return mMiscellaneous != mContainer->mLists.mMiscItems.mList.end();

        case ContainerStore::Type_Probe:

            mProbe = mContainer->mLists.mProbes.mList.begin();
            return mProbe != mContainer->mLists.mProbes.mList.end();

        case ContainerStore::Type_Repair:

            mRepair = mContainer->mLists.mRepairs.mList.begin();
            return mRepair != mContainer->mLists.mRepairs.mList.end();

        case ContainerStore::Type_Weapon:

            mWeapon = mContainer->mLists.mWeapons.mList.begin();
            return mWeapon != mContainer->mLists.mWeapons.mList.end();
    }

    return false;
}

template <class PtrType>
bool MWWorld::ContainerStoreIteratorBase<PtrType>::incIterator()
{
    switch (mType)
    {
        case ContainerStore::Type_Potion:

            ++mPotion;
            return mPotion == mContainer->mLists.mPotions.mList.end();

        case ContainerStore::Type_Apparatus:

            ++mApparatus;
            return mApparatus == mContainer->mLists.mAppas.mList.end();

        case ContainerStore::Type_Armor:

            ++mArmor;
            return mArmor == mContainer->mLists.mArmors.mList.end();

        case ContainerStore::Type_Book:

            ++mBook;
            return mBook == mContainer->mLists.mBooks.mList.end();

        case ContainerStore::Type_Clothing:

            ++mClothing;
            return mClothing == mContainer->mLists.mClothes.mList.end();

        case ContainerStore::Type_Ingredient:

            ++mIngredient;
            return mIngredient == mContainer->mLists.mIngreds.mList.end();

        case ContainerStore::Type_Light:

            ++mLight;
            return mLight == mContainer->mLists.mLights.mList.end();

        case ContainerStore::Type_Lockpick:

            ++mLockpick;
            return mLockpick == mContainer->mLists.mLockpicks.mList.end();

        case ContainerStore::Type_Miscellaneous:

            ++mMiscellaneous;
            return mMiscellaneous == mContainer->mLists.mMiscItems.mList.end();

        case ContainerStore::Type_Probe:

            ++mProbe;
            return mProbe == mContainer->mLists.mProbes.mList.end();

        case ContainerStore::Type_Repair:

            ++mRepair;
            return mRepair == mContainer->mLists.mRepairs.mList.end();

        case ContainerStore::Type_Weapon:

            ++mWeapon;
            return mWeapon == mContainer->mLists.mWeapons.mList.end();
    }

    return true;
}

template <class PtrType>
template <class T>
bool MWWorld::ContainerStoreIteratorBase<PtrType>::isEqual(const ContainerStoreIteratorBase<T>& other) const
{
    if (mContainer != other.mContainer)
        return false;

    if (mType != other.mType)
        return false;

    switch (mType)
    {
        case ContainerStore::Type_Potion:
            return mPotion == other.mPotion;
        case ContainerStore::Type_Apparatus:
            return mApparatus == other.mApparatus;
        case ContainerStore::Type_Armor:
            return mArmor == other.mArmor;
        case ContainerStore::Type_Book:
            return mBook == other.mBook;
        case ContainerStore::Type_Clothing:
            return mClothing == other.mClothing;
        case ContainerStore::Type_Ingredient:
            return mIngredient == other.mIngredient;
        case ContainerStore::Type_Light:
            return mLight == other.mLight;
        case ContainerStore::Type_Lockpick:
            return mLockpick == other.mLockpick;
        case ContainerStore::Type_Miscellaneous:
            return mMiscellaneous == other.mMiscellaneous;
        case ContainerStore::Type_Probe:
            return mProbe == other.mProbe;
        case ContainerStore::Type_Repair:
            return mRepair == other.mRepair;
        case ContainerStore::Type_Weapon:
            return mWeapon == other.mWeapon;
        case -1:
            return true;
    }

    return false;
}

template <class PtrType>
PtrType* MWWorld::ContainerStoreIteratorBase<PtrType>::operator->() const
{
    mPtr = **this;
    return &mPtr;
}

template <class PtrType>
PtrType MWWorld::ContainerStoreIteratorBase<PtrType>::operator*() const
{
    PtrType ptr;

    switch (mType)
    {
        case ContainerStore::Type_Potion:
            ptr = PtrType(&*mPotion, nullptr);
            break;
        case ContainerStore::Type_Apparatus:
            ptr = PtrType(&*mApparatus, nullptr);
            break;
        case ContainerStore::Type_Armor:
            ptr = PtrType(&*mArmor, nullptr);
            break;
        case ContainerStore::Type_Book:
            ptr = PtrType(&*mBook, nullptr);
            break;
        case ContainerStore::Type_Clothing:
            ptr = PtrType(&*mClothing, nullptr);
            break;
        case ContainerStore::Type_Ingredient:
            ptr = PtrType(&*mIngredient, nullptr);
            break;
        case ContainerStore::Type_Light:
            ptr = PtrType(&*mLight, nullptr);
            break;
        case ContainerStore::Type_Lockpick:
            ptr = PtrType(&*mLockpick, nullptr);
            break;
        case ContainerStore::Type_Miscellaneous:
            ptr = PtrType(&*mMiscellaneous, nullptr);
            break;
        case ContainerStore::Type_Probe:
            ptr = PtrType(&*mProbe, nullptr);
            break;
        case ContainerStore::Type_Repair:
            ptr = PtrType(&*mRepair, nullptr);
            break;
        case ContainerStore::Type_Weapon:
            ptr = PtrType(&*mWeapon, nullptr);
            break;
    }

    if (ptr.isEmpty())
        throw std::runtime_error("invalid iterator");

    ptr.setContainerStore(mContainer);

    return ptr;
}

template <class PtrType>
MWWorld::ContainerStoreIteratorBase<PtrType>& MWWorld::ContainerStoreIteratorBase<PtrType>::operator++()
{
    do
    {
        if (incIterator())
            nextType();
    } while (mType != -1 && !(**this).getCellRef().getCount());

    return *this;
}

template <class PtrType>
MWWorld::ContainerStoreIteratorBase<PtrType> MWWorld::ContainerStoreIteratorBase<PtrType>::operator++(int)
{
    ContainerStoreIteratorBase<PtrType> iter(*this);
    ++*this;
    return iter;
}

template <class PtrType>
MWWorld::ContainerStoreIteratorBase<PtrType>& MWWorld::ContainerStoreIteratorBase<PtrType>::operator=(
    const ContainerStoreIteratorBase<PtrType>& rhs)
{
    if (this != &rhs)
    {
        copy(rhs);
    }
    return *this;
}

template <class PtrType>
int MWWorld::ContainerStoreIteratorBase<PtrType>::getType() const
{
    return mType;
}

template <class PtrType>
const MWWorld::ContainerStore* MWWorld::ContainerStoreIteratorBase<PtrType>::getContainerStore() const
{
    return mContainer;
}

template <class PtrType>
MWWorld::ContainerStoreIteratorBase<PtrType>::ContainerStoreIteratorBase(ContainerStoreType container)
    : mType(-1)
    , mMask(0)
    , mContainer(container)
{
}

template <class PtrType>
MWWorld::ContainerStoreIteratorBase<PtrType>::ContainerStoreIteratorBase(int mask, ContainerStoreType container)
    : mType(0)
    , mMask(mask)
    , mContainer(container)
{
    nextType();

    if (mType == -1 || (**this).getCellRef().getCount())
        return;

    ++*this;
}

template <class PtrType>
MWWorld::ContainerStoreIteratorBase<PtrType>::ContainerStoreIteratorBase(
    ContainerStoreType container, typename Iterator<ESM::Potion>::type iterator)
    : mType(MWWorld::ContainerStore::Type_Potion)
    , mMask(MWWorld::ContainerStore::Type_All)
    , mContainer(container)
    , mPotion(iterator)
{
}

template <class PtrType>
MWWorld::ContainerStoreIteratorBase<PtrType>::ContainerStoreIteratorBase(
    ContainerStoreType container, typename Iterator<ESM::Apparatus>::type iterator)
    : mType(MWWorld::ContainerStore::Type_Apparatus)
    , mMask(MWWorld::ContainerStore::Type_All)
    , mContainer(container)
    , mApparatus(iterator)
{
}

template <class PtrType>
MWWorld::ContainerStoreIteratorBase<PtrType>::ContainerStoreIteratorBase(
    ContainerStoreType container, typename Iterator<ESM::Armor>::type iterator)
    : mType(MWWorld::ContainerStore::Type_Armor)
    , mMask(MWWorld::ContainerStore::Type_All)
    , mContainer(container)
    , mArmor(iterator)
{
}

template <class PtrType>
MWWorld::ContainerStoreIteratorBase<PtrType>::ContainerStoreIteratorBase(
    ContainerStoreType container, typename Iterator<ESM::Book>::type iterator)
    : mType(MWWorld::ContainerStore::Type_Book)
    , mMask(MWWorld::ContainerStore::Type_All)
    , mContainer(container)
    , mBook(iterator)
{
}

template <class PtrType>
MWWorld::ContainerStoreIteratorBase<PtrType>::ContainerStoreIteratorBase(
    ContainerStoreType container, typename Iterator<ESM::Clothing>::type iterator)
    : mType(MWWorld::ContainerStore::Type_Clothing)
    , mMask(MWWorld::ContainerStore::Type_All)
    , mContainer(container)
    , mClothing(iterator)
{
}

template <class PtrType>
MWWorld::ContainerStoreIteratorBase<PtrType>::ContainerStoreIteratorBase(
    ContainerStoreType container, typename Iterator<ESM::Ingredient>::type iterator)
    : mType(MWWorld::ContainerStore::Type_Ingredient)
    , mMask(MWWorld::ContainerStore::Type_All)
    , mContainer(container)
    , mIngredient(iterator)
{
}

template <class PtrType>
MWWorld::ContainerStoreIteratorBase<PtrType>::ContainerStoreIteratorBase(
    ContainerStoreType container, typename Iterator<ESM::Light>::type iterator)
    : mType(MWWorld::ContainerStore::Type_Light)
    , mMask(MWWorld::ContainerStore::Type_All)
    , mContainer(container)
    , mLight(iterator)
{
}

template <class PtrType>
MWWorld::ContainerStoreIteratorBase<PtrType>::ContainerStoreIteratorBase(
    ContainerStoreType container, typename Iterator<ESM::Lockpick>::type iterator)
    : mType(MWWorld::ContainerStore::Type_Lockpick)
    , mMask(MWWorld::ContainerStore::Type_All)
    , mContainer(container)
    , mLockpick(iterator)
{
}

template <class PtrType>
MWWorld::ContainerStoreIteratorBase<PtrType>::ContainerStoreIteratorBase(
    ContainerStoreType container, typename Iterator<ESM::Miscellaneous>::type iterator)
    : mType(MWWorld::ContainerStore::Type_Miscellaneous)
    , mMask(MWWorld::ContainerStore::Type_All)
    , mContainer(container)
    , mMiscellaneous(iterator)
{
}

template <class PtrType>
MWWorld::ContainerStoreIteratorBase<PtrType>::ContainerStoreIteratorBase(
    ContainerStoreType container, typename Iterator<ESM::Probe>::type iterator)
    : mType(MWWorld::ContainerStore::Type_Probe)
    , mMask(MWWorld::ContainerStore::Type_All)
    , mContainer(container)
    , mProbe(iterator)
{
}

template <class PtrType>
MWWorld::ContainerStoreIteratorBase<PtrType>::ContainerStoreIteratorBase(
    ContainerStoreType container, typename Iterator<ESM::Repair>::type iterator)
    : mType(MWWorld::ContainerStore::Type_Repair)
    , mMask(MWWorld::ContainerStore::Type_All)
    , mContainer(container)
    , mRepair(iterator)
{
}

template <class PtrType>
MWWorld::ContainerStoreIteratorBase<PtrType>::ContainerStoreIteratorBase(
    ContainerStoreType container, typename Iterator<ESM::Weapon>::type iterator)
    : mType(MWWorld::ContainerStore::Type_Weapon)
    , mMask(MWWorld::ContainerStore::Type_All)
    , mContainer(container)
    , mWeapon(iterator)
{
}

template <class T, class U>
bool MWWorld::operator==(const ContainerStoreIteratorBase<T>& left, const ContainerStoreIteratorBase<U>& right)
{
    return left.isEqual(right);
}

template <class T, class U>
bool MWWorld::operator!=(const ContainerStoreIteratorBase<T>& left, const ContainerStoreIteratorBase<U>& right)
{
    return !(left == right);
}

template class MWWorld::ContainerStoreIteratorBase<MWWorld::Ptr>;
template class MWWorld::ContainerStoreIteratorBase<MWWorld::ConstPtr>;

template bool MWWorld::operator==(
    const ContainerStoreIteratorBase<Ptr>& left, const ContainerStoreIteratorBase<Ptr>& right);
template bool MWWorld::operator!=(
    const ContainerStoreIteratorBase<Ptr>& left, const ContainerStoreIteratorBase<Ptr>& right);
template bool MWWorld::operator==(
    const ContainerStoreIteratorBase<ConstPtr>& left, const ContainerStoreIteratorBase<ConstPtr>& right);
template bool MWWorld::operator!=(
    const ContainerStoreIteratorBase<ConstPtr>& left, const ContainerStoreIteratorBase<ConstPtr>& right);
template bool MWWorld::operator==(
    const ContainerStoreIteratorBase<ConstPtr>& left, const ContainerStoreIteratorBase<Ptr>& right);
template bool MWWorld::operator!=(
    const ContainerStoreIteratorBase<ConstPtr>& left, const ContainerStoreIteratorBase<Ptr>& right);
template bool MWWorld::operator==(
    const ContainerStoreIteratorBase<Ptr>& left, const ContainerStoreIteratorBase<ConstPtr>& right);
template bool MWWorld::operator!=(
    const ContainerStoreIteratorBase<Ptr>& left, const ContainerStoreIteratorBase<ConstPtr>& right);

template void MWWorld::ContainerStoreIteratorBase<MWWorld::Ptr>::copy(const ContainerStoreIteratorBase<Ptr>& src);
template void MWWorld::ContainerStoreIteratorBase<MWWorld::ConstPtr>::copy(const ContainerStoreIteratorBase<Ptr>& src);
template void MWWorld::ContainerStoreIteratorBase<MWWorld::ConstPtr>::copy(
    const ContainerStoreIteratorBase<ConstPtr>& src);
