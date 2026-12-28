#include <components/settings/scenedetail.hpp>
#include "objects.hpp"

#include <osg/Group>
#include <osgUtil/CullVisitor>
#include <bit>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <osg/UserDataContainer>

#include <components/esm/gameprofile.hpp>
#include <components/esm4/loadligh.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/resource/scenemanager.hpp>
#include <components/misc/resourcehelpers.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <components/sceneutil/positionattitudetransform.hpp>
#include <components/sceneutil/unrefqueue.hpp>
#include <components/sceneutil/actorragdollpose.hpp>

#include "../mwbase/environment.hpp"
#include "../mwbase/world.hpp"
#include "../mwworld/class.hpp"
#include "../mwworld/ptr.hpp"

#include "animation.hpp"
#include "looseobjectscenebinding.hpp"
#include "creatureanimation.hpp"
#include "esm4npcanimation.hpp"
#include "npcanimation.hpp"
#include "vismask.hpp"

namespace MWRender
{

    namespace
    {
        // Cull only the visual representation. Physics, detection, AI,
        // activation and save ownership must not depend on video preferences.
        class DetailCull final : public osg::NodeCallback
        {
            using Distance = std::atomic<float> Settings::SceneDetail::*;
            Distance mRange;

        public:
            explicit DetailCull(const MWWorld::Ptr& ptr)
            {
                if (ptr.getType() == ESM::REC_TREE4)
                    mRange = &Settings::SceneDetail::mTreeDistance;
                else if (ptr.getClass().isActor())
                    mRange = &Settings::SceneDetail::mActorDistance;
                else if (ptr.getClass().isItem(ptr))
                    mRange = &Settings::SceneDetail::mItemDistance;
                else
                    mRange = &Settings::SceneDetail::mObjectDistance;
            }

            void operator()(osg::Node* node, osg::NodeVisitor* visitor) override
            {
                if (auto* options = Settings::SceneDetail::active())
                {
                    if (mRange == &Settings::SceneDetail::mTreeDistance)
                    {
                        auto* cull = dynamic_cast<osgUtil::CullVisitor*>(visitor);
                        if (cull && cull->getCurrentCamera())
                        {
                            const auto& name = cull->getCurrentCamera()->getName();
                            if (name == "LocalMapCamera" || (!options->mCanopyShadows && name == "ShadowCamera"))
                                return;
                        }
                    }
                    const float distance = (options->*mRange).load(std::memory_order_relaxed);
                    if (distance > 0)
                    {
                        // A transform's cull callback runs in local space.
                        const auto& scale = static_cast<SceneUtil::PositionAttitudeTransform*>(node)->getScale();
                        const auto& eye = visitor->getEyePoint();
                        const osg::Vec3f offset(eye.x() * scale.x(), eye.y() * scale.y(), eye.z() * scale.z());
                        const float limit = distance + node->getBound().radius();
                        if (offset.length2() > limit * limit)
                            return;
                    }
                }
                traverse(node, visitor);
            }
        };
    }

    Objects::Objects(Resource::ResourceSystem* resourceSystem, const osg::ref_ptr<osg::Group>& rootNode,
        SceneUtil::UnrefQueue& unrefQueue)
        : mRootNode(rootNode)
        , mResourceSystem(resourceSystem)
        , mUnrefQueue(unrefQueue)
    {
    }

    Objects::~Objects()
    {
        for (auto& [reference, binding] : mLooseSceneBindings)
            binding->retire();
        mObjects.clear();

        for (CellMap::iterator iter = mCellSceneNodes.begin(); iter != mCellSceneNodes.end(); ++iter)
            iter->second->getParent(0)->removeChild(iter->second);
        mCellSceneNodes.clear();
    }

