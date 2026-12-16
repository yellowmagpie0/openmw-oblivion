#include <apps/openmw/mwrender/animation.hpp>
#include <apps/openmw/mwworld/ptr.hpp>

#include <games/oblivion/state/runtimestate.hpp>
#include <components/esm4/nativeidle.hpp>
#include <components/misc/osguservalues.hpp>
#include <components/nif/nativetransform.hpp>
#include <components/nif/node.hpp>
#include <components/nifosg/matrixtransform.hpp>
#include <components/resource/niffilemanager.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/resource/scenemanager.hpp>
#include <components/sceneutil/actorragdollpose.hpp>
#include <components/sceneutil/keyframe.hpp>
#include <components/sceneutil/skeleton.hpp>

#include <osg/ValueObject>
#include <osgUtil/UpdateVisitor>

#include <algorithm>
#include <cmath>
#include <exception>
#include <stdexcept>

namespace MWRender
{
    std::optional<Animation::NativePhysicalSource> Animation::captureNativePhysicalSource(
        VFS::Path::NormalizedView model) const
    {
        if (!mObjectRoot || !mResourceSystem || !model.value().ends_with(".nif"))
            return std::nullopt;
        const auto file = mResourceSystem->getNifFileManager()->get(model);
        if (file->mPath != model)
            return std::nullopt;
        auto definition = std::make_shared<const NifBullet::ActorRagdollDefinition>(
            NifBullet::loadActorRagdollDefinition(*file));
        if (definition->mBodies.empty())
            return std::nullopt;
        // This read-only binding validates the asset hash, all body records,
        // bone names and hierarchy against the visible model. Equipment and
        // separately loaded face/body parts retain their own asset identities.
        // Read native controller locals from the first physical admission.
        // The body handoff projects them to rigid poses after composition,
        // including when an authored rotation carries small export errors.
        auto binding = std::make_shared<const SceneUtil::ActorRagdollPoseBinding>(
            *definition, *mObjectRoot, SceneUtil::ActorRagdollPoseBinding::RootSpace::NativeObjectLocal);
        NativePhysicalSource result;
        result.mModel = VFS::Path::Normalized(model);
        result.mDefinition = std::move(definition);
        result.mBinding = std::move(binding);
        result.mRoot = mObjectRoot;
        result.mActor = mPtr;
        result.mOwner = mNativePhysicalSourceIdentity;
        result.mReactionRootRecord = mNativeReactionRootRecord;
        return result;
    }

    std::shared_ptr<const ESM4::RuntimeMeleePoseSnapshot> Animation::captureNativeAnimationDefaults(
        const NativePhysicalSource& source)
    {
        if (!isCurrentNativePhysicalSource(source) || !mResourceSystem)
            throw std::invalid_argument("animation defaults require the current physical asset");
        const auto file = mResourceSystem->getNifFileManager()->get(source.mModel);
        if (file->mHash != source.mDefinition->mSourceHash)
            throw std::invalid_argument("animation defaults asset changed");
        auto result = std::make_shared<ESM4::RuntimeMeleePoseSnapshot>();
        for (const auto& [name, node] : getNodeMap())
        {
            const auto* transform = dynamic_cast<const NifOsg::MatrixTransform*>(node.get());
            if (!transform) continue;
            const auto record = source.mBinding->nodeRecord(*transform);
            if (!record) continue;
            const auto* object = dynamic_cast<const Nif::NiAVObject*>(file->mRecords.at(*record).get());
            if (!object) throw std::invalid_argument("animation default requires an authored NIF transform");
            const auto& local = object->mTransform;
            ESM4::RuntimeMeleePoseTrack track;
            track.mBone = name; track.mScale = local.mScale;
            std::array<float, 9> rotation;
            for (unsigned row = 0; row < 3; ++row)
            {
                track.mTranslation[row] = local.mTranslation[row];
                for (unsigned column = 0; column < 3; ++column)
                    rotation[row * 3 + column] = local.mRotation.mValues[row][column];
            }
            track.mRotation = ESM4::captureSequenceRotation(rotation);
            result->mTracks.push_back(std::move(track));
        }
        result->validate();
        return result;
    }

    bool Animation::isCurrentNativePhysicalSource(const NativePhysicalSource& source) const noexcept
    {
        const auto owner = source.mOwner.lock();
        return owner && owner == mNativePhysicalSourceIdentity && source.mRoot == mObjectRoot
            && source.mActor == mPtr && source.mActor.mCell == mPtr.mCell
            && source.mDefinition && source.mBinding && source.mBinding->isValid()
            && source.mReactionRootRecord == mNativeReactionRootRecord;
    }

