#ifndef GAME_RENDER_ANIMATION_H
#define GAME_RENDER_ANIMATION_H

#include "animationpriority.hpp"
#include "animblendcontroller.hpp"
#include "blendmask.hpp"
#include "bonegroup.hpp"

#include "../mwworld/movementdirection.hpp"
#include "../mwworld/ptr.hpp"

#include <components/misc/strings/algorithm.hpp>
#include <components/sceneutil/animblendrules.hpp>
#include <components/sceneutil/controller.hpp>
#include <components/sceneutil/nodecallback.hpp>
#include <components/sceneutil/nifscenetraversal.hpp>
#include <components/sceneutil/textkeymap.hpp>
#include <components/sceneutil/util.hpp>
#include <components/vfs/pathutil.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace ESM
{
    struct Light;
    struct MagicEffect;
}

namespace ESM4 { struct Light; struct RuntimeMeleePoseSnapshot; }

namespace Resource
{
    class ResourceSystem;
}

namespace Nif
{
    struct NiTransform;
}

namespace NifBullet
{
    struct ActorRagdollDefinition;
    struct RagdollBoneWorldPose;
    struct RagdollNativeBlendPublication;
    struct RagdollGetUpPlan;
}

namespace SceneUtil
{
    class KeyframeHolder;
    struct ControllerSequenceMetadata;
    class KeyframeController;
    class LightSource;
    class LightListCallback;
    class Skeleton;
    class ActorRagdollPoseBinding;
    class ActorRagdollLocalPose;
    struct LightCommon;
}

namespace MWRender
{

    enum class PhysicalPoseAnimation
    {
        Frozen,
        AnimatedTargets,
    };

    class ResetAccumRootCallback;
    class RotateController;
    class TransparencyUpdater;
    class NativeIdleResourceCache;
    struct NativeIdleResourceCacheState;

    using ActiveControllersVector = std::vector<std::pair<osg::ref_ptr<osg::Node>, osg::ref_ptr<osg::Callback>>>;

    class EffectAnimationTime : public SceneUtil::ControllerSource
    {
    private:
        float mTime;

    public:
        float getValue(osg::NodeVisitor* nv) override;

        void addTime(float duration);
        void resetTime(float time);
        float getTime() const;

        EffectAnimationTime()
            : mTime(0)
        {
        }
    };

    /// @brief Detaches the node from its parent when the object goes out of scope.
    class PartHolder
    {
    public:
        PartHolder(osg::ref_ptr<osg::Node> node);

        ~PartHolder();

        const osg::ref_ptr<osg::Node>& getNode() const { return mNode; }

    private:
        osg::ref_ptr<osg::Node> mNode;

        void operator=(const PartHolder&);
        PartHolder(const PartHolder&);
    };
    using PartHolderPtr = std::unique_ptr<PartHolder>;

    struct EffectParams
    {
        std::string mModelName; // Just here so we don't add the same effect twice
        std::shared_ptr<EffectAnimationTime> mAnimTime;
        float mMaxControllerLength;
        std::string mEffectId;
        bool mLoop;
        std::string mBoneName;
    };

    class Animation : public osg::Referenced
    {
    public:
        class PreparedPhysicalPose;
        class PreparedNativeIdleSources;
        using BlendMask = MWRender::BlendMask;
        using BoneGroup = MWRender::BoneGroup;
        using AnimPriority = MWRender::AnimPriority;

        struct NativeSequenceLayer
        {
            std::string mGroup;
            int mBlendMask = BlendMask_All;
            float mTime = 0;
            float mWeight = 1;
            float mEase = 1;
            // Background tracks follow their existing shared animation clock.
            // Reactions and outgoing tracks keep explicit service-owned times.
            bool mFollowAnimationTime = false;
            std::shared_ptr<const ESM4::RuntimeMeleePoseSnapshot> mPoseSnapshot = nullptr;
            // Cyclic native samples expose their own time without seeking or
            // replaying the shared event track on every wrap.
            bool mExposeSampleTime = false;
            // Authored asset locals supply channels absent from recovery clips.
            std::shared_ptr<const ESM4::RuntimeMeleePoseSnapshot> mDefaultPose = nullptr;
            // Standing melee event tracks already send accumulated motion to
            // actor physics. Do not also apply it as a skeleton-local offset.
            bool mAccumulateRootMotion = false;
        };

        struct NativeReactionResources
        {
            std::uint16_t mNativeGroup;
            // Fresh native cache construction makes one resource Single and
            // promotes on the second. These are renderer resource aliases.
            std::vector<std::string> mGroups;
        };

        class TextKeyListener
        {
        public:
            virtual void handleTextKey(
                std::string_view groupname, SceneUtil::TextKeyMap::ConstIterator key, const SceneUtil::TextKeyMap& map)
                = 0;

            virtual ~TextKeyListener() = default;
        };

        void setTextKeyListener(TextKeyListener* listener);
        void clearTextKeyListener(TextKeyListener* expected) noexcept
        {
            if (mTextKeyListener == expected) mTextKeyListener = nullptr;
        }

        virtual bool updateCarriedLeftVisible(const int weaptype) const { return false; }

        typedef std::unordered_map<std::string, osg::ref_ptr<osg::MatrixTransform>, Misc::StringUtils::CiHash,
            Misc::StringUtils::CiEqual>
            NodeMap;

    protected:
        class AnimationTime : public SceneUtil::ControllerSource
        {
        private:
            std::shared_ptr<float> mTimePtr;

        public:
            void setTimePtr(std::shared_ptr<float> time) { mTimePtr = std::move(time); }
            std::shared_ptr<float> getTimePtr() const { return mTimePtr; }

            float getValue(osg::NodeVisitor* nv) override;
        };

        class NullAnimationTime : public SceneUtil::ControllerSource
        {
        public:
            float getValue(osg::NodeVisitor* nv) override { return 0.f; }
        };

