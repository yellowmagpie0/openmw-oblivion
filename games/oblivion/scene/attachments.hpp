#pragma once

#include <osg/Matrix>
#include <osg/Node>
#include <optional>
#include <vector>

namespace Resource { class SceneManager; }

namespace MWRender
{
    // Own the exact attachment path while a native drop is prepared. A later
    // scene move, detach, duplicate parent, or hidden attachment invalidates it.
    // This is an assembled model matrix, not an ESM reference rotation.
    class OblivionAttachedWeaponPose
    {
    public:
        static std::optional<OblivionAttachedWeaponPose> capture(osg::Node& placement, osg::Node& attached);
        const osg::Matrix& getWorldMatrix() const { return mWorldMatrix; }
        const osg::Node* getPlacementNode() const { return mPath.empty() ? nullptr : mPath.front().get(); }
        const osg::Node* getAttachedNode() const { return mPath.empty() ? nullptr : mPath.back().get(); }
        bool matchesCurrentScene() const noexcept;

    private:
        std::vector<osg::ref_ptr<osg::Node>> mPath;
        osg::Matrix mWorldMatrix;
    };

    // TES4 weapon meshes contain their sheath alongside the blade. Hide only
    // that geometry on the drawn instance, leaving the cached model intact.
    void hideOblivionWeaponScabbard(osg::Node& node);
    // Clone only the native arrow shape, retaining its authored local transform.
    // The ammunition model also contains its quiver and spare arrows.
    osg::ref_ptr<osg::Node> cloneOblivionArrowGeometry(
        const osg::Node& ammunition, Resource::SceneManager& sceneManager);
}