    NifBullet::RagdollGetUpPlan Animation::captureNativeGetUpPlan(const NativePhysicalSource& source) const
    {
        if (!isCurrentNativePhysicalSource(source) || !mResourceSystem)
            throw std::invalid_argument("native GetUp requires its current physical source");
        const auto file = mResourceSystem->getNifFileManager()->get(source.mModel);
        const auto root = source.mBinding->sceneRootRecord();
        if (file->mHash != source.mDefinition->mSourceHash || file->mRoots.size() != 1
            || !file->mRoots[0] || file->mRoots[0]->mRecordIndex != root)
            throw std::invalid_argument("native GetUp scene root does not match its parsed actor asset");
        const auto plan = NifBullet::loadActorRagdollGetUpPlan(*file, root);
        const osg::Group* assetRoot = &source.mBinding->sourceAssetRoot();
        std::unordered_map<std::uint32_t, const NifOsg::MatrixTransform*> records;
        std::unordered_set<const osg::Node*> visited;
        const auto walk = [&](auto&& self, const osg::Node& node) -> void {
            std::string hash;
            if (&node != assetRoot && node.getUserValue(Misc::OsgUserValues::sFileHash, hash))
                return;
            if (node.asDrawable()) return;
            if (!visited.insert(&node).second)
                throw std::invalid_argument("cyclic or shared native GetUp renderer tree");
            if (const auto* transform = dynamic_cast<const NifOsg::MatrixTransform*>(&node))
            {
                std::uint32_t record;
                if (!node.getUserValue("recordIndex", record) || !records.emplace(record, transform).second)
                    throw std::invalid_argument("ambiguous native GetUp renderer record");
            }
            if (const auto* group = node.asGroup())
                for (unsigned i = 0; i < group->getNumChildren(); ++i) self(self, *group->getChild(i));
        };
        walk(walk, *assetRoot);
        for (const auto& selected : plan.mNodes)
        {
            const auto live = records.find(selected.mNodeRecord);
            if (live == records.end())
                throw std::invalid_argument("missing native GetUp renderer node");
            const auto* node = dynamic_cast<const Nif::NiNode*>(file->mRecords[selected.mNodeRecord].get());
            if (!node) continue;
            std::vector<std::uint32_t> expected, current;
            for (const auto& child : node->mChildren)
                if (!child.empty()) expected.push_back(child->mRecordIndex);
            const auto children = [&](auto&& self, const osg::Node& child) -> void {
                std::string hash;
                if (child.getUserValue(Misc::OsgUserValues::sFileHash, hash)) return;
                if (dynamic_cast<const NifOsg::MatrixTransform*>(&child))
                {
                    std::uint32_t record;
                    if (!child.getUserValue("recordIndex", record))
                        throw std::invalid_argument("unidentified native GetUp renderer child");
                    current.push_back(record);
                }
                else if (const auto* group = child.asGroup())
                    for (unsigned i = 0; i < group->getNumChildren(); ++i) self(self, *group->getChild(i));
            };
            for (unsigned i = 0; i < live->second->getNumChildren(); ++i)
                children(children, *live->second->getChild(i));
            if (current != expected)
                throw std::invalid_argument("native GetUp renderer child slots changed");
        }
        return plan;
    }

    struct Animation::PreparedPhysicalPose::Data
    {
        struct Chain
        {
            osg::ref_ptr<osg::Node> mNode;
            std::vector<osg::ref_ptr<osg::Callback>> mCallbacks;
            std::vector<osg::ref_ptr<osg::Node>> mChildren;
        };
        Animation* mOwner;
        std::weak_ptr<const char> mIdentity;
        osg::ref_ptr<osg::Group> mRoot;
        MWWorld::Ptr mActor;
        std::uint64_t mGeneration;
        PhysicalPoseAnimation mMode;
        std::unique_ptr<SceneUtil::ActorRagdollPoseBinding> mBinding;
        std::unique_ptr<SceneUtil::ActorRagdollLocalPose> mLocal;
        std::vector<NifBullet::RagdollBoneWorldPose> mBones;
        ActiveControllersVector mExternal, mResident;
        std::vector<Chain> mChains;
    };