    struct Objects::PreparedModel::Data
    {
        Objects* mOwner = nullptr;
        std::weak_ptr<const char> mIdentity;
        std::function<bool()> mReferenceValid;
        MWWorld::Ptr mPtr;
        MWWorld::CellStore* mCell = nullptr;
        ESM::Position mPosition;
        float mScale = 1;
        osg::Quat mRotation;
        osg::Vec3f mAdjustedScale;
        unsigned mNodeMask = 0;
        int mCount = 0;
        osg::ref_ptr<osg::Group> mCellNode;
        osg::ref_ptr<SceneUtil::PositionAttitudeTransform> mInsert;
        osg::ref_ptr<Animation> mAnimation;
        CellMap::node_type mCellEntry;
        PtrAnimationMap::node_type mObjectEntry;
        bool mNewCell = false;
        bool mPublished = false;
        bool mConsumed = false;
        ObjectAnimation* mPhysicalBinding = nullptr;
        SceneUtil::ActorRagdollLocalPose mPhysicalLocal;
        std::shared_ptr<LooseObjectSceneBinding> mSceneBinding;
        LooseSceneMap::node_type mSceneEntry;
        ~Data()
        {
            if (mSceneBinding && !mPublished)
                mSceneBinding->retire();
        }
    };

    Objects::PreparedModel::PreparedModel(std::unique_ptr<Data> data) : mData(std::move(data)) {}
    Objects::PreparedModel::~PreparedModel() = default;
    bool Objects::PreparedModel::hasLiveOwner() const noexcept
    { return mData && !mData->mIdentity.expired(); }
    osg::Vec3f Objects::PreparedModel::worldBoundCenter() const
    {
        if (!hasLiveOwner() || !mData->mInsert->getBound().valid())
            throw std::invalid_argument("prepared native model has no valid world bound");
        return mData->mInsert->getBound().center();
    }
    float Objects::PreparedModel::worldBoundRadius() const
    {
        if (!hasLiveOwner() || !mData->mInsert->getBound().valid())
            throw std::invalid_argument("prepared native model has no valid world bound");
        return mData->mInsert->getBound().radius();
    }
    std::shared_ptr<const LooseObjectSceneBinding> Objects::PreparedModel::looseSceneBinding() const noexcept
    { return mData ? mData->mSceneBinding : nullptr; }

    void Objects::retireLooseSceneBinding(const MWWorld::LiveCellRefBase* reference) noexcept
    {
        const auto found = mLooseSceneBindings.find(reference);
        if (found == mLooseSceneBindings.end()) return;
        found->second->retire();
        mLooseSceneBindings.erase(found);
    }

