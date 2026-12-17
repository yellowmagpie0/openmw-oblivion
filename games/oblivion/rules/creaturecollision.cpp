#include "creaturecollision.hpp"

#include <components/nif/node.hpp>
#include <components/nif/physics.hpp>

bool Oblivion::creatureHasFatigueCollision(const Nif::NiAVObject* root)
{
    constexpr unsigned maxCollisionSearchDepth = 4;
    for (unsigned depth = 0; root && depth < maxCollisionSearchDepth; ++depth)
    {
        if (!root->mCollision.empty() && dynamic_cast<const Nif::bhkCollisionObject*>(root->mCollision.getPtr()))
            return true;
        const auto* node = dynamic_cast<const Nif::NiNode*>(root);
        root = node && !node->mChildren.empty() && !node->mChildren.front().empty()
            ? node->mChildren.front().getPtr() : nullptr;
    }
    return false;
}
