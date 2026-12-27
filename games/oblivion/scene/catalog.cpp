#include <apps/openmw/mwrender/animation.hpp>
#include <apps/openmw/mwworld/ptr.hpp>

#include <games/oblivion/rules/physicalcombat.hpp>
#include <components/resource/keyframemanager.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/sceneutil/keyframe.hpp>
#include <components/vfs/manager.hpp>
#include <components/vfs/recursivedirectoryiterator.hpp>

#include <algorithm>
#include <stdexcept>

namespace MWRender
{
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

        // The horse files animate two skeletons. The horse binds Bip02
        // and the third-person rider binds the Bip01 tracks in the same KF.
        // Keep these aliases separate from the character's own locomotion.
        if (directory.value() == "meshes/characters/_male")
        {
            static constexpr std::pair<std::string_view, std::string_view> gaits[]{
                { "idle", "idle" }, { "walkforward", "forward" }, { "runforward", "fastforward" },
                { "walkback", "backward" }, { "turnleft", "turnleft" }, { "turnright", "turnright" },
                { "swimidle", "swimidle" }, { "swimwalkforward", "swimforward" },
                { "swimwalkback", "swimbackward" }, { "swimturnleft", "swimturnleft" },
                { "swimturnright", "swimturnright" }, { "jumpstart", "jumpstart" },
                { "jumploop", "jumploop" }, { "jumpland", "jumpland" },
            };
            for (const auto& [gait, file] : gaits)
            {
                const VFS::Path::Normalized path("meshes/creatures/horse/" + std::string(file) + ".kf");
                if (mResourceSystem->getVFS()->exists(path))
                    add("rider_" + std::string(gait), path, std::string(file));
            }
        }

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
}
