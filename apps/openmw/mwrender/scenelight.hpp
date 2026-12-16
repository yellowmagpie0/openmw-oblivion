#pragma once

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <components/sceneutil/lightcommon.hpp>

namespace MWRender
{
    inline SceneUtil::LightCommon sceneLight(const ESM4::Light& light)
    {
        const auto* world = MWBase::Environment::get().getWorldOrNull();
        return SceneUtil::LightCommon(light, world ? world->renderRules().mQuadraticFalloff : 0.f);
    }
}
