#ifndef OPENMW_MWWORLD_PROJECTILEMANAGER_H
#define OPENMW_MWWORLD_PROJECTILEMANAGER_H

#include <array>
#include <stdexcept>
#include <string>
#include <functional>
#include <map>
#include <components/esm3/projectilestate.hpp>

#include <osg/PositionAttitudeTransform>
#include <osg/ref_ptr>

#include <components/esm3/effectlist.hpp>
#include <components/vfs/pathutil.hpp>

#include "../mwbase/soundmanager.hpp"

#include "ptr.hpp"

namespace MWPhysics
{
    class PhysicsSystem;
}

namespace Loading
{
    class Listener;
}

namespace osg
{
    class Group;
    class Quat;
}

namespace Resource
{
    class ResourceSystem;
}

namespace MWRender
{
    class EffectAnimationTime;
    class RenderingManager;
}

namespace MWWorld
{
    class ESMStore;

    class ProjectileManager
    {
    public:
        ProjectileManager(osg::Group* parent, Resource::ResourceSystem* resourceSystem,
            MWRender::RenderingManager* rendering, MWPhysics::PhysicsSystem* physics);

        /// If caster is an actor, the actor's facing orientation is used. Otherwise fallbackDirection is used.
        void launchMagicBolt(const ESM::RefId& spellId, const MWWorld::Ptr& caster, const osg::Vec3f& fallbackDirection,
            ESM::RefNum item);

        void launchProjectile(const MWWorld::Ptr& actor, const MWWorld::ConstPtr& projectile, const osg::Vec3f& pos,
            const osg::Quat& orient, const MWWorld::Ptr& bow, float speed, float attackStrength, float attackWindUp);

        void updateCasters();

        void update(float dt);

        void processHits();
        // External simulations own flight and persistence. Keep only the
        // disposable scene nodes here so clear() also removes these views.
        enum class Layer { Magic, Physical };
        struct Visual
        {
            osg::ref_ptr<osg::PositionAttitudeTransform> mNode;
            std::shared_ptr<MWRender::EffectAnimationTime> mClock;
        };
        static osg::Quat flightOrientation(const osg::Vec3f& velocity);
        Visual createEffect(VFS::Path::NormalizedView model, const osg::Vec3f& position,
            const osg::Quat& orientation, const osg::Vec4& color);

        template<class Flights, class Create, class Update>
        void syncVisuals(Layer layer, const Flights& flights, Create create, Update update)
        {
            auto& views = mVisuals[static_cast<size_t>(layer)];
            for (auto it = views.begin(); it != views.end();)
            {
                if (flights.contains(it->first))
                    ++it;
                else
                {
                    mParent->removeChild(it->second.mNode);
                    it = views.erase(it);
                }
            }
            for (const auto& [id, flight] : flights)
            {
                auto it = views.find(id);
                if (it == views.end())
                {
                    // Retain the node before publishing it to the scene.
                    it = views.emplace(id, create(*mResourceSystem, flight)).first;
                    if (!mParent->addChild(it->second.mNode))
                    {
                        views.erase(it);
                        throw std::runtime_error("projectile scene publication rejected");
                    }
                }
                update(it->second, *mResourceSystem, flight);
            }
        }

        /// Removes all current projectiles. Should be called when switching to a new worldspace.
        void clear();

        void write(ESM::ESMWriter& writer, Loading::Listener& progress) const;
        bool readRecord(ESM::ESMReader& reader, uint32_t type);
        std::function<bool()> prepareRead(const std::vector<ESM::ProjectileState>& projectiles,
            const std::vector<ESM::MagicBoltState>& bolts, const ESMStore& content, const ESMStore& incoming);
        size_t countSavedGameRecords() const;
        void saveLoaded(const ESM::ESMReader& reader);

    private:
        osg::ref_ptr<osg::Group> mParent;
        Resource::ResourceSystem* mResourceSystem;
        MWRender::RenderingManager* mRendering;
        MWPhysics::PhysicsSystem* mPhysics;
        float mCleanupTimer;
        const std::shared_ptr<const char> mRestoreIdentity = std::make_shared<const char>();
        std::uint64_t mRestoreGeneration = 0;

        struct State
        {
            osg::ref_ptr<osg::PositionAttitudeTransform> mNode;
            std::shared_ptr<MWRender::EffectAnimationTime> mEffectAnimationTime;

            ESM::RefNum mCaster;
            MWWorld::Ptr mCasterHandle;

            MWWorld::Ptr getCaster();

            // MW-ids of a magic projectile
            std::vector<ESM::RefId> mIdMagic;

            // MW-id of an arrow projectile
            ESM::RefId mIdArrow;

            int mProjectileId;
            bool mToDelete;
        };

        struct MagicBoltState : public State
        {
            ESM::RefId mSpellId;

            // Name of item to display as effect source in magic menu (in case we casted an enchantment)
            std::string mSourceName;

            ESM::EffectList mEffects;

            float mSpeed;
            // Refnum of the casting item
            ESM::RefNum mItem;

            std::vector<MWBase::Sound*> mSounds;
            std::vector<std::function<MWBase::Sound*()>> mPreparedSounds;
            std::set<ESM::RefId> mSoundIds;
        };

        struct ProjectileState : public State
        {
            // RefID of the bow or crossbow the actor was using when this projectile was fired (may be empty)
            ESM::RefId mBowId;

            osg::Vec3f mVelocity;
            float mAttackStrength;
            float mAttackWindUp;
        };

        std::vector<MagicBoltState> mMagicBolts;
        std::array<std::map<std::uint64_t, Visual>, 2> mVisuals;
        std::vector<ProjectileState> mProjectiles;

        void cleanupProjectile(ProjectileState& state);
        void cleanupMagicBolt(MagicBoltState& state);
        void periodicCleanup(float dt);

        void moveProjectiles(float dt);
        void moveMagicBolts(float dt);

        void createModel(State& state, VFS::Path::NormalizedView model, const osg::Vec3f& pos, const osg::Quat& orient,
            bool rotate, bool createLight, osg::Vec4 lightDiffuseColor, VFS::Path::NormalizedView texture = {}, bool publishScene = true,
            const ESMStore* content = nullptr, const ESMStore* incoming = nullptr);
        void update(State& state, float duration);

        void operator=(const ProjectileManager&);
        ProjectileManager(const ProjectileManager&);
    };

}

#endif
