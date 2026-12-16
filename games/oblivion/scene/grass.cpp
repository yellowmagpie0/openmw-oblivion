#include "grass.hpp"
#include "groundcoverplacement.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwrender/groundcover.hpp>
#include <apps/openmw/mwrender/terrainstorage.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwworld/worldspaceutils.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm4/loadgras.hpp>
#include <components/esm4/loadltex.hpp>
#include <components/esm4/loadwrld.hpp>
#include <components/misc/resourcehelpers.hpp>

#include <numbers>

namespace MWRender
{
    namespace
    {
        std::uint32_t mix(std::uint32_t value)
        {
            value ^= value >> 16;
            value *= 0x7feb352du;
            value ^= value >> 15;
            value *= 0x846ca68bu;
            value ^= value >> 16;
            return value;
        }

        float randomUnit(std::uint32_t seed)
        {
            return static_cast<float>(mix(seed) & 0x00ffffffu) / static_cast<float>(0x01000000u);
        }

        // Sample one of the four neighboring paint vertices with bilinear probabilities.
        // The cumulative weights use the same base remainder as the terrain blendmaps.
        class GrassTextureSampler
        {
            static constexpr int sSide = ESM4::Land::sVertsPerSide / 2 + 1;
            struct Layer
            {
                ESM::FormId mTexture;
                std::array<float, sSide * sSide> mCumulative{};
            };
            ESM::FormId mBase;
            std::vector<Layer> mLayers;

        public:
            explicit GrassTextureSampler(const ESM4::Land::Texture& texture)
                : mBase(ESM::FormId::fromUint32(texture.base.formId))
            {
                mLayers.reserve(texture.layers.size());
                for (const auto& paint : texture.layers)
                {
                    auto& layer = mLayers.emplace_back();
                    layer.mTexture = ESM::FormId::fromUint32(paint.texture.formId);
                    for (const auto& entry : paint.data)
                        if (entry.position < layer.mCumulative.size())
                            layer.mCumulative[entry.position] = std::clamp(entry.opacity, 0.f, 1.f);
                    if (mLayers.size() > 1)
                    {
                        const auto& previous = mLayers[mLayers.size() - 2];
                        for (std::size_t i = 0; i < layer.mCumulative.size(); ++i)
                            layer.mCumulative[i] += previous.mCumulative[i];
                    }
                }
            }

            ESM::FormId sample(float x, float y, std::uint32_t seed) const
            {
                if (mLayers.empty())
                    return mBase;
                const int vx = std::min(sSide - 1, static_cast<int>(x * (sSide - 1) + randomUnit(seed)));
                const int vy = std::min(sSide - 1, static_cast<int>(y * (sSide - 1) + randomUnit(seed + 1)));
                const int index = vy * sSide + vx;
                const float roll = randomUnit(seed + 2) * std::max(1.f, mLayers.back().mCumulative[index]);
                for (const auto& layer : mLayers)
                    if (roll < layer.mCumulative[index])
                        return layer.mTexture;
                return mBase;
            }
        };

        struct GrassPalette
        {
            struct Species
            {
                const ESM4::Grass* mGrass;
                VFS::Path::Normalized mModel;
                float mCumulative;
            };
            std::vector<Species> mSpecies;

            GrassPalette(const MWWorld::ESMStore& store, ESM::FormId textureId)
            {
                const auto* texture = store.get<ESM4::LandTexture>().search(textureId);
                if (!texture)
                    return;
                float total = 0.f;
                for (const auto id : texture->mGrass)
                {
                    const auto* grass = store.get<ESM4::Grass>().search(id);
                    if (!grass || grass->mModel.empty() || !grass->mData.density)
                        continue;
                    total += std::min<int>(grass->mData.density, 100);
                    mSpecies.push_back(
                        { grass, Misc::ResourceHelpers::correctMeshPath(grass->mModel.getNormalized()), total });
                }
            }

            const Species* select(float roll) const
            {
                if (mSpecies.empty())
                    return nullptr;
                roll *= std::max(100.f, mSpecies.back().mCumulative);
                for (const auto& species : mSpecies)
                    if (roll < species.mCumulative)
                        return &species;
                return nullptr;
            }
        };
    }

    static void logGrass(const ESM::RefId& worldspace, float density)
    {
        const MWWorld::ESMStore& esmStore = *MWBase::Environment::get().getESMStore();
        Log(Debug::Info) << "M9 native groundcover enabled for " << worldspace.toDebugString() << " with "
                         << esmStore.get<ESM4::Grass>().getSize() << " GRAS records at density " << density;
    }

