#include "animation.hpp"

#include <components/sceneutil/postphysicsupdatevisitor.hpp>
#include <components/esm4/runtimestate.hpp>
#include <components/esm4/nativeidle.hpp>
#include <components/nif/nativetransform.hpp>
#include <components/nif/node.hpp>
#include <components/misc/osguservalues.hpp>
#include <components/nifosg/nifloader.hpp>

#include <exception>

#include <components/sceneutil/actorragdollpose.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <mutex>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <utility>

#include <osg/BlendFunc>
#include <osg/UserDataContainer>
#include <osg/ValueObject>
#include <osg/Material>
#include <osg/Matrix>
#include <osg/MatrixTransform>
#include <osg/Switch>
#include <osgUtil/UpdateVisitor>

#include <osg/Vec4f>
#include <osgParticle/ParticleProcessor>
#include <osgParticle/ParticleSystem>

#include <osgAnimation/Bone>
#include <osgAnimation/UpdateBone>

#include <components/debug/debuglog.hpp>

#include <components/resource/animblendrulesmanager.hpp>
#include <components/resource/keyframemanager.hpp>
#include <components/resource/niffilemanager.hpp>
#include <components/resource/scenemanager.hpp>

#include <components/esm3/loadcont.hpp>
#include <components/esm3/loadcrea.hpp>
#include <components/esm3/loadmgef.hpp>
#include <components/esm3/loadnpc.hpp>
#include <components/esm3/loadrace.hpp>
#include <components/esm4/loadligh.hpp>
#include <components/esm4/loadammo.hpp>
#include <components/esm4/loadweap.hpp>
#include "../mwworld/inventorystore.hpp"
#include "../mwworld/oblivionprofileservices.hpp"

#include <components/misc/constants.hpp>
#include <components/misc/pathhelpers.hpp>
#include <components/misc/resourcehelpers.hpp>

#include <components/nifosg/matrixtransform.hpp>

#include <components/vfs/manager.hpp>
#include <components/vfs/pathutil.hpp>
#include <components/vfs/recursivedirectoryiterator.hpp>

#include <components/sceneutil/keyframe.hpp>
#include <components/sceneutil/lightcommon.hpp>
#include <components/sceneutil/lightmanager.hpp>
#include <components/sceneutil/lightutil.hpp>
#include <components/sceneutil/positionattitudetransform.hpp>
#include <components/sceneutil/skeleton.hpp>
#include <components/sceneutil/statesetupdater.hpp>
#include <components/sceneutil/util.hpp>
#include <components/sceneutil/visitor.hpp>

#include <components/settings/values.hpp>

#include "../mwbase/environment.hpp"
#include "../mwbase/luamanager.hpp"
#include "../mwbase/world.hpp"
#include "../mwworld/cellstore.hpp"
#include "../mwworld/class.hpp"
#include "../mwworld/containerstore.hpp"
#include "../mwworld/esmstore.hpp"

#include "../mwmechanics/character.hpp" // FIXME: for MWMechanics::Priority
#include "../mwmechanics/weapontype.hpp"

#include "actorutil.hpp"
#include "rotatecontroller.hpp"
#include "util.hpp"
#include "vismask.hpp"

namespace
{
    /// Removes all particle systems and related nodes in a subgraph.
    class RemoveParticlesVisitor : public osg::NodeVisitor
    {
    public:
        RemoveParticlesVisitor()
            : osg::NodeVisitor(TRAVERSE_ALL_CHILDREN)
        {
        }

        void apply(osg::Node& node) override
        {
            if (dynamic_cast<osgParticle::ParticleProcessor*>(&node))
                mToRemove.emplace_back(&node);

            traverse(node);
        }

        void apply(osg::Drawable& drw) override
        {
            if (osgParticle::ParticleSystem* partsys = dynamic_cast<osgParticle::ParticleSystem*>(&drw))
                mToRemove.emplace_back(partsys);
        }

        void remove()
        {
            for (osg::Node* node : mToRemove)
            {
                // FIXME: a Drawable might have more than one parent
                if (node->getNumParents())
                    node->getParent(0)->removeChild(node);
            }
            mToRemove.clear();
        }

    private:
        std::vector<osg::ref_ptr<osg::Node>> mToRemove;
    };

    class DayNightCallback : public SceneUtil::NodeCallback<DayNightCallback, osg::Switch*>
    {
    public:
        DayNightCallback()
            : mCurrentState(0)
        {
        }

        void operator()(osg::Switch* node, osg::NodeVisitor* nv)
        {
            unsigned int state = MWBase::Environment::get().getWorld()->getNightDayMode();
            const unsigned int newState = node->getNumChildren() > state ? state : 0;

            if (newState != mCurrentState)
            {
                mCurrentState = newState;
                node->setSingleChildOn(mCurrentState);
            }

            traverse(node, nv);
        }

    private:
        unsigned int mCurrentState;
    };

    class AddSwitchCallbacksVisitor : public osg::NodeVisitor
    {
    public:
        AddSwitchCallbacksVisitor()
            : osg::NodeVisitor(TRAVERSE_ALL_CHILDREN)
        {
        }

        void apply(osg::Switch& switchNode) override
        {
            if (switchNode.getName() == Constants::NightDayLabel)
                switchNode.addUpdateCallback(new DayNightCallback());

            traverse(switchNode);
        }
    };

    class HarvestVisitor : public osg::NodeVisitor
    {
    public:
        HarvestVisitor()
            : osg::NodeVisitor(TRAVERSE_ALL_CHILDREN)
        {
        }

        void apply(osg::Switch& node) override
        {
            if (node.getName() == Constants::HerbalismLabel)
            {
                node.setSingleChildOn(1);
            }

            traverse(node);
        }
    };

    bool equalsParts(std::string_view value, std::string_view s1, std::string_view s2, std::string_view s3 = {})
    {
        if (value.starts_with(s1))
        {
            value = value.substr(s1.size());
            if (value.starts_with(s2))
                return value.substr(s2.size()) == s3;
        }
        return false;
    }

    float calcAnimVelocity(const SceneUtil::TextKeyMap& keys, SceneUtil::KeyframeController* nonaccumctrl,
        const osg::Vec3f& accum, std::string_view groupname)
    {
        float starttime = std::numeric_limits<float>::max();
        float stoptime = 0.0f;

        // Pick the last Loop Stop key and the last Loop Start key.
        // This is required because of broken text keys in AshVampire.nif.
        // It has *two* WalkForward: Loop Stop keys at different times, the first one is used for stopping playback
        // but the animation velocity calculation uses the second one.
        // As result the animation velocity calculation is not correct, and this incorrect velocity must be replicated,
        // because otherwise the Creature's Speed (dagoth uthol) would not be sufficient to move fast enough.
        auto keyiter = keys.rbegin();
        while (keyiter != keys.rend())
        {
            if (equalsParts(keyiter->second, groupname, ": start")
                || equalsParts(keyiter->second, groupname, ": loop start"))
            {
                starttime = keyiter->first;
                break;
            }
            ++keyiter;
        }
        keyiter = keys.rbegin();
        while (keyiter != keys.rend())
        {
            if (equalsParts(keyiter->second, groupname, ": stop"))
                stoptime = keyiter->first;
            else if (equalsParts(keyiter->second, groupname, ": loop stop"))
            {
                stoptime = keyiter->first;
                break;
            }
            ++keyiter;
        }

        if (stoptime > starttime)
        {
            osg::Vec3f startpos = osg::componentMultiply(nonaccumctrl->getTranslation(starttime), accum);
            osg::Vec3f endpos = osg::componentMultiply(nonaccumctrl->getTranslation(stoptime), accum);

            return (startpos - endpos).length() / (stoptime - starttime);
        }

        return 0.0f;
    }

    class GetExtendedBonesVisitor : public osg::NodeVisitor
    {
    public:
        GetExtendedBonesVisitor()
            : osg::NodeVisitor(TRAVERSE_ALL_CHILDREN)
        {
        }

        void apply(osg::Node& node) override
        {
            if (SceneUtil::hasUserDescription(&node, "CustomBone"))
            {
                mFoundBones.emplace_back(&node, node.getParent(0));
                return;
            }

            traverse(node);
        }

        std::vector<std::pair<osg::Node*, osg::Group*>> mFoundBones;
    };

    class RemoveFinishedCallbackVisitor : public SceneUtil::RemoveVisitor
    {
    public:
        bool mHasMagicEffects;

        RemoveFinishedCallbackVisitor()
            : RemoveVisitor()
            , mHasMagicEffects(false)
        {
        }

        void apply(osg::Node& node) override { traverse(node); }

        void apply(osg::Group& group) override
        {
            traverse(group);

            osg::Callback* callback = group.getUpdateCallback();
            if (callback)
            {
                // We should remove empty transformation nodes and finished callbacks here
                MWRender::UpdateVfxCallback* vfxCallback = dynamic_cast<MWRender::UpdateVfxCallback*>(callback);
                if (vfxCallback)
                {
                    if (vfxCallback->mFinished)
                        mToRemove.emplace_back(group.asNode(), group.getParent(0));
                    else
                        mHasMagicEffects = true;
                }
            }
        }

        void apply(osg::MatrixTransform& node) override { traverse(node); }

        void apply(osg::Geometry&) override {}
    };

    class RemoveCallbackVisitor : public SceneUtil::RemoveVisitor
    {
    public:
        bool mHasMagicEffects;

        RemoveCallbackVisitor()
            : RemoveVisitor()
            , mHasMagicEffects(false)
        {
        }

        RemoveCallbackVisitor(std::string_view effectId)
            : RemoveVisitor()
            , mHasMagicEffects(false)
            , mEffectId(effectId)
        {
        }

        void apply(osg::Node& node) override { traverse(node); }

        void apply(osg::Group& group) override
        {
            traverse(group);

            osg::Callback* callback = group.getUpdateCallback();
            if (callback)
            {
                MWRender::UpdateVfxCallback* vfxCallback = dynamic_cast<MWRender::UpdateVfxCallback*>(callback);
                if (vfxCallback)
                {
                    bool toRemove = mEffectId == "" || vfxCallback->mParams.mEffectId == mEffectId;
                    if (toRemove)
                        mToRemove.emplace_back(group.asNode(), group.getParent(0));
                    else
                        mHasMagicEffects = true;
                }
            }
        }

        void apply(osg::MatrixTransform& node) override { traverse(node); }

        void apply(osg::Geometry&) override {}

    private:
        std::string_view mEffectId;
    };

    class FindVfxCallbacksVisitor : public osg::NodeVisitor
    {
    public:
        std::vector<MWRender::UpdateVfxCallback*> mCallbacks;

        FindVfxCallbacksVisitor()
            : osg::NodeVisitor(TRAVERSE_ALL_CHILDREN)
        {
        }

        FindVfxCallbacksVisitor(std::string_view effectId)
            : osg::NodeVisitor(TRAVERSE_ALL_CHILDREN)
            , mEffectId(effectId)
        {
        }

        void apply(osg::Node& node) override { traverse(node); }

        void apply(osg::Group& group) override
        {
            osg::Callback* callback = group.getUpdateCallback();
            if (callback)
            {
                MWRender::UpdateVfxCallback* vfxCallback = dynamic_cast<MWRender::UpdateVfxCallback*>(callback);
                if (vfxCallback)
                {
                    if (mEffectId == "" || vfxCallback->mParams.mEffectId == mEffectId)
                    {
                        mCallbacks.push_back(vfxCallback);
                    }
                }
            }
            traverse(group);
        }

        void apply(osg::MatrixTransform& node) override { traverse(node); }

        void apply(osg::Geometry&) override {}

    private:
        std::string_view mEffectId;
    };

    void assignBoneBlendCallbackRecursive(MWRender::BoneAnimBlendController* controller, osg::Node* parent, bool isRoot)
    {
        // Attempt to cast node to an osgAnimation::Bone
        if (!isRoot && dynamic_cast<osgAnimation::Bone*>(parent))
        {
            // Wrapping in a custom callback object allows for nested callback chaining, otherwise it has link to self
            // issues we need to share the base BoneAnimBlendController as that contains blending information and is
            // guaranteed to update before
            osgAnimation::Bone* bone = static_cast<osgAnimation::Bone*>(parent);
            osg::ref_ptr<osg::Callback> cb = new MWRender::BoneAnimBlendControllerWrapper(controller, bone);

            // Ensure there is no other AnimBlendController - this can happen when using
            // multiple animations with different roots, such as NPC animation
            osg::Callback* updateCb = bone->getUpdateCallback();
            while (updateCb)
            {
                if (dynamic_cast<MWRender::BoneAnimBlendController*>(updateCb))
                {
                    osg::ref_ptr<osg::Callback> nextCb = updateCb->getNestedCallback();
                    bone->removeUpdateCallback(updateCb);
                    updateCb = nextCb;
                }
                else
                {
                    updateCb = updateCb->getNestedCallback();
                }
            }

            // Find UpdateBone callback and bind to just after that (order is important)
            // NOTE: if it doesn't have an UpdateBone callback, we shouldn't be doing blending!
            updateCb = bone->getUpdateCallback();
            while (updateCb)
            {
                if (dynamic_cast<osgAnimation::UpdateBone*>(updateCb))
                {
                    // Override the immediate callback after the UpdateBone
                    osg::ref_ptr<osg::Callback> lastCb = updateCb->getNestedCallback();
                    updateCb->setNestedCallback(cb);
                    if (lastCb)
                        cb->setNestedCallback(lastCb);
                    break;
                }

                updateCb = updateCb->getNestedCallback();
            }
        }

        // Traverse child bones if this is a group
        osg::Group* group = parent->asGroup();
        if (group)
            for (unsigned int i = 0; i < group->getNumChildren(); ++i)
                assignBoneBlendCallbackRecursive(controller, group->getChild(i), false);
    }
}

namespace MWRender
{
    class TransparencyUpdater : public SceneUtil::StateSetUpdater
    {
    public:
        TransparencyUpdater(const float alpha)
            : mAlpha(alpha)
        {
        }

        void setAlpha(const float alpha) { mAlpha = alpha; }

    protected:
        void setDefaults(osg::StateSet* stateset) override
        {
            osg::BlendFunc* blendfunc(new osg::BlendFunc);
            stateset->setAttributeAndModes(blendfunc, osg::StateAttribute::ON | osg::StateAttribute::OVERRIDE);

            stateset->setRenderingHint(osg::StateSet::TRANSPARENT_BIN);
            stateset->setRenderBinMode(osg::StateSet::OVERRIDE_RENDERBIN_DETAILS);

            // FIXME: overriding diffuse/ambient/emissive colors
            osg::Material* material = new osg::Material;
            material->setColorMode(osg::Material::OFF);
            material->setDiffuse(osg::Material::FRONT_AND_BACK, osg::Vec4f(1, 1, 1, mAlpha));
            material->setAmbient(osg::Material::FRONT_AND_BACK, osg::Vec4f(1, 1, 1, 1));
            stateset->setAttributeAndModes(material, osg::StateAttribute::ON | osg::StateAttribute::OVERRIDE);
            stateset->addUniform(
                new osg::Uniform("colorMode", 0), osg::StateAttribute::ON | osg::StateAttribute::OVERRIDE);
        }

        void apply(osg::StateSet* stateset, osg::NodeVisitor* /*nv*/) override
        {
            osg::Material* material
                = static_cast<osg::Material*>(stateset->getAttribute(osg::StateAttribute::MATERIAL));
            material->setAlpha(osg::Material::FRONT_AND_BACK, mAlpha);
        }

    private:
        float mAlpha;
    };

    void UpdateVfxCallback::operator()(osg::Node* node, osg::NodeVisitor* nv)
    {
        traverse(node, nv);

        if (mFinished)
            return;

        double newTime = nv->getFrameStamp()->getSimulationTime();
        if (mStartingTime == 0)
        {
            mStartingTime = newTime;
            return;
        }

        double duration = newTime - mStartingTime;
        mStartingTime = newTime;

        mParams.mAnimTime->addTime(static_cast<float>(duration));
        if (mParams.mAnimTime->getTime() >= mParams.mMaxControllerLength)
        {
            if (mParams.mLoop)
            {
                // Start from the beginning again; carry over the remainder
                // Not sure if this is actually needed, the controller function might already handle loops
                float remainder = mParams.mAnimTime->getTime() - mParams.mMaxControllerLength;
                mParams.mAnimTime->resetTime(remainder);
            }
            else
            {
                // Hide effect immediately
                node->setNodeMask(0);
                mFinished = true;
            }
        }
    }

    class ResetAccumRootCallback : public SceneUtil::NodeCallback<ResetAccumRootCallback, osg::MatrixTransform*>
    {
    public:
        void operator()(osg::MatrixTransform* transform, osg::NodeVisitor* nv)
        {
            osg::Matrix mat = transform->getMatrix();
            osg::Vec3f position = mat.getTrans();
            position = osg::componentMultiply(mResetAxes, position);
            mat.setTrans(position);
            transform->setMatrix(mat);

            traverse(transform, nv);
        }

        void setAccumulate(const osg::Vec3f& accumulate)
        {
            // anything that accumulates (1.f) should be reset in the callback to (0.f)
            mResetAxes.x() = accumulate.x() != 0.f ? 0.f : 1.f;
            mResetAxes.y() = accumulate.y() != 0.f ? 0.f : 1.f;
            mResetAxes.z() = accumulate.z() != 0.f ? 0.f : 1.f;
        }

    private:
        osg::Vec3f mResetAxes;
    };

    Animation::Animation(
        const MWWorld::Ptr& ptr, osg::ref_ptr<osg::Group> parentNode, Resource::ResourceSystem* resourceSystem)
        : mInsert(std::move(parentNode))
        , mSkeleton(nullptr)
        , mNodeMapCreated(false)
        , mPtr(ptr)
        , mResourceSystem(resourceSystem)
        , mAccumulate(1.f, 1.f, 0.f)
        , mTextKeyListener(nullptr)
        , mHeadYawRadians(0.f)
        , mHeadPitchRadians(0.f)
        , mUpperBodyYawRadians(0.f)
        , mLegsYawRadians(0.f)
        , mBodyPitchRadians(0.f)
        , mHasMagicEffects(false)
        , mAlpha(1.f)
        , mPlayScriptedOnly(false)
        , mRequiresBoneMap(false)
    {
        for (size_t i = 0; i < sNumBlendMasks; i++)
            mAnimationTimePtr[i] = std::make_shared<AnimationTime>();

        mLightListCallback = new SceneUtil::LightListCallback;
    }

    namespace
    {
        struct ViewCullCallback : osg::NodeCallback
        {
            bool mVisible = true;
            void operator()(osg::Node* node, osg::NodeVisitor* visitor) override
            {
                if (mVisible) traverse(node, visitor);
            }
        };
    }

    void Animation::setPresentationVisible(bool visible)
    {
        if (!mPresentationCullCallback)
        {
            mPresentationCullCallback = new ViewCullCallback;
            mInsert->addCullCallback(mPresentationCullCallback);
        }
        static_cast<ViewCullCallback*>(mPresentationCullCallback.get())->mVisible = visible;
    }

    Animation::~Animation()
    {
        if (mPlaybackPeer) mPlaybackPeer->mPlaybackPrimary = nullptr;
        if (mPresentationCullCallback) mInsert->removeCullCallback(mPresentationCullCallback);
        removeFromSceneImpl();
    }

    void Animation::setPlaybackPeer(Animation* peer)
    {
        if (peer == mPlaybackPeer.get()) return;
        if (peer && (mPlaybackPrimary || peer == this || peer->mPlaybackPrimary || peer->mPlaybackPeer
                || peer->mPtr != mPtr || !mStates.empty() || !peer->mStates.empty()
                || !mObjectRoot || !peer->mObjectRoot || peer->mObjectRoot == mObjectRoot))
            throw std::invalid_argument("animation views require distinct roots and one playback primary");
        if (mPlaybackPeer) mPlaybackPeer->mPlaybackPrimary = nullptr;
        mPlaybackPeer = peer;
        if (peer)
        {
            peer->mPlaybackPrimary = this;
            peer->mPassivePlayback = true;
        }
    }

    void Animation::setActive(int active)
    {
        if (mPlaybackPeer) mPlaybackPeer->setActive(active);
        if (mSkeleton)
            mSkeleton->setActive(static_cast<SceneUtil::Skeleton::ActiveType>(active));
    }

    void Animation::updatePtr(const MWWorld::Ptr& ptr)
    {
        rebindNativeScenePtr(ptr);
        mPtr = ptr;
    }

    void Animation::setAccumulation(const osg::Vec3f& accum)
    {
        mAccumulate = accum;

        if (mResetAccumRootCallback)
            mResetAccumRootCallback->setAccumulate(mAccumulate);
    }

    // controllerName is used for Collada animated deforming models
    size_t Animation::detectBlendMask(const osg::Node* node, const std::string& controllerName) const
    {
        static const std::string_view sBlendMaskRoots[sNumBlendMasks] = {
            "", /* Lower body / character root */
            "Bip01 Spine1", /* Torso */
            "Bip01 L Clavicle", /* Left arm */
            "Bip01 R Clavicle", /* Right arm */
        };

        while (node != mObjectRoot)
        {
            const std::string& name = node->getName();
            for (size_t i = 1; i < sNumBlendMasks; i++)
            {
                if (name == sBlendMaskRoots[i] || controllerName == sBlendMaskRoots[i])
                    return i;
            }

            assert(node->getNumParents() > 0);

            node = node->getParent(0);
        }

        return 0;
    }

    const SceneUtil::TextKeyMap& Animation::AnimSource::getTextKeys() const
    {
        return mKeyframes->mTextKeys;
    }