        struct AnimSource
        {
            osg::ref_ptr<const SceneUtil::KeyframeHolder> mKeyframes;
            using ControllerMap = std::map<std::string, osg::ref_ptr<SceneUtil::KeyframeController>>;
            ControllerMap mControllerMap[sNumBlendMasks];
            const SceneUtil::TextKeyMap& getTextKeys() const;
            osg::ref_ptr<const SceneUtil::AnimBlendRules> mAnimBlendRules;
        };

        struct AnimState
        {
            std::shared_ptr<AnimSource> mSource;
            float mStartTime = 0;
            float mLoopStartTime = 0;
            float mLoopStopTime = 0;
            float mStopTime = 0;

            std::shared_ptr<float> mTime = std::make_shared<float>(0.0f);
            float mSpeedMult = 1;
            std::optional<float> mFrameTime;

            bool mPlaying = false;
            bool mLoopingEnabled = true;
            uint32_t mLoopCount = 0;

            AnimPriority mPriority{ 0 };
            int mBlendMask = 0;
            bool mAutoDisable = true;

            std::string mGroupname;
            std::string mStartKey;
            std::string mStopKey;

            float getCompletion() const;
            float getTime() const { return *mTime; }
            void setTime(float time) { *mTime = time; }
            bool blendMaskContains(size_t blendMask) const { return (mBlendMask & (1 << blendMask)); }
            bool shouldLoop() const { return getTime() >= mLoopStopTime && mLoopingEnabled && mLoopCount > 0; }
        };

        typedef std::map<std::string, AnimState, std::less<>> AnimStateMap;
        AnimStateMap mStates;

        // A Player's other view has its own resources, controllers and clocks.
        // Only ordinary playback commands follow; native layers remain local.
        osg::ref_ptr<Animation> mPlaybackPeer;
        Animation* mPlaybackPrimary = nullptr;
        bool mPassivePlayback = false;
        osg::ref_ptr<osg::NodeCallback> mPresentationCullCallback;

        typedef std::vector<std::shared_ptr<AnimSource>> AnimSourceList;
        AnimSourceList mAnimSources;
        std::map<std::string, std::shared_ptr<AnimSource>, std::less<>> mNativeIdleSources;
        std::uint64_t mNativeIdleSourceGeneration = 0;
        std::shared_ptr<AnimSource> nativeSequenceSource(std::string_view group);
        std::vector<NativeSequenceLayer> mNativeSequenceLayers;
        std::vector<std::shared_ptr<AnimSource>> mNativeSequenceSources;
        std::vector<std::shared_ptr<NativeSequenceFrame>> mNativeSequenceFrames;
        ActiveControllersVector mNativeSequenceControllers;
        // Invalidates prepared projections, including ordinary callback rebuilds.
        std::uint64_t mNativeSequenceGeneration = 0;
        std::size_t mNativeSequenceBaseControllerCount = 0;
        struct NativeSequencePlan;
        std::unique_ptr<NativeSequencePlan> buildNativeSequencePlan(std::span<const NativeSequenceLayer> layers,
            const AnimSourceList* stagedSources, bool loadSources);
        bool setNativeSequenceLayersImpl(std::span<const NativeSequenceLayer> layers, bool apply);
        void releaseNativeSequenceLayers() noexcept;

        std::unordered_set<std::string> mSupportedAnimations;
        struct LazyAnimSource
        {
            VFS::Path::Normalized mPath;
            std::string mGroup;
        };
        std::map<std::string, LazyAnimSource, std::less<>> mLazyAnimSources;
        std::map<std::string, VFS::Path::Normalized, std::less<>> mNativeReactionFiles;
        std::optional<std::vector<NativeReactionResources>> mNativeReactionCatalog;
        std::optional<std::vector<NativeReactionResources>> mNativeCounterCatalog;
        const std::vector<NativeReactionResources>& getNativeSequenceCatalog(bool counter);
        std::unordered_set<std::string> mLoadedLazyAnimations;
        std::unordered_set<std::string> mReportedLazyAnimations;
        mutable std::vector<std::pair<std::string, MWWorld::MovementDirectionFlags>> mSupportedDirections;

        osg::ref_ptr<osg::Group> mInsert;

        osg::ref_ptr<osg::Group> mObjectRoot;
        SceneUtil::Skeleton* mSkeleton;
        template <class Placement>
        std::unique_ptr<PreparedPhysicalPose> preparePhysicalPoseImpl(
            const NifBullet::ActorRagdollDefinition& definition, const Placement& objectWorld,
            PhysicalPoseAnimation animation, bool nativeObjectLocal);
        template <class Placement>
        std::vector<NifBullet::RagdollBoneWorldPose> samplePhysicalAnimationTargetImpl(
            const Placement& objectWorld, osg::NodeVisitor& frameVisitor);

        std::unique_ptr<SceneUtil::ActorRagdollPoseBinding> mPhysicalPose;
        struct NativeSceneState;
        std::shared_ptr<NativeSceneState> mNativeScene;
        void rebindNativeScenePtr(const MWWorld::Ptr& ptr);
        std::unique_ptr<SceneUtil::ActorRagdollLocalPose> mPhysicalAnimatedLocal;
        bool mPhysicalAnimatedTargets = false;
        std::uint64_t mPhysicalPoseGeneration = 0;
        // Original palette is built from the model before equipment is attached.
        std::unordered_map<std::string, std::uint32_t> mNativeReactionNodeRecords;
        std::string mNativeReactionModelRootName;
        std::optional<std::uint32_t> mNativeReactionRootRecord;
        bool mNativeReactionPaletteInitialized = false;
        bool mNativeReactionFirstSequenceLoaded = false;
        const std::shared_ptr<const char> mNativePhysicalSourceIdentity = std::make_shared<const char>();
        ActiveControllersVector mPhysicalResidentControllers;

        // The node expected to accumulate movement during movement animations.
        osg::ref_ptr<osg::Node> mAccumRoot;

        // The controller animating that node.
        osg::ref_ptr<SceneUtil::KeyframeController> mAccumCtrl;

