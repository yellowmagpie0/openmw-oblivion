#include "attachments.hpp"

#include <components/misc/strings/algorithm.hpp>
#include <components/resource/scenemanager.hpp>
#include <osg/Transform>
#include <algorithm>
#include <cmath>

namespace MWRender
{
    namespace
    {
        bool readAttachedWeaponMatrix(
            const std::vector<osg::ref_ptr<osg::Node>>& path, osg::Matrix& matrix)
        {
            if (path.empty())
                return false;
            matrix.makeIdentity();
            for (std::size_t index = 0; index < path.size(); ++index)
            {
                const osg::Node& node = *path[index];
                if (node.getNodeMask() == 0
                    || (index != 0 && (node.getNumParents() != 1 || node.getParent(0) != path[index - 1].get())))
                    return false;
                if (const auto* transform = dynamic_cast<const osg::Transform*>(&node))
                {
                    if (transform->getReferenceFrame() != osg::Transform::RELATIVE_RF
                        || !transform->computeLocalToWorldMatrix(matrix, nullptr))
                        return false;
                }
            }
            for (unsigned int row = 0; row != 4; ++row)
                for (unsigned int column = 0; column != 4; ++column)
                    if (!std::isfinite(matrix(row, column)))
                        return false;
            return true;
        }
    }

    std::optional<OblivionAttachedWeaponPose> OblivionAttachedWeaponPose::capture(
        osg::Node& placement, osg::Node& attached)
    {
        OblivionAttachedWeaponPose result;
        osg::Node* node = &attached;
        while (true)
        {
            if (std::any_of(result.mPath.begin(), result.mPath.end(),
                    [node](const auto& previous) { return previous.get() == node; }))
                return std::nullopt;
            result.mPath.emplace_back(node);
            if (node == &placement)
                break;
            if (node->getNumParents() != 1)
                return std::nullopt;
            node = node->getParent(0);
        }
        std::reverse(result.mPath.begin(), result.mPath.end());
        if (!readAttachedWeaponMatrix(result.mPath, result.mWorldMatrix))
            return std::nullopt;
        return result;
    }

    bool OblivionAttachedWeaponPose::matchesCurrentScene() const noexcept
    {
        try
        {
            osg::Matrix current;
            return readAttachedWeaponMatrix(mPath, current) && current == mWorldMatrix;
        }
        catch (...)
        {
            return false;
        }
    }

    osg::ref_ptr<osg::Node> cloneOblivionArrowGeometry(
        const osg::Node& ammunition, Resource::SceneManager& sceneManager)
    {
        struct ArrowFinder : osg::NodeVisitor
        {
            const osg::Node* mArrow = nullptr;
            ArrowFinder() : osg::NodeVisitor(TRAVERSE_ALL_CHILDREN)
            {
                setTraversalMask(~0u);
                setNodeMaskOverride(~0u);
            }
            void apply(osg::Node& node) override
            {
                if (mArrow)
                    return;
                if (node.getName() == "Arrow:0")
                    mArrow = &node;
                else
                    traverse(node);
            }
        } finder;
        // NodeVisitor traversal is read-only here; OSG accept lacks a const overload.
        const_cast<osg::Node&>(ammunition).accept(finder);
        return finder.mArrow ? sceneManager.getInstance(finder.mArrow) : nullptr;
    }

    void hideOblivionWeaponScabbard(osg::Node& node)
    {
        struct ScabbardVisitor : osg::NodeVisitor
        {
            ScabbardVisitor()
                : osg::NodeVisitor(TRAVERSE_ALL_CHILDREN)
            {
            }

            void apply(osg::Node& part) override
            {
                const std::string_view name = part.getName();
                // Exported geometry names carry a numeric suffix, e.g. Scb:0.
                if (Misc::StringUtils::ciEqual(name, "Scb")
                    || (name.size() > 4 && name[3] == ':'
                        && Misc::StringUtils::ciEqual(name.substr(0, 3), "Scb")))
                    part.setNodeMask(0);
                else
                    traverse(part);
            }
        } visitor;
        node.accept(visitor);
    }
}