    Animation::PreparedPhysicalPose::PreparedPhysicalPose(std::unique_ptr<Data> data)
        : mData(std::move(data)) {}
    Animation::PreparedPhysicalPose::~PreparedPhysicalPose() = default;

    bool Animation::PreparedPhysicalPose::isValid() const noexcept
    {
        const auto* data = mData.get();
        if (!data || data->mIdentity.expired()) return false;
        const auto& owner = *data->mOwner;
        if (owner.mObjectRoot != data->mRoot || owner.mPtr != data->mActor
            || owner.mPtr.isInCell() != data->mActor.isInCell()
            || (owner.mPtr.isInCell() && owner.mPtr.getCell() != data->mActor.getCell())
            || owner.hasPhysicalPose()
            || owner.mPhysicalPoseGeneration != data->mGeneration
            || owner.mActiveControllers != data->mExternal
            || !data->mBinding || !data->mBinding->matchesLocalPose(*data->mLocal))
            return false;
        for (const auto& chain : data->mChains)
        {
            const osg::Callback* current = chain.mNode->getUpdateCallback();
            for (const auto& callback : chain.mCallbacks)
            {
                if (current != callback) return false;
                current = current->getNestedCallback();
            }
            if (current) return false;
            const osg::Group* group = chain.mNode->asGroup();
            if (group && group->getNumChildren() != chain.mChildren.size()) return false;
            for (std::size_t i = 0; i < chain.mChildren.size(); ++i)
                if (!group || group->getChild(i) != chain.mChildren[i]) return false;
        }
        return true;
    }

    std::span<const NifBullet::RagdollBoneWorldPose> Animation::PreparedPhysicalPose::initialBones() const
    {
        if (!isValid())
            throw std::invalid_argument("consumed, stale or expired prepared renderer pose");
        return mData->mBones;
    }

    template <class Placement>
    std::unique_ptr<Animation::PreparedPhysicalPose> Animation::preparePhysicalPoseImpl(
        const NifBullet::ActorRagdollDefinition& definition, const Placement& objectWorld,
        PhysicalPoseAnimation animation, bool nativeObjectLocal)
    {
        if (hasPhysicalPose())
            throw std::logic_error("physical renderer pose already bound");
        if (animation != PhysicalPoseAnimation::Frozen && animation != PhysicalPoseAnimation::AnimatedTargets)
            throw std::invalid_argument("invalid physical animation mode");
        if (!mObjectRoot)
            throw std::invalid_argument("physical renderer pose requires an object root");
        if (mPhysicalPoseGeneration == std::numeric_limits<std::uint64_t>::max())
            throw std::overflow_error("physical renderer preparation generation exhausted");
        auto data = std::make_unique<PreparedPhysicalPose::Data>();
        data->mOwner = this;
        data->mIdentity = mNativePhysicalSourceIdentity;
        data->mRoot = mObjectRoot;
        data->mActor = mPtr;
        data->mGeneration = mPhysicalPoseGeneration;
        data->mMode = animation;
        data->mBinding = std::make_unique<SceneUtil::ActorRagdollPoseBinding>(definition, *mObjectRoot,
            nativeObjectLocal ? SceneUtil::ActorRagdollPoseBinding::RootSpace::NativeObjectLocal
                              : SceneUtil::ActorRagdollPoseBinding::RootSpace::ObjectLocal);
        data->mBones = data->mBinding->captureWorldBones(objectWorld);
        data->mLocal = std::make_unique<SceneUtil::ActorRagdollLocalPose>(data->mBinding->captureLocalPose());
        data->mExternal = mActiveControllers;
        struct ResidentControllers : osg::NodeVisitor
        {
            const ActiveControllersVector& mExternal;
            ActiveControllersVector mResident;
            PreparedPhysicalPose::Data& mData;
            ResidentControllers(const ActiveControllersVector& external, PreparedPhysicalPose::Data& data)
                : osg::NodeVisitor(TRAVERSE_ALL_CHILDREN), mExternal(external), mData(data)
            {
                // Ownership must cover hidden nodes that can become visible later.
                setNodeMaskOverride(~0u);
            }
            void apply(osg::Node& node) override
            {
                const auto& path = getNodePath();
                if (std::count(path.begin(), path.end(), &node) != 1)
                    throw std::invalid_argument("cyclic physical renderer hierarchy");
                if (std::any_of(mData.mChains.begin(), mData.mChains.end(),
                        [&](const auto& chain) { return chain.mNode == &node; }))
                    return;
                PreparedPhysicalPose::Data::Chain chain;
                chain.mNode = &node;
                for (osg::Callback* callback = node.getUpdateCallback(); callback;
                     callback = callback->getNestedCallback())
                {
                    if (std::find(chain.mCallbacks.begin(), chain.mCallbacks.end(), callback) != chain.mCallbacks.end())
                        throw std::invalid_argument("cyclic physical renderer callback chain");
                    chain.mCallbacks.emplace_back(callback);
                    if (dynamic_cast<osg::MatrixTransform*>(&node)
                        && dynamic_cast<SceneUtil::KeyframeController*>(callback)
                            && std::none_of(mExternal.begin(), mExternal.end(), [&](const auto& entry) {
                                return entry.first == &node && entry.second == callback;
                            }))
                        mResident.emplace_back(&node, callback);
                }
                if (auto* group = node.asGroup())
                    for (unsigned i = 0; i < group->getNumChildren(); ++i)
                        chain.mChildren.emplace_back(group->getChild(i));
                mData.mChains.push_back(std::move(chain));
                traverse(node);
            }
        } resident(mActiveControllers, *data);
        mObjectRoot->accept(resident);
        data->mResident = std::move(resident.mResident);
        for (const auto& [node, callback] : data->mExternal)
        {
            const auto found = std::find_if(data->mChains.begin(), data->mChains.end(),
                [&](const auto& chain) { return chain.mNode == node; });
            if (found == data->mChains.end()
                || std::find(found->mCallbacks.begin(), found->mCallbacks.end(), callback) == found->mCallbacks.end())
                throw std::invalid_argument("selected physical controller is not attached to its renderer");
        }
        return std::unique_ptr<PreparedPhysicalPose>(new PreparedPhysicalPose(std::move(data)));
    }