        // Used to reset the position of the accumulation root every frame - the movement should be applied to the
        // physics system
        osg::ref_ptr<ResetAccumRootCallback> mResetAccumRootCallback;

        // Keep track of controllers that we added to our scene graph.
        // We may need to rebuild these controllers when the active animation groups / sources change.
        ActiveControllersVector mActiveControllers;

        // Keep track of the animation controllers for easy access
        std::map<osg::ref_ptr<osg::Node>, osg::ref_ptr<NifAnimBlendController>> mAnimBlendControllers;
        std::map<osg::ref_ptr<osg::Node>, osg::ref_ptr<BoneAnimBlendController>> mBoneAnimBlendControllers;

        std::shared_ptr<AnimationTime> mAnimationTimePtr[sNumBlendMasks];

        mutable NodeMap mNodeMap;
        mutable bool mNodeMapCreated;

        MWWorld::Ptr mPtr;

        Resource::ResourceSystem* mResourceSystem;

        osg::Vec3f mAccumulate;

        TextKeyListener* mTextKeyListener;

        osg::ref_ptr<RotateController> mHeadController;
        osg::ref_ptr<RotateController> mSpineController;
        osg::ref_ptr<RotateController> mRootController;
        float mHeadYawRadians;
        float mHeadPitchRadians;
        float mUpperBodyYawRadians;
        float mLegsYawRadians;
        float mBodyPitchRadians;

        osg::ref_ptr<RotateController> addRotateController(std::string_view bone);

        bool mHasMagicEffects;

        osg::ref_ptr<SceneUtil::LightSource> mGlowLight;
        const ESM4::Light* mGlowLightDefinition = nullptr;
        osg::ref_ptr<SceneUtil::GlowUpdater> mGlowUpdater;
        osg::ref_ptr<TransparencyUpdater> mTransparencyUpdater;
        osg::ref_ptr<SceneUtil::LightSource> mExtraLightSource;

        float mAlpha;

        mutable std::map<std::string, float, std::less<>> mAnimVelocities;

        osg::ref_ptr<SceneUtil::LightListCallback> mLightListCallback;

        bool mPlayScriptedOnly;
        bool mRequiresBoneMap;

        const NodeMap& getNodeMap() const;
        // Rebind loaded KF tracks after equipment changes the model hierarchy.
        // Preserve playback and controllers for unchanged node/mask bindings.
        void refreshAnimationBindings();
        PartHolderPtr mHeldProjectile;

        // Empty input prepares the native model palette without registering a sequence.
        void bindNativeReactionRoot(std::span<const SceneUtil::ControllerSequenceMetadata> sequences);
        struct NativeReactionBinding
        {
            std::unordered_map<std::string, std::uint32_t> mRecords;
            std::string mModelRootName;
            std::optional<std::uint32_t> mRootRecord;
            bool mFirstSequenceLoaded = false;
        };
        std::optional<NativeReactionBinding> prepareNativeReactionBinding(
            std::span<const SceneUtil::ControllerSequenceMetadata> sequences) const;
        void applyNativeReactionBinding(NativeReactionBinding& binding) noexcept;

        /* Sets the appropriate animations on the bone groups based on priority by finding
         * the highest priority AnimationStates and linking the appropriate controllers stored
         * in the AnimationState to the corresponding nodes.
         */
        void resetActiveGroups();

        size_t detectBlendMask(const osg::Node* node, const std::string& controllerName) const;

        /* Updates the position of the accum root node for the given time, and
         * returns the wanted movement vector from the previous time. */
        void updatePosition(float oldtime, float newtime, osg::Vec3f& position);

        /* Resets the animation to the time of the specified start marker, without
         * moving anything, and set the end time to the specified stop marker. If
         * the marker is not found, or if the markers are the same, it returns
         * false.
         */
        bool reset(AnimState& state, const SceneUtil::TextKeyMap& keys, std::string_view groupname,
            std::string_view start, std::string_view stop, float startpoint, bool loopfallback);

        void handleTextKey(AnimState& state, std::string_view groupname, SceneUtil::TextKeyMap::ConstIterator key,
            const SceneUtil::TextKeyMap& map);

        /** Sets the root model of the object.
         *
         * Note that you must make sure all animation sources are cleared before resetting the object
         * root. All nodes previously retrieved with getNode will also become invalidated.
         * @param forceskeleton Wrap the object root in a Skeleton, even if it contains no skinned parts. Use this if
         * you intend to add skinned parts manually.
         * @param baseonly If true, then any meshes or particle systems in the model are ignored
         *      (useful for NPCs, where only the skeleton is needed for the root, and the actual NPC parts are then
         * assembled from separate files).
         */
        void setObjectRoot(const std::string& model, bool forceskeleton, bool baseonly, bool isCreature);

        void loadAdditionalAnimations(VFS::Path::NormalizedView model, const std::string& baseModel);

        /** Adds the keyframe controllers in the specified model as a new animation source.
         * @note Later added animation sources have the highest priority when it comes to finding a particular
         * animation.
         * @param kfname The file to add the keyframes for. Note that the .nif file extension will be replaced with .kf.
         * @param baseModel The filename of the mObjectRoot, only used for error messages.
         */
        void addAnimSource(std::string_view model, const std::string& baseModel);
        std::shared_ptr<AnimSource> addSingleAnimSource(VFS::Path::NormalizedView kfname, const std::string& baseModel,
            std::string_view groupAlias = {}, bool warnMissingBones = true);
        std::shared_ptr<AnimSource> buildAnimSource(VFS::Path::NormalizedView kfname, const std::string& baseModel,
            std::string_view groupAlias, bool warnMissingBones,
            osg::ref_ptr<const SceneUtil::KeyframeHolder> keyframes, bool requireControllers);

        /** Register every KF below a directory without eagerly cloning its controllers.
         *
         * Bethesda actor archives contain one animation group per KF and hundreds of
         * files per skeleton family.  Registered groups are reported by hasAnimation,
         * then loaded on first playback.  A later registration for the same filename
         * stem has priority, matching the existing AnimSource ordering rules.
         */
        void addAnimDirectory(VFS::Path::NormalizedView directory);
        void ensureAnimSource(std::string_view group);

