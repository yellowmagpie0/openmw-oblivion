#pragma once

#include <memory>
#include <string>
#include <string_view>

namespace osg { class Node; }

namespace MWRender
{
    class NpcAnimation;

    // Optional player and inventory preview rig. No per-bone dispatch.
    struct NpcRig
    {
        virtual ~NpcRig() = default;
        virtual void clearParts() = 0;
        virtual void releaseRoot() = 0;
        virtual void mountRoot() = 0;
        virtual void assemble() = 0;
        virtual void loadAnimations(std::string_view model) = 0;
        virtual void preloadReactions() = 0;
        virtual void update(float duration) = 0;
        virtual void equipmentChanged() = 0;
        virtual void preview(std::string& group, bool& showLeft) = 0;
        virtual void bindPart(osg::Node& node, bool weapon) = 0;
        virtual void attachArrow() = 0;
        std::string_view mShieldBone;
        std::string_view mWeaponBone;
    };

    using NpcRigFactory = std::unique_ptr<NpcRig> (*)(NpcAnimation&);
}