    void Animation::loadAdditionalAnimations(VFS::Path::NormalizedView model, const std::string& baseModel)
    {
        constexpr VFS::Path::NormalizedView meshes("meshes/");
        if (!model.value().starts_with(meshes.value()))
            return;

        std::string path(model.value());

        constexpr VFS::Path::NormalizedView animations("animations/");
        path.replace(0, meshes.value().size(), animations.value());

        const std::string::size_type extensionStart = path.find_last_of(VFS::Path::extensionSeparator);
        if (extensionStart == std::string::npos)
            return;

        path.replace(extensionStart, path.size() - extensionStart, "/");

        constexpr VFS::Path::ExtensionView kf("kf");
        for (const VFS::Path::Normalized& name : mResourceSystem->getVFS()->getRecursiveDirectoryIterator(path))
            if (name.extension() == kf)
                addSingleAnimSource(name, baseModel);
    }

    void Animation::addAnimSource(std::string_view model, const std::string& baseModel)
    {
        constexpr VFS::Path::ExtensionView kf("kf");
        constexpr VFS::Path::ExtensionView nif("nif");

        const VFS::Path::Normalized sourceName(model);
        VFS::Path::Normalized kfname(sourceName);

        if (kfname.extension() == nif)
            kfname.changeExtension(kf);

        if (mResourceSystem->getVFS()->exists(kfname))
        {
            // TES4 scene objects can store their scripted groups in the model even
            // when a companion KF exists (the Temple of the One uses both).
            if (sourceName.extension() == nif && ESM::isESM4Rec(static_cast<ESM::RecNameInts>(mPtr.getType()))
                && !mPtr.getClass().isActor())
                addSingleAnimSource(sourceName, baseModel);
            addSingleAnimSource(kfname, baseModel);
        }
        else if (sourceName.extension() == nif)
            addSingleAnimSource(sourceName, baseModel);

        if (Settings::game().mUseAdditionalAnimSources)
            loadAdditionalAnimations(kfname, baseModel);
    }

    void Animation::addAnimDirectory(VFS::Path::NormalizedView directory)
    {
        ++mNativeIdleSourceGeneration;
        mNativeReactionCatalog.reset();
        mNativeCounterCatalog.reset();
        constexpr VFS::Path::ExtensionView kf("kf");
        std::map<std::string, VFS::Path::Normalized, std::less<>> files;
        for (const VFS::Path::Normalized& name : mResourceSystem->getVFS()->getRecursiveDirectoryIterator(directory))
        {
            if (name.extension() != kf)
                continue;
            std::string group(name.stem());
            if (name.parent() == directory)
                mNativeReactionFiles.insert_or_assign(group, name);
            // Prefer the family-root KF over an idleanims file with the same
            // stem. Archive iterator ordering is not a compatibility rule.
            const auto [it, inserted] = files.try_emplace(group, name);
            if (!inserted && name.value().size() < it->second.value().size())
                it->second = name;
        }

        const auto add = [&](std::string group, const VFS::Path::Normalized& path, std::string sourceGroup) {
            mLazyAnimSources.insert_or_assign(group, LazyAnimSource{ path, std::move(sourceGroup) });
            mSupportedAnimations.insert(std::move(group));
        };
        for (const auto& [group, path] : files)
            add(group, path, group);

        // OpenMW mechanics uses its historic canonical movement group names;
        // Oblivion uses "fast" for running and "backward" for "back".
        // Register aliases only when a native file exists and do the rename in
        // a per-instance KeyframeHolder so the shared resource cache is intact.
        const auto alias = [&](std::string_view target, std::string_view source) {
            if (mLazyAnimSources.contains(target))
                return;
            const auto found = files.find(std::string(source));
            if (found != files.end())
                add(std::string(target), found->second, std::string(source));
        };
        alias("walkforward", files.contains("forward") ? "forward" : "forwardwalk");
        alias("walkback", files.contains("walkbackward") ? "walkbackward"
                : files.contains("backward") ? "backward" : "backwardwalk");
        alias("walkleft", "left");
        alias("walkright", "right");
        alias("runforward", files.contains("walkfastforward") ? "walkfastforward" : "fastforward");
        alias("runback", files.contains("walkfastbackward") ? "walkfastbackward" : "fastbackward");
        alias("runleft", files.contains("walkfastleft") ? "walkfastleft" : "fastleft");
        alias("runright", files.contains("walkfastright") ? "walkfastright" : "fastright");
        alias("turnleft", "walkturnleft");
        alias("turnright", "walkturnright");
        alias("swimwalkforward", "swimforward");
        alias("swimwalkback", "swimbackward");
        alias("swimwalkleft", "swimleft");
        alias("swimwalkright", "swimright");
        alias("swimrunforward", "swimfastforward");
        alias("swimrunback", "swimfastbackward");
        alias("swimrunleft", "swimfastleft");
        alias("swimrunright", "swimfastright");
        alias("sneakback", "sneakbackward");
        // Creature files use Block where the held-input controller requests
        // BlockIdle. Preserve explicit canonical files and the original names.
        // A paused conversation can present a neutral pose while retaining the locomotion or
        // weapon animation to resume when the player closes the menu.
        alias("dialoguestandingidle", "idle");
        alias("blockidle", "block");
        alias("onehandblockidle", "onehandblock");
        alias("twohandblockidle", "twohandblock");
        alias("handtohandblockidle", "handtohandblock");
        if (mPtr.getType() == ESM::REC_CREA4)
        {
            // Some creature families ship only named strike variants. Use a
            // root-directory clip so special-anims overrides remain separate.
            for (std::string_view group : { "handtohandattackleft", "handtohandattackright",
                     "handtohandattackleftpower", "handtohandattackrightpower" })
            {
                const std::string prefix = std::string(group) + "_";
                for (auto file = files.lower_bound(prefix); file != files.end() && file->first.starts_with(prefix); ++file)
                {
                    if (file->second.parent() == directory)
                    {
                        alias(group, file->first);
                        break;
                    }
                }
            }
            // A Gnarl supplies a power strike for each side, with no separate
            // stationary power clip. Preserve the authored hit and end keys.
            if (!mLazyAnimSources.contains("handtohandattackpower"))
            {
                for (std::string_view side : { "handtohandattackrightpower", "handtohandattackleftpower" })
                {
                    if (const auto source = mLazyAnimSources.find(side); source != mLazyAnimSources.end())
                    {
                        add("handtohandattackpower", source->second.mPath, source->second.mGroup);
                        break;
                    }
                }
            }
        }
        alias("death1", files.contains("death") ? "death"
                : (files.contains("deathidle") ? "deathidle" : "stagger"));
        mSupportedDirections.clear();
    }

    void Animation::ensureAnimSource(std::string_view group)
    {
        std::string normalized = Misc::StringUtils::lowerCase(group);
        const auto source = mLazyAnimSources.find(normalized);
        if (source == mLazyAnimSources.end() || !mLoadedLazyAnimations.insert(normalized).second)
            return;

        if (const std::shared_ptr<AnimSource> loaded
            = addSingleAnimSource(source->second.mPath, mObjectRoot ? mObjectRoot->getName() : std::string{},
                source->second.mGroup == normalized ? std::string_view{} : std::string_view(normalized), false))
        {
            const std::size_t boundControllers
                = std::accumulate(std::begin(loaded->mControllerMap), std::end(loaded->mControllerMap), std::size_t{ 0 },
                    [](std::size_t count, const AnimSource::ControllerMap& map) { return count + map.size(); });
            Log(Debug::Info) << "M11 animation loaded: ref=" << mPtr.getCellRef().getRefId()
                             << " group=" << normalized << " source=" << source->second.mPath
                             << " controllers=" << boundControllers << " skipped_tracks="
                             << (loaded->mKeyframes->mKeyframeControllers.size() - boundControllers);
            return;
        }

        Log(Debug::Warning) << "Unable to load registered actor animation group '" << normalized << "' from "
                            << source->second.mPath;
    }

    std::shared_ptr<Animation::AnimSource> Animation::addSingleAnimSource(
        VFS::Path::NormalizedView kfname, const std::string& baseModel, std::string_view groupAlias,
        bool warnMissingBones)
    {
        if (!mResourceSystem->getVFS()->exists(kfname)) return nullptr;
        auto animsrc = buildAnimSource(kfname, baseModel, groupAlias, warnMissingBones,
            mResourceSystem->getKeyframeManager()->get(kfname), true);
        if (!animsrc) return nullptr;
        const auto& controllerMap = animsrc->mKeyframes->mKeyframeControllers;
        const auto& nodeMap = getNodeMap();
        ++mNativeIdleSourceGeneration;
        mAnimSources.push_back(animsrc);
        bindNativeReactionRoot(animsrc->mKeyframes->mControllerSequences);

        mSupportedDirections.clear();
        for (const std::string& group : mAnimSources.back()->getTextKeys().getGroups())
            mSupportedAnimations.insert(group);

        SceneUtil::AssignControllerSourcesVisitor assignVisitor(mAnimationTimePtr[0]);
        mObjectRoot->accept(assignVisitor);

        // Determine the movement accumulation bone if necessary
        if (!mAccumRoot)
        {
            // Priority matters! bip01 is preferred.
            static const std::initializer_list<std::string_view> accumRootNames = { "bip01", "root bone" };
            NodeMap::const_iterator found = nodeMap.end();
            for (const std::string_view& name : accumRootNames)
            {
                found = nodeMap.find(name);
                if (found == nodeMap.end())
                    continue;
                for (SceneUtil::KeyframeHolder::KeyframeControllerMap::const_iterator it = controllerMap.begin();
                     it != controllerMap.end(); ++it)
                {
                    if (Misc::StringUtils::ciEqual(it->first, name))
                    {
                        mAccumRoot = found->second;
                        break;
                    }
                }
                if (mAccumRoot)
                    break;
            }
        }

        return animsrc;
    }

    std::shared_ptr<Animation::AnimSource> Animation::buildAnimSource(VFS::Path::NormalizedView kfname,
        const std::string& baseModel, std::string_view groupAlias, bool warnMissingBones,
        osg::ref_ptr<const SceneUtil::KeyframeHolder> keyframes, bool requireControllers)
    {
        if (!mObjectRoot || !keyframes || keyframes->mTextKeys.empty()
            || (requireControllers && keyframes->mKeyframeControllers.empty())) return nullptr;
        if (!groupAlias.empty())
        {
            osg::ref_ptr<SceneUtil::KeyframeHolder> renamed
                = new SceneUtil::KeyframeHolder(*keyframes, osg::CopyOp::SHALLOW_COPY);
            const std::string sourceGroup(kfname.stem());
            SceneUtil::TextKeyMap keys;
            for (const auto& [time, text] : renamed->mTextKeys)
            {
                if (text.starts_with(sourceGroup) && text.substr(sourceGroup.size()).starts_with(":"))
                    keys.emplace(time, std::string(groupAlias) + text.substr(sourceGroup.size()));
                else
                    keys.emplace(time, std::string(text));
            }
            renamed->mTextKeys = std::move(keys);
            for (auto& sequence : renamed->mControllerSequences)
                if (Misc::StringUtils::ciEqual(sequence.mGroup, sourceGroup))
                    sequence.mGroup = groupAlias;

            keyframes = std::move(renamed);
        }

        std::shared_ptr<AnimSource> animsrc = std::make_shared<AnimSource>();

        animsrc->mKeyframes = std::move(keyframes);

        const NodeMap& nodeMap = getNodeMap();
        const auto& controllerMap = animsrc->mKeyframes->mKeyframeControllers;
        for (SceneUtil::KeyframeHolder::KeyframeControllerMap::const_iterator it = controllerMap.begin();
             it != controllerMap.end(); ++it)
        {
            std::string bonename = Misc::StringUtils::lowerCase(it->first);
            NodeMap::const_iterator found = nodeMap.find(bonename);
            if (found == nodeMap.end())
            {
                if (warnMissingBones)
                    Log(Debug::Warning) << "Warning: addAnimSource: can't find bone '" + bonename << "' in "
                                        << baseModel << " (referenced by " << kfname << ")";
                continue;
            }

            osg::Node* node = found->second;

            size_t blendMask = detectBlendMask(node, it->second->getName());

            // clone the controller, because each Animation needs its own ControllerSource
            osg::ref_ptr<SceneUtil::KeyframeController> cloned
                = osg::clone(it->second.get(), osg::CopyOp::SHALLOW_COPY);
            cloned->setSource(mAnimationTimePtr[blendMask]);

            animsrc->mControllerMap[blendMask].insert(std::make_pair(bonename, cloned));
        }

        // Get the blending rules
        if (Settings::game().mSmoothAnimTransitions)
        {
            constexpr VFS::Path::ExtensionView yaml("yaml");

            // Note, even if the actual config is .json - we should send a .yaml path to AnimBlendRulesManager, the
            // manager will check for .json if it will not find a specified .yaml file.
            VFS::Path::Normalized blendConfigPath(kfname);
            blendConfigPath.changeExtension(yaml);

            // globalBlendConfigPath is only used with actors! Objects have no default blending.
            constexpr VFS::Path::NormalizedView globalBlendConfigPath("animations/animation-config.yaml");

            osg::ref_ptr<const SceneUtil::AnimBlendRules> blendRules;
            if (mPtr.getClass().isActor())
            {
                blendRules
                    = mResourceSystem->getAnimBlendRulesManager()->getRules(globalBlendConfigPath, blendConfigPath);
                if (blendRules == nullptr)
                    Log(Debug::Warning) << "Unable to find animation blending rules: '" << blendConfigPath << "' or '"
                                        << globalBlendConfigPath << "'";
            }
            else
            {
                blendRules = mResourceSystem->getAnimBlendRulesManager()->getRules(blendConfigPath, blendConfigPath);
            }

            // At this point blendRules will either be nullptr or an AnimBlendRules instance with > 0 rules inside.
            animsrc->mAnimBlendRules = blendRules;
        }

        return animsrc;
    }

    std::optional<Animation::NativeReactionBinding> Animation::prepareNativeReactionBinding(std::span<const SceneUtil::ControllerSequenceMetadata> sequences) const
    {
        if (!mObjectRoot || mNativeReactionRootRecord
            || (mNativeReactionPaletteInitialized && (sequences.empty() || mNativeReactionFirstSequenceLoaded)))
            return std::nullopt;
        NativeReactionBinding result{mNativeReactionNodeRecords, mNativeReactionModelRootName,
            mNativeReactionRootRecord, mNativeReactionFirstSequenceLoaded};
        if (!mNativeReactionPaletteInitialized)
        {
            struct NativePalette : osg::NodeVisitor
            {
                std::unordered_map<std::string, std::uint32_t> mRecords;
                std::string mModelRootName;
                bool mFoundModelRoot = false;
                NativePalette() : osg::NodeVisitor(TRAVERSE_ALL_CHILDREN)
                {
                    setNodeMaskOverride(~0u);
                }
                void apply(osg::Node& node) override
                {
                    std::uint32_t record;
                    if (node.getUserValue("recordIndex", record))
                    {
                        if (!mFoundModelRoot)
                        {
                            mModelRootName = node.getName();
                            mFoundModelRoot = true;
                        }
                        // Serialized empty names become null pointers in the original
                        // loader. Renderer wrappers have no native record identity.
                        if (!node.getName().empty())
                            mRecords.insert_or_assign(node.getName(), record);
                    }
                    traverse(node);
                }
            } palette;
            mObjectRoot->accept(palette);
            result.mRecords.swap(palette.mRecords);
            result.mModelRootName.swap(palette.mModelRootName);
        }
        if (sequences.empty() || result.mFirstSequenceLoaded) return result;
        // Native manager query471600 returns the first nonnull sequence's root,
        // even when that root is null. It does not search subsequent sequences.
        const auto& authoredName = sequences.front().mAccumRootName;
        const auto& name = authoredName.empty() ? result.mModelRootName : authoredName;
        const auto found = result.mRecords.find(name);
        if (found != result.mRecords.end())
            result.mRootRecord = found->second;
        result.mFirstSequenceLoaded = true;
        return result;
    }

    void Animation::applyNativeReactionBinding(NativeReactionBinding& binding) noexcept
    {
        mNativeReactionNodeRecords.swap(binding.mRecords);
        mNativeReactionModelRootName.swap(binding.mModelRootName);
        mNativeReactionRootRecord.swap(binding.mRootRecord);
        mNativeReactionPaletteInitialized = true;
        mNativeReactionFirstSequenceLoaded = binding.mFirstSequenceLoaded;
    }

    void Animation::bindNativeReactionRoot(std::span<const SceneUtil::ControllerSequenceMetadata> sequences)
    {
        if (auto binding = prepareNativeReactionBinding(sequences))
        {
            applyNativeReactionBinding(*binding);
            ++mNativeIdleSourceGeneration;
        }
    }

    Animation::NativeIdleResource::NativeIdleResource(VFS::Path::Normalized model,
        osg::ref_ptr<const SceneUtil::KeyframeHolder> frames)
        : mModel(std::move(model)), mFrames(std::move(frames)) {}
    struct NativeIdleResourceCacheState
    {
        struct Entry
        {
            std::weak_ptr<const Animation::NativeIdleResource> mResource;
            const Animation::NativeIdleResource* mIdentity;
        };
        Resource::ResourceSystem& mResources;
        std::mutex mMutex;
        std::map<std::string, Entry, std::less<>> mEntries;
        explicit NativeIdleResourceCacheState(Resource::ResourceSystem& resources) : mResources(resources) {}
    };

    Animation::NativeIdleResource::~NativeIdleResource()
    {
        if (!mCachePublished) return;
        if (const auto cache = mCache.lock())
        {
            const std::lock_guard lock(cache->mMutex);
            const auto found = cache->mEntries.find(mCacheKey);
            // Another acquire may replace an expired weak entry while this
            // destructor waits for the lock. Never erase its newer identity.
            if (found != cache->mEntries.end() && found->second.mIdentity == this)
                cache->mEntries.erase(found);
        }
    }
    const VFS::Path::Normalized& Animation::NativeIdleResource::model() const { return mModel; }
    const std::string& Animation::NativeIdleResource::fileHash() const { return mFrames->mFileHash; }
    const SceneUtil::ControllerSequenceMetadata& Animation::NativeIdleResource::metadata() const
    { return mFrames->mControllerSequences.front(); }

    std::optional<osg::Vec3f> Animation::NativeIdleResource::rootTranslation(float frame) const
    {
        const auto& sequence = metadata();
        if (!std::isfinite(frame) || frame < sequence.mStartTime || frame > sequence.mStopTime
            || sequence.mAccumRootName.empty())
            return std::nullopt;
        const SceneUtil::KeyframeController* root = nullptr;
        for (const auto& [name, controller] : mFrames->mKeyframeControllers)
            if (Misc::StringUtils::ciEqual(name, sequence.mAccumRootName))
            {
                if (root || !controller) return std::nullopt;
                root = controller.get();
            }
        if (!root) return std::nullopt;
        const float span = sequence.mStopTime - sequence.mStartTime;
        const float time = span > 0
            ? std::lerp(sequence.mTimelineStart, sequence.mTimelineStop, (frame - sequence.mStartTime) / span)
            : sequence.mTimelineStart;
        const auto translation = root->getTranslation(time);
        for (unsigned axis = 0; axis < 3; ++axis)
            if (!std::isfinite(translation[axis])) return std::nullopt;
        return translation;
    }

    std::shared_ptr<const Animation::NativeIdleResource> Animation::NativeIdleResource::retainSourceArtifact() const
    {
        return std::shared_ptr<const NativeIdleResource>(new NativeIdleResource(mModel, mFrames));
    }

    std::shared_ptr<const Animation::NativeIdleResource> Animation::acquireNativeIdleResource(
        std::string_view model) const
    {
        return mResourceSystem ? acquireNativeIdleResource(*mResourceSystem, model) : nullptr;
    }

    std::shared_ptr<const Animation::NativeIdleResource> Animation::acquireNativeIdleResource(
        Resource::ResourceSystem& resources, std::string_view model)
    {
        if (!ESM4::nativeIdleHasFile(model)) return nullptr;
        model = model.substr(0, model.find('\0'));
        const auto path = Misc::ResourceHelpers::correctMeshPath(VFS::Path::Normalized(model));
        if (!resources.getVFS()->exists(path)) return nullptr;
        const auto frames = resources.getKeyframeManager()->get(path);
        // A filename-stem alias cannot disambiguate multiplexed sequences.
        // A trackless native sequence still carries a valid clock/resource.
        if (!frames || frames->mControllerSequences.size() != 1 || frames->mFileHash.size() != 16)
            return nullptr;
        return std::shared_ptr<const NativeIdleResource>(new NativeIdleResource(path, frames));
    }

    NativeIdleResourceCache::NativeIdleResourceCache(Resource::ResourceSystem& resources)
        : mState(std::make_shared<NativeIdleResourceCacheState>(resources)) {}
    NativeIdleResourceCache::~NativeIdleResourceCache() = default;

    std::shared_ptr<const Animation::NativeIdleResource> NativeIdleResourceCache::insert(
        std::string key, const Animation::NativeIdleResource& source)
    {
        // Caller holds the cache lock. An allocation failure before publication
        // destroys an unregistered resource without recursively taking it.
        auto resource = std::shared_ptr<Animation::NativeIdleResource>(
            new Animation::NativeIdleResource(source.mModel, source.mFrames));
        resource->mCache = mState;
        resource->mCacheKey = key;
        mState->mEntries.insert_or_assign(std::move(key),
            NativeIdleResourceCacheState::Entry{resource, resource.get()});
        resource->mCachePublished = true;
        return resource;
    }