        /** Adds an additional light to the given node using the specified ESM record. */
        void addExtraLight(osg::ref_ptr<osg::Group> parent, const SceneUtil::LightCommon& light);

        void clearAnimSources();

        /**
         * Provided to allow derived classes adding their own controllers. Note, the controllers must be added to
         * mActiveControllers so they get cleaned up properly on the next controller rebuild. A controller rebuild may
         * be necessary to ensure correct ordering.
         */
        virtual void addControllers();

        void removeFromSceneImpl();

        template <typename ControllerType>
        inline osg::Callback* handleBlendTransform(const osg::ref_ptr<osg::Node>& node,
            osg::ref_ptr<SceneUtil::KeyframeController> keyframeController,
            std::map<osg::ref_ptr<osg::Node>, osg::ref_ptr<ControllerType>>& blendControllers,
            const AnimBlendStateData& stateData, const osg::ref_ptr<const SceneUtil::AnimBlendRules>& blendRules,
            const AnimState& active);

        void animationEnded(AnimState& state) const;

    public:
        Animation(
            const MWWorld::Ptr& ptr, osg::ref_ptr<osg::Group> parentNode, Resource::ResourceSystem* resourceSystem);

        /// Must be thread safe
        virtual ~Animation();

        MWWorld::ConstPtr getPtr() const { return mPtr; }

        MWWorld::Ptr getPtr() { return mPtr; }

        /// Set active flag on the object skeleton, if one exists.
        /// @see SceneUtil::Skeleton::setActive
        /// 0 = Inactive, 1 = Active in place, 2 = Active
        void setActive(int active);

        osg::Group* getOrCreateObjectRoot();

        osg::Group* getObjectRoot();
        const osg::Group* getObjectRoot() const { return mObjectRoot.get(); }
        std::optional<std::array<float, 4>> nativeReactionWorldBound(const osg::Node& sceneRoot) const;

        /**
         * @brief Add an effect mesh attached to a bone or the insert scene node
         * @param model
         * @param effectId An ID for this effect by which you can identify it later. If this is not wanted, set to -1.
         * @param loop Loop the effect. If false, it is removed automatically after it finishes playing. If true,
         *              you need to remove it manually using removeEffect when the effect should end.
         * @param bonename Bone to attach to, or empty string to use the scene node instead
         * @param texture override the texture specified in the model's materials - if empty, do not override
         * @param useAmbientLight attach white ambient light to the root VFX node of the scenegraph (Morrowind default)
         * @param autoTransform auto-calculate vfx transform
         * @param transform apply a relative transform
         * @note Will not add an effect twice.
         */
        void addEffect(std::string_view model, std::string_view effectId, bool loop = false,
            std::string_view bonename = {}, std::string_view texture = {}, bool useAmbientLight = true,
            bool autoTransform = true, const std::optional<osg::Matrix>& transform = std::nullopt);

        void removeEffect(std::string_view effectId);
        void removeEffects();
        std::vector<std::string_view> getLoopingEffects() const;

        // Add a spell casting glow to an object. From measuring video taken from the original engine,
        // the glow seems to be about 1.5 seconds except for telekinesis, which is 1 second.
        void addSpellCastGlow(const osg::Vec4f& color, float glowDuration = 1.5);

        virtual void updatePtr(const MWWorld::Ptr& ptr);

        bool hasAnimation(std::string_view anim) const;

        bool isLoopingAnimation(std::string_view group) const;

        // Specifies the axis' to accumulate on. Non-accumulated axis will just
        // move visually, but not affect the actual movement. Each x/y/z value
        // should be on the scale of 0 to 1.
        void setAccumulation(const osg::Vec3f& accum);

        /** Plays an animation.
         * Creates or updates AnimationStates to represent and manage animation playback.
         * \param groupname Name of the animation group to play.
         * \param priority Priority of the animation. The animation will play on
         *                 bone groups that don't have another animation set of a
         *                 higher priority.
         * \param blendMask Bone groups to play the animation on.
         * \param autodisable Automatically disable the animation when it stops
         *                    playing.
         * \param speedmult Speed multiplier for the animation.
         * \param start Key marker from which to start.
         * \param stop Key marker to stop at.
         * \param startpoint How far in between the two markers to start. 0 starts
         *                   at the start marker, 1 starts at the stop marker.
         * \param loops How many times to loop the animation. This will use the
         *              "loop start" and "loop stop" markers if they exist,
         *              otherwise it may fall back to "start" and "stop", but only if
         *              the \a loopFallback parameter is true.
         * \param loopFallback Allow looping an animation that has no loop keys, i.e. fall back to use
         *                     the "start" and "stop" keys for looping?
         */
        enum class PlaybackScope { AllViews, ThisView };
        void setPlaybackPeer(Animation* peer);
        Animation* getPlaybackPeer() const { return mPlaybackPeer.get(); }
        bool isPassivePlayback() const { return mPassivePlayback; }
        // Requires a private insertion group, as used for paired Player roots.
        void setPresentationVisible(bool visible);

        // Native slots can share a legacy priority. Retain this resident group
        // and its existing clock when replacing other states at that priority.
        void play(std::string_view groupname, const AnimPriority& priority, int blendMask, bool autodisable,
            float speedmult, std::string_view start, std::string_view stop, float startpoint, uint32_t loops,
            bool loopfallback = false, PlaybackScope scope = PlaybackScope::AllViews,
            std::string_view retainedGroup = {});

        /** Adjust the speed multiplier of an already playing animation.
         */
        void adjustSpeedMult(const std::string& groupname, float speedmult);

        /** Returns true if the named animation group is playing. */
        bool isPlaying(std::string_view groupname) const;
        bool isAnyGroupPlaying() const;

        /// Returns true if no important animations are currently playing on the upper body.
        bool upperBodyReady() const;

