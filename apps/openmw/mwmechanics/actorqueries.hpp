#pragma once

#include "actors.hpp"
#include "actorutil.hpp"
#include "creaturestats.hpp"
#include "../mwbase/environment.hpp"
#include "../mwbase/mechanicsmanager.hpp"
#include "../mwbase/world.hpp"
#include "../mwworld/class.hpp"

#include <components/settings/values.hpp>

namespace MWMechanics
{
    namespace ActorFrame
    {
        bool isConscious(const MWWorld::Ptr& ptr);
    }

    struct DefaultActorQueries
    {
        std::optional<bool> detected(const MWWorld::Ptr&, const MWWorld::Ptr&) const { return std::nullopt; }
        std::optional<bool> fighting(const MWWorld::Ptr&, const MWWorld::Ptr&) const { return std::nullopt; }
        void fastForward(double) {}
        bool handles(const MWWorld::Ptr&) const { return false; }
    };

    template <class Queries>
    bool Actors::isActorDetected(const MWWorld::Ptr& actor, const MWWorld::Ptr& observer) const
    {
        if (!actor.getClass().isActor())
            return false;

        Queries queries;
        if (!observer.isEmpty())
            if (const auto result = queries.detected(observer, actor))
                return *result;

        // If an observer is NPC, check if he detected an actor
        if (!observer.isEmpty() && observer.getClass().isNpc())
        {
            return MWBase::Environment::get().getWorld()->getLOS(observer, actor)
                && MWBase::Environment::get().getMechanicsManager()->awarenessCheck(actor, observer);
        }

        // Otherwise check if any actor in AI processing range sees the target actor
        std::vector<MWWorld::Ptr> neighbors;
        osg::Vec3f position(actor.getRefData().getPosition().asVec3());
        getObjectsInRange(position, static_cast<float>(Settings::game().mActorsProcessingRange), neighbors);
        for (const MWWorld::Ptr& neighbor : neighbors)
        {
            if (neighbor == actor)
                continue;

            if (const auto detected = queries.detected(neighbor, actor))
            {
                if (*detected)
                    return true;
                continue;
            }

            const bool result = MWBase::Environment::get().getWorld()->getLOS(neighbor, actor)
                && MWBase::Environment::get().getMechanicsManager()->awarenessCheck(actor, neighbor);

            if (result)
                return true;
        }

        return false;
    }

    template <class Queries>
    std::vector<MWWorld::Ptr> Actors::getActorsFighting(const MWWorld::Ptr& actor) const
    {
        Queries queries;
        std::vector<MWWorld::Ptr> list;
        std::vector<MWWorld::Ptr> neighbors;
        const osg::Vec3f position(actor.getRefData().getPosition().asVec3());
        getObjectsInRange(position, static_cast<float>(Settings::game().mActorsProcessingRange), neighbors);
        for (const MWWorld::Ptr& neighbor : neighbors)
        {
            if (neighbor == actor)
                continue;

            if (const auto result = queries.fighting(neighbor, actor))
            {
                if (*result)
                    list.push_back(neighbor);
                continue;
            }

            const CreatureStats& stats = neighbor.getClass().getCreatureStats(neighbor);
            if (stats.isDead())
                continue;

            if (stats.getAiSequence().isInCombat(actor))
                list.push_back(neighbor);
        }
        return list;
    }

    template <class Queries>
    void Actors::fastForwardAi(double hours) const
    {
        if (!MWBase::Environment::get().getMechanicsManager()->isAIActive())
            return;

        Queries queries;
        queries.fastForward(hours);

        for (const Actor& actor : mActors)
        {
            if (actor.isInvalid())
                continue;
            const MWWorld::Ptr ptr = actor.getPtr();
            if (ptr == getPlayer() || !ActorFrame::isConscious(ptr) || ptr.getClass().getCreatureStats(ptr).isParalyzed())
                continue;
            if (queries.handles(ptr))
                continue;
            MWMechanics::AiSequence& seq = ptr.getClass().getCreatureStats(ptr).getAiSequence();
            seq.fastForward(ptr);
        }
    }
}