    std::unique_ptr<Objects::PreparedModel> Objects::prepareModel(const MWWorld::Ptr& ptr,
        const std::string& model, const osg::Quat& rotation, unsigned nodeMask,
        const NifBullet::ActorRagdollDefinition* physicalDefinition, std::function<bool()> referenceValid)
    {
        if (referenceValid && !referenceValid())
            throw std::invalid_argument("prepared model reference is retired");
        if (ptr.isEmpty() || !ptr.isInCell() || ptr.getClass().isActor() || ptr.getClass().useAnim()
            || ptr.getContainerStore()
            || ptr.getCellRef().getCount() <= 0 || ptr.getRefData().getBaseNode() || mObjects.contains(ptr.mRef))
            throw std::invalid_argument("prepared model requires an unregistered non-animated world object");
        auto data = std::make_unique<PreparedModel::Data>();
        data->mOwner = this;
        data->mIdentity = mModelPreparationIdentity;
        data->mReferenceValid = std::move(referenceValid);
        data->mPtr = ptr;
        data->mCell = ptr.getCell();
        data->mPosition = ptr.getRefData().getPosition();
        data->mScale = ptr.getCellRef().getScale();
        data->mRotation = rotation;
        data->mNodeMask = nodeMask;
        data->mCount = ptr.getCellRef().getCount();
        for (unsigned axis = 0; axis < 3; ++axis)
            if (!std::isfinite(data->mPosition.pos[axis]) || !std::isfinite(data->mPosition.rot[axis]))
                throw std::invalid_argument("nonfinite prepared model placement");
        if (!std::isfinite(data->mScale) || data->mScale <= 0)
            throw std::invalid_argument("invalid prepared model scale");
        double norm = 0;
        for (unsigned axis = 0; axis < 4; ++axis)
        {
            if (!std::isfinite(rotation[axis]))
                throw std::invalid_argument("nonfinite prepared model rotation");
            norm += rotation[axis] * rotation[axis];
        }
        if (std::abs(norm - 1.) > 1e-5)
            throw std::invalid_argument("prepared model rotation is not a unit quaternion");
        data->mInsert = new SceneUtil::PositionAttitudeTransform;
        data->mInsert->setPosition(data->mPosition.asVec3());
        data->mInsert->setAttitude(rotation);
        osg::Vec3f scale(data->mScale, data->mScale, data->mScale);
        ptr.getClass().adjustScale(ptr, scale, true);
        for (unsigned axis = 0; axis < 3; ++axis)
            if (!std::isfinite(scale[axis]) || scale[axis] <= 0)
                throw std::invalid_argument("invalid adjusted prepared model scale");
        data->mInsert->setScale(scale);
        data->mAdjustedScale = scale;
        data->mInsert->setNodeMask(nodeMask);
        if (Settings::SceneDetail::active())
            data->mInsert->addCullCallback(new DetailCull(ptr));
        data->mInsert->getOrCreateUserDataContainer()->addUserObject(new PtrHolder(ptr));
        // Require a real source template rather than the ordinary error marker.
        // ObjectAnimation subsequently clones this same cached valid template.
        if (!model.empty())
            mResourceSystem->getSceneManager()->getTemplate(VFS::Path::toNormalized(model), true, true);
        if (data->mReferenceValid && !data->mReferenceValid())
            throw std::invalid_argument("prepared model reference retired during source loading");
        // Build the actual animation/model on its detached parent, without
        // changing the live reference's base node.
        const bool allowLight = ptr.getType() != ESM::REC_LIGH4
            || !(ptr.get<ESM4::Light>()->mBase->mData.flags & ESM4::Light::OffDefault);
        osg::ref_ptr<ObjectAnimation> animation = new ObjectAnimation(ptr, osg::ref_ptr<osg::Group>(data->mInsert),
            model, mResourceSystem, false, allowLight);
        data->mAnimation = animation;
        if (physicalDefinition)
        {
            auto placement = Nif::NiTransform::getIdentity();
            placement.mTranslation = data->mPosition.asVec3();
            placement.mScale = data->mScale;
            const auto matrix = osg::Matrixf::rotate(rotation);
            for (unsigned row = 0; row < 3; ++row)
                for (unsigned column = 0; column < 3; ++column)
                    placement.mRotation.mValues[row][column] = matrix(column, row);
            animation->bindLoosePhysicalPose(*physicalDefinition, placement);
            data->mPhysicalLocal = animation->getLoosePhysicalPose()->captureLocalPose();
            data->mPhysicalBinding = animation;
            data->mSceneBinding = std::shared_ptr<LooseObjectSceneBinding>(new LooseObjectSceneBinding(
                *animation, *data->mInsert, *this, *physicalDefinition));
            LooseSceneMap stagedBindings;
            stagedBindings.emplace(ptr.mRef, data->mSceneBinding);
            data->mSceneEntry = stagedBindings.extract(stagedBindings.begin());
        }
        PtrAnimationMap stagedObjects;
        stagedObjects.emplace(ptr.mRef, data->mAnimation);
        data->mObjectEntry = stagedObjects.extract(stagedObjects.begin());
        if (const auto found = mCellSceneNodes.find(data->mCell); found != mCellSceneNodes.end())
            data->mCellNode = found->second;
        else
        {
            data->mNewCell = true;
            data->mCellNode = new osg::Group;
            data->mCellNode->setName("Cell Root");
            if (!data->mCellNode->addChild(data->mInsert))
                throw std::runtime_error("private model parent admission rejected");
            CellMap stagedCells;
            stagedCells.emplace(data->mCell, data->mCellNode);
            data->mCellEntry = stagedCells.extract(stagedCells.begin());
        }
        return std::unique_ptr<PreparedModel>(new PreparedModel(std::move(data)));
    }

