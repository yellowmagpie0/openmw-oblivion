#include <apps/openmw/mwworld/worldmodel.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>

#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <apps/openmw/mwrender/objects.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadbook.hpp>
#include <type_traits>
#include <games/oblivion/rules/dropplacement.hpp>
#include <components/nifbullet/actorragdoll.hpp>
#include <cmath>
#include <set>
#include <stdexcept>

namespace MWWorld
{
    struct WorldModel::PreparedLooseWeaponAdmission::Data
    {
        struct Entry
        {
            // Destroy borrowed resource preparations before their private node.
            std::variant<std::unique_ptr<CellStore::PreparedInsertion<ESM4::Weapon>>,
                std::unique_ptr<CellStore::PreparedInsertion<ESM4::Armor>>,
                std::unique_ptr<CellStore::PreparedInsertion<ESM4::MiscItem>>,
                std::unique_ptr<CellStore::PreparedInsertion<ESM4::Clothing>>,
                std::unique_ptr<CellStore::PreparedInsertion<ESM4::Ammunition>>,
                std::unique_ptr<CellStore::PreparedInsertion<ESM4::Key>>,
                std::unique_ptr<CellStore::PreparedInsertion<ESM4::Light>>,
                std::unique_ptr<CellStore::PreparedInsertion<ESM4::Ingredient>>,
                std::unique_ptr<CellStore::PreparedInsertion<ESM4::Apparatus>>,
                std::unique_ptr<CellStore::PreparedInsertion<ESM4::Book>>> mCell;
            CellStore* mOwner = nullptr;
            MWRender::Objects* mObjects = nullptr;
            std::unique_ptr<MWRender::Objects::PreparedModel> mModel;
            MWPhysics::PhysicsSystem* mPhysics = nullptr;
            std::unique_ptr<MWPhysics::PreparedLooseObject> mBody;
            bool mModelPublished = false, mBodyPublished = false;

            bool currentCell() const
            {
                return std::visit([&](const auto& insertion) {
                    return insertion && mOwner->validatePreparedInsertion(*insertion);
                }, mCell);
            }

            void publishCell()
            {
                std::visit([&](auto& insertion) { mOwner->commitPreparedInsertion(*insertion); }, mCell);
            }
        };
        std::vector<Entry> mEntries;
        std::vector<Ptr> mReferences;
        std::unique_ptr<PreparedPtrReplacement> mRegistry;
        bool mConsumed = false;

        bool current() const
        {
            // Retire borrowed cells/references before any dereference after
            // World destruction, clear or a scene callback changing registry.
            if (mConsumed || !mRegistry->isValid()) return false;
            for (std::size_t i = 0; i < mEntries.size(); ++i)
            {
                const auto& entry = mEntries[i];
                if (!entry.mModel->hasLiveOwner() || !entry.mBody->hasLiveOwner()
                    || !entry.currentCell()
                    || (entry.mModelPublished
                        ? !entry.mObjects->validatePublishedModel(*entry.mModel)
                        : !entry.mObjects->validatePreparedModel(*entry.mModel))
                    || (entry.mBodyPublished
                        ? !entry.mPhysics->hasLooseObject(mReferences[i])
                        : !entry.mPhysics->validatePreparedLooseObject(*entry.mBody)))
                    return false;
            }
            return true;
        }

        void rollback()
        {
            // Reverse order also removes shared-cell children before its root.
            for (std::size_t i = mEntries.size(); i-- > 0;)
            {
                auto& entry = mEntries[i];
                if (entry.mBodyPublished && entry.mBody->hasLiveOwner())
                    entry.mPhysics->removeLooseObject(mReferences[i]);
                if (entry.mModelPublished && entry.mModel->hasLiveOwner())
                    entry.mObjects->rollbackModelAdmission(*entry.mModel);
            }
            mConsumed = true;
        }
    };

    WorldModel::PreparedLooseWeaponAdmission::PreparedLooseWeaponAdmission(std::unique_ptr<Data> data)
        : mData(std::move(data)) {}
    WorldModel::PreparedLooseWeaponAdmission::~PreparedLooseWeaponAdmission() = default;

    bool WorldModel::PreparedLooseWeaponAdmission::isValid() const
    {
        return mData && mData->current();
    }

    std::span<const Ptr> WorldModel::PreparedLooseWeaponAdmission::references() const noexcept
    {
        return mData ? std::span<const Ptr>(mData->mReferences) : std::span<const Ptr>{};
    }

    Ptr WorldModel::PreparedLooseWeaponAdmission::commit()
    {
        return commit(LooseWeaponPublicationHooks{});
    }

