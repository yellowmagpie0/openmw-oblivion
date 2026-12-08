#include "util.hpp"

#include <algorithm>
#include <cmath>

#include <osg/Group>
#include <osg/Transform>
#include <osg/Node>
#include <osg/Drawable>
#include <osg/ValueObject>

#include <components/misc/resourcehelpers.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <components/resource/imagemanager.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/resource/scenemanager.hpp>
#include <components/sceneutil/lightmanager.hpp>
#include <components/sceneutil/texturetype.hpp>
#include <components/sceneutil/util.hpp>
#include <components/sceneutil/visitor.hpp>
#include <components/settings/values.hpp>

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

    namespace
    {
        struct TextureOverrideVisitor : osg::NodeVisitor
        {
            explicit TextureOverrideVisitor(VFS::Path::NormalizedView texture, Resource::ResourceSystem* resourcesystem)
                : osg::NodeVisitor(TRAVERSE_ALL_CHILDREN)
                , mTexture(texture)
                , mResourcesystem(resourcesystem)
            {
            }

            void apply(osg::Node& node) override
            {
                int index = 0;
                if (node.getUserValue("overrideFx", index))
                {
                    if (index == 1)
                        overrideTexture(mTexture, mResourcesystem, node);
                }
                traverse(node);
            }

            VFS::Path::NormalizedView mTexture;
            Resource::ResourceSystem* mResourcesystem;
        };

        struct ImageTextureOverrideVisitor : osg::NodeVisitor
        {
            ImageTextureOverrideVisitor(osg::ref_ptr<osg::Image> image, Resource::ResourceSystem* resourceSystem)
                : osg::NodeVisitor(TRAVERSE_ALL_CHILDREN)
                , mImage(std::move(image))
                , mResourceSystem(resourceSystem)
            {
            }

            void apply(osg::Node& node) override
            {
                int index = 0;
                if (node.getUserValue("overrideFx", index) && index == 1)
                    overrideTexture(mImage, mResourceSystem, node);
                traverse(node);
            }

            osg::ref_ptr<osg::Image> mImage;
            Resource::ResourceSystem* mResourceSystem;
        };

        void setDiffuseTexture(osg::StateSet& stateSet, osg::Texture2D& texture)
        {
            constexpr osg::StateAttribute::GLModeValue modes
                = osg::StateAttribute::ON | osg::StateAttribute::OVERRIDE;
            stateSet.setTextureAttributeAndModes(0, &texture, modes);
            stateSet.setTextureAttribute(0, new SceneUtil::TextureType("diffuseMap"), modes);
        }

        struct AllTextureOverrideVisitor : osg::NodeVisitor
        {
            AllTextureOverrideVisitor(osg::ref_ptr<osg::Texture2D> texture, osg::Image* normal)
                : osg::NodeVisitor(TRAVERSE_ALL_CHILDREN)
                , mTexture(std::move(texture))
                , mNormal(normal)
            {
            }

            void replace(osg::StateSet& state)
            {
                setDiffuseTexture(state, *mTexture);
                if (!mNormal)
                    return;
                for (unsigned unit = 1; unit < state.getTextureAttributeList().size(); ++unit)
                {
                    const auto* pair = state.getTextureAttributePair(unit, osg::StateAttribute::TEXTURE);
                    const auto* original = pair ? dynamic_cast<const osg::Texture2D*>(pair->first.get()) : nullptr;
                    if (!original)
                        continue;
                    const auto& type = SceneUtil::getTextureType(state, *original, unit);
                    if (type == "normalMap" || type == "normalSpecularMap")
                    {
                        osg::ref_ptr<osg::Texture2D> texture = new osg::Texture2D(*original, osg::CopyOp::SHALLOW_COPY);
                        texture->setImage(mNormal);
                        state.setTextureAttribute(unit, texture, pair->second);
                    }
                }
            }

            void apply(osg::Node& node) override
            {
                if (node.getStateSet() != nullptr)
                {
                    osg::ref_ptr<osg::StateSet> stateSet
                        = new osg::StateSet(*node.getStateSet(), osg::CopyOp::SHALLOW_COPY);
                    replace(*stateSet);
                    node.setStateSet(std::move(stateSet));
                    ++mCount;
                }
                traverse(node);
            }

            void apply(osg::Drawable& drawable) override
            {
                osg::ref_ptr<osg::StateSet> stateSet = drawable.getStateSet() != nullptr
                    ? new osg::StateSet(*drawable.getStateSet(), osg::CopyOp::SHALLOW_COPY)
                    : new osg::StateSet;
                replace(*stateSet);
                drawable.setStateSet(std::move(stateSet));
                ++mCount;
                traverse(drawable);
            }

            osg::ref_ptr<osg::Texture2D> mTexture;
            osg::Image* mNormal;
            std::size_t mCount = 0;
        };
    }

    void configureEffectState(osg::Node& node, Resource::SceneManager& sceneManager, bool useAmbientLight)
    {
        if (!useAmbientLight && !sceneManager.getSupportsNormalsRT())
            return;

        // Model instances share their template StateSet. A draw thread may still
        // be applying its attributes for another instance of this effect.
        const auto* shared = node.getStateSet();
        const auto copy = useAmbientLight ? osg::CopyOp::DEEP_COPY_UNIFORMS : osg::CopyOp::SHALLOW_COPY;
        osg::ref_ptr<osg::StateSet> state = shared
            ? new osg::StateSet(*shared, copy)
            : new osg::StateSet;
        if (useAmbientLight)
            SceneUtil::configureSunAmbientOverride(osg::Vec4f(1, 1, 1, 1), state);
        sceneManager.setUpNormalsRTForStateSet(state, false);
        node.setStateSet(std::move(state));
    }

    void overrideFirstRootTexture(
        VFS::Path::NormalizedView texture, Resource::ResourceSystem* resourceSystem, osg::Node& node)
    {
        TextureOverrideVisitor overrideVisitor(texture, resourceSystem);
        node.accept(overrideVisitor);
    }

    void overrideFirstRootTexture(
        osg::ref_ptr<osg::Image> image, Resource::ResourceSystem* resourceSystem, osg::Node& node)
    {
        ImageTextureOverrideVisitor overrideVisitor(std::move(image), resourceSystem);
        node.accept(overrideVisitor);
    }

    void overrideTexture(VFS::Path::NormalizedView texture, Resource::ResourceSystem* resourceSystem, osg::Node& node)
    {
        if (texture.empty())
            return;
        const VFS::Path::Normalized correctedTexture
            = Misc::ResourceHelpers::correctTexturePath(texture, *resourceSystem->getVFS());
        overrideTexture(resourceSystem->getImageManager()->getImage(correctedTexture), resourceSystem, node);
    }

    void overrideTexture(osg::ref_ptr<osg::Image> image, Resource::ResourceSystem* resourceSystem, osg::Node& node)
    {
        if (image == nullptr)
            return;
        // Not sure if wrap settings should be pulled from the overridden texture?
        osg::ref_ptr<osg::Texture2D> tex = new osg::Texture2D(std::move(image));
        tex->setWrap(osg::Texture::WRAP_S, osg::Texture::CLAMP_TO_EDGE);
        tex->setWrap(osg::Texture::WRAP_T, osg::Texture::CLAMP_TO_EDGE);
        resourceSystem->getSceneManager()->applyFilterSettings(tex);

        osg::ref_ptr<osg::StateSet> stateset;
        if (const osg::StateSet* const src = node.getStateSet())
            stateset = new osg::StateSet(*src, osg::CopyOp::SHALLOW_COPY);
        else
            stateset = new osg::StateSet;

        setDiffuseTexture(*stateset, *tex);

        node.setStateSet(stateset);
    }

    std::size_t overrideAllTextures(
        VFS::Path::NormalizedView texture, Resource::ResourceSystem* resourceSystem, osg::Node& node)
    {
        if (texture.empty())
            return 0;
        const VFS::Path::Normalized correctedTexture
            = Misc::ResourceHelpers::correctTexturePath(texture, *resourceSystem->getVFS());
        return overrideAllTextures(
            resourceSystem->getImageManager()->getImage(correctedTexture), resourceSystem, node);
    }

    std::size_t overrideAllTextures(
        osg::ref_ptr<osg::Image> image, Resource::ResourceSystem* resourceSystem, osg::Node& node, osg::Image* normalImage)
    {
        if (image == nullptr)
            return 0;
        osg::ref_ptr<osg::Texture2D> texture = new osg::Texture2D(std::move(image));
        texture->setWrap(osg::Texture::WRAP_S, osg::Texture::CLAMP_TO_EDGE);
        texture->setWrap(osg::Texture::WRAP_T, osg::Texture::CLAMP_TO_EDGE);
        resourceSystem->getSceneManager()->applyFilterSettings(texture);
        AllTextureOverrideVisitor visitor(std::move(texture), normalImage);
        node.accept(visitor);
        return visitor.mCount;
    }

    bool shouldAddMSAAIntermediateTarget()
    {
        return Settings::shaders().mAntialiasAlphaTest && Settings::video().mAntialiasing > 1;
    }
}
