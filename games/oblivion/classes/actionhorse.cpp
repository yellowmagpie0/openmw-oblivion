/*
  Copyright (C) 2026 OpenMW contributors

  This file is part of OpenMW.

  OpenMW is free software: you can redistribute it and/or modify it under the
  terms of the GNU General Public License version 3, as published by the
  Free Software Foundation.
*/
#include "actionhorse.hpp"
#include <games/oblivion/world/oblivionownership.hpp>
#include "../state/runtimestate.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <games/oblivion/mechanics/oblivionai.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>

namespace MWWorld
{
    ActionHorse::ActionHorse(const Ptr& horse)
        : Action(false, horse)
    {
    }

    void ActionHorse::executeImp(const Ptr& actor)
    {
        auto* world = dynamic_cast<World*>(static_cast<MWBase::World*>(MWBase::Environment::get().getWorld()));
        if (world == nullptr)
            return;
        MWMechanics::OblivionAiService* const ai = MWMechanics::packageService(*world);
        if (ai == nullptr || !ai->isHorse(getTarget()))
            return;
        const ESM::FormKey horse = getTarget().getCellRef().getFormKey();
        const ESM4::RuntimeActorAiState* state = ai->state(actor);
        if (state != nullptr && state->mMount == horse)
            ai->dismountHorse(actor);
        else if (ai->mountHorse(actor, getTarget()) && actor == world->getPlayerPtr())
            recordOblivionHorseTheft(*world, getTarget());
    }
}