    bool Objects::validatePreparedModel(const PreparedModel& prepared) const
    {
        const auto* data = prepared.mData.get();
        if (!data || data->mOwner != this || data->mIdentity.lock() != mModelPreparationIdentity
            || data->mPublished || data->mConsumed || data->mObjectEntry.empty()
            || (data->mReferenceValid && !data->mReferenceValid()))
            return false;
        const auto& ptr = data->mPtr;
        if (data->mPhysicalBinding)
        {
            const auto* root = data->mAnimation->getObjectRoot();
            if (!root || root->getNumParents() != 1 || root->getParent(0) != data->mInsert
                || !data->mInsert->containsNode(root)
                || !data->mPhysicalBinding->getLoosePhysicalPose()->matchesLocalPose(data->mPhysicalLocal)
                || !data->mSceneBinding->isValidFor(ptr) || data->mSceneEntry.empty()
                || mLooseSceneBindings.contains(ptr.mRef)) return false;
        }
        if (ptr.getCell() != data->mCell || ptr.getCellRef().getCount() != data->mCount
            || ptr.getRefData().getBaseNode() || mObjects.contains(ptr.mRef)
            || std::bit_cast<std::uint32_t>(ptr.getCellRef().getScale()) != std::bit_cast<std::uint32_t>(data->mScale))
            return false;
        const auto& pos = ptr.getRefData().getPosition();
        for (unsigned axis = 0; axis < 3; ++axis)
            if (std::bit_cast<std::uint32_t>(pos.pos[axis]) != std::bit_cast<std::uint32_t>(data->mPosition.pos[axis])
                || std::bit_cast<std::uint32_t>(pos.rot[axis]) != std::bit_cast<std::uint32_t>(data->mPosition.rot[axis]))
                return false;
        const auto cell = mCellSceneNodes.find(data->mCell);
        return data->mNewCell ? cell == mCellSceneNodes.end() && !data->mCellEntry.empty()
            : cell != mCellSceneNodes.end() && cell->second == data->mCellNode
                && mRootNode->containsNode(data->mCellNode);
    }

    bool Objects::validatePublishedModel(const PreparedModel& prepared) const
    {
        const auto* data = prepared.mData.get();
        if (!data || data->mOwner != this || data->mIdentity.lock() != mModelPreparationIdentity
            || !data->mPublished || data->mConsumed
            || (data->mReferenceValid && !data->mReferenceValid()))
            return false;
        if (data->mPhysicalBinding)
        {
            const auto* root = data->mAnimation->getObjectRoot();
            if (!root || root->getNumParents() != 1 || root->getParent(0) != data->mInsert
                || !data->mInsert->containsNode(root)
                || !data->mPhysicalBinding->getLoosePhysicalPose()->matchesLocalPose(data->mPhysicalLocal)
                || !data->mSceneBinding->isValidFor(data->mPtr, true)) return false;
        }
        const auto object = mObjects.find(data->mPtr.mRef);
        const auto cell = mCellSceneNodes.find(data->mCell);
        if (object == mObjects.end() || object->second != data->mAnimation
            || data->mPtr.getRefData().getBaseNode() != data->mInsert
            || cell == mCellSceneNodes.end() || cell->second != data->mCellNode
            || !mRootNode->containsNode(data->mCellNode) || !data->mCellNode->containsNode(data->mInsert)
            || data->mInsert->getPosition() != data->mPosition.asVec3()
            || data->mInsert->getAttitude() != data->mRotation
            || data->mInsert->getScale() != data->mAdjustedScale || data->mInsert->getNodeMask() != data->mNodeMask
            || data->mPtr.getCellRef().getCount() != data->mCount
            || std::bit_cast<std::uint32_t>(data->mPtr.getCellRef().getScale())
                != std::bit_cast<std::uint32_t>(data->mScale))
            return false;
        const auto& position = data->mPtr.getRefData().getPosition();
        for (unsigned axis = 0; axis < 3; ++axis)
            if (std::bit_cast<std::uint32_t>(position.pos[axis]) != std::bit_cast<std::uint32_t>(data->mPosition.pos[axis])
                || std::bit_cast<std::uint32_t>(position.rot[axis]) != std::bit_cast<std::uint32_t>(data->mPosition.rot[axis]))
                return false;
        return true;
    }

