#pragma once

#include <osg/Vec3f>
#include <unordered_set>

namespace Nif
{
    struct NiAVObject;
    struct NiMaterialProperty;
}

namespace NifOsg
{
    // Selected once per file. Mixed content can reference meshes exported by
    // different tools, so these rules follow the asset, not the active world.
    struct FormatTraits
    {
        explicit FormatTraits(unsigned version);

        bool hasScabbardName(const Nif::NiAVObject& node) const;
        bool hasPhysicalTarget(const Nif::NiAVObject& node) const;
        void inspectRoot(const Nif::NiAVObject* root);
        struct MaterialChannels
        {
            osg::Vec3f mAmbient;
            osg::Vec3f mSpecular;
            bool mRefraction;
        };
        MaterialChannels channels(const Nif::NiMaterialProperty& source, bool skinned, bool hasVertexColors) const;

        const bool mTes4Materials;
        const bool mScabbardNames;
        const bool mPhysicalHierarchy;
        std::unordered_set<const Nif::NiAVObject*> mPhysicalRoots;
        std::unordered_set<const Nif::NiAVObject*> mPhysicalNodes;
    };
}