    bool Animation::commitPhysicalPose(PreparedPhysicalPose& prepared) noexcept
    {
        if (!prepared.isValid() || prepared.mData->mOwner != this) return false;
        auto& data = *prepared.mData;
        // All allocation, traversal and validation finished during preparation.
        // Retain selected external controllers for manual animation sampling;
        // rebuilding the same selection here would add a fallible callback.
        for (const auto& [node, callback] : data.mResident)
        {
            node->removeUpdateCallback(callback);
            callback->setNestedCallback(nullptr);
        }
        for (const auto& [node, callback] : mActiveControllers)
        {
            node->removeUpdateCallback(callback);
            callback->setNestedCallback(nullptr);
        }
        mPhysicalResidentControllers = std::move(data.mResident);
        mPhysicalPose = std::move(data.mBinding);
        mPhysicalAnimatedTargets = data.mMode == PhysicalPoseAnimation::AnimatedTargets;
        if (mPhysicalAnimatedTargets)
            mPhysicalAnimatedLocal = std::move(data.mLocal);
        else
            mAccumCtrl = nullptr;
        ++mPhysicalPoseGeneration;
        return true;
    }

    std::unique_ptr<Animation::PreparedPhysicalPose> Animation::preparePhysicalPose(
        const NifBullet::ActorRagdollDefinition& definition, const osg::Matrixf& objectWorld,
        PhysicalPoseAnimation animation)
    {
        return preparePhysicalPoseImpl(definition, objectWorld, animation, false);
    }

    std::unique_ptr<Animation::PreparedPhysicalPose> Animation::preparePhysicalPose(
        const NifBullet::ActorRagdollDefinition& definition, const Nif::NiTransform& objectWorld,
        PhysicalPoseAnimation animation)
    {
        return preparePhysicalPoseImpl(definition, objectWorld, animation, false);
    }

    std::unique_ptr<Animation::PreparedPhysicalPose> Animation::prepareNativePhysicalPose(
        const NifBullet::ActorRagdollDefinition& definition, const Nif::NiTransform& objectWorld,
        PhysicalPoseAnimation animation)
    {
        return preparePhysicalPoseImpl(definition, objectWorld, animation, true);
    }