    bool Objects::commitModel(PreparedModel& prepared, const PreparedModel* cellAdmission)
    {
        auto* pending = prepared.mData.get();
        if (cellAdmission && pending && pending->mOwner == this
            && pending->mIdentity.lock() == mModelPreparationIdentity
            && pending->mNewCell && !pending->mPublished && !pending->mConsumed)
        {
            if (!validatePublishedModel(*cellAdmission)
                || cellAdmission->mData->mCell != pending->mCell)
                return false;
            // Only this transaction's already admitted sibling can replace the
            // detached root. Retain the original placement/count snapshots.
            pending->mCellNode->removeChild(pending->mInsert);
            pending->mCellNode = cellAdmission->mData->mCellNode;
            pending->mNewCell = false;
            pending->mCellEntry = {};
        }
        if (!validatePreparedModel(prepared)) return false;
        auto& data = *prepared.mData;
        osg::Group* parent = data.mNewCell ? mRootNode.get() : data.mCellNode.get();
        osg::Node* child = data.mNewCell ? static_cast<osg::Node*>(data.mCellNode.get()) : data.mInsert.get();
        try
        {
            if (!parent->addChild(child))
                throw std::runtime_error("model scene admission rejected");
            // A parent callback can clear World and destroy a borrowed live
            // reference while addChild runs. Check before any Ptr publication.
            if (data.mReferenceValid && !data.mReferenceValid())
                throw std::logic_error("model reference retired during scene admission");
        }
        catch (...)
        {
            // Include the attempted child if a parent inserts and then throws.
            if (parent->containsNode(child)) parent->removeChild(child);
            throw;
        }
        if (data.mNewCell) mCellSceneNodes.insert(std::move(data.mCellEntry));
        mObjects.insert(std::move(data.mObjectEntry));
        data.mPtr.getRefData().setBaseNode(data.mInsert);
        if (data.mSceneBinding)
        {
            mLooseSceneBindings.insert(std::move(data.mSceneEntry));
            data.mSceneBinding->publish();
        }
        data.mPublished = true;
        return true;
    }

    bool Objects::rollbackModelAdmission(PreparedModel& prepared)
    {
        auto* data = prepared.mData.get();
        if (!data || data->mOwner != this || data->mIdentity.lock() != mModelPreparationIdentity
            || !data->mPublished || data->mConsumed
            || (data->mReferenceValid && !data->mReferenceValid()))
            return false;
        const auto object = mObjects.find(data->mPtr.mRef);
        const auto cell = mCellSceneNodes.find(data->mCell);
        if (object == mObjects.end() || object->second != data->mAnimation
            || data->mPtr.getRefData().getBaseNode() != data->mInsert
            || cell == mCellSceneNodes.end() || cell->second != data->mCellNode
            || !data->mCellNode->containsNode(data->mInsert))
            return false;
        retireLooseSceneBinding(data->mPtr.mRef);
        data->mCellNode->removeChild(data->mInsert);
        data->mPtr.getRefData().setBaseNode(nullptr);
        mObjects.erase(object);
        if (data->mNewCell && data->mCellNode->getNumChildren() == 0)
        {
            mRootNode->removeChild(data->mCellNode);
            mCellSceneNodes.erase(cell);
        }
        data->mPublished = false;
        data->mConsumed = true;
        return true;
    }

    void Objects::insertBegin(const MWWorld::Ptr& ptr)
    {
        assert(mObjects.find(ptr.mRef) == mObjects.end());

        osg::ref_ptr<osg::Group> cellnode;

        CellMap::iterator found = mCellSceneNodes.find(ptr.getCell());
        if (found == mCellSceneNodes.end())
        {
            cellnode = new osg::Group;
            cellnode->setName("Cell Root");
            mRootNode->addChild(cellnode);
            mCellSceneNodes[ptr.getCell()] = cellnode;
        }
        else
            cellnode = found->second;

        osg::ref_ptr<SceneUtil::PositionAttitudeTransform> insert(new SceneUtil::PositionAttitudeTransform);
        cellnode->addChild(insert);

        insert->getOrCreateUserDataContainer()->addUserObject(new PtrHolder(ptr));

        const float* f = ptr.getRefData().getPosition().pos;

        insert->setPosition(osg::Vec3(f[0], f[1], f[2]));

        const float scale = ptr.getCellRef().getScale();
        osg::Vec3f scaleVec(scale, scale, scale);
        ptr.getClass().adjustScale(ptr, scaleVec, true);
        insert->setScale(scaleVec);
        if (Settings::SceneDetail::active())
            insert->addCullCallback(new DetailCull(ptr));

        ptr.getRefData().setBaseNode(std::move(insert));
    }