        /** Gets info about the given animation group.
         * \param groupname Animation group to check.
         * \param complete Stores completion amount (0 = at start key, 0.5 = half way between start and stop keys), etc.
         * \param speedmult Stores the animation speed multiplier
         * \return True if the animation is active, false otherwise.
         */
        bool getInfo(std::string_view groupname, float* complete = nullptr, float* speedmult = nullptr,
            uint32_t* loopcount = nullptr) const;

        /// Returns the group name of the animation currently active on that bone group.
        std::string_view getActiveGroup(BoneGroup boneGroup) const;

        /// Get the absolute position in the animation track of the first text key with the given group.
        float getStartTime(const std::string& groupname) const;

        /// Get the absolute position in the animation track of the text key
        float getTextKeyTime(std::string_view textKey) const;

        // Group-scoped bare TES4 keys use the same winning source as playback.
        // Missing keys return -1; keys in another group/source never qualify.
        float getTextKeyTimeInGroup(std::string_view group, std::string_view keyPrefix);
        // Playing source wins; otherwise use the winning group source. Missing
        // or ambiguous metadata never falls back to an older source.
        const SceneUtil::ControllerSequenceMetadata* getControllerSequenceMetadata(std::string_view group);
        // Classify root-directory KF resources by authored sequence name.
        // Multiple variants require a known listing order from one archive
        // and directory; ambiguous loose/overlay order is rejected.
        const std::vector<NativeReactionResources>& getNativeReactionCatalog();
        const std::vector<NativeReactionResources>& getNativeCounterCatalog();
        // Loaded resource ownership is independent of a scene's source list.
        // Native request construction acquires the file before sequence start.
        class NativeIdleResource
        {
            VFS::Path::Normalized mModel;
            osg::ref_ptr<const SceneUtil::KeyframeHolder> mFrames;
            std::weak_ptr<NativeIdleResourceCacheState> mCache;
            std::string mCacheKey;
            bool mCachePublished = false;
            NativeIdleResource(VFS::Path::Normalized model,
                osg::ref_ptr<const SceneUtil::KeyframeHolder> frames);
            friend class Animation;
            friend class NativeIdleResourceCache;
        public:
            ~NativeIdleResource();
            NativeIdleResource(const NativeIdleResource&) = delete;
            NativeIdleResource& operator=(const NativeIdleResource&) = delete;
            const VFS::Path::Normalized& model() const;
            const std::string& fileHash() const;
            const SceneUtil::ControllerSequenceMetadata& metadata() const;
            // Sample the retained KF's accumulation root in authored sequence
            // coordinates, without starting playback or changing scene clocks.
            std::optional<osg::Vec3f> rootTranslation(float frame) const;
            // Keep the exact parsed KF for an NI source without extending the
            // native loaded-info cache entry's lifetime. No backend lookup.
            std::shared_ptr<const NativeIdleResource> retainSourceArtifact() const;
        };
        std::shared_ptr<const NativeIdleResource> acquireNativeIdleResource(std::string_view model) const;
        static std::shared_ptr<const NativeIdleResource> acquireNativeIdleResource(
            Resource::ResourceSystem& resources, std::string_view model);
        class PreparedNativeIdleSources
        {
            struct Data;
            std::unique_ptr<Data> mData;
            explicit PreparedNativeIdleSources(std::unique_ptr<Data> data);
            friend class Animation;
        public:
            ~PreparedNativeIdleSources();
            PreparedNativeIdleSources(const PreparedNativeIdleSources&) = delete;
            PreparedNativeIdleSources& operator=(const PreparedNativeIdleSources&) = delete;
            bool isValid() const noexcept;
            bool commit() noexcept;
            std::size_t size() const noexcept;
            const std::string& group(std::size_t index) const;
            const VFS::Path::Normalized& model(std::size_t index) const;
            const std::string& fileHash(std::size_t index) const;
            const SceneUtil::ControllerSequenceMetadata& metadata(std::size_t index) const;
        };
        // Stage retained resources in caller order over one source snapshot.
        // One guarded commit publishes every alias and the first sequence root.
        // Duplicate aliases may share renderer sources; this does not merge
        // caller-owned request/resource/sequence identities or clocks.
        std::unique_ptr<PreparedNativeIdleSources> prepareNativeIdleSources(
            std::span<const NativeIdleResource* const> resources);
        class PreparedNativeIdleSource
        {
            struct Data;
            std::unique_ptr<Data> mData;
            explicit PreparedNativeIdleSource(std::unique_ptr<Data> data);
            friend class Animation;
        public:
            ~PreparedNativeIdleSource();
            PreparedNativeIdleSource(const PreparedNativeIdleSource&) = delete;
            PreparedNativeIdleSource& operator=(const PreparedNativeIdleSource&) = delete;
            bool isValid() const noexcept;
            bool commit() noexcept;
            const std::string& group() const;
            const VFS::Path::Normalized& model() const;
            const std::string& fileHash() const;
            const SceneUtil::ControllerSequenceMetadata& metadata() const;
        };
        // Resolve the authored IDLE model path relative to meshes, independently of filename-stem
        // aliases. Preparation changes no live source, playback or callbacks.
        // Commit registers a resource alias; the physical owner owns slot5/time.
        std::unique_ptr<PreparedNativeIdleSource> prepareNativeIdleSource(std::string_view model);
        // Bind an already acquired resource over the current scene/source list.
        // No KF lookup: cache eviction or replacement at the same path cannot
        // change the file owned by a pending request. The result has fresh guards.
        std::unique_ptr<PreparedNativeIdleSource> prepareNativeIdleSource(const NativeIdleResource& resource);
        // Actual currently selected group for a renderer body mask; no loading.
        std::string_view getActiveAnimationGroup(BoneGroup group) const;


        /// Get the current absolute position in the animation track for the animation that is currently playing from
        /// the given group.
        float getCurrentTime(std::string_view groupname) const;