    template <class Placement>
    std::vector<NifBullet::RagdollBoneWorldPose> Animation::samplePhysicalAnimationTargetImpl(
        const Placement& objectWorld, osg::NodeVisitor& frameVisitor)
    {
        if (!mPhysicalPose || !mPhysicalAnimatedTargets || !mPhysicalAnimatedLocal)
            throw std::logic_error("animated physical renderer pose is not bound");
        const osg::FrameStamp* stamp = frameVisitor.getFrameStamp();
        if (frameVisitor.getVisitorType() != osg::NodeVisitor::UPDATE_VISITOR || !stamp
            || !std::isfinite(stamp->getSimulationTime()) || !std::isfinite(stamp->getReferenceTime()))
            throw std::invalid_argument("physical animation sampling requires a finite update frame");
        // Validate placement and binding identities before invoking any callback.
        mPhysicalPose->captureWorldBones(objectWorld);
        auto physical = mPhysicalPose->captureLocalPose();
        struct Call
        {
            osg::ref_ptr<osg::Node> mNode;
            osg::ref_ptr<osg::Callback> mCallback;
            osg::NodePath mPath;
            std::vector<unsigned> mOrder;
        };
        std::vector<Call> calls;
        ActiveControllersVector controllers = mPhysicalResidentControllers;
        controllers.insert(controllers.end(), mActiveControllers.begin(), mActiveControllers.end());
        calls.reserve(controllers.size());
        for (const auto& [node, callback] : controllers)
        {
            if (!node || !callback)
                throw std::invalid_argument("physical animation has an invalid controller");
            Call call{ node, callback, {}, {} };
            osg::Node* current = node;
            call.mPath.push_back(current);
            while (current != mObjectRoot)
            {
                if (current->getNumParents() != 1)
                    throw std::invalid_argument("physical animation controller requires a unique root path");
                osg::Group* parent = current->getParent(0);
                unsigned index = parent->getChildIndex(current);
                if (index >= parent->getNumChildren())
                    throw std::invalid_argument("physical animation controller has an invalid parent");
                call.mOrder.push_back(index);
                current = parent;
                if (std::find(call.mPath.begin(), call.mPath.end(), current) != call.mPath.end())
                    throw std::invalid_argument("physical animation controller has a cyclic parent path");
                call.mPath.push_back(current);
            }
            std::reverse(call.mPath.begin(), call.mPath.end());
            std::reverse(call.mOrder.begin(), call.mOrder.end());
            calls.push_back(std::move(call));
        }
        // Match ordinary depth-first scene traversal, preserving callback order on each node.
        std::stable_sort(calls.begin(), calls.end(), [](const Call& a, const Call& b) {
            return a.mOrder < b.mOrder;
        });
        osgUtil::UpdateVisitor sampler;
        sampler.setFrameStamp(new osg::FrameStamp(*stamp));
        sampler.setTraversalNumber(frameVisitor.getTraversalNumber());
        sampler.setTraversalMask(frameVisitor.getTraversalMask());
        sampler.setNodeMaskOverride(frameVisitor.getNodeMaskOverride());
        sampler.setTraversalMode(osg::NodeVisitor::TRAVERSE_NONE);
        try
        {
            mPhysicalPose->restoreLocalPose(*mPhysicalAnimatedLocal);
            for (const Call& call : calls)
            {
                if (!std::all_of(call.mPath.begin(), call.mPath.end(), [&](const osg::Node* node) {
                        return sampler.validNodeMask(*node);
                    }))
                    continue;
                for (osg::Node* node : call.mPath)
                    sampler.pushOntoNodePath(node);
                if (!call.mCallback->run(call.mNode, &sampler))
                    throw std::invalid_argument("physical animation controller rejected update visitor");
                for (std::size_t i = 0; i < call.mPath.size(); ++i)
                    sampler.popFromNodePath();
            }
            auto target = mPhysicalPose->captureWorldBones(objectWorld);
            auto animated = std::make_unique<SceneUtil::ActorRagdollLocalPose>(mPhysicalPose->captureLocalPose());
            mPhysicalPose->restoreLocalPose(physical);
            mPhysicalAnimatedLocal = std::move(animated);
            return target;
        }
        catch (...)
        {
            mPhysicalPose->restoreLocalPose(physical);
            throw;
        }
    }

    std::vector<NifBullet::RagdollBoneWorldPose> Animation::beginPhysicalPose(
        const NifBullet::ActorRagdollDefinition& definition, const osg::Matrixf& objectWorld,
        PhysicalPoseAnimation animation)
    {
        auto prepared = preparePhysicalPose(definition, objectWorld, animation);
        auto bones = std::move(prepared->mData->mBones);
        if (!commitPhysicalPose(*prepared))
            throw std::invalid_argument("renderer changed before physical pose admission");
        return bones;
    }