    std::shared_ptr<const Animation::NativeIdleResource> NativeIdleResourceCache::find(std::string_view model) const
    {
        const auto key = ESM4::nativeIdleResourceKey(model);
        const std::lock_guard lock(mState->mMutex);
        if (const auto found = mState->mEntries.find(key); found != mState->mEntries.end())
            return found->second.mResource.lock();
        return nullptr;
    }

    std::shared_ptr<const Animation::NativeIdleResource> NativeIdleResourceCache::publishLoaded(
        std::string_view model, const Animation::NativeIdleResource& loaded)
    {
        auto key = ESM4::nativeIdleResourceKey(model);
        model = model.substr(0, model.find('\0'));
        if (loaded.model() != Misc::ResourceHelpers::correctMeshPath(VFS::Path::Normalized(model)))
            throw std::invalid_argument("native idle publication has a foreign resource path");
        const std::lock_guard lock(mState->mMutex);
        if (const auto found = mState->mEntries.find(key); found != mState->mEntries.end())
            if (auto resource = found->second.mResource.lock()) return resource;
        return insert(std::move(key), loaded);
    }

    std::shared_ptr<const Animation::NativeIdleResource> NativeIdleResourceCache::acquire(std::string_view model)
    {
        if (auto resource = find(model)) return resource;
        const auto source = Animation::acquireNativeIdleResource(mState->mResources, model);
        return source ? publishLoaded(model, *source) : nullptr;
    }

    std::shared_ptr<const Animation::NativeIdleResource> NativeIdleResourceCache::admit(
        std::string_view model, const Animation::NativeIdleResource& validated)
    {
        auto key = ESM4::nativeIdleResourceKey(model);
        model = model.substr(0, model.find('\0'));
        if (validated.model() != Misc::ResourceHelpers::correctMeshPath(VFS::Path::Normalized(model)))
            throw std::invalid_argument("native idle readmission has a foreign resource path");
        std::unique_lock lock(mState->mMutex);
        if (const auto found = mState->mEntries.find(key); found != mState->mEntries.end())
            if (auto resource = found->second.mResource.lock())
            {
                if (resource->fileHash() != validated.fileHash())
                {
                    lock.unlock();
                    throw std::invalid_argument("native idle readmission conflicts with resident loaded info");
                }
                return resource;
            }
        return insert(std::move(key), validated);
    }

    std::size_t NativeIdleResourceCache::size() const
    {
        const std::lock_guard lock(mState->mMutex);
        return mState->mEntries.size();
    }

    struct Animation::PreparedNativeIdleSources::Data
    {
        struct Entry
        {
            VFS::Path::Normalized mModel;
            std::string mGroup;
            std::shared_ptr<AnimSource> mSource;
        };
        Animation* mOwner;
        std::weak_ptr<const char> mIdentity;
        osg::ref_ptr<osg::Group> mRoot;
        MWWorld::Ptr mActor;
        std::uint64_t mGeneration;
        std::vector<Entry> mEntries;
        AnimSourceList mSources;
        std::unordered_set<std::string> mSupported;
        std::map<std::string, std::shared_ptr<AnimSource>, std::less<>> mIdleSources;
        std::optional<NativeReactionBinding> mReactionBinding;
        osg::ref_ptr<osg::Node> mAccumRoot;
        bool mChanged = false;
        bool mConsumed = false;
    };

    Animation::PreparedNativeIdleSources::PreparedNativeIdleSources(std::unique_ptr<Data> data)
        : mData(std::move(data)) {}
    Animation::PreparedNativeIdleSources::~PreparedNativeIdleSources() = default;

    bool Animation::PreparedNativeIdleSources::isValid() const noexcept
    {
        const auto* data = mData.get();
        if (!data || data->mConsumed || data->mIdentity.expired()) return false;
        const auto& owner = *data->mOwner;
        return owner.mObjectRoot == data->mRoot && owner.mPtr == data->mActor
            && owner.mPtr.isInCell() == data->mActor.isInCell()
            && (!owner.mPtr.isInCell() || owner.mPtr.getCell() == data->mActor.getCell())
            && owner.mNativeIdleSourceGeneration == data->mGeneration;
    }

    bool Animation::PreparedNativeIdleSources::commit() noexcept
    {
        if (!isValid()) return false;
        auto& data = *mData;
        auto& owner = *data.mOwner;
        if (data.mChanged)
        {
            owner.mAnimSources.swap(data.mSources);
            owner.mSupportedAnimations.swap(data.mSupported);
            owner.mNativeIdleSources.swap(data.mIdleSources);
            if (data.mReactionBinding) owner.applyNativeReactionBinding(*data.mReactionBinding);
            owner.mAccumRoot = data.mAccumRoot;
            owner.mSupportedDirections.clear();
            ++owner.mNativeIdleSourceGeneration;
        }
        data.mConsumed = true;
        return true;
    }

    std::size_t Animation::PreparedNativeIdleSources::size() const noexcept { return mData->mEntries.size(); }
    const std::string& Animation::PreparedNativeIdleSources::group(std::size_t index) const
    { return mData->mEntries.at(index).mGroup; }
    const VFS::Path::Normalized& Animation::PreparedNativeIdleSources::model(std::size_t index) const
    { return mData->mEntries.at(index).mModel; }
    const std::string& Animation::PreparedNativeIdleSources::fileHash(std::size_t index) const
    { return mData->mEntries.at(index).mSource->mKeyframes->mFileHash; }
    const SceneUtil::ControllerSequenceMetadata& Animation::PreparedNativeIdleSources::metadata(std::size_t index) const
    { return mData->mEntries.at(index).mSource->mKeyframes->mControllerSequences.front(); }

    std::unique_ptr<Animation::PreparedNativeIdleSources> Animation::prepareNativeIdleSources(
        std::span<const NativeIdleResource* const> resources)
    {
        if (!mObjectRoot || !mResourceSystem || mPtr.isEmpty()) return nullptr;
        auto data = std::make_unique<PreparedNativeIdleSources::Data>();
        data->mOwner = this;
        data->mIdentity = mNativePhysicalSourceIdentity;
        data->mRoot = mObjectRoot;
        data->mActor = mPtr;
        data->mGeneration = mNativeIdleSourceGeneration;
        data->mSources = mAnimSources;
        data->mSupported = mSupportedAnimations;
        data->mIdleSources = mNativeIdleSources;
        data->mAccumRoot = mAccumRoot;
        data->mEntries.reserve(resources.size());
        const auto hex = [](std::string_view value) {
            constexpr char digits[] = "0123456789abcdef";
            std::string out;
            out.reserve(value.size() * 2);
            for (unsigned char c : value)
            {
                out.push_back(digits[c >> 4]);
                out.push_back(digits[c & 15]);
            }
            return out;
        };
        for (const auto* resource : resources)
        {
            if (!resource) return nullptr;
            const auto& path = resource->mModel;
            const auto& frames = resource->mFrames;
            const std::string group = "native_idle_" + hex(path.value()) + "_" + hex(frames->mFileHash);
            if (mLazyAnimSources.contains(group)) return nullptr;
            std::shared_ptr<AnimSource> source;
            if (const auto found = data->mIdleSources.find(group); found != data->mIdleSources.end())
            {
                const auto winner = std::find_if(data->mSources.rbegin(), data->mSources.rend(), [&](const auto& entry) {
                    return entry->getTextKeys().findGroupStart(group) != entry->getTextKeys().end();
                });
                if (winner == data->mSources.rend() || *winner != found->second) return nullptr;
                source = found->second;
            }
            else
            {
                if (data->mSupported.contains(group)) return nullptr;
                source = buildAnimSource(path, mObjectRoot->getName(), group, false, frames, false);
                if (!source) return nullptr;
                data->mSources.push_back(source);
                data->mSupported.insert(group);
                data->mIdleSources.emplace(group, source);
                // Preserve the first newly registered sequence's root even
                // when it resolves to null. Later entries cannot replace it.
                if (!data->mReactionBinding)
                    data->mReactionBinding = prepareNativeReactionBinding(source->mKeyframes->mControllerSequences);
                if (!data->mAccumRoot)
                    for (const auto name : {"bip01", "root bone"})
                    {
                        const auto bone = getNodeMap().find(name);
                        if (bone != getNodeMap().end()
                            && std::any_of(frames->mKeyframeControllers.begin(), frames->mKeyframeControllers.end(),
                                [&](const auto& entry) { return Misc::StringUtils::ciEqual(entry.first, name); }))
                        {
                            data->mAccumRoot = bone->second;
                            break;
                        }
                    }
                data->mChanged = true;
            }
            data->mEntries.push_back({path, group, std::move(source)});
        }
        return std::unique_ptr<PreparedNativeIdleSources>(new PreparedNativeIdleSources(std::move(data)));
    }

    struct Animation::PreparedNativeIdleSource::Data
    {
        std::unique_ptr<PreparedNativeIdleSources> mBatch;
    };
    Animation::PreparedNativeIdleSource::PreparedNativeIdleSource(std::unique_ptr<Data> data)
        : mData(std::move(data)) {}
    Animation::PreparedNativeIdleSource::~PreparedNativeIdleSource() = default;
    bool Animation::PreparedNativeIdleSource::isValid() const noexcept
    { return mData && mData->mBatch->isValid(); }
    bool Animation::PreparedNativeIdleSource::commit() noexcept
    { return mData && mData->mBatch->commit(); }
    const std::string& Animation::PreparedNativeIdleSource::group() const { return mData->mBatch->group(0); }
    const VFS::Path::Normalized& Animation::PreparedNativeIdleSource::model() const { return mData->mBatch->model(0); }
    const std::string& Animation::PreparedNativeIdleSource::fileHash() const { return mData->mBatch->fileHash(0); }
    const SceneUtil::ControllerSequenceMetadata& Animation::PreparedNativeIdleSource::metadata() const
    { return mData->mBatch->metadata(0); }

    std::unique_ptr<Animation::PreparedNativeIdleSource> Animation::prepareNativeIdleSource(std::string_view model)
    {
        if (!mObjectRoot || mPtr.isEmpty()) return nullptr;
        const auto resource = acquireNativeIdleResource(model);
        return resource ? prepareNativeIdleSource(*resource) : nullptr;
    }

    std::unique_ptr<Animation::PreparedNativeIdleSource> Animation::prepareNativeIdleSource(
        const NativeIdleResource& resource)
    {
        const NativeIdleResource* resources[] = {&resource};
        auto batch = prepareNativeIdleSources(resources);
        if (!batch) return nullptr;
        auto data = std::make_unique<PreparedNativeIdleSource::Data>();
        data->mBatch = std::move(batch);
        return std::unique_ptr<PreparedNativeIdleSource>(new PreparedNativeIdleSource(std::move(data)));
    }

    void Animation::clearAnimSources()
    {
        ++mNativeIdleSourceGeneration;
        mNativeIdleSources.clear();
        if (!mNativeSequenceLayers.empty()) setNativeSequenceLayers({});
        mStates.clear();

        for (size_t i = 0; i < sNumBlendMasks; i++)
            mAnimationTimePtr[i]->setTimePtr(std::shared_ptr<float>());

        mAccumCtrl = nullptr;

        mSupportedAnimations.clear();
        mLazyAnimSources.clear();
        mNativeReactionFiles.clear();
        mNativeReactionCatalog.reset();
        mNativeCounterCatalog.reset();
        mLoadedLazyAnimations.clear();
        mReportedLazyAnimations.clear();
        mSupportedDirections.clear();
        mAnimSources.clear();
        mNativeReactionFirstSequenceLoaded = false;

        mAnimVelocities.clear();
    }

    bool Animation::hasAnimation(std::string_view anim) const
    {
        return mSupportedAnimations.find(Misc::StringUtils::lowerCase(anim)) != mSupportedAnimations.end();
    }

    bool Animation::isLoopingAnimation(std::string_view group) const
    {
        // In Morrowind, a some animation groups are always considered looping, regardless
        // of loop start/stop keys.
        // To be match vanilla behavior we probably only need to check this list, but we don't
        // want to prevent modded animations with custom group names from looping either.
        static const std::unordered_set<std::string_view> loopingAnimations = { "walkforward", "walkback", "walkleft",
            "walkright", "swimwalkforward", "swimwalkback", "swimwalkleft", "swimwalkright", "runforward", "runback",
            "runleft", "runright", "swimrunforward", "swimrunback", "swimrunleft", "swimrunright", "sneakforward",
            "sneakback", "sneakleft", "sneakright", "turnleft", "turnright", "swimturnleft", "swimturnright",
            "spellturnleft", "spellturnright", "torch", "idle", "idle2", "idle3", "idle4", "idle5", "idle6", "idle7",
            "idle8", "idle9", "idlesneak", "idlestorm", "idleswim", "jump", "inventoryhandtohand",
            "inventoryweapononehand", "inventoryweapontwohand", "inventoryweapontwowide" };
        static const std::vector<std::string_view> shortGroups = MWMechanics::getAllWeaponTypeShortGroups();

        if (getTextKeyTime(std::string(group) + ": loop start") >= 0)
            return true;

        // Most looping animations have variants for each weapon type shortgroup.
        // Just remove the shortgroup instead of enumerating all of the possible animation groupnames.
        // Make sure we pick the longest shortgroup so e.g. "bow" doesn't get picked over "crossbow"
        // when the shortgroup is crossbow.
        std::size_t suffixLength = 0;
        for (std::string_view suffix : shortGroups)
        {
            if (suffix.length() > suffixLength && group.ends_with(suffix))
            {
                suffixLength = suffix.length();
            }
        }
        group.remove_suffix(suffixLength);

        return loopingAnimations.count(group) > 0;
    }

    float Animation::getStartTime(const std::string& groupname) const
    {
        for (AnimSourceList::const_reverse_iterator iter(mAnimSources.rbegin()); iter != mAnimSources.rend(); ++iter)
        {
            const SceneUtil::TextKeyMap& keys = (*iter)->getTextKeys();

            const auto found = keys.findGroupStart(groupname);
            if (found != keys.end())
                return found->first;
        }
        return -1.f;
    }

    float Animation::getTextKeyTime(std::string_view textKey) const
    {
        for (AnimSourceList::const_reverse_iterator iter(mAnimSources.rbegin()); iter != mAnimSources.rend(); ++iter)
        {
            const SceneUtil::TextKeyMap& keys = (*iter)->getTextKeys();

            for (auto iterKey = keys.begin(); iterKey != keys.end(); ++iterKey)
            {
                if (iterKey->second.starts_with(textKey))
                    return iterKey->first;
            }
        }

        return -1.f;
    }

    float Animation::getTextKeyTimeInGroup(std::string_view group, std::string_view keyPrefix)
    {
        ensureAnimSource(group);
        const auto inspect = [&](const SceneUtil::TextKeyMap& keys, const AnimState& bounds) {
            for (auto it = keys.lowerBound(bounds.mStartTime), end = keys.upperBound(bounds.mStopTime);
                 it != end; ++it)
                if (it->second.starts_with(keyPrefix))
                    return it->first;
            return -1.f;
        };
        const auto state = mStates.find(group);
        if (state != mStates.end())
        {
            AnimState bounds;
            const auto& keys = state->second.mSource->getTextKeys();
            return reset(bounds, keys, group, "start", "stop", 0, false) ? inspect(keys, bounds) : -1.f;
        }
        for (auto it = mAnimSources.rbegin(); it != mAnimSources.rend(); ++it)
        {
            AnimState bounds;
            const auto& keys = (*it)->getTextKeys();
            if (reset(bounds, keys, group, "start", "stop", 0, false))
                return inspect(keys, bounds);
        }
        return -1.f;
    }

    std::shared_ptr<Animation::AnimSource> Animation::nativeSequenceSource(std::string_view group)
    {
        ensureAnimSource(group);
        const auto playing = mStates.find(group);
        if (playing != mStates.end())
            return playing->second.mSource;
        for (auto it = mAnimSources.rbegin(); it != mAnimSources.rend(); ++it)
        {
            AnimState bounds;
            if (reset(bounds, (*it)->getTextKeys(), group, "start", "stop", 0, false))
                return *it;
        }
        return {};
    }

    const SceneUtil::ControllerSequenceMetadata* Animation::getControllerSequenceMetadata(std::string_view group)
    {
        const auto source = nativeSequenceSource(group);
        const SceneUtil::ControllerSequenceMetadata* result = nullptr;
        if (source)
            for (const auto& sequence : source->mKeyframes->mControllerSequences)
                if (Misc::StringUtils::ciEqual(sequence.mGroup, group))
                {
                    if (result) return nullptr;
                    result = &sequence;
                }
        return result;
    }

    const std::vector<Animation::NativeReactionResources>& Animation::getNativeReactionCatalog()
    {
        return getNativeSequenceCatalog(false);
    }

    const std::vector<Animation::NativeReactionResources>& Animation::getNativeCounterCatalog()
    {
        return getNativeSequenceCatalog(true);
    }

    const std::vector<Animation::NativeReactionResources>& Animation::getNativeSequenceCatalog(bool counter)
    {
        auto& catalog = counter ? mNativeCounterCatalog : mNativeReactionCatalog;
        if (catalog) return *catalog;
        if (!mResourceSystem)
            throw std::invalid_argument("native reaction catalog requires a resource system");
        struct Candidate
        {
            std::string mGroup;
            VFS::Path::Normalized mPath;
            std::optional<VFS::ArchiveFileOrder> mOrder;
        };
        std::map<std::uint16_t, std::vector<Candidate>> groups;
        const auto* vfs = mResourceSystem->getVFS();
        for (const auto& [group, path] : mNativeReactionFiles)
        {
            const auto source = mLazyAnimSources.find(group);
            if (source == mLazyAnimSources.end() || source->second.mPath != path)
                throw std::invalid_argument("native reaction resource lost its renderer alias");
            const auto keyframes = mResourceSystem->getKeyframeManager()->get(path);
            if (!keyframes) continue;
            for (const auto& metadata : keyframes->mControllerSequences)
                if (const auto code = (counter ? ESM4::nativeCounterSequenceGroup(metadata.mSequenceName, path.filename().value())
                                         : ESM4::nativeReactionSequenceGroup(metadata.mSequenceName, path.filename().value())))
                {
                    if (keyframes->mControllerSequences.size() != 1)
                        throw std::invalid_argument("native reaction KF contains ambiguous controller sequences");
                    groups[*code].push_back({group, path, vfs->getArchiveFileOrder(path)});
                }
        }
        std::vector<NativeReactionResources> result;
        result.reserve(groups.size());
        for (auto& [code, candidates] : groups)
        {
            if (candidates.size() > 1)
            {
                const auto& first = candidates.front();
                if (!first.mOrder || std::any_of(candidates.begin(), candidates.end(), [&](const auto& candidate) {
                        return !candidate.mOrder || candidate.mOrder->mArchive != first.mOrder->mArchive
                            || candidate.mPath.parent() != first.mPath.parent();
                    }))
                    throw std::invalid_argument("native reaction variants have no established archive order");
                std::sort(candidates.begin(), candidates.end(), [](const auto& a, const auto& b) {
                    return a.mOrder->mIndex < b.mOrder->mIndex;
                });
                for (std::size_t i = 1; i < candidates.size(); ++i)
                    if (candidates[i - 1].mOrder->mIndex == candidates[i].mOrder->mIndex)
                        throw std::invalid_argument("native reaction catalog duplicates an archive resource");
            }
            NativeReactionResources resources{code, {}};
            for (const auto& candidate : candidates) resources.mGroups.push_back(candidate.mGroup);
            result.push_back(std::move(resources));
        }
        catalog = std::move(result);
        return *catalog;
    }

    std::string_view Animation::getActiveAnimationGroup(BoneGroup group) const
    {
        const auto mask = static_cast<std::size_t>(group);
        if (mask >= sNumBlendMasks)
            throw std::invalid_argument("invalid animation body mask");
        auto active = mStates.end();
        for (auto state = mStates.begin(); state != mStates.end(); ++state)
            if (state->second.blendMaskContains(mask)
                && (active == mStates.end() || active->second.mPriority[group] < state->second.mPriority[group]))
                active = state;
        return active == mStates.end() ? std::string_view{} : std::string_view(active->first);
    }

    void Animation::handleTextKey(AnimState& state, std::string_view groupname,
        SceneUtil::TextKeyMap::ConstIterator key, const SceneUtil::TextKeyMap& map)
    {
        std::string_view evt = key->second;

        if (evt.starts_with(groupname) && evt.substr(groupname.size()).starts_with(": "))
        {
            size_t off = groupname.size() + 2;
            if (evt.substr(off) == "loop start")
                state.mLoopStartTime = key->first;
            else if (evt.substr(off) == "loop stop")
                state.mLoopStopTime = key->first;
        }

        try
        {
            if (!mPassivePlayback && mTextKeyListener != nullptr)
                mTextKeyListener->handleTextKey(groupname, key, map);
        }
        catch (std::exception& e)
        {
            Log(Debug::Error) << "Error handling text key " << evt << ": " << e.what();
        }
    }

