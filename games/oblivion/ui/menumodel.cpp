#include "menumodel.hpp"

#include "tilemenu.hpp"

#include <components/nif/controller.hpp>
#include <components/nif/data.hpp>
#include <components/nif/niffile.hpp>
#include <components/nif/node.hpp>
#include <components/nif/texture.hpp>
#include <components/nifosg/controller.hpp>
#include <components/vfs/manager.hpp>

#include <algorithm>
#include <cmath>
#include <map>
#include <stdexcept>

namespace Oblivion::Ui
{
    struct MenuModel::Data
    {
        struct Motion
        {
            NifOsg::Vec3Interpolator mPosition;
            NifOsg::FloatInterpolator mRotateY, mRotateZ;
        };

        struct Clip
        {
            float mStart, mStop, mRate;
            std::map<std::string, Motion, std::less<>> mNodes;
        };

        std::map<std::string, std::string, std::less<>> mTextures;
        std::map<unsigned, Clip> mClips;
    };

    MenuModel::MenuModel(const VFS::Manager& vfs, const TileMenu& menu, std::string_view tileName,
        std::string_view replacement)
        : mData(std::make_unique<Data>())
    {
        const auto* tile = menu.find(tileName);
        if (!tile)
            throw std::runtime_error("Missing menu model tile " + std::string(tileName));
        const auto filename = replacement.empty() ? menu.value(*tile, "filename") : std::string(replacement);
        const VFS::Path::Normalized path("meshes/menus/" + filename);
        Nif::NIFFile file(path);
        Nif::Reader(file, nullptr).parse(vfs.get(path));

        std::map<std::string, const Nif::NiControllerSequence*> sequences;
        for (const auto& record : file.mRecords)
        {
            if (const auto* sequence = dynamic_cast<const Nif::NiControllerSequence*>(record.get()))
                sequences.emplace(sequence->mName, sequence);
            const auto* layer = dynamic_cast<const Nif::NiGeometry*>(record.get());
            if (!layer)
                continue;
            for (const auto& property : layer->mProperties)
            {
                if (property.empty())
                    continue;
                const auto* mapping = dynamic_cast<const Nif::NiTexturingProperty*>(property.getPtr());
                if (!mapping || mapping->mTextures.empty() || mapping->mTextures.front().mSourceTexture.empty())
                    continue;
                const auto& source = mapping->mTextures.front().mSourceTexture->mFile;
                // The exporter names the first mesh of node "pickB" "pickB:0".
                mData->mTextures.emplace(layer->mName.substr(0, layer->mName.find(':')),
                    VFS::Path::Normalized(source).value());
            }
        }

        for (unsigned i = 1; i <= sequences.size(); ++i)
        {
            const auto name = menu.value(*tile, "_animation_" + std::to_string(i));
            const auto it = sequences.find(name);
            if (it == sequences.end())
                continue;
            const auto& sequence = *it->second;
            if (!(sequence.mStopTime > sequence.mStartTime) || !(sequence.mFrequency > 0))
                throw std::runtime_error("Invalid menu timeline in " + filename);
            auto& clip = mData->mClips[i];
            clip.mStart = sequence.mStartTime;
            clip.mStop = sequence.mStopTime;
            clip.mRate = sequence.mFrequency;
            for (const auto& binding : sequence.mControlledBlocks)
            {
                if (binding.mInterpolator.empty())
                    continue;
                const auto* keys = dynamic_cast<const Nif::NiTransformInterpolator*>(binding.mInterpolator.getPtr());
                if (!keys || keys->mData.empty())
                    continue;
                auto& motion = clip.mNodes[binding.mNodeName];
                motion.mPosition = { keys->mData->mTranslations, osg::Vec3f() };
                motion.mRotateY = { keys->mData->mYRotations, 0.f };
                motion.mRotateZ = { keys->mData->mZRotations, 0.f };
            }
        }
    }

    MenuModel::~MenuModel() = default;

    const std::string& MenuModel::texture(std::string_view node) const
    {
        const auto it = mData->mTextures.find(node);
        if (it == mData->mTextures.end())
            throw std::runtime_error("Missing menu texture for " + std::string(node));
        return it->second;
    }

    float MenuModel::duration(unsigned animation) const
    {
        const auto& clip = mData->mClips.at(animation);
        return (clip.mStop - clip.mStart) / clip.mRate;
    }

    MenuModel::Pose MenuModel::sample(unsigned animation, std::string_view node, float seconds) const
    {
        const auto& clip = mData->mClips.at(animation);
        const auto it = clip.mNodes.find(node);
        if (it == clip.mNodes.end())
            throw std::runtime_error("Missing menu motion for " + std::string(node));
        const auto& motion = it->second;
        const auto t = std::clamp(clip.mStart + seconds * clip.mRate, clip.mStart, clip.mStop);
        const auto offset = motion.mPosition.interpKey(t) - motion.mPosition.interpKey(clip.mStart);
        return { offset.x(), offset.y(), motion.mRotateY.interpKey(t), motion.mRotateZ.interpKey(t) };
    }
}