    std::vector<NifBullet::RagdollBoneWorldPose> Animation::samplePhysicalAnimationTarget(
        const osg::Matrixf& objectWorld, osg::NodeVisitor& frameVisitor)
    {
        return samplePhysicalAnimationTargetImpl(objectWorld, frameVisitor);
    }

    std::vector<NifBullet::RagdollBoneWorldPose> Animation::capturePhysicalPose(
        const osg::Matrixf& objectWorld) const
    {
        if (!mPhysicalPose)
            throw std::logic_error("physical renderer pose is not bound");
        return mPhysicalPose->captureWorldBones(objectWorld);
    }

    void Animation::applyPhysicalPose(std::span<const NifBullet::RagdollBoneWorldPose> poses,
        const osg::Matrixf& objectWorld)
    {
        if (!mPhysicalPose)
            throw std::logic_error("physical renderer pose is not bound");
        mPhysicalPose->applyWorldBones(poses, objectWorld);
    }

    std::vector<NifBullet::RagdollBoneWorldPose> Animation::beginPhysicalPose(
        const NifBullet::ActorRagdollDefinition& definition, const Nif::NiTransform& objectWorld,
        PhysicalPoseAnimation animation)
    {
        auto prepared = preparePhysicalPose(definition, objectWorld, animation);
        auto bones = std::move(prepared->mData->mBones);
        if (!commitPhysicalPose(*prepared))
            throw std::invalid_argument("renderer changed before physical pose admission");
        return bones;
    }

    std::vector<NifBullet::RagdollBoneWorldPose> Animation::samplePhysicalAnimationTarget(
        const Nif::NiTransform& objectWorld, osg::NodeVisitor& frameVisitor)
    {
        return samplePhysicalAnimationTargetImpl(objectWorld, frameVisitor);
    }

    std::vector<NifBullet::RagdollBoneWorldPose> Animation::capturePhysicalPose(const Nif::NiTransform& objectWorld) const
    {
        if (!mPhysicalPose)
            throw std::logic_error("physical renderer pose is not bound");
        return mPhysicalPose->captureWorldBones(objectWorld);
    }

    void Animation::applyPhysicalPose(std::span<const NifBullet::RagdollBoneWorldPose> poses,
        const Nif::NiTransform& objectWorld)
    {
        if (!mPhysicalPose)
            throw std::logic_error("physical renderer pose is not bound");
        mPhysicalPose->applyWorldBones(poses, objectWorld);
    }

    std::vector<std::uint32_t> Animation::physicalBodyNodeOrder() const
    {
        if (!mPhysicalPose)
            throw std::logic_error("native physical renderer is not bound");
        return mPhysicalPose->bodyNodeOrder();
    }

    std::vector<NifBullet::RagdollBoneWorldPose> Animation::publishNativePhysicalFrame(
        std::span<const NifBullet::RagdollNativeBlendPublication> publications,
        const Nif::NiTransform& objectWorld)
    {
        if (!mPhysicalPose || !mPhysicalAnimatedTargets || !mPhysicalAnimatedLocal)
            throw std::logic_error("native physical frame requires sampled animated targets");
        const auto previous = mPhysicalPose->captureLocalPose();
        try
        {
            mPhysicalPose->restoreLocalPose(*mPhysicalAnimatedLocal);
            return mPhysicalPose->applyNativeFrame(publications, objectWorld);
        }
        catch (...)
        {
            mPhysicalPose->restoreLocalPose(previous);
            throw;
        }
    }

    void Animation::endPhysicalPose()
    {
        if (mNativeScene) { endNativeScene(); return; }
        if (!mPhysicalPose)
            return;
        std::exception_ptr failure;
        if (mPhysicalAnimatedTargets)
        {
            try
            {
                mPhysicalPose->restoreLocalPose(*mPhysicalAnimatedLocal);
            }
            catch (...)
            {
                // Changed/expired hierarchy cannot restore locals, but teardown
                // must still release the borrowed physical binding and restore
                // controller ownership. Preserve the original diagnostic.
                failure = std::current_exception();
            }
        }
        mPhysicalPose.reset();
        mPhysicalAnimatedLocal.reset();
        mPhysicalAnimatedTargets = false;
        for (const auto& [node, callback] : mPhysicalResidentControllers)
            node->addUpdateCallback(callback);
        mPhysicalResidentControllers.clear();
        try
        {
            resetActiveGroups();
        }
        catch (...)
        {
            if (!failure)
                failure = std::current_exception();
        }
        if (failure)
            std::rethrow_exception(failure);
    }
}