    Ptr WorldModel::PreparedLooseWeaponAdmission::commit(const LooseWeaponPublicationHooks& hooks)
    {
        if (bool(hooks.mValidate) != bool(hooks.mPublish))
            throw std::invalid_argument("loose weapon compound publication requires both hooks");
        if (!isValid() || (hooks.mValidate && !hooks.mValidate(hooks.mContext)) || !isValid()) return {};
        auto& data = *mData;
        try
        {
            // All external scene admissions precede every physical admission.
            // A later scene callback can invalidate an earlier model or any
            // source without encountering a partly published physical group.
            for (std::size_t i = 0; i < data.mEntries.size(); ++i)
            {
                auto& entry = data.mEntries[i];
                const MWRender::Objects::PreparedModel* sibling = nullptr;
                for (std::size_t j = 0; j < i; ++j)
                    if (data.mEntries[j].mOwner == entry.mOwner && data.mEntries[j].mObjects == entry.mObjects)
                    {
                        sibling = data.mEntries[j].mModel.get();
                        break;
                    }
                // Pending roots in the same cell become valid after rebasing
                // onto the transaction's admitted sibling, inside commitModel.
                if (!data.mRegistry->isValid() || !entry.mModel->hasLiveOwner()
                    || !entry.mBody->hasLiveOwner()
                    || !entry.currentCell()
                    || !entry.mObjects->commitModel(*entry.mModel, sibling))
                    throw std::logic_error("loose weapon group changed during scene publication");
                entry.mModelPublished = true;
            }
            if (!data.current())
                throw std::logic_error("loose weapon group changed after scene publication");
            for (auto& entry : data.mEntries)
            {
                if (!entry.mPhysics->commitLooseObject(*entry.mBody))
                    throw std::logic_error("loose weapon group physical admission rejected");
                entry.mBodyPublished = true;
            }
            // Final callback-free validation precedes all source/contact/serial
            // writes. One hook and registry swap publish the entire group.
            if (!data.current() || (hooks.mValidate && !hooks.mValidate(hooks.mContext)) || !data.current())
                throw std::logic_error("loose weapon compound inputs changed before publication");
            if (hooks.mPublish) hooks.mPublish(hooks.mContext);
            data.mRegistry->commit();
            for (auto& entry : data.mEntries) entry.publishCell();
            data.mConsumed = true;
            return data.mReferences.front();
        }
        catch (...)
        {
            data.rollback();
            throw;
        }
    }

    std::unique_ptr<WorldModel::PreparedLooseWeaponAdmission> WorldModel::prepareLooseWeaponAdmission(
        CellStore& cell, const LiveCellRef<ESM4::Weapon>& reference,
        MWRender::Objects& objects, MWPhysics::PhysicsSystem& physics,
        const std::string& model, const osg::Quat& rotation, unsigned nodeMask,
        const NifBullet::ActorRagdollDefinition& definition, float lengthScale,
        std::span<const btTransform> poses, int collisionGroup, int collisionMask)
    {
        const std::array<LooseWeaponAdmission, 1> admissions{{
            {cell, reference, objects, physics, model, rotation, nodeMask, definition, lengthScale,
                poses, collisionGroup, collisionMask}}};
        return prepareLooseWeaponAdmissions(admissions);
    }

