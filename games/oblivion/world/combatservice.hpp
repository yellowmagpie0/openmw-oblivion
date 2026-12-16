#pragma once

#include "runtimestorage.hpp"

namespace MWMechanics
{
    inline OblivionCombatService* combatService(MWWorld::World& world) noexcept
    {
        auto* storage = world.runtimeStorage();
        return storage ? storage->mOblivionCombat.get() : nullptr;
    }

    inline const OblivionCombatService* combatService(const MWWorld::World& world) noexcept
    {
        const auto* storage = world.runtimeStorage();
        return storage ? storage->mOblivionCombat.get() : nullptr;
    }
}