    void Animation::play(std::string_view groupname, const AnimPriority& priority, int blendMask, bool autodisable,
        float speedmult, std::string_view start, std::string_view stop, float startpoint, uint32_t loops,
        bool loopfallback, PlaybackScope scope, std::string_view retainedGroup)
    {
        if (mPlaybackPeer && scope == PlaybackScope::AllViews
            && (groupname.empty() || mPlaybackPeer->hasAnimation(groupname)))
            mPlaybackPeer->play(groupname, priority, blendMask, autodisable, speedmult,
                start, stop, startpoint, loops, loopfallback, PlaybackScope::ThisView, retainedGroup);
        if (!mObjectRoot)
            return;

        ensureAnimSource(groupname);
        if (mAnimSources.empty())
            return;

        if (groupname.empty())
        {
            resetActiveGroups();
            return;
        }

        AnimStateMap::iterator foundstateiter = mStates.find(groupname);
        if (foundstateiter != mStates.end())
        {
            foundstateiter->second.mPriority = priority;
        }

        AnimStateMap::iterator stateiter = mStates.begin();
        while (stateiter != mStates.end())
        {
            if (stateiter->second.mPriority == priority && stateiter->first != groupname
                && stateiter->first != retainedGroup)
            {
                animationEnded(stateiter->second);
                stateiter = mStates.erase(stateiter);
            }
            else
                ++stateiter;
        }

        if (foundstateiter != mStates.end())
        {
            resetActiveGroups();
            return;
        }

        /* Look in reverse; last-inserted source has priority. */
        AnimState state;
        AnimSourceList::reverse_iterator iter(mAnimSources.rbegin());
        for (; iter != mAnimSources.rend(); ++iter)
        {
            const SceneUtil::TextKeyMap& textkeys = (*iter)->getTextKeys();
            if (reset(state, textkeys, groupname, start, stop, startpoint, loopfallback))
            {
                state.mSource = *iter;
                state.mSpeedMult = speedmult;
                state.mLoopCount = loops;
                state.mPlaying = (state.getTime() < state.mStopTime);
                state.mPriority = priority;
                state.mBlendMask = blendMask;
                state.mAutoDisable = autodisable;
                state.mGroupname = groupname;
                state.mStartKey = start;
                state.mStopKey = stop;
                mStates[std::string{ groupname }] = state;

                const std::string lowerGroup = Misc::StringUtils::lowerCase(groupname);
                if (mLoadedLazyAnimations.contains(lowerGroup) && mReportedLazyAnimations.insert(lowerGroup).second)
                {
                    const std::size_t boundControllers = std::accumulate(std::begin(state.mSource->mControllerMap),
                        std::end(state.mSource->mControllerMap), std::size_t{ 0 },
                        [](std::size_t count, const AnimSource::ControllerMap& map) { return count + map.size(); });
                    Log(Debug::Info) << "M11 animation playing: ref=" << mPtr.getCellRef().getRefId()
                                     << " group=" << groupname << " start=" << state.mStartTime
                                     << " stop=" << state.mStopTime << " bound_controllers=" << boundControllers;
                }

                if (state.mPlaying)
                {
                    auto textkey = textkeys.lowerBound(state.getTime());
                    while (textkey != textkeys.end() && textkey->first <= state.getTime())
                    {
                        handleTextKey(state, groupname, textkey, textkeys);
                        ++textkey;
                    }
                }

                if (state.getTime() >= state.mLoopStopTime && state.mLoopCount > 0)
                {
                    state.mLoopCount--;
                    state.setTime(state.mLoopStartTime);
                    state.mPlaying = true;
                    if (state.getTime() >= state.mLoopStopTime)
                        break;

                    auto textkey = textkeys.lowerBound(state.getTime());
                    while (textkey != textkeys.end() && textkey->first <= state.getTime())
                    {
                        handleTextKey(state, groupname, textkey, textkeys);
                        ++textkey;
                    }
                }

                break;
            }
        }

        resetActiveGroups();
    }

    bool Animation::reset(AnimState& state, const SceneUtil::TextKeyMap& keys, std::string_view groupname,
        std::string_view start, std::string_view stop, float startpoint, bool loopfallback)
    {
        // Look for text keys in reverse. This normally wouldn't matter, but for some reason undeadwolf_2.nif has two
        // separate walkforward keys, and the last one is supposed to be used.
        auto groupend = keys.rbegin();
        for (; groupend != keys.rend(); ++groupend)
        {
            if (groupend->second.starts_with(groupname) && groupend->second.compare(groupname.size(), 2, ": ") == 0)
                break;
        }

        auto startkey = groupend;
        while (startkey != keys.rend() && !equalsParts(startkey->second, groupname, ": ", start))
            ++startkey;
        if (startkey == keys.rend() && start == "loop start")
        {
            startkey = groupend;
            while (startkey != keys.rend() && !equalsParts(startkey->second, groupname, ": start"))
                ++startkey;
        }
        if (startkey == keys.rend())
            return false;

        auto stopkey = groupend;
        std::size_t checkLength = groupname.size() + 2 + stop.size();
        while (stopkey != keys.rend()
            // We have to ignore extra garbage at the end.
            // The Scrib's idle3 animation has "Idle3: Stop." instead of "Idle3: Stop".
            // Why, just why? :(
            && !equalsParts(std::string_view{ stopkey->second }.substr(0, checkLength), groupname, ": ", stop))
            ++stopkey;
        if (stopkey == keys.rend())
            return false;

        if (startkey->first > stopkey->first)
            return false;

        state.mStartTime = startkey->first;
        if (loopfallback)
        {
            state.mLoopStartTime = startkey->first;
            state.mLoopStopTime = stopkey->first;
        }
        else
        {
            state.mLoopStartTime = startkey->first;
            state.mLoopStopTime = std::numeric_limits<float>::max();
        }
        state.mStopTime = stopkey->first;

        state.setTime(state.mStartTime + ((state.mStopTime - state.mStartTime) * startpoint));

        // mLoopStartTime and mLoopStopTime normally get assigned when encountering these keys while playing the
        // animation (see handleTextKey). But if startpoint is already past these keys, or start time is == stop time,
        // we need to assign them now.

        auto key = groupend;
        for (; key != startkey && key != keys.rend(); ++key)
        {
            if (key->first > state.getTime())
                continue;

            if (equalsParts(key->second, groupname, ": loop start"))
                state.mLoopStartTime = key->first;
            else if (equalsParts(key->second, groupname, ": loop stop"))
                state.mLoopStopTime = key->first;
        }

        return true;
    }

    void Animation::setTextKeyListener(TextKeyListener* listener)
    {
        mTextKeyListener = listener;
    }

    const Animation::NodeMap& Animation::getNodeMap() const
    {
        if (!mNodeMapCreated && mObjectRoot)
        {
            // If the base of this animation is an osgAnimation, we should map the bones not matrix transforms
            if (mRequiresBoneMap)
            {
                SceneUtil::NodeMapVisitorBoneOnly visitor(mNodeMap);
                mObjectRoot->accept(visitor);
            }
            else
            {
                SceneUtil::NodeMapVisitor visitor(mNodeMap);
                mObjectRoot->accept(visitor);
            }
            mNodeMapCreated = true;
        }
        return mNodeMap;
    }

    bool Animation::attachOblivionArrow()
    {
        const auto* world = MWBase::Environment::get().getWorld().operator MWBase::World*();
        if (!world || world->getGameProfile() != ESM::GameProfile::Oblivion
            || mPtr.isEmpty() || !mPtr.getClass().hasInventoryStore(mPtr) || !mResourceSystem)
            return false;
        const auto target = getNodeMap().find("ArrowBone");
        if (target == getNodeMap().end())
            return false;
        const auto& inventory = mPtr.getClass().getInventoryStore(mPtr);
        const auto bow = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
        const auto ammo = inventory.getSlot(MWWorld::InventoryStore::Slot_Ammunition);
        if (bow == inventory.end() || ammo == inventory.end()
            || bow->getCellRef().getCount() <= 0 || ammo->getCellRef().getCount() <= 0)
            return false;
        const auto& store = world->getStore();
        const auto bowId = MWWorld::OblivionProfileServices::nativeItemId(store, bow->getCellRef().getRefId());
        const auto ammoId = MWWorld::OblivionProfileServices::nativeItemId(store, ammo->getCellRef().getRefId());
        const auto* weapon = store.get<ESM4::Weapon>().search(bowId);
        const auto* arrow = store.get<ESM4::Ammunition>().search(ammoId);
        if (!weapon || weapon->mData.type != 5 || !arrow || arrow->mModel.empty())
            return false;
        const auto path = Misc::ResourceHelpers::correctMeshPath(arrow->mModel.getNormalized());
        auto* scene = mResourceSystem->getSceneManager();
        const auto model = scene->getTemplate(path);
        auto geometry = cloneOblivionArrowGeometry(*model, *scene);
        if (!geometry)
            return false;
        auto prepared = std::make_unique<PartHolder>(geometry);
        if (!target->second->addChild(geometry))
            return false;
        mOblivionHeldArrow.swap(prepared);
        return true;
    }

    void Animation::detachOblivionArrow() noexcept
    {
        mOblivionHeldArrow.reset();
    }

    std::optional<osg::Vec3f> Animation::getOblivionHeldArrowPosition() const
    {
        if (!mOblivionHeldArrow || mPtr.isEmpty()) return {};
        auto* placement = mPtr.getRefData().getBaseNode();
        if (!placement) return {};
        // The renderer has several camera/shadow paths above the actor. The
        // actor placement owns the physical pose; require an unambiguous path
        // only between that placement and the attached arrow.
        const auto pose = OblivionAttachedWeaponPose::capture(*placement, *mOblivionHeldArrow->getNode());
        if (!pose) return {};
        const auto position = pose->getWorldMatrix().getTrans();
        if (!std::isfinite(position.x()) || !std::isfinite(position.y()) || !std::isfinite(position.z())) return {};
        return position;
    }

    void Animation::refreshAnimationBindings()
    {
        if (!mObjectRoot)
            return;
        NodeMap nodes;
        if (mRequiresBoneMap)
        {
            SceneUtil::NodeMapVisitorBoneOnly visitor(nodes);
            mObjectRoot->accept(visitor);
        }
        else
        {
            SceneUtil::NodeMapVisitor visitor(nodes);
            mObjectRoot->accept(visitor);
        }

        // Missing targets remain in the immutable source and can become
        // available after a later equipment attachment. Prepare all maps
        // before replacing any currently selected bindings.
        using Bindings = std::array<AnimSource::ControllerMap, sNumBlendMasks>;
        std::vector<Bindings> prepared(mAnimSources.size());
        for (std::size_t i = 0; i < mAnimSources.size(); ++i)
        {
            const auto& source = mAnimSources[i];
            for (const auto& [name, controller] : source->mKeyframes->mKeyframeControllers)
            {
                const std::string bone = Misc::StringUtils::lowerCase(name);
                const auto target = nodes.find(bone);
                if (target == nodes.end())
                    continue;
                const std::size_t mask = detectBlendMask(target->second, controller->getName());
                const auto existing = source->mControllerMap[mask].find(bone);
                osg::ref_ptr<SceneUtil::KeyframeController> bound;
                if (existing != source->mControllerMap[mask].end())
                    bound = existing->second;
                else
                {
                    bound = osg::clone(controller.get(), osg::CopyOp::SHALLOW_COPY);
                    bound->setSource(mAnimationTimePtr[mask]);
                }
                prepared[i][mask].emplace(bone, std::move(bound));
            }
        }

        mNodeMap.swap(nodes);
        mNodeMapCreated = true;
        for (std::size_t i = 0; i < mAnimSources.size(); ++i)
            for (std::size_t mask = 0; mask < sNumBlendMasks; ++mask)
                mAnimSources[i]->mControllerMap[mask].swap(prepared[i][mask]);

        // Detached equipment must not stay alive in the smoothing caches.
        const auto removed = [&](const auto& entry) {
            return std::none_of(mNodeMap.begin(), mNodeMap.end(),
                [&](const auto& node) { return node.second.get() == entry.first.get(); });
        };
        std::erase_if(mAnimBlendControllers, removed);
        std::erase_if(mBoneAnimBlendControllers, removed);
        resetActiveGroups();
    }

    template <typename ControllerType>
    inline osg::Callback* Animation::handleBlendTransform(const osg::ref_ptr<osg::Node>& node,
        osg::ref_ptr<SceneUtil::KeyframeController> keyframeController,
        std::map<osg::ref_ptr<osg::Node>, osg::ref_ptr<ControllerType>>& blendControllers,
        const AnimBlendStateData& stateData, const osg::ref_ptr<const SceneUtil::AnimBlendRules>& blendRules,
        const AnimState& active)
    {
        osg::ref_ptr<ControllerType> animController;
        if (blendControllers.contains(node))
        {
            animController = blendControllers.at(node);
            animController->setKeyframeTrack(keyframeController, stateData, blendRules);
        }
        else
        {
            animController = new ControllerType(keyframeController, stateData, blendRules);
            blendControllers.emplace(node, animController);

            if constexpr (std::is_same_v<ControllerType, BoneAnimBlendController>)
                assignBoneBlendCallbackRecursive(animController, node, true);
        }

        keyframeController->mTime = active.mTime;

        osg::Callback* asCallback = animController->getAsCallback();
        if constexpr (std::is_same_v<ControllerType, BoneAnimBlendController>)
        {
            // IMPORTANT: we must gather all transforms at point of change before next update
            // instead of at the root update callback because the root bone may require blending.
            if (animController->getBlendTrigger())
                animController->gatherRecursiveBoneTransforms(static_cast<osgAnimation::Bone*>(node.get()));

            // Register blend callback after the initial animation callback
            node->addUpdateCallback(asCallback);
            mActiveControllers.emplace_back(node, asCallback);

            return keyframeController->getAsCallback();
        }
        else
            return asCallback;
    }

    void Animation::resetActiveGroups()
    {
        if (mNativeSequenceGeneration != std::numeric_limits<std::uint64_t>::max())
            ++mNativeSequenceGeneration;
        std::optional<SceneUtil::ActorRagdollLocalPose> physical;
        if (mPhysicalPose && mPhysicalAnimatedTargets)
        {
            physical = mPhysicalPose->captureLocalPose();
            mPhysicalPose->restoreLocalPose(*mPhysicalAnimatedLocal);
        }
        try
        {
            // remove all previous external controllers from the scene graph
            for (auto it = mActiveControllers.begin(); it != mActiveControllers.end(); ++it)
            {
                osg::Node* node = it->first;
                node->removeUpdateCallback(it->second);

                // Should be no longer needed with OSG 3.4
                it->second->setNestedCallback(nullptr);
            }

            mActiveControllers.clear();
            mNativeSequenceBaseControllerCount = 0;

            mAccumCtrl = nullptr;

            // Keep selected animation states frozen, but detach their transform
            // callbacks while the physical projection owns these bones.
            if (mPhysicalPose && !mPhysicalAnimatedTargets)
                return;

            for (size_t blendMask = 0; blendMask < sNumBlendMasks; blendMask++)
            {
                AnimStateMap::const_iterator active = mStates.end();

                AnimStateMap::const_iterator state = mStates.begin();
                for (; state != mStates.end(); ++state)
                {
                    if (!state->second.blendMaskContains(blendMask))
                        continue;

                    if (active == mStates.end()
                        || active->second.mPriority[(BoneGroup)blendMask] < state->second.mPriority[(BoneGroup)blendMask])
                        active = state;
                }

                mAnimationTimePtr[blendMask]->setTimePtr(
                    active == mStates.end() ? std::shared_ptr<float>() : active->second.mTime);

                // add external controllers for the AnimSource active in this blend mask
                if (active != mStates.end())
                {
                    std::shared_ptr<AnimSource> animsrc = active->second.mSource;
                    const AnimBlendStateData stateData
                        = { .mGroupname = active->second.mGroupname, .mStartKey = active->second.mStartKey };

                    for (AnimSource::ControllerMap::iterator it = animsrc->mControllerMap[blendMask].begin();
                         it != animsrc->mControllerMap[blendMask].end(); ++it)
                    {
                        osg::ref_ptr<osg::Node> node = getNodeMap().at(
                            it->first); // this should not throw, we already checked for the node existing in addAnimSource

                        const bool useSmoothAnims = Settings::game().mSmoothAnimTransitions;

                        osg::Callback* callback = it->second->getAsCallback();
                        if (useSmoothAnims)
                        {
                            if (dynamic_cast<NifOsg::MatrixTransform*>(node.get()))
                            {
                                callback = handleBlendTransform<NifAnimBlendController>(node, it->second,
                                    mAnimBlendControllers, stateData, animsrc->mAnimBlendRules, active->second);
                            }
                            else if (dynamic_cast<osgAnimation::Bone*>(node.get()))
                            {
                                callback = handleBlendTransform<BoneAnimBlendController>(node, it->second,
                                    mBoneAnimBlendControllers, stateData, animsrc->mAnimBlendRules, active->second);
                            }
                        }

                        node->addUpdateCallback(callback);
                        mActiveControllers.emplace_back(node, callback);

                        if (blendMask == 0 && node == mAccumRoot)
                        {
                            mAccumCtrl = it->second;

                            // make sure reset is last in the chain of callbacks
                            if (!mResetAccumRootCallback)
                            {
                                mResetAccumRootCallback = new ResetAccumRootCallback;
                                mResetAccumRootCallback->setAccumulate(mAccumulate);
                            }
                            mAccumRoot->addUpdateCallback(mResetAccumRootCallback);
                            mActiveControllers.emplace_back(mAccumRoot, mResetAccumRootCallback);
                        }
                    }
                }
            }

            mNativeSequenceBaseControllerCount = mActiveControllers.size();
            for (const auto& [node, callback] : mNativeSequenceControllers)
            {
                node->addUpdateCallback(callback);
                mActiveControllers.emplace_back(node, callback);
            }
            addControllers();

            if (mPhysicalAnimatedTargets)
            {
                // Retain these callbacks for explicit sampling, outside scene traversal.
                for (const auto& [node, callback] : mActiveControllers)
                {
                    node->removeUpdateCallback(callback);
                    callback->setNestedCallback(nullptr);
                }
            }
        }
        catch (...)
        {
            if (physical)
            {
                for (const auto& [node, callback] : mActiveControllers)
                {
                    node->removeUpdateCallback(callback);
                    callback->setNestedCallback(nullptr);
                }
                mPhysicalPose->restoreLocalPose(*physical);
            }
            throw;
        }
        if (physical)
            mPhysicalPose->restoreLocalPose(*physical);
    }

    void Animation::adjustSpeedMult(const std::string& groupname, float speedmult)
    {
        if (mPlaybackPeer) mPlaybackPeer->adjustSpeedMult(groupname, speedmult);
        AnimStateMap::iterator state(mStates.find(groupname));
        if (state != mStates.end())
            state->second.mSpeedMult = speedmult;
    }

    bool Animation::isAnyGroupPlaying() const
    {
        return std::ranges::any_of(mStates, [](const auto& entry) { return entry.second.mPlaying; });
    }

    bool Animation::isPlaying(std::string_view groupname) const
    {
        AnimStateMap::const_iterator state(mStates.find(groupname));
        if (state != mStates.end())
            return state->second.mPlaying;
        return false;
    }

    bool Animation::getInfo(std::string_view groupname, float* complete, float* speedmult, uint32_t* loopcount) const
    {
        AnimStateMap::const_iterator iter = mStates.find(groupname);
        if (iter == mStates.end())
        {
            if (complete)
                *complete = 0.0f;
            if (speedmult)
                *speedmult = 0.0f;
            if (loopcount)
                *loopcount = 0;
            return false;
        }

        if (complete)
        {
            *complete = iter->second.getCompletion();
        }
        if (speedmult)
            *speedmult = iter->second.mSpeedMult;

        if (loopcount)
            *loopcount = iter->second.mLoopCount;
        return true;
    }

    std::string_view Animation::getActiveGroup(BoneGroup boneGroup) const
    {
        if (auto timePtr = mAnimationTimePtr[boneGroup]->getTimePtr())
            for (auto& state : mStates)
                if (state.second.mTime == timePtr)
                    return state.first;
        return "";
    }

    float Animation::getCurrentTime(std::string_view groupname) const
    {
        for (const auto& layer : mNativeSequenceLayers)
            if (layer.mExposeSampleTime && Misc::StringUtils::ciEqual(layer.mGroup, groupname))
                return layer.mTime;
        AnimStateMap::const_iterator iter = mStates.find(groupname);
        if (iter == mStates.end())
            return -1.f;

        return iter->second.getTime();
    }

    void Animation::disable(std::string_view groupname, PlaybackScope scope)
    {
        if (mPlaybackPeer && scope == PlaybackScope::AllViews)
            mPlaybackPeer->disable(groupname, PlaybackScope::ThisView);
        AnimStateMap::iterator iter = mStates.find(groupname);
        if (iter != mStates.end())
        {
            animationEnded(iter->second);
            mStates.erase(iter);
        }
        resetActiveGroups();
    }

    float Animation::getVelocity(std::string_view groupname) const
    {
        if (!mAccumRoot)
            return 0.0f;

        std::map<std::string, float>::const_iterator found = mAnimVelocities.find(groupname);
        if (found != mAnimVelocities.end())
            return found->second;

        // Look in reverse; last-inserted source has priority.
        AnimSourceList::const_reverse_iterator animsrc(mAnimSources.rbegin());
        for (; animsrc != mAnimSources.rend(); ++animsrc)
        {
            const SceneUtil::TextKeyMap& keys = (*animsrc)->getTextKeys();
            if (keys.hasGroupStart(groupname))
                break;
        }
        if (animsrc == mAnimSources.rend())
            return 0.0f;

        float velocity = 0.0f;
        const SceneUtil::TextKeyMap& keys = (*animsrc)->getTextKeys();

        const AnimSource::ControllerMap& ctrls = (*animsrc)->mControllerMap[0];
        for (AnimSource::ControllerMap::const_iterator it = ctrls.begin(); it != ctrls.end(); ++it)
        {
            if (Misc::StringUtils::ciEqual(it->first, mAccumRoot->getName()))
            {
                velocity = calcAnimVelocity(keys, it->second, mAccumulate, groupname);
                break;
            }
        }

        // If there's no velocity, keep looking
        if (!(velocity > 1.0f))
        {
            AnimSourceList::const_reverse_iterator animiter = mAnimSources.rbegin();
            while (*animiter != *animsrc)
                ++animiter;

            while (!(velocity > 1.0f) && ++animiter != mAnimSources.rend())
            {
                const SceneUtil::TextKeyMap& keys2 = (*animiter)->getTextKeys();

                const AnimSource::ControllerMap& ctrls2 = (*animiter)->mControllerMap[0];
                for (AnimSource::ControllerMap::const_iterator it = ctrls2.begin(); it != ctrls2.end(); ++it)
                {
                    if (Misc::StringUtils::ciEqual(it->first, mAccumRoot->getName()))
                    {
                        velocity = calcAnimVelocity(keys2, it->second, mAccumulate, groupname);
                        break;
                    }
                }
            }
        }

        mAnimVelocities.emplace(groupname, velocity);

        return velocity;
    }

