#include "projectiles.hpp"
#include "attachments.hpp"

#include <apps/openmw/mwworld/projectilemanager.hpp>
#include <apps/openmw/mwrender/animation.hpp>
#include <apps/openmw/mwrender/vismask.hpp>
#include <games/oblivion/rules/magiccaster.hpp>
#include <games/oblivion/rules/projectilerules.hpp>
#include <components/misc/resourcehelpers.hpp>
#include <components/resource/keyframemanager.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/resource/scenemanager.hpp>
#include <components/sceneutil/keyframe.hpp>

namespace
{
    float oblivionProjectileAnimationTime(Resource::ResourceSystem& resources,
        const ESM4::MagicProjectileState& projectile)
    {
        const osg::Vec3f velocity(projectile.mVelocity[0], projectile.mVelocity[1], projectile.mVelocity[2]);
        const float age = projectile.mDistance / velocity.length();
        const auto model = Misc::ResourceHelpers::correctMeshPath(VFS::Path::Normalized(projectile.mModel));
        const auto frames = resources.getKeyframeManager()->get(model);
        const SceneUtil::ControllerSequenceMetadata* flight = nullptr;
        for (const auto& sequence : frames->mControllerSequences)
            if (sequence.mGroup == "specialidle_projectile")
            {
                if (flight) throw std::runtime_error("ambiguous native projectile animation");
                flight = &sequence;
            }
        if (!flight) return age; // Legacy assets without named effect phases.
        const float duration = flight->mStopTime - flight->mStartTime;
        const float span = flight->mTimelineStop - flight->mTimelineStart;
        if (!std::isfinite(duration) || duration <= 0 || !std::isfinite(span) || span <= 0
            || !std::isfinite(flight->mFrequency) || flight->mFrequency <= 0)
            throw std::runtime_error("invalid native projectile animation timing");
        float time = age * flight->mFrequency;
        if (flight->mCycleType == 0) time = std::fmod(time, duration);
        else if (flight->mCycleType == 1)
        {
            time = std::fmod(time, 2 * duration);
            if (time > duration) time = 2 * duration - time;
        }
        else if (flight->mCycleType == 2) time = std::min(time, duration);
        else throw std::runtime_error("unsupported native projectile animation cycle");
        return flight->mTimelineStart + time * span / duration;
    }

    osg::Vec3f vectorOf(const auto& v) { return { v[0], v[1], v[2] }; }
}

namespace Oblivion
{
    using MWWorld::ProjectileManager;

    void syncMagic(ProjectileManager& manager, const std::map<std::uint64_t, ESM4::MagicProjectileState>& flights)
    {
        manager.syncVisuals(ProjectileManager::Layer::Magic, flights,
            [&manager](Resource::ResourceSystem&, const auto& flight) {
                const auto color = flight.mEffectCode == ESM::fourCC("SHDG")
                    ? osg::Vec4(.6f, .7f, 1.f, 1.f) : osg::Vec4(1.f, .4f, .1f, 1.f);
                return manager.createEffect(Misc::ResourceHelpers::correctMeshPath(VFS::Path::Normalized(flight.mModel)),
                    vectorOf(flight.mPosition), ProjectileManager::flightOrientation(vectorOf(flight.mVelocity)), color);
            },
            [](ProjectileManager::Visual& view, Resource::ResourceSystem& resources, const auto& flight) {
                view.mNode->setPosition(vectorOf(flight.mPosition));
                view.mNode->setAttitude(ProjectileManager::flightOrientation(vectorOf(flight.mVelocity)));
                // Select the flight sequence and recover its phase from saved distance.
                view.mClock->resetTime(oblivionProjectileAnimationTime(resources, flight));
            });
    }

    void syncArrows(ProjectileManager& manager, const std::map<std::uint64_t, ESM4::ArrowProjectileState>& flights)
    {
        manager.syncVisuals(ProjectileManager::Layer::Physical, flights,
            [](Resource::ResourceSystem& resources, const auto& arrow) {
                auto* scene = resources.getSceneManager();
                const auto model = scene->getTemplate(VFS::Path::Normalized(arrow.mModel));
                const auto geometry = MWRender::cloneOblivionArrowGeometry(*model, *scene);
                if (!geometry) throw std::runtime_error("native flight model has no Arrow:0");
                ProjectileManager::Visual view;
                view.mNode = new osg::PositionAttitudeTransform;
                view.mNode->setNodeMask(MWRender::Mask_Effect);
                view.mNode->addChild(geometry);
                return view;
            },
            [](ProjectileManager::Visual& view, Resource::ResourceSystem&, const auto& arrow) {
                view.mNode->setPosition(vectorOf(arrow.mPosition));
                const auto velocity = vectorOf(arrow.mVelocity);
                if (velocity.length2() > 0)
                    view.mNode->setAttitude(ProjectileManager::flightOrientation(velocity));
            });
    }
}