    std::unique_ptr<WorldModel::PreparedLooseWeaponAdmission> WorldModel::prepareLooseWeaponAdmissions(
        std::span<const LooseWeaponAdmission> admissions, std::span<const Ptr> inventoryInsertions)
    {
        if (admissions.empty()) throw std::invalid_argument("loose weapon group must not be empty");
        auto data = std::make_unique<PreparedLooseWeaponAdmission::Data>();
        data->mEntries.reserve(admissions.size());
        data->mReferences.reserve(admissions.size());
        const auto residents = getResidentPtrs();
        std::set<ESM::FormKey> keys;
        for (const auto& admission : admissions)
        {
            auto& cell = admission.mCell;
            const auto& model = admission.mModel;
            const auto found = mCells.find(cell.getCell()->getId());
            std::visit([&](const auto& borrowed) {
                const auto& reference = borrowed.get();
                using Record = std::remove_cv_t<std::remove_pointer_t<decltype(reference.mBase)>>;
                const auto* placed = reference.mRef.getNativeReference();
                const auto baseKey = reference.mBase
                    ? mStore.get<Record>().findFormKey(reference.mBase->mId) : std::nullopt;
                const auto cellKey = mStore.get<ESM4::Cell>().findFormKey(cell.getCell()->getId());
                if (found == mCells.end() || &found->second != &cell || !placed
                    || !reference.mBase || mStore.get<Record>().search(reference.mBase->mId) != reference.mBase
                    || !baseKey || !baseKey->isContent() || !cellKey || !cellKey->isContent()
                    || placed->mBaseObj != reference.mBase->mId || placed->mBaseKey != *baseKey
                    || placed->mParent != cell.getCell()->getId() || placed->mParentKey != *cellKey
                    || !placed->mId.isZeroOrUnset() || !placed->mFormKey.isDynamic()
                    || placed->mFormKey.mValue == 0 || reference.mRef.getCount(false) <= 0
                    || (!std::is_same_v<Record, ESM4::Ammunition> && !std::is_same_v<Record, ESM4::MiscItem>
                        && !std::is_same_v<Record, ESM4::Book> && reference.mRef.getCount(false) != 1)
                    || model.empty())
                    throw std::invalid_argument("loose weapon admission requires an identified native instance and managed native cell");
                const float scale = reference.mRef.getScale();
                if (ESM4::droppedReferenceScale(scale) != scale)
                    throw std::invalid_argument("loose weapon admission requires a resolved native reference scale");
                // A caller can construct a FormKey struct directly, bypassing the
                // validated factory. Do not publish an identity its save reader rejects.
                ESM::FormKey::dynamic(placed->mFormKey.mNamespace, placed->mFormKey.mValue);
                if (reference.isDeleted() || !reference.mData.isEnabled())
                    throw std::invalid_argument("loose weapon admission requires a live enabled instance");
                if (const auto condition = reference.mRef.getNativeItemCondition())
                {
                    if constexpr (std::is_same_v<Record, ESM4::MiscItem> || std::is_same_v<Record, ESM4::Clothing>
                        || std::is_same_v<Record, ESM4::Ammunition> || std::is_same_v<Record, ESM4::Key>
                        || std::is_same_v<Record, ESM4::Light> || std::is_same_v<Record, ESM4::Ingredient>
                        || std::is_same_v<Record, ESM4::Apparatus> || std::is_same_v<Record, ESM4::Book>)
                        throw std::invalid_argument("loose miscellaneous prop/clothing cannot have durability");
                    else if (!std::isfinite(*condition) || *condition < 0
                        || reference.mBase->mData.health == 0 || *condition > reference.mBase->mData.health)
                        throw std::invalid_argument("loose weapon condition exceeds native base health");
                }
                const auto charge = reference.mRef.getEnchantmentCharge();
                if constexpr (std::is_same_v<Record, ESM4::MiscItem> || std::is_same_v<Record, ESM4::Key>
                    || std::is_same_v<Record, ESM4::Light> || std::is_same_v<Record, ESM4::Ingredient>
                    || std::is_same_v<Record, ESM4::Apparatus> || std::is_same_v<Record, ESM4::Book>)
                {
                    if (charge != -1.f)
                        throw std::invalid_argument("loose miscellaneous prop cannot have enchantment charge");
                }
                else if (!std::isfinite(charge) || (charge != -1.f && (charge < 0
                    || reference.mBase->mEnchantment.isZeroOrUnset()
                    || charge > reference.mBase->mEnchantmentPoints)))
                    throw std::invalid_argument("loose weapon charge exceeds native enchantment capacity");
                for (const auto& resident : residents)
                    if (resident.getCellRef().getFormKey() == placed->mFormKey)
                        throw std::invalid_argument("loose weapon stable identity already exists");
                if (!keys.insert(placed->mFormKey).second)
                    throw std::invalid_argument("loose weapon group has duplicate stable identities");
                auto& entry = data->mEntries.emplace_back();
                entry.mCell = cell.prepareInsertion(reference);
                entry.mOwner = &cell;
                entry.mObjects = &admission.mObjects;
                entry.mPhysics = &admission.mPhysics;
                data->mReferences.push_back(std::visit([&](auto& insertion) {
                    return Ptr(insertion->get(), &cell);
                }, entry.mCell));
            }, admission.mReference);
        }
        // Assign all local RefNums from one private registry copy, preserving
        // public counters and all original caller references on cancellation.
        // Disarm may split a spare stack while equipping one instance. Publish
        // those private inventory nodes in the same registry swap as the drop.
        std::vector<Ptr> inserted = data->mReferences;
        for (const auto& item : inventoryInsertions)
        {
            if (item.isEmpty() || !item.getContainerStore() || item.isInCell())
                throw std::invalid_argument("loose drop inventory insertion requires a detached inventory item");
            inserted.push_back(item);
        }
        data->mRegistry = std::make_unique<PreparedPtrReplacement>(preparePtrReplacement({}, inserted));
        for (std::size_t i = 0; i < admissions.size(); ++i)
        {
            const auto& admission = admissions[i];
            auto& entry = data->mEntries[i];
            const auto& ptr = data->mReferences[i];
            entry.mModel = entry.mObjects->prepareModel(ptr, admission.mModel, admission.mRotation, admission.mNodeMask,
                admission.mDefinition.mSourceHash.empty() ? nullptr : &admission.mDefinition);
            const float scale = ptr.getCellRef().getScale();
            std::optional<NifBullet::ActorRagdollDefinition> scaled;
            if (scale != 1.f)
                scaled = NifBullet::ragdollDefinitionWithNativeScaledProperties(admission.mDefinition, scale);
            entry.mBody = entry.mPhysics->prepareLooseObject(ptr, scaled ? *scaled : admission.mDefinition,
                admission.mLengthScale, admission.mPoses, admission.mCollisionGroup, admission.mCollisionMask,
                entry.mModel->looseSceneBinding());
        }
        return std::unique_ptr<PreparedLooseWeaponAdmission>(new PreparedLooseWeaponAdmission(std::move(data)));
    }
}
