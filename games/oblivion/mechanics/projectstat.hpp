#pragma once

#include <apps/openmw/mwmechanics/stat.hpp>
#include <games/oblivion/rules/actorvalues.hpp>
#include <games/oblivion/rules/physicalcombat.hpp>

#include <stdexcept>
#include <type_traits>

namespace Oblivion
{
    // Specialize when publishing the view. Ordinary reads use the cached
    // scalar. Only a Lua preview with pending overrides calls the composer.
    template <ESM4::ActorValueOwner Owner, ESM4::ActorValueProcess Process, class T>
    void publishStat(MWMechanics::Stat<T>& target, const ESM4::ActorValueState& state)
    {
        const auto compose = [](float base, const ESM4::ActorValueModifiers& modifiers) -> T {
            if constexpr (std::is_integral_v<T>)
                return ESM4::composeIntegerActorValue(ESM4::combatBaseValue(base), modifiers, Owner, Process);
            else
                return ESM4::composeActorValue({base, modifiers}, Owner, Process);
        };
        const T current = compose(state.mBase, state.mModifiers);
        T base, modifier;
        if constexpr (std::is_integral_v<T>)
        {
            base = ESM4::combatBaseValue(state.mBase);
            modifier = ESM4::composeIntegerActorValue(0,
                {std::nullopt, state.mModifiers[0], std::nullopt}, Owner, Process);
        }
        else
        {
            base = state.mBase;
            modifier = state.mModifiers[0].value_or(0.f);
        }
        target.setProjection(base, modifier, {state.mBase, state.mModifiers, current, compose});
    }

    template <ESM4::ActorValueOwner Owner, ESM4::ActorValueProcess Process>
    void publishStat(MWMechanics::AttributeValue& target, const ESM4::ActorValueState& state)
    {
        const float current = ESM4::composeActorValue(state, Owner, Process);
        const auto preview = [](float base, float modifier, float script, float damage) {
            return ESM4::composeActorValue({base, {modifier, script, -damage}}, Owner, Process);
        };
        target.setProjection(state.mBase, state.mModifiers[0].value_or(0.f), -state.mModifiers[2].value_or(0.f),
            {current, state.mModifiers[1].value_or(0.f), preview});
    }

    template <class T>
    void projectStat(T& target, const ESM4::ActorValueState& state,
        ESM4::ActorValueOwner owner, ESM4::ActorValueProcess process)
    {
        ESM4::validateActorValueState(state);
        using Owner = ESM4::ActorValueOwner;
        using Process = ESM4::ActorValueProcess;
        if (owner != Owner::Player && owner != Owner::NonPlayer)
            throw std::invalid_argument("invalid native actor-value owner");
        if (process != Process::Active && process != Process::Low)
            throw std::invalid_argument("invalid native actor-value process");
        if (owner == Owner::Player)
        {
            if (process == Process::Active)
                publishStat<Owner::Player, Process::Active>(target, state);
            else
                publishStat<Owner::Player, Process::Low>(target, state);
        }
        else if (process == Process::Active)
            publishStat<Owner::NonPlayer, Process::Active>(target, state);
        else
            publishStat<Owner::NonPlayer, Process::Low>(target, state);
    }
}