    void Objects::insertModel(const MWWorld::Ptr& ptr, const std::string& mesh, bool allowLight)
    {
        insertBegin(ptr);
        ptr.getRefData().getBaseNode()->setNodeMask(Mask_Object);
        bool animated = ptr.getClass().useAnim();
        std::string animationMesh = mesh;
        if (animated && !mesh.empty())
        {
            animationMesh = Misc::ResourceHelpers::correctActorModelPath(
                VFS::Path::toNormalized(mesh), mResourceSystem->getVFS());
            if (animationMesh == mesh && Misc::StringUtils::ciEndsWith(animationMesh, ".nif")
                && !MWBase::Environment::get().getWorld()->renderRules().mAnimateEmbeddedControllers)
                animated = false;
        }

        osg::ref_ptr<ObjectAnimation> anim(
            new ObjectAnimation(ptr, animationMesh, mResourceSystem, animated, allowLight));

        mObjects.emplace(ptr.mRef, std::move(anim));
    }

    void Objects::insertCreature(const MWWorld::Ptr& ptr, const std::string& mesh, bool weaponsShields)
    {
        insertBegin(ptr);
        ptr.getRefData().getBaseNode()->setNodeMask(Mask_Actor);

        bool animated = true;
        std::string animationMesh
            = Misc::ResourceHelpers::correctActorModelPath(VFS::Path::toNormalized(mesh), mResourceSystem->getVFS());
        if (animationMesh == mesh && Misc::StringUtils::ciEndsWith(animationMesh, ".nif"))
            animated = false;

        // CreatureAnimation
        osg::ref_ptr<Animation> anim;

        if (weaponsShields)
            anim = new CreatureWeaponAnimation(ptr, animationMesh, mResourceSystem, animated);
        else
            anim = new CreatureAnimation(ptr, animationMesh, mResourceSystem, animated);

        if (mObjects.emplace(ptr.mRef, anim).second)
            ptr.getClass().getContainerStore(ptr).setContListener(static_cast<ActorAnimation*>(anim.get()));
    }

    osg::ref_ptr<Animation> Objects::createESM4Npc(
        const MWWorld::Ptr& ptr, osg::ref_ptr<osg::Group> node) const
    {
        if (mNpcFactory)
            return mNpcFactory(ptr, std::move(node), mResourceSystem);
        return new ESM4NpcAnimation(ptr, std::move(node), mResourceSystem);
    }

    void Objects::insertNPC(const MWWorld::Ptr& ptr)
    {
        insertBegin(ptr);
        ptr.getRefData().getBaseNode()->setNodeMask(Mask_Actor);

        if (ptr.getType() == ESM::REC_NPC_4)
        {
            auto anim = createESM4Npc(ptr, osg::ref_ptr<osg::Group>(ptr.getRefData().getBaseNode()));
            if (mObjects.emplace(ptr.mRef, anim).second)
                if (auto* listener = dynamic_cast<MWWorld::InventoryStoreListener*>(anim.get()))
                    ptr.getClass().getInventoryStore(ptr).setInvListener(listener);
        }
        else
        {
            osg::ref_ptr<NpcAnimation> anim(
                new NpcAnimation(ptr, osg::ref_ptr<osg::Group>(ptr.getRefData().getBaseNode()), mResourceSystem));

            if (mObjects.emplace(ptr.mRef, anim).second)
            {
                ptr.getClass().getInventoryStore(ptr).setInvListener(anim.get());
                ptr.getClass().getInventoryStore(ptr).setContListener(anim.get());
            }
        }
    }

