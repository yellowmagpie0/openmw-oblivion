#include "formattraits.hpp"

#include <components/misc/strings/algorithm.hpp>
#include <components/nif/extra.hpp>
#include <components/nif/niffile.hpp>
#include <components/nif/node.hpp>
#include <components/nif/physics.hpp>
#include <components/nif/property.hpp>

#include <algorithm>
#include <string_view>
#include <vector>

namespace NifOsg
{
    FormatTraits::FormatTraits(unsigned version)
        // TES4 head parts also retain older NetImmerse versions.
        : mTes4Materials(version == 0x0a000100 || version == Nif::NIFFile::VER_OB_OLD
              || version == 0x14000004 || version == Nif::NIFFile::VER_OB)
        , mScabbardNames(version > Nif::NIFFile::VER_MW && version <= Nif::NIFFile::VER_OB)
        // The Iron Key is a 10.2.0.0 export with a Havok body.
        , mPhysicalHierarchy(version == 0x0a020000 || version == 0x14000004 || version == Nif::NIFFile::VER_OB)
    {
    }

    bool FormatTraits::hasScabbardName(const Nif::NiAVObject& node) const
    {
        if (!mScabbardNames)
            return false;
        const std::string_view name = node.mName;
        return Misc::StringUtils::ciEqual(name, "Scb")
            || (name.size() > 4 && name[3] == ':' && Misc::StringUtils::ciEqual(name.substr(0, 3), "Scb"));
    }

    bool FormatTraits::hasPhysicalTarget(const Nif::NiAVObject& node) const
    {
        return mPhysicalHierarchy && !node.mCollision.empty()
            && dynamic_cast<const Nif::bhkCollisionObject*>(node.mCollision.getPtr());
    }

    void FormatTraits::inspectRoot(const Nif::NiAVObject* root, bool singleRoot)
    {
        if (mTes4Materials && singleRoot)
        {
            for (const auto& extra : root->getExtraList())
            {
                if (extra.empty())
                    continue;
                const auto* parent = dynamic_cast<const Nif::NiStringExtraData*>(extra.getPtr());
                if (parent && parent->mName == "Prn" && !parent->mData.empty())
                {
                    mRigidAttachment = true;
                    break;
                }
            }
        }
        if (!mPhysicalHierarchy)
            return;
        std::vector<const Nif::NiAVObject*> pending{ root };
        std::unordered_set<const Nif::NiAVObject*> visited;
        bool physical = false;
        while (!pending.empty())
        {
            const auto* node = pending.back();
            pending.pop_back();
            if (!visited.insert(node).second)
                continue;
            physical = physical || hasPhysicalTarget(*node);
            if (const auto* branch = dynamic_cast<const Nif::NiNode*>(node))
                for (const auto& child : branch->mChildren)
                    if (!child.empty())
                        pending.push_back(child.getPtr());
        }
        if (physical)
        {
            mPhysicalRoots.insert(root);
            mPhysicalNodes.insert(visited.begin(), visited.end());
        }
    }

    FormatTraits::MaterialChannels FormatTraits::channels(const Nif::NiMaterialProperty& source,
        bool skinned, bool hasVertexColors) const
    {
        // Rigid parts attached to a bone (e.g. a Clannfear head) share the
        // skinned body's lighting even though they have no skin weights.
        const bool useDiffuse = mTes4Materials && (skinned || mRigidAttachment) && !hasVertexColors
            && source.mAmbient == osg::Vec3f();
        const auto ambient = useDiffuse ? source.mDiffuse : source.mAmbient;
        const float glossiness = std::clamp(source.mGlossiness, 0.f, 128.f);
        // A zero exponent on the Argonian head otherwise lights the entire mesh.
        const auto specular = mTes4Materials && glossiness == 0.f ? osg::Vec3f() : source.mSpecular;
        const std::string_view name(source.mName);
        const auto type = name.substr(0, name.find_first_of(" \t\r\n"));
        const bool refraction = mTes4Materials
            && (Misc::StringUtils::ciEqual(type, "Refract") || Misc::StringUtils::ciEqual(type, "RefractF"));
        return { ambient, specular, refraction };
    }
}