        // Supply one monotonic, absolute renderer-track time for the next
        // runAnimation call. Text keys and root motion still traverse normally.
        // Missing groups return false; invalid times or looping groups throw.
        bool setAnimationFrameTime(std::string_view groupname, float time,
            PlaybackScope scope = PlaybackScope::AllViews);

        class PreparedNativeSequenceLayers
        {
            struct Data;
            std::unique_ptr<Data> mData;
            explicit PreparedNativeSequenceLayers(std::unique_ptr<Data> data);
            friend class Animation;
        public:
            ~PreparedNativeSequenceLayers();
            PreparedNativeSequenceLayers(const PreparedNativeSequenceLayers&) = delete;
            PreparedNativeSequenceLayers& operator=(const PreparedNativeSequenceLayers&) = delete;
            bool isValid() const noexcept;
            bool commit() noexcept;
        };
        // Resolve only retained sources (including an optional staged batch).
        // Preparation preserves scene callbacks, ordinary states and transforms.
        // Commit on the renderer update thread, outside controller callbacks.
        // All source aliases and native layers publish together without loading
        // resources, rebuilding ordinary callbacks or allocating during commit.
        std::unique_ptr<PreparedNativeSequenceLayers> prepareNativeSequenceLayers(
            std::span<const NativeSequenceLayer> layers,
            std::unique_ptr<PreparedNativeIdleSources> sources = {});

        // Project explicit native sequence samples, in occupied-slot order.
        // Uses each winning KF's per-node priority and node blend settings.
        // The caller owns lifecycle, event traversal, root motion and clocks;
        // this method neither plays events nor allocates combat actions.
        // Missing/ambiguous sources return false without replacing the plan.
        // Malformed frames throw. Empty input releases the projection.
        bool setNativeSequenceLayers(std::span<const NativeSequenceLayer> layers);
        // Validate both view plans before changing either published projection.
        bool setNativeSequenceLayersForViews(std::span<const NativeSequenceLayer> body,
            std::span<const NativeSequenceLayer> firstPerson);
        std::vector<NativeSequenceLayer> nativePlayingSequenceLayers(
            std::span<const std::string_view> excluded, bool excludeLocomotion = false);
        std::optional<NativeSequenceLayer> nativeLocomotionSource();
        std::optional<ESM4::RuntimeMeleePoseSnapshot> captureNativeSequencePose(
            std::string_view group, float destinationFrame);

        /** Disables the specified animation group;
         * \param groupname Animation group to disable.
         */
        void disable(std::string_view groupname, PlaybackScope scope = PlaybackScope::AllViews);

        /** Retrieves the velocity (in units per second) that the animation will move. */
        float getVelocity(std::string_view groupname) const;

        virtual osg::Vec3f runAnimation(float duration);

        class NativePhysicalSource
        {
            friend class Animation;
            VFS::Path::Normalized mModel;
            std::shared_ptr<const NifBullet::ActorRagdollDefinition> mDefinition;
            std::shared_ptr<const SceneUtil::ActorRagdollPoseBinding> mBinding;
            osg::ref_ptr<osg::Group> mRoot;
            MWWorld::Ptr mActor;
            std::weak_ptr<const char> mOwner;
            std::optional<std::uint32_t> mReactionRootRecord;
        public:
            const VFS::Path::Normalized& model() const { return mModel; }
            const std::shared_ptr<const NifBullet::ActorRagdollDefinition>& definition() const { return mDefinition; }
            const std::shared_ptr<const SceneUtil::ActorRagdollPoseBinding>& binding() const { return mBinding; }
            std::optional<std::uint32_t> reactionRootRecord() const { return mReactionRootRecord; }
        };
        // Resolve geometry against the currently rendered NIF hierarchy before
        // preparing a contact's physical reaction. No controller/body writes.
        // The sequence-selected reaction root stays distinct from file root0.
        std::optional<NativePhysicalSource> captureNativePhysicalSource(VFS::Path::NormalizedView model) const;
        std::shared_ptr<const ESM4::RuntimeMeleePoseSnapshot> captureNativeAnimationDefaults(
            const NativePhysicalSource& source);
        bool isCurrentNativePhysicalSource(const NativePhysicalSource& source) const noexcept;
        // GetUp uses the actor's full scene root, independently of the KF
        // accumulator root. Validate the current rendered source child order
        // against its NIF; separate equipment assets are outside this tree.
        NifBullet::RagdollGetUpPlan captureNativeGetUpPlan(const NativePhysicalSource& source) const;