    void Animation::updatePosition(float oldtime, float newtime, osg::Vec3f& position)
    {
        // Get the difference from the last update, and move the position
        osg::Vec3f off = osg::componentMultiply(mAccumCtrl->getTranslation(newtime), mAccumulate);
        position += off - osg::componentMultiply(mAccumCtrl->getTranslation(oldtime), mAccumulate);
    }

    bool Animation::setAnimationFrameTime(std::string_view groupname, float time, PlaybackScope scope)
    {
        if (!std::isfinite(time))
            throw std::invalid_argument("animation frame time must be finite");
        const auto found = mStates.find(groupname);
        if (found == mStates.end())
            return false;
        auto& state = found->second;
        if (state.mLoopCount != 0 || time < state.getTime() || time > state.mStopTime)
            throw std::invalid_argument("animation frame time requires a monotonic nonlooping track");
        if (mPlaybackPeer && scope == PlaybackScope::AllViews)
        {
            // This is an ordinary playback command, not native view timing.
            // Each peer clamps to its own authored interval. Native owners
            // publish separate ThisView targets from their independent clocks.
            const auto other = mPlaybackPeer->mStates.find(groupname);
            if (other != mPlaybackPeer->mStates.end())
            {
                const auto& target = other->second;
                mPlaybackPeer->setAnimationFrameTime(groupname,
                    std::clamp(time, target.getTime(), target.mStopTime), PlaybackScope::ThisView);
            }
        }
        state.mFrameTime = time;
        return true;
    }

    std::vector<Animation::NativeSequenceLayer> Animation::nativePlayingSequenceLayers(
        std::span<const std::string_view> excluded, bool excludeLocomotion)
    {
        std::vector<NativeSequenceLayer> result;
        for (const auto& [group, state] : mStates)
        {
            if (std::any_of(excluded.begin(), excluded.end(),
                    [&](std::string_view name) { return Misc::StringUtils::ciEqual(name, group); })) continue;
            const auto* metadata = getControllerSequenceMetadata(group);
            if (!metadata) throw std::invalid_argument("shared animation has no native sequence metadata");
            if (excludeLocomotion && ESM4::nativeLocomotionSequenceGroup(metadata->mSequenceName, group)) continue;
            result.push_back({group, state.mBlendMask, state.getTime(), metadata->mWeight, 1, true});
        }
        return result;
    }

    std::optional<Animation::NativeSequenceLayer> Animation::nativeLocomotionSource()
    {
        // The legacy adapter can retain an upper-body idle beside movement.
        // Select the actual lower-body locomotion source, excluding slot3/4
        // even when their tracks currently have higher legacy priority.
        auto selected = mStates.end();
        bool selectedLower = false;
        for (auto state = mStates.begin(); state != mStates.end(); ++state)
        {
            if (!state->second.mPlaying && state->second.mAutoDisable) continue;
            const auto* metadata = getControllerSequenceMetadata(state->first);
            if (!metadata || !ESM4::nativeLocomotionSequenceGroup(metadata->mSequenceName, state->first)) continue;
            const bool lower = state->second.blendMaskContains(static_cast<std::size_t>(BoneGroup_LowerBody));
            const auto mask = lower ? BoneGroup_LowerBody : BoneGroup_Torso;
            if (selected == mStates.end() || (lower && !selectedLower)
                || (lower == selectedLower && selected->second.mPriority[mask] < state->second.mPriority[mask]))
            {
                selected = state;
                selectedLower = lower;
            }
        }
        if (selected == mStates.end()) return {};
        const auto* metadata = getControllerSequenceMetadata(selected->first);
        return NativeSequenceLayer{selected->first, BlendMask_All, selected->second.getTime(), metadata->mWeight, 1};
    }

    std::optional<std::array<float, 4>> Animation::nativeReactionWorldBound(const osg::Node& sceneRoot) const
    {
        const auto* root = getObjectRoot();
        if (!root || !root->getBound().valid()) return {};
        std::optional<osg::Matrixf> parentWorld;
        for (auto path : root->getParentalNodePaths(const_cast<osg::Node*>(&sceneRoot)))
            if (!path.empty() && path.front() == &sceneRoot)
            {
                if (parentWorld)
                    throw std::invalid_argument("native reaction bound has multiple scene placements");
                // A transform's bound is already in its parent's coordinates.
                // Including the root again would apply its transform twice.
                path.pop_back();
                parentWorld = osg::Matrixf(osg::computeLocalToWorld(path));
            }
        if (!parentWorld) return {};
        const auto& local = root->getBound();
        const osg::Vec3f center = local.center() * *parentWorld;
        const auto scale = parentWorld->getScale();
        const float radius = static_cast<float>(double(local.radius()) * std::max({scale.x(), scale.y(), scale.z()}));
        return std::array{center.x(), center.y(), center.z(), radius};
    }

    std::optional<ESM4::RuntimeMeleePoseSnapshot> Animation::captureNativeSequencePose(
        std::string_view group, float destinationFrame)
    {
        const auto source = nativeSequenceSource(group);
        const auto* metadata = getControllerSequenceMetadata(group);
        if (!source || !metadata) return {};
        ESM4::RuntimeMeleePoseSnapshot result;
        result.mDestinationFrame = destinationFrame;
        const auto& nodes = getNodeMap();
        for (const auto& [bone, priority] : metadata->mTransformPriorities)
        {
            const auto name = Misc::StringUtils::lowerCase(bone);
            bool controlled = false;
            for (const auto& map : source->mControllerMap) controlled |= map.contains(name);
            // Original6C9F10 skips blocks without a controller/interpolator.
            // Stock KFs also author tracks absent from this actor's skeleton;
            // capture only the tracks admitted by the source binding.
            if (!controlled) continue;
            const auto found = nodes.find(name);
            if (found == nodes.end()) return {};
            const auto* node = dynamic_cast<const NifOsg::MatrixTransform*>(found->second.get());
            if (!node) return {};
            auto local = Nif::NiTransform::getIdentity();
            if (node->mScale != 0) local = node->getControllerTransform();
            else
            {
                // At zero scale the retained unscaled rotation is still the
                // native local. There is no inverse scale to reconstruct it.
                const auto& matrix = node->getMatrix();
                if (matrix(3, 3) != 1) return {};
                local.mRotation = node->mRotationScale;
                local.mScale = node->mScale;
                for (unsigned row = 0; row < 3; ++row)
                {
                    if (matrix(row, 3) != 0
                        || !Nif::tryStoreNativeTransformFloat(matrix(3, row), local.mTranslation[row])) return {};
                    for (unsigned column = 0; column < 3; ++column)
                        if (matrix(column, row) != 0) return {};
                }
            }
            ESM4::RuntimeMeleePoseTrack track;
            track.mBone = name;
            track.mPriority = priority;
            track.mScale = local.mScale;
            std::array<float, 9> rotation;
            for (unsigned row = 0; row < 3; ++row)
            {
                track.mTranslation[row] = local.mTranslation[row];
                for (unsigned column = 0; column < 3; ++column)
                    rotation[row * 3 + column] = local.mRotation.mValues[row][column];
            }
            track.mRotation = ESM4::captureSequenceRotation(rotation);
            result.mTracks.push_back(std::move(track));
        }
        result.validate();
        return result;
    }

    bool Animation::setNativeSequenceLayers(std::span<const NativeSequenceLayer> layers)
    {
        return setNativeSequenceLayersImpl(layers, true);
    }

    bool Animation::setNativeSequenceLayersForViews(std::span<const NativeSequenceLayer> body,
        std::span<const NativeSequenceLayer> firstPerson)
    {
        if (!mPlaybackPeer) return false;
        if (!setNativeSequenceLayersImpl(body, false)
            || !mPlaybackPeer->setNativeSequenceLayersImpl(firstPerson, false)) return false;
        return setNativeSequenceLayersImpl(body, true)
            && mPlaybackPeer->setNativeSequenceLayersImpl(firstPerson, true);
    }

    struct Animation::NativeSequencePlan
    {
        std::vector<NativeSequenceLayer> mLayers;
        std::vector<std::shared_ptr<AnimSource>> mSources;
        std::vector<std::shared_ptr<const float>> mClocks;
        std::vector<std::shared_ptr<NativeSequenceFrame>> mFrames;
        ActiveControllersVector mControllers;
        bool mSame = false;
    };

    std::unique_ptr<Animation::NativeSequencePlan> Animation::buildNativeSequencePlan(
        std::span<const NativeSequenceLayer> layers, const AnimSourceList* stagedSources, bool loadSources)
    {
        if (layers.size() > 255)
            throw std::invalid_argument("too many native sequence layers");
        if (mNativeSequenceGeneration == std::numeric_limits<std::uint64_t>::max())
            throw std::overflow_error("native sequence projection generation exhausted");
        auto plan = std::make_unique<NativeSequencePlan>();
        plan->mLayers.assign(layers.begin(), layers.end());
        auto& sources = plan->mSources;
        sources.reserve(layers.size());
        auto& clocks = plan->mClocks;
        clocks.reserve(layers.size());
        const auto sourceFor = [&](std::string_view group) -> std::shared_ptr<AnimSource> {
            if (loadSources) return nativeSequenceSource(group);
            const auto& available = stagedSources ? *stagedSources : mAnimSources;
            const auto playing = mStates.find(group);
            if (playing != mStates.end())
                return std::find(available.begin(), available.end(), playing->second.mSource) != available.end()
                    ? playing->second.mSource : nullptr;
            for (auto source = available.rbegin(); source != available.rend(); ++source)
            {
                AnimState bounds;
                if (reset(bounds, (*source)->getTextKeys(), group, "start", "stop", 0, false)) return *source;
            }
            return {};
        };
        const auto metadataFor = [](const std::shared_ptr<AnimSource>& source, std::string_view group) {
            const SceneUtil::ControllerSequenceMetadata* result = nullptr;
            if (source)
                for (const auto& metadata : source->mKeyframes->mControllerSequences)
                    if (Misc::StringUtils::ciEqual(metadata.mGroup, group))
                    {
                        if (result) return static_cast<const SceneUtil::ControllerSequenceMetadata*>(nullptr);
                        result = &metadata;
                    }
            return result;
        };
        for (const auto& layer : layers)
        {
            if (layer.mGroup.empty() || !layer.mBlendMask || (layer.mBlendMask & ~BlendMask_All)
                || !std::isfinite(layer.mTime) || !std::isfinite(layer.mWeight) || layer.mWeight < 0
                || !std::isfinite(layer.mEase) || layer.mEase < 0 || layer.mEase > 1)
                throw std::invalid_argument("invalid native sequence layer frame");
            if (layer.mExposeSampleTime && (layer.mFollowAnimationTime || layer.mPoseSnapshot))
                throw std::invalid_argument("exposed native time requires an explicit destination sample");
            const auto earlierLayers = layers.first(static_cast<std::size_t>(&layer - layers.data()));
            if (layer.mExposeSampleTime && std::any_of(earlierLayers.begin(), earlierLayers.end(),
                    [&](const auto& earlier) { return earlier.mExposeSampleTime
                        && Misc::StringUtils::ciEqual(earlier.mGroup, layer.mGroup); }))
                throw std::invalid_argument("ambiguous exposed native sequence time");
            auto source = sourceFor(layer.mGroup);
            const auto* metadata = metadataFor(source, layer.mGroup);
            if (!source || !metadata) return nullptr;
            if (!loadSources)
                for (const auto& controllers : source->mControllerMap)
                    for (const auto& [name, controller] : controllers)
                    {
                        const auto node = getNodeMap().find(name);
                        if (node == getNodeMap().end() || !Misc::StringUtils::ciEqual(node->second->getName(), name))
                            return nullptr;
                    }
            if (layer.mDefaultPose) layer.mDefaultPose->validate();
            if (layer.mPoseSnapshot)
            {
                layer.mPoseSnapshot->validate();
                if (layer.mFollowAnimationTime)
                    throw std::invalid_argument("captured native pose cannot follow an animation clock");
            }
            if (!std::isfinite(metadata->mTimelineStart) || !std::isfinite(metadata->mTimelineStop)
                || metadata->mTimelineStop < metadata->mTimelineStart
                || (!layer.mPoseSnapshot
                    && (layer.mTime < metadata->mTimelineStart || layer.mTime > metadata->mTimelineStop)))
                throw std::invalid_argument("native sequence sample outside source timeline");
            std::shared_ptr<const float> clock;
            if (layer.mFollowAnimationTime)
            {
                const auto playing = mStates.find(layer.mGroup);
                if (playing == mStates.end()) return nullptr;
                clock = playing->second.mTime;
                if (!std::isfinite(*clock) || *clock < metadata->mTimelineStart || *clock > metadata->mTimelineStop)
                    throw std::invalid_argument("native background sample outside source timeline");
            }
            clocks.push_back(std::move(clock));
            sources.push_back(std::move(source));
        }
        bool same = layers.size() == mNativeSequenceLayers.size() && sources == mNativeSequenceSources;
        for (std::size_t i = 0; same && i < layers.size(); ++i)
            same = layers[i].mGroup == mNativeSequenceLayers[i].mGroup
                && layers[i].mBlendMask == mNativeSequenceLayers[i].mBlendMask
                && layers[i].mPoseSnapshot == mNativeSequenceLayers[i].mPoseSnapshot
                && layers[i].mDefaultPose == mNativeSequenceLayers[i].mDefaultPose
                && layers[i].mAccumulateRootMotion == mNativeSequenceLayers[i].mAccumulateRootMotion;
        plan->mSame = same;
        if (same) return plan;
        auto& frames = plan->mFrames;
        std::map<osg::ref_ptr<osg::Node>, std::vector<NativeSequenceController::Track>> tracks;
        const auto& nodes = getNodeMap();
        for (std::size_t i = 0; i < layers.size(); ++i)
        {
            const auto& layer = layers[i];
            const auto* metadata = metadataFor(sources[i], layer.mGroup);
            std::map<std::string, std::uint8_t, std::less<>> priorities;
            for (const auto& [name, priority] : metadata->mTransformPriorities)
                if (!priorities.emplace(Misc::StringUtils::lowerCase(name), priority).second) return nullptr;
            auto frame = std::make_shared<NativeSequenceFrame>();
            frame->mTime = layer.mTime;
            frame->mWeight = layer.mWeight;
            frame->mEase = layer.mEase;
            frame->mAnimationTime = clocks[i];
            frames.push_back(frame);
            if (layer.mPoseSnapshot)
            {
                for (const auto& pose : layer.mPoseSnapshot->mTracks)
                {
                    const auto name = Misc::StringUtils::lowerCase(pose.mBone);
                    const auto node = nodes.find(name);
                    if (!priorities.contains(name) || node == nodes.end()
                        || !dynamic_cast<NifOsg::MatrixTransform*>(node->second.get())) return nullptr;
                    bool admitted = false;
                    for (std::size_t mask = 0; mask < sNumBlendMasks; ++mask)
                        if ((layer.mBlendMask & (1 << mask)) && sources[i]->mControllerMap[mask].contains(name))
                            admitted = true;
                    if (!admitted) return nullptr;
                    tracks[node->second].push_back({nullptr, frame, pose.mPriority,
                        ESM4::SequenceBlendPose{pose.mTranslation, pose.mRotation, pose.mScale}});
                }
                continue;
            }
            std::set<std::string, std::less<>> animatedNodes;
            for (std::size_t mask = 0; mask < sNumBlendMasks; ++mask)
            {
                if (!(layer.mBlendMask & (1 << mask))) continue;
                for (const auto& [name, controller] : sources[i]->mControllerMap[mask])
                {
                    const auto priority = priorities.find(name);
                    const auto node = nodes.find(name);
                    if (priority == priorities.end() || node == nodes.end()
                        || !dynamic_cast<NifOsg::MatrixTransform*>(node->second.get())) return nullptr;
                    osg::ref_ptr<SceneUtil::KeyframeController> cloned
                        = osg::clone(controller.get(), osg::CopyOp::SHALLOW_COPY);
                    cloned->getAsCallback()->setNestedCallback(nullptr);
                    std::optional<ESM4::SequenceBlendPose> defaults;
                    if (layer.mDefaultPose)
                        for (const auto& pose : layer.mDefaultPose->mTracks)
                            if (Misc::StringUtils::ciEqual(pose.mBone, name))
                            {
                                defaults = ESM4::SequenceBlendPose{pose.mTranslation, pose.mRotation, pose.mScale};
                                break;
                            }
                    tracks[node->second].push_back({std::move(cloned), frame, priority->second, {}, defaults});
                    animatedNodes.insert(name);
                }
            }
            // A physical body can also own nodes omitted entirely by this KF.
            // Keep those nodes in animation space during recovery instead of
            // feeding their previous physical locals into the next sample.
            if (layer.mDefaultPose)
                for (const auto& pose : layer.mDefaultPose->mTracks)
                {
                    const auto name = Misc::StringUtils::lowerCase(pose.mBone);
                    if (animatedNodes.contains(name)) continue;
                    const auto node = nodes.find(name);
                    if (node == nodes.end() || !dynamic_cast<NifOsg::MatrixTransform*>(node->second.get()))
                        return nullptr;
                    tracks[node->second].push_back({nullptr, frame, 0,
                        ESM4::SequenceBlendPose{pose.mTranslation, pose.mRotation, pose.mScale}});
                }
        }
        auto& controllers = plan->mControllers;
        for (auto& [node, nodeTracks] : tracks)
        {
            float threshold = 0;
            bool highest = false, ambiguous = false;
            node->getUserValue("nativeSequenceBlendThreshold", threshold);
            node->getUserValue("nativeSequenceBlendOnlyHighest", highest);
            node->getUserValue("nativeSequenceBlendAmbiguous", ambiguous);
            if (ambiguous) return nullptr;
            const bool accumulated = node == mAccumRoot && std::any_of(layers.begin(), layers.end(),
                [](const auto& layer) { return layer.mAccumulateRootMotion; });
            controllers.emplace_back(node, new NativeSequenceController(std::move(nodeTracks), threshold, highest,
                accumulated ? mAccumulate : osg::Vec3f()));
        }
        return plan;
    }

    struct Animation::PreparedNativeSequenceLayers::Data
    {
        struct Chain
        {
            osg::ref_ptr<osg::Node> mNode;
            std::string mName;
            std::vector<osg::ref_ptr<osg::Node>> mChildren;
            std::vector<osg::ref_ptr<osg::Callback>> mExpected, mNext;
            osg::ref_ptr<osg::UserDataContainer> mUserData;
            std::vector<osg::ref_ptr<osg::Object>> mUserObjects;
            std::vector<std::string> mUserNames;
            std::vector<std::pair<osg::ref_ptr<osg::FloatValueObject>, float>> mFloats;
            std::vector<std::pair<osg::ref_ptr<osg::BoolValueObject>, bool>> mBools;
        };
        Animation* mOwner;
        std::weak_ptr<const char> mIdentity;
        osg::ref_ptr<osg::Group> mRoot;
        MWWorld::Ptr mActor;
        std::uint64_t mSourceGeneration, mProjectionGeneration, mPhysicalGeneration;
        const SceneUtil::ActorRagdollPoseBinding* mPhysical;
        std::shared_ptr<NativeSceneState> mNativeScene;
        bool mAnimatedTargets, mConsumed = false;
        std::unique_ptr<PreparedNativeIdleSources> mSourceBatch;
        std::unique_ptr<NativeSequencePlan> mPlan;
        ActiveControllersVector mExpectedActive, mNextActive;
        std::size_t mExpectedBase = 0, mNextBase = 0;
        osg::ref_ptr<osg::Node> mExpectedAccumRoot;
        osg::ref_ptr<SceneUtil::KeyframeController> mExpectedAccum, mNextAccum;
        osg::ref_ptr<ResetAccumRootCallback> mExpectedReset, mNextReset;
        osg::Vec3f mAccumulate;
        std::vector<Chain> mChains;
        std::vector<std::pair<osg::ref_ptr<osg::Callback>, osg::ref_ptr<osg::Callback>>> mNestedWrites;
    };

    Animation::PreparedNativeSequenceLayers::PreparedNativeSequenceLayers(std::unique_ptr<Data> data)
        : mData(std::move(data)) {}
    Animation::PreparedNativeSequenceLayers::~PreparedNativeSequenceLayers() = default;

