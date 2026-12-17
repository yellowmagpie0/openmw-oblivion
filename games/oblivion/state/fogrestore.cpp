#include "fogrestore.hpp"

#include <cmath>
#include <cstring>
#include <limits>
#include <stdexcept>

#include <osgDB/ReadFile>

#include <components/debug/debuglog.hpp>
#include <components/files/memorystream.hpp>
#include <components/misc/constants.hpp>

namespace ESM4
{
    ESM::FogState prepareFogState(const ESM::FogState& state, bool interior)
    {
        if (interior)
        {
            for (float value : {state.mNorthMarkerAngle, state.mBounds.mMinX, state.mBounds.mMinY,
                     state.mBounds.mMaxX, state.mBounds.mMaxY, state.mCenterX, state.mCenterY})
                if (!std::isfinite(value))
                    throw std::runtime_error("Saved local-map fog has a nonfinite interior value");
            // Local-map coordinates and segment counts are represented by int.
            // Compute in double so finite float subtraction cannot overflow first.
            const auto fitsGrid = [](double value) {
                const double index = std::ceil(value / Constants::CellSizeInUnits);
                return index >= std::numeric_limits<int>::min() && index <= std::numeric_limits<int>::max();
            };
            const double width = double(state.mBounds.mMaxX) - state.mBounds.mMinX;
            const double height = double(state.mBounds.mMaxY) - state.mBounds.mMinY;
            if (width < 0 || height < 0 || !fitsGrid(width) || !fitsGrid(height))
                throw std::runtime_error("Saved local-map fog has unrepresentable interior bounds");
            for (float value : {state.mBounds.mMinX, state.mBounds.mMinY, state.mBounds.mMaxX,
                     state.mBounds.mMaxY, state.mCenterX, state.mCenterY})
                if (!fitsGrid(value))
                    throw std::runtime_error("Saved local-map fog has unrepresentable interior bounds");
        }
        ESM::FogState result = state;
        for (auto& texture : result.mFogTextures)
        {
            texture.mPrepared = true;
            texture.mPreparedImage = nullptr;
            if (texture.mImageData.empty()) continue;
            // Bound recognized PNG dimensions before the codec allocates pixels.
            static constexpr unsigned char signature[]{137, 80, 78, 71, 13, 10, 26, 10};
            const auto& data = texture.mImageData;
            // The first chunk starts with its length and type, followed by two big-endian dimensions.
            static constexpr char header[] = "IHDR";
            constexpr auto typeOffset = sizeof(signature) + sizeof(std::uint32_t);
            constexpr auto typeSize = sizeof(header) - 1;
            constexpr auto widthOffset = typeOffset + typeSize;
            constexpr auto heightOffset = widthOffset + sizeof(std::uint32_t);
            if (data.size() >= heightOffset + sizeof(std::uint32_t)
                && std::memcmp(data.data(), signature, sizeof(signature)) == 0
                && std::memcmp(data.data() + typeOffset, header, typeSize) == 0)
            {
                const auto dimension = [&](std::size_t offset) {
                    std::uint32_t value = 0;
                    for (std::size_t i = offset; i != offset + sizeof(value); ++i)
                        value = (value << 8) | static_cast<unsigned char>(data[i]);
                    return value;
                };
                if (dimension(widthOffset) != ESM::FogTexture::Resolution
                    || dimension(heightOffset) != ESM::FogTexture::Resolution)
                    throw std::runtime_error("Saved local-map fog image must be 32x32 RGBA unsigned bytes");
            }
            auto* codec = osgDB::Registry::instance()->getReaderWriterForExtension("png");
            if (!codec)
                throw std::runtime_error("Local-map fog PNG decoder is unavailable");
            Files::IMemStream stream(texture.mImageData.data(), texture.mImageData.size());
            auto decoded = codec->readImage(stream);
            if (!decoded.success() || !decoded.getImage())
            {
                // Existing local-map restoration skips unreadable optional fog images.
                Log(Debug::Warning) << "Skipping unreadable saved local-map fog: " << decoded.message();
                continue;
            }
            if (!ESM::isUsableFogImage(*decoded.getImage()))
                throw std::runtime_error("Saved local-map fog image must be 32x32 RGBA unsigned bytes");
            texture.mPreparedImage = decoded.getImage();
            texture.mPreparedImage->flipVertical();
        }
        return result;
    }
}