        class PreparedPhysicalPose
        {
            struct Data;
            std::unique_ptr<Data> mData;
            explicit PreparedPhysicalPose(std::unique_ptr<Data> data);
            friend class Animation;
        public:
            ~PreparedPhysicalPose();
            PreparedPhysicalPose(const PreparedPhysicalPose&) = delete;
            PreparedPhysicalPose& operator=(const PreparedPhysicalPose&) = delete;
            bool isValid() const noexcept;
            std::span<const NifBullet::RagdollBoneWorldPose> initialBones() const;
        };
        struct NativeSceneFrame
        {
            Nif::NiTransform mPlacement = Nif::NiTransform::getIdentity();
            // Asset-scoped record identity, after this node's ordinary
            // callbacks and composition. The caller owns physical clocks,
            // controller phase, collision dispatch and subtype state.
            std::function<SceneUtil::NifSceneTraversal::CollisionResult(
                std::uint32_t, const Nif::NiTransform&)> mCollision;
        };
        using NativeSceneFrameSource = std::function<NativeSceneFrame(
            const MWWorld::Ptr&, const osg::FrameStamp&, unsigned)>;
        class PreparedNativeScene
        {
            std::shared_ptr<NativeSceneState> mState;
            explicit PreparedNativeScene(std::shared_ptr<NativeSceneState> state);
            friend class Animation;
        public:
            ~PreparedNativeScene();
            PreparedNativeScene(const PreparedNativeScene&) = delete;
            PreparedNativeScene& operator=(const PreparedNativeScene&) = delete;
            bool isValid() const noexcept;
            std::span<const NifBullet::RagdollBoneWorldPose> initialBones() const;
        };
        // Stage native cache ownership and the root update callback without
        // detaching resident/selected controllers or changing scene matrices.
        // After commit, normal OSG update traversal obtains one frame from the
        // source and performs per-node native collision projection. The source
        // supplies current placement and resolved timing; no timer is invented.
        // Current ordinary NIF hierarchy policy applies. No source/owner release
        // or topology changes are permitted inside frame/controller callbacks.
        // drawingWorld is the world scene boundary, below camera/view aliases.
        std::unique_ptr<PreparedNativeScene> prepareNativeScene(
            const NifBullet::ActorRagdollDefinition& definition, const Nif::NiTransform& placement,
            NativeSceneFrameSource source, osg::Group* drawingWorld = nullptr,
            std::shared_ptr<const ESM4::RuntimeMeleePoseSnapshot> defaults = nullptr);
        std::shared_ptr<const ESM4::RuntimeMeleePoseSnapshot> nativeSceneAnimationDefaults() const;
        bool commitNativeScene(PreparedNativeScene& prepared) noexcept;
        void endNativeScene();
        bool hasNativeScene() const { return mNativeScene != nullptr; }
        // Normal OSG callbacks/collision run once before the shared world step.
        // PostPhysicsUpdateVisitor later rebases drawing without repeating them.
        // Repeated calls for the same finite frame stamp are idempotent.
        bool updateNativeSceneBeforePhysics(const osg::FrameStamp& stamp, unsigned traversalNumber);
        // Stage binding, local checkpoint and exact callback chains without
        // detaching anything. Commit only on this renderer's update thread.
        std::unique_ptr<PreparedPhysicalPose> preparePhysicalPose(
            const NifBullet::ActorRagdollDefinition& definition, const osg::Matrixf& objectWorld,
            PhysicalPoseAnimation animation = PhysicalPoseAnimation::Frozen);
        std::unique_ptr<PreparedPhysicalPose> preparePhysicalPose(
            const NifBullet::ActorRagdollDefinition& definition, const Nif::NiTransform& objectWorld,
            PhysicalPoseAnimation animation = PhysicalPoseAnimation::Frozen);
        // Native body admission keeps controller transform bits and uses Single
        // hierarchy composition/writeback with placement outside the authored root.
        std::unique_ptr<PreparedPhysicalPose> prepareNativePhysicalPose(
            const NifBullet::ActorRagdollDefinition& definition, const Nif::NiTransform& objectWorld,
            PhysicalPoseAnimation animation = PhysicalPoseAnimation::Frozen);
        bool commitPhysicalPose(PreparedPhysicalPose& prepared) noexcept;

        // Borrowed renderer projection; physical bodies and lifecycle state
        // remain with the physics scheduler and native actor authority.
        std::vector<NifBullet::RagdollBoneWorldPose> beginPhysicalPose(
            const NifBullet::ActorRagdollDefinition& definition, const osg::Matrixf& objectWorld,
            PhysicalPoseAnimation animation = PhysicalPoseAnimation::Frozen);
        // After runAnimation, sample detached pose callbacks with this frame's
        // visitor information. No scene/effect/geometry traversal; restore the
        // current physical locals before returning. Body driving remains owned
        // by the caller. Requires AnimatedTargets mode and stable topology.
        std::vector<NifBullet::RagdollBoneWorldPose> samplePhysicalAnimationTarget(
            const osg::Matrixf& objectWorld, osg::NodeVisitor& frameVisitor);
        std::vector<NifBullet::RagdollBoneWorldPose> capturePhysicalPose(const osg::Matrixf& objectWorld) const;
        void applyPhysicalPose(std::span<const NifBullet::RagdollBoneWorldPose> poses,
            const osg::Matrixf& objectWorld);
        // Native placement retains uniform scale separately from rotation.
        // The caller scales physical graph properties independently.
        std::vector<NifBullet::RagdollBoneWorldPose> beginPhysicalPose(
            const NifBullet::ActorRagdollDefinition& definition, const Nif::NiTransform& objectWorld,
            PhysicalPoseAnimation animation = PhysicalPoseAnimation::Frozen);
        std::vector<NifBullet::RagdollBoneWorldPose> samplePhysicalAnimationTarget(
            const Nif::NiTransform& objectWorld, osg::NodeVisitor& frameVisitor);
        std::vector<NifBullet::RagdollBoneWorldPose> capturePhysicalPose(const Nif::NiTransform& objectWorld) const;
        void applyPhysicalPose(std::span<const NifBullet::RagdollBoneWorldPose> poses,
            const Nif::NiTransform& objectWorld);
        std::vector<std::uint32_t> physicalBodyNodeOrder() const;
        // Publish against the most recently sampled animated locals. Preserve
        // native inactive/world-only/local-write distinctions; return this
        // frame's exact native world bones independently of controller locals.
        std::vector<NifBullet::RagdollBoneWorldPose> publishNativePhysicalFrame(
            std::span<const NifBullet::RagdollNativeBlendPublication> publications,
            const Nif::NiTransform& objectWorld);
        void endPhysicalPose();
        bool hasPhysicalPose() const { return mPhysicalPose != nullptr || mNativeScene != nullptr; }
        // Current controller/physical locals, independent of file bind poses
        // and optional drawing traversal projections. Exact native node names.
        std::optional<Nif::NiTransform> captureNativeNodeWorldPose(
            std::string_view name, const Nif::NiTransform& placement) const;
        std::optional<std::uint32_t> getNativeReactionRootRecord() const { return mNativeReactionRootRecord; }

        void setLoopingEnabled(std::string_view groupname, bool enabled);

        /// This is typically called as part of runAnimation, but may be called manually if needed.
        void updateEffects();

        /// Return a node with the specified name, or nullptr if not existing.
        /// @note The matching is case-insensitive.
        const osg::Node* getNode(std::string_view name) const;

