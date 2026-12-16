#pragma once

#include <apps/openmw/mwrender/animation.hpp>

namespace MWRender
{
    struct NativeIdleResourceCacheState;

    class Animation::NativeIdleResource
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

    class Animation::PreparedNativeIdleSources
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

    class Animation::PreparedNativeIdleSource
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
}