    bool Animation::PreparedNativeSequenceLayers::isValid() const noexcept
    {
        const auto* data = mData.get();
        if (!data || data->mConsumed || data->mIdentity.expired()) return false;
        const auto& owner = *data->mOwner;
        if (owner.mObjectRoot != data->mRoot || owner.mPtr != data->mActor
            || owner.mPtr.isInCell() != data->mActor.isInCell()
            || (owner.mPtr.isInCell() && owner.mPtr.getCell() != data->mActor.getCell())
            || owner.mNativeIdleSourceGeneration != data->mSourceGeneration
            || owner.mNativeSequenceGeneration != data->mProjectionGeneration
            || owner.mPhysicalPoseGeneration != data->mPhysicalGeneration
            || owner.mPhysicalPose.get() != data->mPhysical || owner.mNativeScene != data->mNativeScene
            || owner.mPhysicalAnimatedTargets != data->mAnimatedTargets
            || owner.mActiveControllers != data->mExpectedActive
            || owner.mNativeSequenceBaseControllerCount != data->mExpectedBase
            || owner.mAccumRoot != data->mExpectedAccumRoot || owner.mAccumCtrl != data->mExpectedAccum
            || owner.mResetAccumRootCallback != data->mExpectedReset || owner.mAccumulate != data->mAccumulate
            || (data->mSourceBatch && !data->mSourceBatch->isValid())) return false;
        for (const auto& chain : data->mChains)
        {
            if (chain.mNode->getName() != chain.mName || chain.mNode->getUserDataContainer() != chain.mUserData)
                return false;
            const auto* group = chain.mNode->asGroup();
            if (group && group->getNumChildren() != chain.mChildren.size()) return false;
            for (std::size_t i = 0; i < chain.mChildren.size(); ++i)
                if (!group || group->getChild(i) != chain.mChildren[i]) return false;
            const osg::Callback* current = chain.mNode->getUpdateCallback();
            for (const auto& expected : chain.mExpected)
            {
                if (current != expected) return false;
                current = current->getNestedCallback();
            }
            if (current) return false;
            if (chain.mUserData && chain.mUserData->getNumUserObjects() != chain.mUserObjects.size()) return false;
            for (std::size_t i = 0; i < chain.mUserObjects.size(); ++i)
            {
                const auto* object = chain.mUserData->getUserObject(i);
                if (object != chain.mUserObjects[i] || (object && object->getName() != chain.mUserNames[i])) return false;
            }
            for (const auto& [value, expected] : chain.mFloats)
                if (value->getValue() != expected) return false;
            for (const auto& [value, expected] : chain.mBools)
                if (value->getValue() != expected) return false;
        }
        return true;
    }

    bool Animation::PreparedNativeSequenceLayers::commit() noexcept
    {
        if (!isValid()) return false;
        auto& data = *mData;
        auto& owner = *data.mOwner;
        // A source batch performs only guarded swaps. No fallible work follows it.
        if (data.mSourceBatch && !data.mSourceBatch->commit()) return false;
        auto& plan = *data.mPlan;
        if (plan.mSame)
        {
            for (std::size_t i = 0; i < plan.mLayers.size(); ++i)
            {
                auto& frame = *owner.mNativeSequenceFrames[i];
                frame.mTime = plan.mLayers[i].mTime;
                frame.mWeight = plan.mLayers[i].mWeight;
                frame.mEase = plan.mLayers[i].mEase;
                frame.mAnimationTime = plan.mClocks[i];
            }
        }
        else
        {
            owner.mNativeSequenceSources.swap(plan.mSources);
            owner.mNativeSequenceFrames.swap(plan.mFrames);
            owner.mNativeSequenceControllers.swap(plan.mControllers);
        }
        owner.mNativeSequenceLayers.swap(plan.mLayers);
        for (const auto& [callback, next] : data.mNestedWrites) callback->setNestedCallback(next);
        for (const auto& chain : data.mChains)
        {
            osg::Callback* next = chain.mNext.empty() ? nullptr : chain.mNext.front().get();
            if (chain.mNode->getUpdateCallback() != next) chain.mNode->setUpdateCallback(next);
        }
        owner.mActiveControllers.swap(data.mNextActive);
        owner.mNativeSequenceBaseControllerCount = data.mNextBase;
        owner.mAccumCtrl = data.mNextAccum;
        owner.mResetAccumRootCallback = data.mNextReset;
        ++owner.mNativeSequenceGeneration;
        data.mConsumed = true;
        return true;
    }

    std::unique_ptr<Animation::PreparedNativeSequenceLayers> Animation::prepareNativeSequenceLayers(
        std::span<const NativeSequenceLayer> layers, std::unique_ptr<PreparedNativeIdleSources> sources)
    {
        if (!mObjectRoot) return {};
        if (sources && (!sources->isValid() || sources->mData->mOwner != this))
            throw std::invalid_argument("native projection requires its current source batch");
        auto data = std::make_unique<PreparedNativeSequenceLayers::Data>();
        data->mOwner = this; data->mIdentity = mNativePhysicalSourceIdentity;
        data->mRoot = mObjectRoot; data->mActor = mPtr;
        data->mSourceGeneration = mNativeIdleSourceGeneration;
        data->mProjectionGeneration = mNativeSequenceGeneration;
        data->mPhysicalGeneration = mPhysicalPoseGeneration;
        data->mPhysical = mPhysicalPose.get(); data->mNativeScene = mNativeScene;
        data->mAnimatedTargets = mPhysicalAnimatedTargets;
        data->mSourceBatch = std::move(sources);
        data->mPlan = buildNativeSequencePlan(layers,
            data->mSourceBatch ? &data->mSourceBatch->mData->mSources : nullptr, false);
        if (!data->mPlan) return {};
        data->mExpectedActive = mActiveControllers;
        data->mExpectedBase = mNativeSequenceBaseControllerCount;
        if (data->mExpectedBase > mActiveControllers.size())
            throw std::logic_error("native projection lost its ordinary callback boundary");
        data->mExpectedAccumRoot = mAccumRoot;
        data->mExpectedAccum = data->mNextAccum = mAccumCtrl;
        data->mExpectedReset = data->mNextReset = mResetAccumRootCallback;
        data->mAccumulate = mAccumulate;
        const auto nextRoot = data->mSourceBatch ? data->mSourceBatch->mData->mAccumRoot : mAccumRoot;
        const bool rebindRoot = nextRoot != mAccumRoot;
        if (rebindRoot)
        {
            data->mNextAccum = nullptr;
            if (nextRoot && (!mPhysicalPose || mPhysicalAnimatedTargets))
            {
                auto active = mStates.end();
                for (auto state = mStates.begin(); state != mStates.end(); ++state)
                    if (state->second.blendMaskContains(BoneGroup_LowerBody)
                        && (active == mStates.end()
                            || active->second.mPriority[BoneGroup_LowerBody] < state->second.mPriority[BoneGroup_LowerBody]))
                        active = state;
                if (active != mStates.end())
                    for (const auto& [name, controller] : active->second.mSource->mControllerMap[0])
                    {
                        const auto found = getNodeMap().find(name);
                        if (found != getNodeMap().end() && found->second == nextRoot) data->mNextAccum = controller;
                    }
            }
            if (data->mNextAccum)
            {
                data->mNextReset = new ResetAccumRootCallback;
                data->mNextReset->setAccumulate(mAccumulate);
            }
        }
        const auto oldNative = [&](const auto& entry) {
            return std::find(mNativeSequenceControllers.begin(), mNativeSequenceControllers.end(), entry)
                != mNativeSequenceControllers.end();
        };
        const auto oldReset = [&](const auto& entry) {
            return rebindRoot && entry.second == mResetAccumRootCallback;
        };
        ActiveControllersVector extra;
        for (std::size_t i = 0; i < mActiveControllers.size(); ++i)
        {
            const auto& entry = mActiveControllers[i];
            if (oldNative(entry) || oldReset(entry)) continue;
            (i < data->mExpectedBase ? data->mNextActive : extra).push_back(entry);
        }
        if (rebindRoot && data->mNextAccum) data->mNextActive.emplace_back(nextRoot, data->mNextReset);
        data->mNextBase = data->mNextActive.size();
        const auto& nextNative = data->mPlan->mSame ? mNativeSequenceControllers : data->mPlan->mControllers;
        data->mNextActive.insert(data->mNextActive.end(), nextNative.begin(), nextNative.end());
        data->mNextActive.insert(data->mNextActive.end(), extra.begin(), extra.end());
        struct Chains : osg::NodeVisitor
        {
            PreparedNativeSequenceLayers::Data& mData;
            explicit Chains(PreparedNativeSequenceLayers::Data& data)
                : osg::NodeVisitor(TRAVERSE_ALL_CHILDREN), mData(data) { setNodeMaskOverride(~0u); }
            void apply(osg::Node& node) override
            {
                const auto& path = getNodePath();
                if (std::count(path.begin(), path.end(), &node) != 1)
                    throw std::invalid_argument("cyclic native projection hierarchy");
                if (std::any_of(mData.mChains.begin(), mData.mChains.end(),
                        [&](const auto& chain) { return chain.mNode == &node; })) return;
                PreparedNativeSequenceLayers::Data::Chain chain;
                chain.mNode = &node; chain.mName = node.getName();
                if (auto* group = node.asGroup())
                    for (unsigned i = 0; i < group->getNumChildren(); ++i) chain.mChildren.emplace_back(group->getChild(i));
                for (auto* callback = node.getUpdateCallback(); callback; callback = callback->getNestedCallback())
                {
                    if (std::find(chain.mExpected.begin(), chain.mExpected.end(), callback) != chain.mExpected.end())
                        throw std::invalid_argument("cyclic native projection callback chain");
                    chain.mExpected.emplace_back(callback);
                }
                chain.mUserData = node.getUserDataContainer();
                if (chain.mUserData)
                    for (unsigned i = 0; i < chain.mUserData->getNumUserObjects(); ++i)
                    {
                        auto* object = chain.mUserData->getUserObject(i);
                        chain.mUserObjects.emplace_back(object);
                        chain.mUserNames.push_back(object ? object->getName() : "");
                        if (!object) continue;
                        if (object->getName() == "nativeSequenceBlendThreshold")
                            if (auto* value = dynamic_cast<osg::FloatValueObject*>(object))
                                chain.mFloats.emplace_back(value, value->getValue());
                        if (object->getName() == "nativeSequenceBlendOnlyHighest" || object->getName() == "nativeSequenceBlendAmbiguous")
                            if (auto* value = dynamic_cast<osg::BoolValueObject*>(object))
                                chain.mBools.emplace_back(value, value->getValue());
                    }
                mData.mChains.push_back(std::move(chain));
                traverse(node);
            }
        } chains(*data);
        mObjectRoot->accept(chains);
        for (const auto& [node, callback] : mActiveControllers)
        {
            const bool attached = std::any_of(data->mChains.begin(), data->mChains.end(), [&](const auto& chain) {
                return chain.mNode == node
                    && std::find(chain.mExpected.begin(), chain.mExpected.end(), callback) != chain.mExpected.end();
            });
            if (attached == bool(mPhysicalPose))
                throw std::invalid_argument("native projection has stale controller attachment");
        }
        for (auto& chain : data->mChains)
        {
            for (const auto& callback : chain.mExpected)
            {
                const std::pair entry{chain.mNode, callback};
                if (!oldNative(entry) && !oldReset(entry)) chain.mNext.push_back(callback);
            }
            if (!mPhysicalPose)
            {
                auto position = std::find_if(chain.mNext.begin(), chain.mNext.end(), [&](const auto& callback) {
                    return std::find(extra.begin(), extra.end(), std::pair{chain.mNode, callback}) != extra.end();
                });
                if (rebindRoot && data->mNextAccum && chain.mNode == nextRoot)
                    position = std::next(chain.mNext.insert(position, data->mNextReset));
                for (const auto& [node, callback] : nextNative)
                    if (node == chain.mNode) position = std::next(chain.mNext.insert(position, callback));
            }
        }
        // Every admitted controller must belong to the captured hierarchy.
        for (const auto& [node, callback] : data->mNextActive)
            if (std::none_of(data->mChains.begin(), data->mChains.end(),
                    [&](const auto& chain) { return chain.mNode == node; })) return {};
        std::map<osg::ref_ptr<osg::Callback>, osg::ref_ptr<osg::Callback>> successors;
        for (const auto& chain : data->mChains)
            for (std::size_t i = 0; i < chain.mNext.size(); ++i)
            {
                osg::ref_ptr<osg::Callback> next = i + 1 < chain.mNext.size() ? chain.mNext[i + 1] : nullptr;
                const auto [found, inserted] = successors.emplace(chain.mNext[i], next);
                if (!inserted && found->second != next)
                    throw std::invalid_argument("native projection would mutate a shared callback chain");
            }
        for (const auto& [node, callback] : mNativeSequenceControllers) successors.try_emplace(callback, nullptr);
        if (rebindRoot && mResetAccumRootCallback) successors.try_emplace(mResetAccumRootCallback, nullptr);
        for (const auto& [callback, next] : successors)
            if (callback->getNestedCallback() != next) data->mNestedWrites.emplace_back(callback, next);
        return std::unique_ptr<PreparedNativeSequenceLayers>(new PreparedNativeSequenceLayers(std::move(data)));
    }

    bool Animation::setNativeSequenceLayersImpl(std::span<const NativeSequenceLayer> layers, bool apply)
    {
        auto plan = buildNativeSequencePlan(layers, nullptr, true);
        if (!plan) return false;
        if (!apply) return true;
        if (plan->mSame)
        {
            for (std::size_t i = 0; i < layers.size(); ++i)
            {
                auto& frame = *mNativeSequenceFrames[i];
                frame.mTime = layers[i].mTime;
                frame.mWeight = layers[i].mWeight;
                frame.mEase = layers[i].mEase;
                frame.mAnimationTime = plan->mClocks[i];
                mNativeSequenceLayers[i].mTime = layers[i].mTime;
                mNativeSequenceLayers[i].mWeight = layers[i].mWeight;
                mNativeSequenceLayers[i].mEase = layers[i].mEase;
                mNativeSequenceLayers[i].mFollowAnimationTime = layers[i].mFollowAnimationTime;
                mNativeSequenceLayers[i].mExposeSampleTime = layers[i].mExposeSampleTime;
            }
            ++mNativeSequenceGeneration;
            return true;
        }
        mNativeSequenceLayers.swap(plan->mLayers);
        mNativeSequenceSources.swap(plan->mSources);
        mNativeSequenceFrames.swap(plan->mFrames);
        mNativeSequenceControllers.swap(plan->mControllers);
        resetActiveGroups();
        return true;
    }

    osg::Vec3f Animation::runAnimation(float duration)
    {
        if (mPlaybackPeer) mPlaybackPeer->runAnimation(duration);
        if (mPhysicalPose && !mPhysicalAnimatedTargets)
        {
            updateEffects();
            return {};
        }
        osg::Vec3f movement(0.f, 0.f, 0.f);
        AnimStateMap::iterator stateiter = mStates.begin();
        while (stateiter != mStates.end())
        {
            AnimState& state = stateiter->second;
            if (mPlayScriptedOnly && !state.mPriority.contains(MWMechanics::Priority_Scripted))
            {
                ++stateiter;
                continue;
            }

            const SceneUtil::TextKeyMap& textkeys = state.mSource->getTextKeys();
            auto textkey = textkeys.upperBound(state.getTime());

            const auto frameTime = std::exchange(state.mFrameTime, std::nullopt);
            float timepassed = duration * state.mSpeedMult;
            while (state.mPlaying)
            {
                if (!state.shouldLoop())
                {
                    // Keep the supplied float intact across intermediate keys;
                    // subtracting and readding a remainder can change one bit.
                    const float targetTime = frameTime.value_or(state.getTime() + timepassed);
                    if (textkey == textkeys.end() || textkey->first > targetTime)
                    {
                        if (mAccumCtrl && state.mTime == mAnimationTimePtr[0]->getTimePtr())
                            updatePosition(state.getTime(), targetTime, movement);
                        state.setTime(std::min(targetTime, state.mStopTime));
                    }
                    else
                    {
                        if (mAccumCtrl && state.mTime == mAnimationTimePtr[0]->getTimePtr())
                            updatePosition(state.getTime(), textkey->first, movement);
                        state.setTime(textkey->first);
                    }

                    state.mPlaying = (state.getTime() < state.mStopTime);
                    timepassed = targetTime - state.getTime();

                    while (textkey != textkeys.end() && textkey->first <= state.getTime())
                    {
                        handleTextKey(state, stateiter->first, textkey, textkeys);
                        ++textkey;
                    }
                }
                if (state.shouldLoop())
                {
                    state.mLoopCount--;
                    state.setTime(state.mLoopStartTime);
                    state.mPlaying = true;

                    textkey = textkeys.lowerBound(state.getTime());
                    while (textkey != textkeys.end() && textkey->first <= state.getTime())
                    {
                        handleTextKey(state, stateiter->first, textkey, textkeys);
                        ++textkey;
                    }

                    if (state.getTime() >= state.mLoopStopTime)
                        break;
                }

                if (timepassed <= 0.0f)
                    break;
            }

            if (!state.mPlaying && state.mAutoDisable)
            {
                animationEnded(stateiter->second);
                stateiter = mStates.erase(stateiter);

                resetActiveGroups();
            }
            else
                ++stateiter;
        }

        updateEffects();

        const float epsilon = 0.001f;
        float yawOffset = 0;
        if (mRootController)
        {
            bool enable = std::abs(mLegsYawRadians) > epsilon || std::abs(mBodyPitchRadians) > epsilon;
            mRootController->setEnabled(enable);
            if (enable)
            {
                osg::Quat legYaw = osg::Quat(mLegsYawRadians, osg::Vec3f(0, 0, 1));
                mRootController->setRotate(legYaw * osg::Quat(mBodyPitchRadians, osg::Vec3f(1, 0, 0)));
                yawOffset = mLegsYawRadians;
                // When yawing the root, also update the accumulated movement.
                movement = legYaw * movement;
            }
        }
        if (mSpineController)
        {
            float yaw = mUpperBodyYawRadians - yawOffset;
            bool enable = std::abs(yaw) > epsilon;
            mSpineController->setEnabled(enable);
            if (enable)
            {
                mSpineController->setRotate(osg::Quat(yaw, osg::Vec3f(0, 0, 1)));
                yawOffset = mUpperBodyYawRadians;
            }
        }
        if (mHeadController)
        {
            float yaw = mHeadYawRadians - yawOffset;
            bool enable = (std::abs(mHeadPitchRadians) > epsilon || std::abs(yaw) > epsilon);
            mHeadController->setEnabled(enable);
            if (enable)
                mHeadController->setRotate(
                    osg::Quat(mHeadPitchRadians, osg::Vec3f(1, 0, 0)) * osg::Quat(yaw, osg::Vec3f(0, 0, 1)));
        }

        return movement;
    }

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

    struct Animation::NativeSceneState
    {
        struct Frame
        {
            unsigned mNumber;
            double mSimulation, mReference;
            bool operator==(const Frame&) const = default;
            explicit Frame(const osg::FrameStamp& stamp)
                : mNumber(stamp.getFrameNumber()), mSimulation(stamp.getSimulationTime()),
                  mReference(stamp.getReferenceTime())
            {
                if (!std::isfinite(mSimulation) || !std::isfinite(mReference))
                    throw std::invalid_argument("nonfinite native renderer frame");
            }
        };
        struct Chain
        {
            osg::ref_ptr<osg::Node> mNode;
            std::vector<osg::ref_ptr<osg::Callback>> mCallbacks;
        };
        struct Update : SceneUtil::PrePhysicsSceneCallback
        {
            std::weak_ptr<NativeSceneState> mState;
            explicit Update(const std::shared_ptr<NativeSceneState>& state) : mState(state) {}
            bool finishAfterPhysics(osg::NodeVisitor& visitor) override
            {
                const auto state = mState.lock();
                if (!state) return false;
                if (!state->current() || state->mUpdating || state->mPrePhysicsInProgress || !visitor.getFrameStamp())
                    throw std::invalid_argument("invalid native renderer post-physics owner");
                const Frame frame(*visitor.getFrameStamp());
                if (state->mBeforePhysics && state->mBeforePhysics->mNumber == frame.mNumber
                    && *state->mBeforePhysics != frame)
                    throw std::invalid_argument("native frame stamp changed during physics");
                // An owner admitted after the pre-step pass waits until the
                // next frame. Its prepared cache still needs current placement.
                state->mTraversal->refreshDrawingPlacement(*visitor.getFrameStamp(), visitor.getTraversalNumber());
                return true;
            }
            void operator()(osg::Node* node, osg::NodeVisitor* visitor) override
            {
                // The explicit native traversal evaluates the live nested root
                // chain with child traversal suppressed, then visits children.
                if (SceneUtil::NifSceneTraversal::updateMode(visitor))
                {
                    traverse(node, visitor);
                    return;
                }
                const auto state = mState.lock();
                if (!state) { traverse(node, visitor); return; }
                const auto* stamp = visitor->getFrameStamp();
                if (!state->current() || state->mUpdating || !stamp
                    || visitor->getVisitorType() != osg::NodeVisitor::UPDATE_VISITOR
                    || !std::isfinite(stamp->getSimulationTime()) || !std::isfinite(stamp->getReferenceTime()))
                    throw std::invalid_argument("stale, reentrant or invalid native renderer frame");
                if (state->mBeforePhysics && *state->mBeforePhysics == Frame(*stamp))
                    throw std::logic_error("native scene already advanced before physics");
                struct Reset
                {
                    NativeSceneState& mState;
                    ~Reset()
                    {
                        mState.mUpdating = false;
                        if (mState.mClosed) mState.mTraversal->retire();
                    }
                } reset{*state};
                state->mUpdating = true;
                const auto source = state->mSource;
                auto frame = source(state->mActor, *stamp, visitor->getTraversalNumber());
                if (!state->current()) throw std::invalid_argument("native renderer owner changed during frame preparation");
                SceneUtil::NifSceneTraversal::Callbacks callbacks;
                callbacks.mCollision = [state, collision = std::move(frame.mCollision)](
                    const NifOsg::MatrixTransform& target, const Nif::NiTransform& animated) {
                    if (!state->current()) throw std::invalid_argument("native renderer source changed during traversal");
                    const auto record = state->mBinding->nodeRecord(target);
                    return record && collision ? collision(*record, animated)
                                               : SceneUtil::NifSceneTraversal::CollisionResult{};
                };
                state->mTraversal->updateObjectLocalFromVisitor(*visitor, frame.mPlacement, callbacks);
            }
        };
        Animation* mOwner;
        std::weak_ptr<const char> mIdentity;
        osg::ref_ptr<osg::Group> mRoot;
        osg::observer_ptr<osg::Group> mDrawingWorld;
        MWWorld::Ptr mActor;
        std::uint64_t mGeneration;
        NativeSceneFrameSource mSource;
        std::string mActorLabel;
        std::shared_ptr<const ESM4::RuntimeMeleePoseSnapshot> mDefaults;
        std::unique_ptr<SceneUtil::ActorRagdollPoseBinding> mBinding;
        std::unique_ptr<SceneUtil::NifSceneTraversal> mTraversal;
        osg::ref_ptr<Update> mCallback;
        ActiveControllersVector mExternal;
        std::vector<Chain> mChains;
        std::vector<NifBullet::RagdollBoneWorldPose> mBones;
        bool mPublished = false, mUpdating = false, mPrePhysicsInProgress = false, mClosed = false;
        std::optional<Frame> mBeforePhysics;