        MWWorld::MovementDirectionFlags getSupportedMovementDirections(
            std::span<const std::string_view> prefixes) const;

        bool getPlayScriptedOnly() const { return mPlayScriptedOnly; }
        void setPlayScriptedOnly(bool playScriptedOnly)
        {
            mPlayScriptedOnly = playScriptedOnly;
            if (mPlaybackPeer) mPlaybackPeer->setPlayScriptedOnly(playScriptedOnly);
        }

        virtual bool useShieldAnimations() const { return false; }
        virtual bool getWeaponsShown() const { return false; }
        virtual void showWeapons(bool showWeapon) {}
        virtual bool getCarriedLeftShown() const { return false; }
        virtual void showCarriedLeft(bool show) {}
        virtual void setWeaponGroup(const std::string& group, bool relativeDuration) {}
        virtual void setVampire(bool vampire) {}
        /// A value < 1 makes the animation translucent, 1.f = fully opaque
        void setAlpha(float alpha);
        virtual void setPitchFactor(float factor) {}
        Resource::ResourceSystem* animationResources() const { return mResourceSystem; }
        bool bindHeldProjectile(std::string_view bone, osg::ref_ptr<osg::Node> geometry);
        void clearHeldProjectile() noexcept { mHeldProjectile.reset(); }
        osg::Node* heldProjectile() const { return mHeldProjectile ? mHeldProjectile->getNode().get() : nullptr; }
        virtual void attachArrow() {}
        virtual void detachArrow() {}
        virtual void releaseArrow(float attackStrength, float attackWindUp) {}
        virtual void enableHeadAnimation(bool enable) {}
        // TODO: move outside of this class
        /// Makes this object glow, by placing a Light in its center.
        /// @param effect Controls the radius and intensity of the light.
        virtual void setLightEffect(float effect, const ESM4::Light* definition = nullptr);

        virtual void setHeadPitch(float pitchRadians);
        virtual void setHeadYaw(float yawRadians);
        virtual float getHeadPitch() const;
        virtual float getHeadYaw() const;

        virtual void setUpperBodyYawRadians(float v) { mUpperBodyYawRadians = v; }
        virtual void setLegsYawRadians(float v) { mLegsYawRadians = v; }
        virtual float getUpperBodyYawRadians() const { return mUpperBodyYawRadians; }
        virtual float getLegsYawRadians() const { return mLegsYawRadians; }
        virtual void setBodyPitchRadians(float v) { mBodyPitchRadians = v; }
        virtual float getBodyPitchRadians() const { return mBodyPitchRadians; }

        virtual void setAccurateAiming(bool enabled) {}
        virtual bool canBeHarvested() const { return false; }
        virtual void harvest(const MWWorld::Ptr& ptr) {}

        virtual void removeFromScene();

    private:
        Animation(const Animation&);
        void operator=(Animation&);
    };

    // Native loaded-info identity belongs to the resource provider, across
    // actor renderers. Backend VFS aliases and hashes are not this identity.
    class NativeIdleResourceCache
    {
        std::shared_ptr<NativeIdleResourceCacheState> mState;
        std::shared_ptr<const Animation::NativeIdleResource> insert(std::string key,
            const Animation::NativeIdleResource& source);
    public:
        explicit NativeIdleResourceCache(Resource::ResourceSystem& resources);
        ~NativeIdleResourceCache();
        NativeIdleResourceCache(const NativeIdleResourceCache&) = delete;
        NativeIdleResourceCache& operator=(const NativeIdleResourceCache&) = delete;
        // Lookup never loads a file. Independent cold jobs publish their loaded
        // candidates later; the first resident native key wins reconciliation.
        std::shared_ptr<const Animation::NativeIdleResource> find(std::string_view model) const;
        std::shared_ptr<const Animation::NativeIdleResource> publishLoaded(std::string_view model,
            const Animation::NativeIdleResource& loaded);
        // Convenience for the ready-resource profile; file loading occurs
        // outside the registry lock, followed by the same reconciliation.
        std::shared_ptr<const Animation::NativeIdleResource> acquire(std::string_view model);
        // Readmission first validates current winning bytes independently.
        // A conflicting resident info must not be silently replaced or reused.
        std::shared_ptr<const Animation::NativeIdleResource> admit(std::string_view model,
            const Animation::NativeIdleResource& validated);
        std::size_t size() const;
    };

    class ObjectAnimation : public Animation
    {
        std::unique_ptr<SceneUtil::ActorRagdollPoseBinding> mLoosePhysicalPose;
    public:
        ObjectAnimation(const MWWorld::Ptr& ptr, const std::string& model, Resource::ResourceSystem* resourceSystem,
            bool animated, bool allowLight);
        ObjectAnimation(const MWWorld::Ptr& ptr, osg::ref_ptr<osg::Group> parentNode, const std::string& model,
            Resource::ResourceSystem* resourceSystem, bool animated, bool allowLight);
        ~ObjectAnimation() override;

        // Passive model binding: preparation does not change controller or
        // animation ownership. Physical scene publication belongs to World.
        void bindLoosePhysicalPose(const NifBullet::ActorRagdollDefinition& definition,
            const Nif::NiTransform& objectWorld);
        SceneUtil::ActorRagdollPoseBinding* getLoosePhysicalPose() noexcept { return mLoosePhysicalPose.get(); }
        const SceneUtil::ActorRagdollPoseBinding* getLoosePhysicalPose() const noexcept { return mLoosePhysicalPose.get(); }

        bool canBeHarvested() const override;
        void harvest(const MWWorld::Ptr& ptr) override;
    };

    class UpdateVfxCallback : public SceneUtil::NodeCallback<UpdateVfxCallback>
    {
    public:
        UpdateVfxCallback(EffectParams& params)
            : mFinished(false)
            , mParams(params)
            , mStartingTime(0)
        {
        }

        bool mFinished;
        EffectParams mParams;

        void operator()(osg::Node* node, osg::NodeVisitor* nv);

    private:
        double mStartingTime;
    };
}
#endif
