#include <components/esm4/animationlimits.hpp>
#include <games/oblivion/scene/idleresources.hpp>
#include <apps/openmw/mwrender/sequenceplan.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <components/nif/nativetransform.hpp>
#include <components/nifosg/matrixtransform.hpp>
#include <components/sceneutil/actorragdollpose.hpp>
#include <osg/ValueObject>
#include <apps/openmw/mwworld/ptr.hpp>

#include <components/esm4/nativeidle.hpp>
#include <components/misc/resourcehelpers.hpp>
#include <components/resource/keyframemanager.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/sceneutil/keyframe.hpp>

#include <algorithm>
#include <cmath>
#include <mutex>
#include <stdexcept>

namespace MWRender
{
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

    std::unique_ptr<Animation::NativeSequencePlan> Animation::buildNativeSequencePlan(
        std::span<const NativeSequenceLayer> layers, const AnimSourceList* stagedSources, bool loadSources)
    {
        if (layers.size() > ESM4::MaxBlendLayers)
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
        std::span<const NativeSequenceLayer> layers)
    {
        return prepareNativeSequenceLayers(layers, {});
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
        plan->install(*this);
        return true;
    }
}