        bool ownerMatches() const noexcept
        {
            return !mIdentity.expired() && mOwner->mObjectRoot == mRoot && mOwner->mPtr == mActor
                && mOwner->mPtr.isInCell() == mActor.isInCell()
                && (!mActor.isInCell() || mOwner->mPtr.getCell() == mActor.getCell())
                && mOwner->mPhysicalPoseGeneration == mGeneration;
        }
        bool prepared() const noexcept
        {
            if (mPublished || mClosed || !ownerMatches() || mOwner->hasPhysicalPose()
                || mOwner->mActiveControllers != mExternal || !mBinding->isValid() || !mTraversal->isValid()) return false;
            for (const auto& chain : mChains)
            {
                const osg::Callback* current = chain.mNode->getUpdateCallback();
                for (const auto& expected : chain.mCallbacks)
                {
                    if (current != expected) return false;
                    current = current->getNestedCallback();
                }
                if (current) return false;
            }
            return true;
        }
        bool current() const noexcept
        {
            return mPublished && !mClosed && ownerMatches() && mOwner->mNativeScene.get() == this
                && mRoot->getUpdateCallback() == mCallback && mBinding->isValid() && mTraversal->isValid();
        }
        void close() noexcept
        {
            if (mClosed) return;
            mClosed = true;
            if (mPublished)
            {
                mRoot->removeUpdateCallback(mCallback);
                mCallback->setNestedCallback(nullptr);
            }
            if (!mUpdating && mTraversal) mTraversal->retire();
        }
        ~NativeSceneState() { close(); }
    };

