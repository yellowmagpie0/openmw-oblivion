#pragma once

#include <apps/openmw/mwmechanics/characterplayback.hpp>

namespace Oblivion
{
    std::unique_ptr<MWMechanics::CharacterPlayback> makePlayback(MWMechanics::CharacterController& controller);
}
