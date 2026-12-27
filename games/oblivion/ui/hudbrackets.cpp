#include "hudbrackets.hpp"
#include "tilemenu.hpp"

#include <components/nif/controller.hpp>
#include <components/nif/data.hpp>
#include <components/nif/extra.hpp>
#include <components/nif/niffile.hpp>
#include <components/nif/node.hpp>
#include <components/nif/texture.hpp>
#include <components/nifosg/controller.hpp>
#include <components/vfs/manager.hpp>

#include <osg/BoundingBox>

#include <algorithm>
#include <map>
#include <stdexcept>

namespace Oblivion::Ui
{
    struct HudBrackets::Data
    {
        struct Motion
        {
            NifOsg::Vec3Interpolator mTranslation;
            NifOsg::FloatInterpolator mScale;
        };

        struct Track
        {
            float mStart, mStop, mFrequency;
            std::array<Motion, 2> mMotion;
            std::string mSound;
        };

        std::array<Image, 2> mImages;
        Pose mPlanes;
        std::map<std::pair<int, int>, Track> mTracks;
    };

    HudBrackets::HudBrackets(const VFS::Manager& vfs, const TileMenu& hud)
        : mData(std::make_unique<Data>())
    {
        const auto* tile = hud.find("hudmain_brackets");
        if (!tile)
            throw std::runtime_error("Missing HUD bracket tile");
        const VFS::Path::Normalized path("meshes/menus/" + hud.value(*tile, "filename"));
        Nif::NIFFile file(path);
        Nif::Reader(file, nullptr).parse(vfs.get(path));

        std::map<std::string, std::size_t> nodes;
        std::map<std::string, const Nif::NiControllerSequence*> sequences;
        for (const auto& record : file.mRecords)
        {
            if (const auto* sequence = dynamic_cast<const Nif::NiControllerSequence*>(record.get()))
                sequences.emplace(sequence->mName, sequence);
            const auto* quad = dynamic_cast<const Nif::NiGeometry*>(record.get());
            if (!quad || quad->mData.empty() || quad->mParents.empty() || quad->mData->mUVList.empty())
                continue;
            const auto index = nodes.size();
            if (index >= mData->mImages.size() || !nodes.emplace(quad->mParents.front()->mName, index).second)
                throw std::runtime_error("Unexpected HUD bracket geometry");
            auto& image = mData->mImages[index];
            for (const auto& property : quad->mProperties)
                if (!property.empty())
                    if (const auto* layer = dynamic_cast<const Nif::NiTexturingProperty*>(property.getPtr());
                        layer && !layer->mTextures.empty() && !layer->mTextures.front().mSourceTexture.empty())
                        image.mTexture = VFS::Path::Normalized(layer->mTextures.front().mSourceTexture->mFile).value();

            // Each animated parent supplies translation and uniform scale.
            // Keep the local origin of the mesh and the padded DDS subregion.
            osg::BoundingBoxf box, crop;
            const auto local = quad->mTransform.toMatrix();
            for (const auto& vertex : quad->mData->mVertices)
                box.expandBy(vertex * local);
            for (const auto& uv : quad->mData->mUVList.front())
                crop.expandBy(uv.x(), uv.y(), 0);
            if (!box.valid() || !crop.valid() || image.mTexture.empty())
                throw std::runtime_error("Incomplete HUD bracket plane");
            mData->mPlanes[index] = { box.xMin(), -box.zMax(), box.xMax() - box.xMin(), box.zMax() - box.zMin() };
            image.mCrop = { crop.xMin(), crop.yMin(), crop.xMax() - crop.xMin(), crop.yMax() - crop.yMin() };
        }
        if (nodes.size() != mData->mImages.size())
            throw std::runtime_error("Missing HUD bracket geometry");

        for (int from = 1; from <= 4; ++from)
        {
            for (int to = 1; to <= 4; ++to)
            {
                if (from == to)
                    continue;
                const auto name = hud.value(*tile, "_animation_" + std::to_string(10 * from + to));
                const auto& sequence = *sequences.at(name);
                auto& track = mData->mTracks[{ from, to }];
                track.mStart = sequence.mStartTime;
                track.mStop = sequence.mStopTime;
                track.mFrequency = sequence.mFrequency;
                if (track.mStop < track.mStart)
                    throw std::runtime_error("Reversed HUD bracket timeline");
                std::array<bool, 2> bound{};
                for (const auto& binding : sequence.mControlledBlocks)
                {
                    const auto node = nodes.find(binding.mNodeName);
                    if (node == nodes.end() || binding.mInterpolator.empty())
                        continue;
                    const auto* keys = dynamic_cast<const Nif::NiTransformInterpolator*>(binding.mInterpolator.getPtr());
                    if (!keys || keys->mData.empty())
                        continue;
                    auto& motion = track.mMotion[node->second];
                    motion.mTranslation = { keys->mData->mTranslations, keys->mDefaultValue.mTranslation };
                    motion.mScale = { keys->mData->mScales, keys->mDefaultValue.mScale };
                    bound[node->second] = true;
                }
                if (!bound[0] || !bound[1])
                    throw std::runtime_error("Missing HUD bracket track " + name);
                if (!sequence.mTextKeys.empty())
                    if (const auto* keys = dynamic_cast<const Nif::NiTextKeyExtraData*>(sequence.mTextKeys.getPtr()))
                        for (const auto& key : keys->mList)
                            if (key.mText.starts_with("Sound: "))
                                track.mSound = "UI" + key.mText.substr(7);
            }
        }
    }

    HudBrackets::~HudBrackets() = default;

    const std::array<HudBrackets::Image, 2>& HudBrackets::images() const
    {
        return mData->mImages;
    }

    std::string_view HudBrackets::sound(int from, int to) const
    {
        return mData->mTracks.at({ from, to }).mSound;
    }

    HudBrackets::Pose HudBrackets::sample(int from, int to, float elapsed) const
    {
        const auto& track = mData->mTracks.at({ from, to });
        const auto time = std::clamp(track.mStart + elapsed * track.mFrequency, track.mStart, track.mStop);
        Pose result = mData->mPlanes;
        for (std::size_t i = 0; i < result.size(); ++i)
        {
            const auto& motion = track.mMotion[i];
            const auto position = motion.mTranslation.interpKey(time);
            const auto scale = motion.mScale.interpKey(time);
            auto& box = result[i];
            box.mLeft = position.x() + box.mLeft * scale;
            box.mTop = -position.z() + box.mTop * scale;
            box.mWidth *= scale;
            box.mHeight *= scale;
        }
        return result;
    }
}
