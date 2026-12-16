#pragma once

#include <optional>
#include <osg/Vec3f>

namespace MWRender { class Animation; }

namespace Oblivion
{
    bool attachHeldArrow(MWRender::Animation& animation);
    std::optional<osg::Vec3f> heldArrowPosition(MWRender::Animation& animation);
}