    static void sampleGrass(Groundcover::InstanceMap& farInstances, Groundcover::InstanceMap& nearInstances,
        float size, const osg::Vec2f& center, TerrainStorage* terrain, const ESM::RefId& worldspace,
        float density, std::atomic_bool& logged)
    {
        if (terrain == nullptr)
            return;

        constexpr float cellSize = ESM4::Land::sRealSize;
        // Oblivion_default.ini uses iMinGrassSize=80. Fit the lattice exactly to cell edges.
        static constexpr int samplesPerSide = ESM4::Land::sRealSize / 80;
        constexpr float spacing = cellSize / samplesPerSide;
        const MWWorld::ESMStore& store = *MWBase::Environment::get().getESMStore();
        const auto& worlds = store.get<ESM4::World>();
        const auto* waterWorld = MWWorld::getWorldspaceFeature(worlds, worldspace, ESM4::World::UseFlag_Water);
        const float waterHeight = waterWorld ? waterWorld->mWaterLevel : std::numeric_limits<float>::lowest();
        std::map<ESM::FormId, GrassPalette> palettes;
        const osg::Vec2f minBound = center - osg::Vec2f(size / 2.f, size / 2.f);
        const osg::Vec2f maxBound = center + osg::Vec2f(size / 2.f, size / 2.f);
        const int minCellX = static_cast<int>(std::floor(minBound.x()));
        const int minCellY = static_cast<int>(std::floor(minBound.y()));
        const int maxCellX = static_cast<int>(std::ceil(maxBound.x()));
        const int maxCellY = static_cast<int>(std::ceil(maxBound.y()));

        for (int cellX = minCellX; cellX < maxCellX; ++cellX)
        {
            for (int cellY = minCellY; cellY < maxCellY; ++cellY)
            {
                const auto land = terrain->getLand({ cellX, cellY, worldspace });
                const auto* data = land ? land->getData(ESM4::Land::LAND_VHGT) : nullptr;
                if (!data)
                    continue;

                std::array<std::optional<GrassTextureSampler>, 4> quadrants;
                const auto first
                    = [](float edge) { return std::max(0, static_cast<int>(std::floor(edge * samplesPerSide))); };
                const auto last = [](float edge) {
                    return std::min(samplesPerSide, static_cast<int>(std::ceil(edge * samplesPerSide)));
                };
                const int endX = last(maxBound.x() - cellX);
                const int endY = last(maxBound.y() - cellY);
                for (int y = first(minBound.y() - cellY); y < endY; ++y)
                {
                    for (int x = first(minBound.x() - cellX); x < endX; ++x)
                    {
                        const std::uint32_t seed = mix(static_cast<std::uint32_t>(cellX) * 0x8da6b343u
                            ^ static_cast<std::uint32_t>(cellY) * 0xd8163841u
                            ^ static_cast<std::uint32_t>(y * samplesPerSide + x));
                        if (randomUnit(seed) >= density)
                            continue;
                        const float centerX = (x + 0.5f) / samplesPerSide;
                        const float centerY = (y + 0.5f) / samplesPerSide;
                        const int qx = centerX >= 0.5f;
                        const int qy = centerY >= 0.5f;
                        const int quadrant = qy * 2 + qx;
                        auto& sampler = quadrants[quadrant];
                        if (!sampler)
                            sampler.emplace(data->getEsm4Texture(quadrant));
                        const auto texture = sampler->sample(centerX * 2 - qx, centerY * 2 - qy, seed + 1);
                        const auto& palette = palettes.try_emplace(texture, store, texture).first->second;
                        const auto* species = palette.select(randomUnit(seed + 4));
                        if (!species)
                            continue;

                        const auto& traits = species->mGrass->mData;
                        const float jitter = std::clamp(traits.positionRange, 0.f, spacing * 0.5f) / cellSize;
                        const float localX = centerX + (randomUnit(seed + 6) * 2.f - 1.f) * jitter;
                        const float localY = centerY + (randomUnit(seed + 7) * 2.f - 1.f) * jitter;
                        if (localX < minBound.x() - cellX || localX >= maxBound.x() - cellX
                            || localY < minBound.y() - cellY || localY >= maxBound.y() - cellY)
                            continue;

                        const auto [height, normal] = sampleGrassSurface(data->getHeights(), localX, localY);
                        if (!acceptsGrassWaterDistance(
                                traits.waterDistApplication, traits.distanceFromWater, height - waterHeight))
                            continue;
                        const float slope = osg::RadiansToDegrees(std::acos(std::clamp(normal.z(), 0.f, 1.f)));
                        if (slope < traits.minSlope || slope > traits.maxSlope)
                            continue;

                        ESM::Position position;
                        position.pos[0] = (cellX + localX) * cellSize;
                        position.pos[1] = (cellY + localY) * cellSize;
                        position.pos[2] = height;
                        if (traits.flags & 0x04)
                        {
                            // The shader applies pitch and roll after the random heading.
                            position.rot[0] = std::asin(std::clamp(normal.y(), -1.f, 1.f));
                            position.rot[1] = -std::atan2(normal.x(), normal.z());
                        }
                        position.rot[2] = randomUnit(seed + 8) * 2.f * std::numbers::pi_v<float>;
                        const float scale
                            = 1.f + (randomUnit(seed + 9) * 2.f - 1.f) * std::clamp(traits.heightRange, 0.f, 1.f);
                        // A stable quarter of the cover extends to the configured horizon.
                        auto& instances = randomUnit(seed + 10) < 0.25f ? farInstances : nearInstances;
                        auto& entry = instances[species->mModel].emplace_back(position, scale);
                        entry.mWidthScale = (traits.flags & 0x02) ? scale : 1.f;
                        entry.mGroundNormal = (traits.flags & 0x01) ? osg::Vec3f() : normal;
                        entry.mBrightness = 1.f - randomUnit(seed + 11) * std::clamp(traits.colorRange, 0.f, 1.f);
                    }
                }
            }
        }
        if (!logged.load(std::memory_order_relaxed))
        {
            std::size_t instanceCount = 0;
            for (const auto& [_, entries] : farInstances)
                instanceCount += entries.size();
            for (const auto& [_, entries] : nearInstances)
                instanceCount += entries.size();
            if (instanceCount != 0 && !logged.exchange(true))
            {
                Log(Debug::Info) << "M9 native groundcover populated a terrain chunk with " << instanceCount
                                 << " GRAS instances";
            }
        }
    }

    const GrassSampler& grassSampler()
    {
        static constexpr GrassSampler sampler{ &logGrass, &sampleGrass };
        return sampler;
    }
}
