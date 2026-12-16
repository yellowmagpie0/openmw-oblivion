#ifndef OPENMW_MWMECHANICS_COMBATSELECTION_H
#define OPENMW_MWMECHANICS_COMBATSELECTION_H

#include <cstdint>
#include <optional>
#include <span>

namespace MWBase { class World; }

namespace MWWorld { class World; class Ptr; }

namespace MWMechanics
{
    // Shared read-only native fight policy for Player encounters and authored
    // force greetings. A missing disposition/process is not a friendly result.
    std::optional<std::int32_t> oblivionFightScore(MWWorld::World& world, const MWWorld::Ptr& actor,
        const MWWorld::Ptr& target, std::optional<std::int32_t> friendDisposition = std::nullopt);
    std::optional<std::int32_t> oblivionPlayerFightScore(MWWorld::World& world, const MWWorld::Ptr& actor);

    // Directed combat owns controls while engaged. Ordinary styles approach
    // through native navigation; S4's deterministic profiles remain stationary.
    // Tactical block/dodge/power choice and general target selection remain S7.
    bool updateOblivionMeleeAi(MWBase::World& world, const MWWorld::Ptr& actor, bool enabled, float duration = 0.f);

    // Ordinary active actors can acquire a detected hostile Player without a
    // script StartCombat. Existing directed controllers retain their targets.
    bool acquireOblivionPlayerCombat(MWBase::World& world, const MWWorld::Ptr& actor);
    // Scan resident native actors using the same disposition/fight/detection gates.
    // Existing controllers keep their targets; nearest positive candidate wins.
    bool acquireOblivionCombat(MWBase::World& world, const MWWorld::Ptr& actor,
        std::span<const MWWorld::Ptr> candidates);
}

#endif