    struct Objects::PreparedModelRemoval::Data
    {
        Objects* mOwner = nullptr;
        std::weak_ptr<const char> mIdentity;
        MWWorld::Ptr mPtr;
        MWWorld::CellStore* mCell = nullptr;
        int mCount = 0;
        osg::ref_ptr<osg::Group> mCellNode;
        osg::ref_ptr<osg::Node> mInsert;
        osg::ref_ptr<Animation> mAnimation;
        std::size_t mQueueSize = 0;
        bool mCommitted = false;
    };

    Objects::PreparedModelRemoval::PreparedModelRemoval(std::unique_ptr<Data> data)
        : mData(std::move(data)) {}
    Objects::PreparedModelRemoval::~PreparedModelRemoval() = default;

    bool Objects::PreparedModelRemoval::isValid() const
    {
        const auto& data = *mData;
        if (data.mCommitted || data.mIdentity.expired())
            return false;
        const auto& owner = *data.mOwner;
        const auto object = owner.mObjects.find(data.mPtr.mRef);
        if (!data.mAnimation)
            return object == owner.mObjects.end() && !data.mPtr.getRefData().getBaseNode()
                && data.mPtr.getCellRef().getCount() == data.mCount;
        const auto cell = owner.mCellSceneNodes.find(data.mCell);
        return object != owner.mObjects.end() && object->second == data.mAnimation
            && cell != owner.mCellSceneNodes.end() && cell->second == data.mCellNode
            && data.mPtr.getRefData().getBaseNode() == data.mInsert
            && data.mInsert->getNumParents() == 1 && data.mInsert->getParent(0) == data.mCellNode
            && data.mPtr.getCellRef().getCount() == data.mCount
            && owner.mUnrefQueue.canPushPrepared(data.mQueueSize);
    }

    bool Objects::PreparedModelRemoval::commit()
    {
        if (!isValid())
            return false;
        auto& data = *mData;
        if (data.mAnimation)
        {
            auto& owner = *data.mOwner;
            const auto index = data.mCellNode->getChildIndex(data.mInsert);
            // The engine owns this exact ordinary Group. Detach the public
            // placement node while retaining its private animation subtree.
            data.mCellNode->osg::Group::removeChildren(index, 1);
            owner.retireLooseSceneBinding(data.mPtr.mRef);
            owner.mObjects.erase(data.mPtr.mRef);
            owner.mUnrefQueue.push(osg::ref_ptr<osg::Referenced>(data.mAnimation));
            data.mPtr.getRefData().setBaseNode(nullptr);
        }
        data.mCommitted = true;
        return true;
    }

    std::unique_ptr<Objects::PreparedModelRemoval> Objects::prepareModelRemoval(const MWWorld::Ptr& ptr)
    {
        if (ptr.isEmpty() || !ptr.isInCell() || ptr.getClass().isActor() || ptr.getClass().useAnim()
            || ptr.getContainerStore() || ptr.getCellRef().getCount() <= 0)
            throw std::invalid_argument("prepared model removal requires a live non-animated world item");
        auto data = std::make_unique<PreparedModelRemoval::Data>();
        data->mOwner = this;
        data->mIdentity = mModelPreparationIdentity;
        data->mPtr = ptr;
        data->mCell = ptr.getCell();
        data->mCount = ptr.getCellRef().getCount();
        data->mInsert = ptr.getRefData().getBaseNode();
        const auto object = mObjects.find(ptr.mRef);
        if (data->mInsert)
        {
            const auto cell = mCellSceneNodes.find(data->mCell);
            if (object == mObjects.end() || cell == mCellSceneNodes.end()
                || typeid(*object->second) != typeid(ObjectAnimation)
                || typeid(*cell->second) != typeid(osg::Group)
                || data->mInsert->getNumParents() != 1 || data->mInsert->getParent(0) != cell->second)
                throw std::invalid_argument("unexpected prepared item model binding");
            data->mCellNode = cell->second;
            data->mAnimation = object->second;
            data->mQueueSize = mUnrefQueue.getSize();
            mUnrefQueue.reserveAdditional(1);
        }
        else if (object != mObjects.end())
            throw std::invalid_argument("item animation has no placement node");
        return std::unique_ptr<PreparedModelRemoval>(new PreparedModelRemoval(std::move(data)));
    }