    Animation::PreparedNativeScene::PreparedNativeScene(std::shared_ptr<NativeSceneState> state)
        : mState(std::move(state)) {}
    Animation::PreparedNativeScene::~PreparedNativeScene() = default;
    bool Animation::PreparedNativeScene::isValid() const noexcept { return mState && mState->prepared(); }
    std::span<const NifBullet::RagdollBoneWorldPose> Animation::PreparedNativeScene::initialBones() const
    {
        if (!isValid()) throw std::invalid_argument("consumed, stale or expired native scene preparation");
        return mState->mBones;
    }
    std::unique_ptr<Animation::PreparedNativeScene> Animation::prepareNativeScene(
        const NifBullet::ActorRagdollDefinition& definition, const Nif::NiTransform& placement,
        NativeSceneFrameSource source, osg::Group* drawingWorld,
        std::shared_ptr<const ESM4::RuntimeMeleePoseSnapshot> defaults)
    {
        if (hasPhysicalPose() || !mObjectRoot || !source)
            throw std::invalid_argument("native scene preparation requires an unbound renderer and frame source");
        if (mPhysicalPoseGeneration == std::numeric_limits<std::uint64_t>::max())
            throw std::overflow_error("physical renderer preparation generation exhausted");
        auto state = std::make_shared<NativeSceneState>();
        state->mOwner = this; state->mIdentity = mNativePhysicalSourceIdentity;
        state->mRoot = mObjectRoot; state->mActor = mPtr; state->mGeneration = mPhysicalPoseGeneration;
        state->mActorLabel = mPtr.isEmpty() ? "none" : mPtr.getCellRef().getFormKey().serialize();
        if (defaults) defaults->validate();
        state->mDefaults = std::move(defaults);
        state->mDrawingWorld = drawingWorld;
        state->mSource = std::move(source); state->mExternal = mActiveControllers;
        state->mBinding = std::make_unique<SceneUtil::ActorRagdollPoseBinding>(definition, *mObjectRoot,
            SceneUtil::ActorRagdollPoseBinding::RootSpace::NativeObjectLocal);
        state->mBones = state->mBinding->captureWorldBones(placement);
        if (auto* native = dynamic_cast<NifOsg::MatrixTransform*>(mObjectRoot.get()))
            state->mTraversal = SceneUtil::NifSceneTraversal::prepareObjectLocal(
                *native, placement, Nif::NativeTransformPrecision::Single, drawingWorld);
        else
            state->mTraversal = SceneUtil::NifSceneTraversal::prepareObjectLocalContainer(
                *mObjectRoot, placement, Nif::NativeTransformPrecision::Single, drawingWorld);
        struct Chains : osg::NodeVisitor
        {
            NativeSceneState& mState;
            explicit Chains(NativeSceneState& state) : osg::NodeVisitor(TRAVERSE_ALL_CHILDREN), mState(state)
            { setNodeMaskOverride(~0u); }
            void apply(osg::Node& node) override
            {
                if (std::any_of(mState.mChains.begin(), mState.mChains.end(),
                        [&](const auto& chain) { return chain.mNode == &node; })) return;
                NativeSceneState::Chain chain; chain.mNode = &node;
                for (osg::Callback* callback = node.getUpdateCallback(); callback; callback = callback->getNestedCallback())
                {
                    if (std::find(chain.mCallbacks.begin(), chain.mCallbacks.end(), callback) != chain.mCallbacks.end())
                        throw std::invalid_argument("cyclic native renderer callback chain");
                    chain.mCallbacks.emplace_back(callback);
                }
                mState.mChains.push_back(std::move(chain));
                traverse(node);
            }
        } chains(*state);
        mObjectRoot->accept(chains);
        state->mCallback = new NativeSceneState::Update(state);
        return std::unique_ptr<PreparedNativeScene>(new PreparedNativeScene(std::move(state)));
    }
    bool Animation::commitNativeScene(PreparedNativeScene& prepared) noexcept
    {
        if (!prepared.isValid() || prepared.mState->mOwner != this) return false;
        auto state = prepared.mState;
        if (!state->mTraversal->commitPrepared()) return false;
        state->mCallback->setNestedCallback(mObjectRoot->getUpdateCallback());
        mObjectRoot->setUpdateCallback(state->mCallback);
        state->mPublished = true;
        state->mGeneration = ++mPhysicalPoseGeneration;
        mNativeScene = std::move(state);
        mNativeScene->mChains.clear();
        mNativeScene->mExternal.clear();
        return true;
    }
    void Animation::rebindNativeScenePtr(const MWWorld::Ptr& ptr)
    {
        if (!mNativeScene) return;
        if (mNativeScene->mUpdating || mNativeScene->mPrePhysicsInProgress) throw std::logic_error("native scene cannot rebind during its update");
        mNativeScene->mActor = ptr;
    }
    void Animation::endNativeScene()
    {
        if (!mNativeScene) return;
        if (mNativeScene->mUpdating || mNativeScene->mPrePhysicsInProgress) throw std::logic_error("native scene cannot release during its update");
        if (mNativeScene->current()) mNativeScene->mTraversal->restoreAnimationLocals();
        mNativeScene->close();
        mNativeScene.reset();
    }
    std::shared_ptr<const ESM4::RuntimeMeleePoseSnapshot> Animation::nativeSceneAnimationDefaults() const
    {
        return mNativeScene ? mNativeScene->mDefaults : nullptr;
    }
    bool Animation::updateNativeSceneBeforePhysics(const osg::FrameStamp& stamp, unsigned traversalNumber)
    {
        if (!mNativeScene) return false;
        const auto state = mNativeScene;
        const NativeSceneState::Frame frame(stamp);
        if (!state->current() || state->mUpdating || state->mPrePhysicsInProgress)
        {
            std::ostringstream error;
            error << "stale or reentrant native renderer pre-physics owner: actor=" << state->mActorLabel
                << " updating=" << state->mUpdating << " pre_physics=" << state->mPrePhysicsInProgress
                << " identity=" << !state->mIdentity.expired()
                << " root=" << (mObjectRoot == state->mRoot) << " ptr=" << (mPtr == state->mActor)
                << " generation=" << mPhysicalPoseGeneration << " expected_generation=" << state->mGeneration
                << " callback=" << (state->mRoot->getUpdateCallback() == state->mCallback)
                << " binding=" << state->mBinding->isValid() << " traversal=" << state->mTraversal->isValid()
                << " physical_pose=" << (mPhysicalPose != nullptr);
            throw std::invalid_argument(error.str());
        }
        if (state->mBeforePhysics == frame) return false;
        osgUtil::UpdateVisitor visitor;
        visitor.setFrameStamp(new osg::FrameStamp(stamp));
        visitor.setTraversalNumber(traversalNumber);
        visitor.setNodeMaskOverride(~0u);
        std::vector<osg::ref_ptr<osg::Node>> parents;
        for (osg::Node* node = state->mRoot;
             state->mDrawingWorld.valid() ? node != state->mDrawingWorld.get() : node->getNumParents() != 0;)
        {
            if (node->getNumParents() != 1)
                throw std::invalid_argument("ambiguous native renderer ancestor path");
            node = node->getParent(0);
            if (node == state->mRoot
                || std::any_of(parents.begin(), parents.end(),
                    [node](const auto& parent) { return parent.get() == node; }))
                throw std::invalid_argument("cyclic native renderer ancestor path");
            parents.emplace_back(node);
        }
        for (auto it = parents.rbegin(); it != parents.rend(); ++it)
            visitor.pushOntoNodePath(it->get());
        struct Reset
        {
            bool& mFlag;
            ~Reset() { mFlag = false; }
        } reset{state->mPrePhysicsInProgress};
        state->mPrePhysicsInProgress = true;
        state->mRoot->accept(visitor);
        if (!state->current()) throw std::invalid_argument("native scene changed during pre-physics traversal");
        state->mBeforePhysics = frame;
        return true;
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

    void Animation::setLoopingEnabled(std::string_view groupname, bool enabled)
    {
        if (mPlaybackPeer) mPlaybackPeer->setLoopingEnabled(groupname, enabled);
        AnimStateMap::iterator state(mStates.find(groupname));
        if (state != mStates.end())
            state->second.mLoopingEnabled = enabled;
    }

    void loadBonesFromFile(
        osg::ref_ptr<osg::Node>& baseNode, VFS::Path::NormalizedView model, Resource::ResourceSystem* resourceSystem)
    {
        const osg::Node* node = resourceSystem->getSceneManager()->getTemplate(model).get();
        osg::ref_ptr<osg::Node> sheathSkeleton(
            const_cast<osg::Node*>(node)); // const-trickery required because there is no const version of NodeVisitor

        GetExtendedBonesVisitor getBonesVisitor;
        sheathSkeleton->accept(getBonesVisitor);
        for (auto& nodePair : getBonesVisitor.mFoundBones)
        {
            SceneUtil::FindByNameVisitor findVisitor(nodePair.second->getName());
            baseNode->accept(findVisitor);

            osg::Group* sheathParent = findVisitor.mFoundNode;
            if (sheathParent)
            {
                osg::Node* copy = static_cast<osg::Node*>(nodePair.first->clone(osg::CopyOp::DEEP_COPY_NODES));
                sheathParent->addChild(copy);
            }
        }
    }

    void injectCustomBones(
        osg::ref_ptr<osg::Node>& node, const std::string& model, Resource::ResourceSystem* resourceSystem)
    {
        if (model.empty())
            return;

        std::string animationPath = model;
        if (animationPath.find("meshes") == 0)
        {
            animationPath.replace(0, 6, "animations");
        }
        animationPath.replace(animationPath.size() - 4, 4, "/");

        for (const VFS::Path::Normalized& name : resourceSystem->getVFS()->getRecursiveDirectoryIterator(animationPath))
        {
            if (Misc::getFileExtension(name) == "nif")
                loadBonesFromFile(node, name, resourceSystem);
        }
    }

    osg::ref_ptr<osg::Node> getModelInstance(Resource::ResourceSystem* resourceSystem, const std::string& model,
        bool baseonly, bool inject, const std::string& defaultSkeleton)
    {
        Resource::SceneManager* sceneMgr = resourceSystem->getSceneManager();
        if (baseonly)
        {
            typedef std::map<std::string, osg::ref_ptr<osg::Node>> Cache;
            static Cache cache;
            Cache::iterator found = cache.find(model);
            if (found == cache.end())
            {
                osg::ref_ptr<osg::Node> created = sceneMgr->getInstance(VFS::Path::toNormalized(model));

                if (inject)
                {
                    injectCustomBones(created, defaultSkeleton, resourceSystem);
                    injectCustomBones(created, model, resourceSystem);
                }

                SceneUtil::CleanObjectRootVisitor removeDrawableVisitor;
                created->accept(removeDrawableVisitor);
                removeDrawableVisitor.remove();

                cache.insert(std::make_pair(model, created));

                return sceneMgr->getInstance(created);
            }
            else
                return sceneMgr->getInstance(found->second);
        }
        else
        {
            osg::ref_ptr<osg::Node> created = sceneMgr->getInstance(VFS::Path::toNormalized(model));

            if (inject)
            {
                injectCustomBones(created, defaultSkeleton, resourceSystem);
                injectCustomBones(created, model, resourceSystem);
            }

            return created;
        }
    }

    void Animation::setObjectRoot(const std::string& model, bool forceskeleton, bool baseonly, bool isCreature)
    {
        endNativeScene();
        detachOblivionArrow();
        mNativeReactionNodeRecords.clear();
        mNativeReactionModelRootName.clear();
        mNativeReactionRootRecord.reset();
        mNativeReactionPaletteInitialized = false;
        mNativeReactionFirstSequenceLoaded = false;
        mPhysicalPose.reset();
        mPhysicalAnimatedLocal.reset();
        mPhysicalAnimatedTargets = false;
        mPhysicalResidentControllers.clear();
        releaseNativeSequenceLayers();
        osg::ref_ptr<osg::StateSet> previousStateset;
        if (mObjectRoot)
        {
            if (mLightListCallback)
                mObjectRoot->removeCullCallback(mLightListCallback);
            if (mTransparencyUpdater)
                mObjectRoot->removeCullCallback(mTransparencyUpdater);
            previousStateset = mObjectRoot->getStateSet();
            mObjectRoot->getParent(0)->removeChild(mObjectRoot);
        }
        mObjectRoot = nullptr;
        mSkeleton = nullptr;

        mNodeMap.clear();
        mNodeMapCreated = false;
        mActiveControllers.clear();
        mAccumRoot = nullptr;
        mAccumCtrl = nullptr;

        std::string defaultSkeleton;
        bool inject = false;

        if (Settings::game().mUseAdditionalAnimSources && mPtr.getClass().isActor())
        {
            if (isCreature && mPtr.getType() == ESM::Creature::sRecordId)
            {
                MWWorld::LiveCellRef<ESM::Creature>* ref = mPtr.get<ESM::Creature>();
                if (ref->mBase->mFlags & ESM::Creature::Bipedal)
                {
                    defaultSkeleton = Settings::models().mXbaseanim.get().value();
                    inject = true;
                }
            }
            else if (!isCreature && mPtr.getType() == ESM::NPC::sRecordId)
            {
                inject = true;
                MWWorld::LiveCellRef<ESM::NPC>* ref = mPtr.get<ESM::NPC>();
                if (!ref->mBase->mModel.empty())
                {
                    // If NPC has a custom animation model attached, we should inject bones from default skeleton for
                    // given race and gender as well Since it is a quite rare case, there should not be a noticable
                    // performance loss Note: consider that player and werewolves have no custom animation files
                    // attached for now
                    const MWWorld::ESMStore& store = *MWBase::Environment::get().getESMStore();
                    const ESM::Race* race = store.get<ESM::Race>().find(ref->mBase->mRace);

                    const bool firstPerson = false;
                    const bool isBeast = (race->mData.mFlags & ESM::Race::Beast) != 0;
                    const bool isFemale = !ref->mBase->isMale();
                    const bool werewolf = false;

                    defaultSkeleton = Misc::ResourceHelpers::correctActorModelPath(
                        VFS::Path::toNormalized(getActorSkeleton(firstPerson, isFemale, isBeast, werewolf)),
                        mResourceSystem->getVFS());
                }
            }
        }

        if (!forceskeleton)
        {
            osg::ref_ptr<osg::Node> created
                = getModelInstance(mResourceSystem, model, baseonly, inject, defaultSkeleton);
            mInsert->addChild(created);
            mObjectRoot = created->asGroup();
            if (!mObjectRoot)
            {
                mInsert->removeChild(created);
                mObjectRoot = new osg::Group;
                mObjectRoot->addChild(created);
                mInsert->addChild(mObjectRoot);
            }
            osg::ref_ptr<SceneUtil::Skeleton> skel = dynamic_cast<SceneUtil::Skeleton*>(mObjectRoot.get());
            if (skel)
                mSkeleton = skel.get();
        }
        else
        {
            osg::ref_ptr<osg::Node> created
                = getModelInstance(mResourceSystem, model, baseonly, inject, defaultSkeleton);
            osg::ref_ptr<SceneUtil::Skeleton> skel = dynamic_cast<SceneUtil::Skeleton*>(created.get());
            if (!skel)
            {
                skel = new SceneUtil::Skeleton;
                skel->addChild(created);
            }
            mSkeleton = skel.get();
            mObjectRoot = skel;
            mInsert->addChild(mObjectRoot);
        }

        bindNativeReactionRoot({});

        // osgAnimation formats with skeletons should have their nodemap be bone instances
        // FIXME: better way to detect osgAnimation here instead of relying on extension?
        mRequiresBoneMap = mSkeleton != nullptr && !Misc::StringUtils::ciEndsWith(model, ".nif");

        if (previousStateset)
            mObjectRoot->setStateSet(previousStateset);

        if (isCreature)
        {
            SceneUtil::RemoveTriBipVisitor removeTriBipVisitor;
            mObjectRoot->accept(removeTriBipVisitor);
            removeTriBipVisitor.remove();
        }

        if (!mLightListCallback)
            mLightListCallback = new SceneUtil::LightListCallback;
        mObjectRoot->addCullCallback(mLightListCallback);
        if (mTransparencyUpdater)
            mObjectRoot->addCullCallback(mTransparencyUpdater);
    }

    osg::Group* Animation::getObjectRoot()
    {
        return mObjectRoot.get();
    }

    osg::Group* Animation::getOrCreateObjectRoot()
    {
        if (mObjectRoot)
            return mObjectRoot.get();

        mObjectRoot = new osg::Group;
        mInsert->addChild(mObjectRoot);
        return mObjectRoot.get();
    }

    void Animation::addSpellCastGlow(const osg::Vec4f& color, float glowDuration)
    {
        if (!mGlowUpdater || (mGlowUpdater->isDone() || (mGlowUpdater->isPermanentGlowUpdater() == true)))
        {
            if (mGlowUpdater && mGlowUpdater->isDone())
                mObjectRoot->removeUpdateCallback(mGlowUpdater);

            if (mGlowUpdater && mGlowUpdater->isPermanentGlowUpdater())
            {
                mGlowUpdater->setColor(color);
                mGlowUpdater->setDuration(glowDuration);
            }
            else if (mObjectRoot)
                mGlowUpdater = SceneUtil::addEnchantedGlow(mObjectRoot, mResourceSystem, color, glowDuration);
        }
    }

    void Animation::addExtraLight(osg::ref_ptr<osg::Group> parent, const SceneUtil::LightCommon& esmLight)
    {
        bool exterior = mPtr.isInCell() && mPtr.getCell()->getCell()->isExterior();

        mExtraLightSource = SceneUtil::addLight(parent, esmLight, Mask_Lighting, exterior);
        mExtraLightSource->setActorFade(mAlpha);
    }

    void Animation::addEffect(std::string_view model, std::string_view effectId, bool loop, std::string_view bonename,
        std::string_view texture, bool useAmbientLight, bool autoTransform, const std::optional<osg::Matrix>& transform)
    {
        if (!mObjectRoot.get())
            return;

        // Early out if we already have this effect
        FindVfxCallbacksVisitor visitor(effectId);
        mInsert->accept(visitor);

        for (std::vector<UpdateVfxCallback*>::iterator it = visitor.mCallbacks.begin(); it != visitor.mCallbacks.end();
             ++it)
        {
            UpdateVfxCallback* callback = *it;

            if (loop && !callback->mFinished && callback->mParams.mLoop && callback->mParams.mBoneName == bonename)
                return;
        }

        EffectParams params;
        params.mModelName = model;
        osg::ref_ptr<osg::Group> parentNode;
        if (bonename.empty())
            parentNode = mInsert;
        else
        {
            NodeMap::const_iterator found = getNodeMap().find(bonename);
            if (found == getNodeMap().end())
                throw std::runtime_error("Can't find bone " + std::string{ bonename });

            parentNode = found->second;
        }

        osg::ref_ptr<SceneUtil::PositionAttitudeTransform> trans = new SceneUtil::PositionAttitudeTransform;

        osg::Matrix finalTransform;

        if (!mPtr.getClass().isNpc() && autoTransform)
        {
            osg::Vec3f bounds(MWBase::Environment::get().getWorld()->getHalfExtents(mPtr) * 2.f);
            float scale = std::max({ bounds.x(), bounds.y(), bounds.z() / 2.f }) / 64.f;
            if (scale > 1.f)
                finalTransform = osg::Matrix::scale(scale, scale, scale);
            float offset = 0.f;
            if (bounds.z() < 128.f)
                offset = bounds.z() - 128.f;
            else if (bounds.z() < bounds.x() + bounds.y())
                offset = 128.f - bounds.z();
            if (MWBase::Environment::get().getWorld()->isFlying(mPtr))
                offset /= 20.f;

            finalTransform.setTrans(osg::Vec3f(0.f, 0.f, offset * scale));
        }

        if (transform)
        {
            finalTransform *= (*transform);
        }

        trans->setScale(finalTransform.getScale());
        trans->setAttitude(finalTransform.getRotate());
        trans->setPosition(finalTransform.getTrans());
        // The effect owns this transform and its callbacks independently of
        // the actor's native skeleton and physical pose.
        trans->setUserValue("openmwNativeActorAttachment", true);

        auto& sceneManager = *mResourceSystem->getSceneManager();
        osg::ref_ptr<osg::Node> node = sceneManager.getInstance(VFS::Path::toNormalized(model), trans);

        SceneUtil::FindMaxControllerLengthVisitor findMaxLengthVisitor;
        node->accept(findMaxLengthVisitor);

        node->setNodeMask(Mask_Effect);

        params.mMaxControllerLength = findMaxLengthVisitor.getMaxLength();
        params.mLoop = loop;
        params.mEffectId = effectId;
        params.mBoneName = bonename;
        params.mAnimTime = std::make_shared<EffectAnimationTime>();
        trans->addUpdateCallback(new UpdateVfxCallback(params));

        SceneUtil::AssignControllerSourcesVisitor assignVisitor(
            std::shared_ptr<SceneUtil::ControllerSource>(params.mAnimTime));
        node->accept(assignVisitor);

        overrideFirstRootTexture(VFS::Path::toNormalized(texture), mResourceSystem, *node);
        configureEffectState(*node, sceneManager, useAmbientLight);
        parentNode->addChild(trans);
        mHasMagicEffects = true;
    }

    void Animation::removeEffect(std::string_view effectId)
    {
        RemoveCallbackVisitor visitor(effectId);
        mInsert->accept(visitor);
        visitor.remove();
        mHasMagicEffects = visitor.mHasMagicEffects;
    }

    void Animation::removeEffects()
    {
        removeEffect("");
    }

    std::vector<std::string_view> Animation::getLoopingEffects() const
    {
        if (!mHasMagicEffects)
            return {};

        FindVfxCallbacksVisitor visitor;
        mInsert->accept(visitor);

        std::vector<std::string_view> out;

        for (std::vector<UpdateVfxCallback*>::iterator it = visitor.mCallbacks.begin(); it != visitor.mCallbacks.end();
             ++it)
        {
            UpdateVfxCallback* callback = *it;

            if (callback->mParams.mLoop && !callback->mFinished)
                out.push_back(callback->mParams.mEffectId);
        }
        return out;
    }

    void Animation::updateEffects()
    {
        // We do not need to visit scene every frame.
        // We can use a bool flag to check in spellcasting effect found.
        if (!mHasMagicEffects)
            return;

        // TODO: objects without animation still will have
        // transformation nodes with finished callbacks
        RemoveFinishedCallbackVisitor visitor;
        mInsert->accept(visitor);
        visitor.remove();
        mHasMagicEffects = visitor.mHasMagicEffects;
    }

    bool Animation::upperBodyReady() const
    {
        for (AnimStateMap::const_iterator stateiter = mStates.begin(); stateiter != mStates.end(); ++stateiter)
        {
            if (stateiter->second.mPriority.contains(int(MWMechanics::Priority_Hit))
                || stateiter->second.mPriority.contains(int(MWMechanics::Priority_Weapon))
                || stateiter->second.mPriority.contains(int(MWMechanics::Priority_Knockdown))
                || stateiter->second.mPriority.contains(int(MWMechanics::Priority_Death)))
                return false;
        }
        return true;
    }

    std::optional<Nif::NiTransform> Animation::captureNativeNodeWorldPose(
        std::string_view name, const Nif::NiTransform& placement) const
    {
        if (!mObjectRoot) return std::nullopt;
        return SceneUtil::captureNativeNodeWorldPose(*mObjectRoot, name, placement);
    }

    const osg::Node* Animation::getNode(std::string_view name) const
    {
        NodeMap::const_iterator found = getNodeMap().find(name);
        if (found == getNodeMap().end())
            return nullptr;
        else
            return found->second;
    }

    void Animation::setAlpha(float alpha)
    {
        if (mPlaybackPeer) mPlaybackPeer->setAlpha(alpha);
        if (alpha == mAlpha || !mObjectRoot)
            return;
        mAlpha = alpha;

        // TODO: we use it to fade actors away too, but it would be nice to have a dithering shader instead.
        if (alpha != 1.f)
        {
            if (mTransparencyUpdater == nullptr)
            {
                mTransparencyUpdater = new TransparencyUpdater(alpha);
                mObjectRoot->addCullCallback(mTransparencyUpdater);
            }
            else
                mTransparencyUpdater->setAlpha(alpha);
        }
        else
        {
            mObjectRoot->removeCullCallback(mTransparencyUpdater);
            mTransparencyUpdater = nullptr;
        }
        if (mExtraLightSource)
            mExtraLightSource->setActorFade(alpha);
    }

    void Animation::setLightEffect(float effect, const ESM4::Light* definition)
    {
        // Both Player views collect lights on update, including the view hidden during cull.
        if (mPlaybackPeer) mPlaybackPeer->setLightEffect(definition ? 0.f : effect);
        if (effect == 0)
        {
            if (mGlowLight)
            {
                mInsert->removeChild(mGlowLight);
                mGlowLight = nullptr;
                mGlowLightDefinition = nullptr;
            }
        }
        else
        {
            // 1 pt of Light magnitude corresponds to 1 foot of radius
            float radius = effect * std::ceil(Constants::UnitsPerFoot);
            // Arbitrary multiplier used to make the obvious cut-off less obvious
            const float cutoffMult = definition ? 1.f : 3.f;

            if (!mGlowLight || (radius * cutoffMult) != mGlowLight->getRadius() || definition != mGlowLightDefinition)
            {
                if (mGlowLight)
                {
                    mInsert->removeChild(mGlowLight);
                    mGlowLight = nullptr;
                }

                const bool exterior = mPtr.isInCell() && mPtr.getCell()->getCell()->isExterior();
                mGlowLightDefinition = definition;
                if (definition)
                {
                    SceneUtil::LightCommon appearance(*definition);
                    appearance.mRadius = radius;
                    mGlowLight = SceneUtil::createLightSource(appearance, Mask_Lighting, exterior, osg::Vec4f());
                    mInsert->addChild(mGlowLight);
                    return;
                }

                osg::ref_ptr<SceneUtil::Light> light(new SceneUtil::Light);
                light->setDiffuse(osg::Vec4f(0, 0, 0, 0));
                light->setSpecular(osg::Vec4f(0, 0, 0, 0));
                light->setAmbient(osg::Vec4f(1.5f, 1.5f, 1.5f, 1.f));

                SceneUtil::configureLight(light, radius, exterior);

                mGlowLight = new SceneUtil::LightSource;
                mGlowLight->setNodeMask(Mask_Lighting);
                mInsert->addChild(mGlowLight);
                mGlowLight->setLight(light);
            }

            mGlowLight->setRadius(radius * cutoffMult);
        }
    }

    void Animation::addControllers()
    {
        mHeadController = addRotateController("bip01 head");
        mSpineController = addRotateController("bip01 spine1");
        mRootController = addRotateController("bip01");
    }

    osg::ref_ptr<RotateController> Animation::addRotateController(std::string_view bone)
    {
        auto iter = getNodeMap().find(bone);
        if (iter == getNodeMap().end())
            return nullptr;
        osg::MatrixTransform* node = iter->second;

        bool foundKeyframeCtrl = false;
        osg::Callback* cb = node->getUpdateCallback();
        while (cb)
        {
            if (dynamic_cast<NifAnimBlendController*>(cb) || dynamic_cast<BoneAnimBlendController*>(cb)
                || dynamic_cast<SceneUtil::KeyframeController*>(cb))
            {
                foundKeyframeCtrl = true;
                break;
            }
            cb = cb->getNestedCallback();
        }
        // Note: AnimBlendController also does the reset so if one is present - we should add the rotation node
        // Without KeyframeController the orientation will not be reseted each frame, so
        // RotateController shouldn't be used for such nodes.
        if (!foundKeyframeCtrl)
            return nullptr;

        osg::ref_ptr<RotateController> controller(new RotateController(mObjectRoot.get()));
        node->addUpdateCallback(controller);
        mActiveControllers.emplace_back(node, controller);
        return controller;
    }

    void Animation::setHeadPitch(float pitchRadians)
    {
        mHeadPitchRadians = pitchRadians;
    }

    void Animation::setHeadYaw(float yawRadians)
    {
        mHeadYawRadians = yawRadians;
    }

    float Animation::getHeadPitch() const
    {
        return mHeadPitchRadians;
    }

    float Animation::getHeadYaw() const
    {
        return mHeadYawRadians;
    }

    void Animation::removeFromScene()
    {
        if (mNativeScene && (mNativeScene->mUpdating || mNativeScene->mPrePhysicsInProgress))
            throw std::logic_error("native scene cannot detach during its update");
        if (mPlaybackPeer) mPlaybackPeer->removeFromScene();
        removeFromSceneImpl();
    }

    void Animation::releaseNativeSequenceLayers() noexcept
    {
        if (mNativeSequenceGeneration != std::numeric_limits<std::uint64_t>::max())
            ++mNativeSequenceGeneration;
        std::erase_if(mActiveControllers, [&](const auto& active) {
            const bool native = std::find(mNativeSequenceControllers.begin(), mNativeSequenceControllers.end(), active)
                != mNativeSequenceControllers.end();
            if (native)
            {
                active.first->removeUpdateCallback(active.second);
                active.second->setNestedCallback(nullptr);
            }
            return native;
        });
        mNativeSequenceControllers.clear();
        mNativeSequenceFrames.clear();
        mNativeSequenceSources.clear();
        mNativeSequenceLayers.clear();
    }

    void Animation::removeFromSceneImpl()
    {
        if (mNativeScene) { mNativeScene->close(); mNativeScene.reset(); }
        detachOblivionArrow();
        mNativeReactionNodeRecords.clear();
        mNativeReactionModelRootName.clear();
        mNativeReactionRootRecord.reset();
        mNativeReactionPaletteInitialized = false;
        mNativeReactionFirstSequenceLoaded = false;
        mPhysicalPose.reset();
        mPhysicalAnimatedLocal.reset();
        mPhysicalAnimatedTargets = false;
        mPhysicalResidentControllers.clear();
        releaseNativeSequenceLayers();
        if (mGlowLight != nullptr)
            mInsert->removeChild(mGlowLight);

        if (mObjectRoot != nullptr)
            mInsert->removeChild(mObjectRoot);
    }

    void Animation::animationEnded(AnimState& state) const
    {
        if (mPassivePlayback) return;
        MWBase::Environment::get().getLuaManager()->animationEnded(
            mPtr, state.mGroupname, state.getTime(), state.getCompletion(), state.mStartKey, state.mStopKey);
    }

    MWWorld::MovementDirectionFlags Animation::getSupportedMovementDirections(
        std::span<const std::string_view> prefixes) const
    {
        MWWorld::MovementDirectionFlags result = 0;
        for (const std::string_view prefix : prefixes)
        {
            auto it = std::find_if(mSupportedDirections.begin(), mSupportedDirections.end(),
                [prefix](const auto& direction) { return direction.first == prefix; });
            if (it == mSupportedDirections.end())
            {
                mSupportedDirections.emplace_back(prefix, 0);
                it = mSupportedDirections.end() - 1;
                for (const std::string_view animation : mSupportedAnimations)
                {
                    if (!animation.starts_with(prefix))
                        continue;
                    if (animation.ends_with("forward"))
                        it->second |= MWWorld::MovementDirectionFlag_Forward;
                    else if (animation.ends_with("back"))
                        it->second |= MWWorld::MovementDirectionFlag_Back;
                    else if (animation.ends_with("left"))
                        it->second |= MWWorld::MovementDirectionFlag_Left;
                    else if (animation.ends_with("right"))
                        it->second |= MWWorld::MovementDirectionFlag_Right;
                }
            }
            result |= it->second;
        }
        return result;
    }

    // ------------------------------------------------------

    float Animation::AnimationTime::getValue(osg::NodeVisitor*)
    {
        if (mTimePtr)
            return *mTimePtr;
        return 0.f;
    }

    float EffectAnimationTime::getValue(osg::NodeVisitor*)
    {
        return mTime;
    }

    void EffectAnimationTime::addTime(float duration)
    {
        mTime += duration;
    }

    void EffectAnimationTime::resetTime(float time)
    {
        mTime = time;
    }

    float EffectAnimationTime::getTime() const
    {
        return mTime;
    }

    // --------------------------------------------------------------------------------

    ObjectAnimation::ObjectAnimation(const MWWorld::Ptr& ptr, const std::string& model,
        Resource::ResourceSystem* resourceSystem, bool animated, bool allowLight)
        : ObjectAnimation(ptr, osg::ref_ptr<osg::Group>(ptr.getRefData().getBaseNode()), model,
            resourceSystem, animated, allowLight)
    {
    }

    ObjectAnimation::ObjectAnimation(const MWWorld::Ptr& ptr, osg::ref_ptr<osg::Group> parentNode,
        const std::string& model, Resource::ResourceSystem* resourceSystem, bool animated, bool allowLight)
        : Animation(ptr, std::move(parentNode), resourceSystem)
    {
        if (!model.empty())
        {
            setObjectRoot(model, false, false, false);
            const bool nativeAnimatedStatic
                = ptr.getType() == ESM::REC_STAT4 && NifOsg::hasEmbeddedControllerSequences(mObjectRoot);
            if (animated || nativeAnimatedStatic)
                addAnimSource(model, model);

            // Some TES4 scenery uses a clamped SpecialIdle as its initial pose.
            // Hold its endpoint until a scripted group takes over.
            if (nativeAnimatedStatic && !hasAnimation("idle"))
            {
                const auto* initialPose = getControllerSequenceMetadata("specialidle");
                if (initialPose && initialPose->mCycleType == 2)
                    play("specialidle", MWMechanics::Priority_Default, BlendMask_All, false, 1.f, "start", "stop", 1.f, 0);
            }

            if (!ptr.getClass().getEnchantment(ptr).empty())
                mGlowUpdater = SceneUtil::addEnchantedGlow(
                    mObjectRoot, mResourceSystem, ptr.getClass().getEnchantmentColor(ptr));
        }
        if (ptr.getType() == ESM::Light::sRecordId && allowLight)
            addExtraLight(getOrCreateObjectRoot(), SceneUtil::LightCommon(*ptr.get<ESM::Light>()->mBase));
        if (ptr.getType() == ESM4::Light::sRecordId && allowLight)
            addExtraLight(getOrCreateObjectRoot(), SceneUtil::LightCommon(*ptr.get<ESM4::Light>()->mBase));

        if (!allowLight && mObjectRoot)
        {
            RemoveParticlesVisitor visitor;
            mObjectRoot->accept(visitor);
            visitor.remove();
        }

        if (Settings::game().mDayNightSwitches && SceneUtil::hasUserDescription(mObjectRoot, Constants::NightDayLabel))
        {
            AddSwitchCallbacksVisitor visitor;
            mObjectRoot->accept(visitor);
        }

        if (Settings::game().mGraphicHerbalism && ptr.getRefData().getCustomData() != nullptr
            && ObjectAnimation::canBeHarvested())
        {
            harvest(ptr);
        }
    }

    ObjectAnimation::~ObjectAnimation() = default;

    void ObjectAnimation::bindLoosePhysicalPose(const NifBullet::ActorRagdollDefinition& definition,
        const Nif::NiTransform& objectWorld)
    {
        if (mLoosePhysicalPose || !mObjectRoot)
            throw std::logic_error("loose physical model requires an unbound object root");
        if (definition.mReferenceRoot)
        {
            struct FindRoot : osg::NodeVisitor
            {
                unsigned mRecord;
                unsigned mMatches = 0;
                NifOsg::MatrixTransform* mTransform = nullptr;
                explicit FindRoot(unsigned record) : osg::NodeVisitor(TRAVERSE_ALL_CHILDREN), mRecord(record)
                { setNodeMaskOverride(~0u); }
                void apply(osg::Node& node) override
                {
                    unsigned record;
                    if (node.getUserValue("recordIndex", record) && record == mRecord)
                    {
                        ++mMatches;
                        mTransform = dynamic_cast<NifOsg::MatrixTransform*>(&node);
                    }
                    traverse(node);
                }
            } root(definition.mReferenceAssetRoot.value_or(*definition.mReferenceRoot));
            mObjectRoot->accept(root);
            if (root.mMatches != 1 || !root.mTransform
                || root.mTransform->getDataVariance() != osg::Object::DYNAMIC)
                throw std::invalid_argument("loose reference requires a private mutable NIF root");
            if (definition.mReferenceAssetRoot)
            {
                if (*definition.mReferenceAssetRoot == *definition.mReferenceRoot
                    || root.mTransform->getNumParents() != 1)
                    throw std::invalid_argument("invalid retained loose reference root mapping");
                // Native retains the file root below its generated BSFadeNode.
                // The outer OSG placement still owns the REFR pose here; this
                // private native wrapper has a unit local transform.
                osg::ref_ptr<NifOsg::MatrixTransform> wrapper
                    = new NifOsg::MatrixTransform(Nif::NiTransform::getIdentity());
                wrapper->setDataVariance(osg::Object::DYNAMIC);
                wrapper->setUserValue("recordIndex", *definition.mReferenceRoot);
                wrapper->setUserValue("nativeNifRecordType", static_cast<unsigned>(Nif::RC_NiNode));
                wrapper->setUserValue("nativeNifLoadedFlags", 14u);
                auto* parent = root.mTransform->getParent(0);
                wrapper->addChild(root.mTransform);
                parent->replaceChild(root.mTransform, wrapper);
            }
            else
            {
                // An ordinary folded file root represents the normalized
                // generated wrapper, whose local pose is replaced by the REFR.
                root.mTransform->setScale(1.f);
                root.mTransform->setRotation(Nif::NiTransform::getIdentity().mRotation);
                root.mTransform->setTranslation({0, 0, 0});
            }
            if (definition.mReferenceScabbard)
            {
                FindRoot scabbard(*definition.mReferenceScabbard);
                mObjectRoot->accept(scabbard);
                if (scabbard.mMatches != 1 || !scabbard.mTransform
                    || scabbard.mTransform->getDataVariance() != osg::Object::DYNAMIC
                    || scabbard.mTransform->getNumParents() != 1
                    || definition.mReferenceScabbard == definition.mReferenceRoot
                    || definition.mReferenceScabbard == definition.mReferenceAssetRoot)
                    throw std::invalid_argument("loose weapon requires a private scabbard branch");
                // The definition already selected collision with this literal
                // source slot absent. OSG stores the surviving children compactly.
                osg::ref_ptr<NifOsg::MatrixTransform> lease = scabbard.mTransform;
                if (!scabbard.mTransform->getParent(0)->removeChild(scabbard.mTransform))
                    throw std::invalid_argument("cannot detach loose weapon scabbard");
            }
        }
        auto binding = std::make_unique<SceneUtil::ActorRagdollPoseBinding>(definition, *mObjectRoot);
        binding->captureWorldBones(objectWorld);
        mLoosePhysicalPose = std::move(binding);
    }

    void ObjectAnimation::harvest(const MWWorld::Ptr& ptr)
    {
        const MWWorld::ContainerStore& store = ptr.getClass().getContainerStore(ptr);
        if (!store.hasVisibleItems())
        {
            HarvestVisitor visitor;
            mObjectRoot->accept(visitor);
        }
    }

    bool ObjectAnimation::canBeHarvested() const
    {
        if (mPtr.getType() != ESM::Container::sRecordId)
            return false;

        const MWWorld::LiveCellRef<ESM::Container>* ref = mPtr.get<ESM::Container>();
        if (!(ref->mBase->mFlags & ESM::Container::Organic))
            return false;

        return SceneUtil::hasUserDescription(mObjectRoot, Constants::HerbalismLabel);
    }

    // ------------------------------

    PartHolder::PartHolder(osg::ref_ptr<osg::Node> node)
        : mNode(std::move(node))
    {
    }

    PartHolder::~PartHolder()
    {
        if (mNode.get() && !mNode->getNumParents())
            Log(Debug::Verbose) << "Part \"" << mNode->getName() << "\" has no parents";

        if (mNode.get() && mNode->getNumParents())
        {
            if (mNode->getNumParents() > 1)
                Log(Debug::Verbose) << "Part \"" << mNode->getName() << "\" has multiple (" << mNode->getNumParents()
                                    << ") parents";
            mNode->getParent(0)->removeChild(mNode);
        }
    }

    float Animation::AnimState::getCompletion() const
    {
        if (mStopTime > mStartTime)
            return (getTime() - mStartTime) / (mStopTime - mStartTime);
        else
            return mPlaying ? 0.0f : 1.0f;
    }
}
