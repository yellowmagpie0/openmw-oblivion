#include <components/esm4/actorvalueids.hpp>
#include <games/oblivion/world/game.hpp>
#include "bindings.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <games/oblivion/mechanics/oblivionmelee.hpp>
#include <apps/openmw/mwworld/bindingrules.hpp>
#include <apps/openmw/mwworld/cellstore.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <games/oblivion/world/oblivionskilltraining.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>

#include <games/oblivion/rules/actorvalues.hpp>

#include <algorithm>
#include <array>

namespace Oblivion
{
    namespace
    {
        using MWWorld::Ptr;
        using MWWorld::StatKey;

        MWWorld::World& world()
        {
            return dynamic_cast<MWWorld::World&>(*MWBase::Environment::get().getWorld());
        }

        std::uint8_t skillValue(const ESM::RefId& id)
        {
            const auto& ids = MWWorld::oblivionSkillIds();
            const auto found = std::find(ids.begin(), ids.end(), id);
            if (found == ids.end())
                throw std::invalid_argument("unknown native skill");
            return ESM4::AV::skillId(static_cast<unsigned>(found - ids.begin()));
        }

        std::uint8_t actorValue(const StatKey& key)
        {
            switch (key.mKind)
            {
                case StatKey::Resource:
                    return static_cast<std::uint8_t>(ESM4::AV::Health + key.mIndex);
                case StatKey::Skill:
                    return skillValue(key.mSkill);
                case StatKey::Attribute:
                    if (key.mIndex < 0 || key.mIndex >= ESM4::AV::AttributeCount)
                        throw std::invalid_argument("unknown native attribute");
                    return static_cast<std::uint8_t>(key.mIndex);
                case StatKey::Ai:
                    constexpr std::array values{ ESM4::AV::Energy, ESM4::AV::Aggression,
                        ESM4::AV::Confidence, ESM4::AV::Responsibility };
                    return values.at(static_cast<std::size_t>(key.mIndex));
            }
            throw std::invalid_argument("unknown actor value");
        }

        float cacheBase(const Ptr& ptr, StatKey key, float value)
        {
            const auto kind = ptr.getType() == ESM::REC_CREA4 ? ESM4::ActorBaseKind::Creature : ESM4::ActorBaseKind::Npc;
            const auto prepared = ESM4::prepareActorBaseValueFloatSet(
                kind, actorValue(key), value, ESM4::ActorValueConversionMode::Sse);
            if (!prepared || !std::holds_alternative<std::int32_t>(prepared->mValue))
                throw std::invalid_argument("native attribute/skill base request requires integer field storage");
            return static_cast<float>(std::get<std::int32_t>(prepared->mValue));
        }

        void write(const Ptr& ptr, StatKey key, std::string_view property, float requested)
        {
            const auto id = actorValue(key);
            const bool accepted = key.mKind == StatKey::Resource
                ? MWWorld::Game::requestResourceCurrent(world(), ptr, id, requested)
                : property == "base" ? MWWorld::Game::requestStatBase(world(), ptr, id, requested)
                                     : MWWorld::Game::requestStatModifier(world(), ptr, id, property == "damage", requested);
            if (!accepted)
                throw std::logic_error("native stat view has no registered actor authority");
        }

        float skillRequirement(const Ptr& ptr, const ESM::RefId& id)
        {
            return MWWorld::oblivionPlayerSkillProgressRequirement(
                *MWBase::Environment::get().getESMStore(), ptr, skillValue(id));
        }

        void reputation(const Ptr& ptr, int amount)
        {
            if (!MWWorld::Game::requestReputation(world(), ptr, amount))
                throw std::runtime_error("Native Fame is not ready");
        }

        void crime(int amount)
        {
            if (!MWWorld::Game::setPlayerCrimeLevel(world(), amount))
                throw std::runtime_error("Native Player crime level is not ready");
        }

        ESM::RefId weatherRegion(MWBase::World& owner)
        {
            const Ptr player = owner.getPlayerPtr();
            if (!player.isInCell())
                throw std::runtime_error("Cannot change weather before the player enters a cell");
            return player.getCell()->getCell()->getClimate();
        }
    }

    const MWWorld::BindingRules& bindingRules()
    {
        static const MWWorld::BindingRules rules{ &cacheBase, &write, &skillRequirement, &reputation, &crime,
            &MWMechanics::oblivionParalyzed, &weatherRegion };
        return rules;
    }
}