    bool Objects::removeObject(const MWWorld::Ptr& ptr)
    {
        retireLooseSceneBinding(ptr.mRef);
        if (!ptr.getRefData().getBaseNode())
            return true;

        const auto iter = mObjects.find(ptr.mRef);
        if (iter != mObjects.end())
        {
            iter->second->removeFromScene();
            mUnrefQueue.push(std::move(iter->second));
            mObjects.erase(iter);

            if (ptr.getClass().isActor())
            {
                if (ptr.getClass().hasInventoryStore(ptr))
                    ptr.getClass().getInventoryStore(ptr).setInvListener(nullptr);

                ptr.getClass().getContainerStore(ptr).setContListener(nullptr);
            }

            ptr.getRefData().getBaseNode()->getParent(0)->removeChild(ptr.getRefData().getBaseNode());

            ptr.getRefData().setBaseNode(nullptr);
            return true;
        }
        return false;
    }

    void Objects::removeCell(const MWWorld::CellStore* store)
    {
        for (PtrAnimationMap::iterator iter = mObjects.begin(); iter != mObjects.end();)
        {
            MWWorld::Ptr ptr = iter->second->getPtr();
            if (ptr.getCell() == store)
            {
                retireLooseSceneBinding(ptr.mRef);
                if (ptr.getClass().isActor() && ptr.getRefData().getCustomData())
                {
                    if (ptr.getClass().hasInventoryStore(ptr))
                        ptr.getClass().getInventoryStore(ptr).setInvListener(nullptr);
                    ptr.getClass().getContainerStore(ptr).setContListener(nullptr);
                }

                iter->second->removeFromScene();
                mUnrefQueue.push(std::move(iter->second));
                iter = mObjects.erase(iter);
            }
            else
                ++iter;
        }

        CellMap::iterator cell = mCellSceneNodes.find(store);
        if (cell != mCellSceneNodes.end())
        {
            cell->second->getParent(0)->removeChild(cell->second);
            mCellSceneNodes.erase(cell);
        }
    }

    void Objects::updatePtr(const MWWorld::Ptr& old, const MWWorld::Ptr& cur)
    {
        osg::ref_ptr<osg::Node> objectNode = cur.getRefData().getBaseNode();
        if (!objectNode)
            return;

        MWWorld::CellStore* newCell = cur.getCell();

        osg::Group* cellnode;
        if (mCellSceneNodes.find(newCell) == mCellSceneNodes.end())
        {
            cellnode = new osg::Group;
            mRootNode->addChild(cellnode);
            mCellSceneNodes[newCell] = cellnode;
        }
        else
        {
            cellnode = mCellSceneNodes[newCell];
        }

        osg::UserDataContainer* userDataContainer = objectNode->getUserDataContainer();
        if (userDataContainer)
            for (unsigned int i = 0; i < userDataContainer->getNumUserObjects(); ++i)
            {
                if (dynamic_cast<PtrHolder*>(userDataContainer->getUserObject(i)))
                    userDataContainer->setUserObject(i, new PtrHolder(cur));
            }

        if (objectNode->getNumParents())
            objectNode->getParent(0)->removeChild(objectNode);
        cellnode->addChild(objectNode);

        PtrAnimationMap::iterator iter = mObjects.find(old.mRef);
        if (iter != mObjects.end())
            iter->second->updatePtr(cur);
    }

    void Objects::collectNativeSceneAnimations(std::vector<osg::ref_ptr<Animation>>& result) const
    {
        for (const auto& [_, animation] : mObjects)
            if (animation->hasNativeScene()) result.push_back(animation);
    }

    Animation* Objects::getAnimation(const MWWorld::Ptr& ptr)
    {
        PtrAnimationMap::const_iterator iter = mObjects.find(ptr.mRef);
        if (iter != mObjects.end())
            return iter->second;

        return nullptr;
    }

    const Animation* Objects::getAnimation(const MWWorld::ConstPtr& ptr) const
    {
        PtrAnimationMap::const_iterator iter = mObjects.find(ptr.mRef);
        if (iter != mObjects.end())
            return iter->second;

        return nullptr;
    }

}
