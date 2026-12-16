#ifndef OPENMW_MWRENDER_GROUNDCOVER_H
#define OPENMW_MWRENDER_GROUNDCOVER_H

#include <atomic>

#include <components/esm3/loadcell.hpp>
#include <components/resource/scenemanager.hpp>
#include <components/terrain/quadtreeworld.hpp>
#include <components/vfs/pathutil.hpp>

namespace MWWorld
{
    class ESMStore;
    class GroundcoverStore;
}
namespace osg
{
    class Program;
}

namespace MWRender
{
    class TerrainStorage;
    struct GrassSampler;

    typedef std::tuple<osg::Vec2f, float> GroundcoverChunkId; // Center, Size
    class Groundcover : public Resource::GenericResourceManager<GroundcoverChunkId>,
                        public Terrain::QuadTreeWorld::ChunkManager
    {
    public:
        Groundcover(Resource::SceneManager* sceneManager, float density, float viewDistance,
            const MWWorld::GroundcoverStore& store, TerrainStorage* terrainStorage = nullptr,
            ESM::RefId worldspace = ESM::RefId(), const GrassSampler* sampler = nullptr);
        ~Groundcover();

        osg::ref_ptr<osg::Node> getChunk(float size, const osg::Vec2f& center, unsigned char lod, unsigned int lodFlags,
            bool activeGrid, const osg::Vec3f& viewPoint, bool compile) override;

        unsigned int getNodeMask() override;

        void reportStats(unsigned int frameNumber, osg::Stats* stats) const override;

        struct GroundcoverEntry
        {
            ESM::Position mPos;
            float mScale;
            float mWidthScale;
            osg::Vec3f mGroundNormal;
            float mBrightness = 1.f;

            GroundcoverEntry(const ESM::CellRef& ref)
                : mPos(ref.mPos)
                , mScale(ref.mScale)
                , mWidthScale(ref.mScale)
            {
            }

            GroundcoverEntry(const ESM::Position& pos, float scale)
                : mPos(pos)
                , mScale(scale)
                , mWidthScale(scale)
            {
            }
        };

        using InstanceMap = std::map<VFS::Path::Normalized, std::vector<GroundcoverEntry>, std::less<>>;

    private:
        Resource::SceneManager* mSceneManager;
        float mDensity;
        osg::ref_ptr<osg::StateSet> mStateset;
        osg::ref_ptr<osg::Program> mProgramTemplate;
        const MWWorld::GroundcoverStore& mGroundcoverStore;
        TerrainStorage* mTerrainStorage;
        ESM::RefId mWorldspace;
        const GrassSampler* mSampler;
        std::atomic_bool mLoggedNativeInstances{ false };

        osg::ref_ptr<osg::Node> createChunk(InstanceMap& instances, const osg::Vec2f& center, float rangeFactor);
        void collectInstances(InstanceMap& instances, float size, const osg::Vec2f& center);
    };

    struct GrassSampler
    {
        void (*mStart)(const ESM::RefId& worldspace, float density);
        void (*mCollect)(Groundcover::InstanceMap& farInstances, Groundcover::InstanceMap& nearInstances,
            float size, const osg::Vec2f& center, TerrainStorage* terrain, const ESM::RefId& worldspace,
            float density, std::atomic_bool& logged);
    };
}

#endif
