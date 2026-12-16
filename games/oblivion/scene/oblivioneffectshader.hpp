#ifndef OPENMW_MWRENDER_OBLIVIONEFFECTSHADER_H
#define OPENMW_MWRENDER_OBLIVIONEFFECTSHADER_H

#include <string_view>
#include <cstddef>
#include <memory>

namespace osg { class Group; class Node; }
namespace ESM4 { struct EffectShader; }
namespace Resource { class ResourceSystem; }

namespace MWRender
{
    // The currently supported TES4 visual is a particle-only EFSH. Reject
    // membrane shaders explicitly rather than substituting an actor glow.
    void validateOblivionParticleShader(const ESM4::EffectShader& shader);

    // Player PMS extracts only the particle layer. False means there is no layer to schedule.
    [[nodiscard]] bool validateOblivionPlayerParticles(const ESM4::EffectShader& shader);

    // One instance per model and stable shader identity. Simulation time comes
    // from the world, never the render clock (menus must pause the effect).
    // Recreated models reconstruct the emitter from its saved elapsed time.
    void advanceOblivionParticleShader(osg::Group& model, std::string_view identity,
        const ESM4::EffectShader& shader, Resource::ResourceSystem& resources,
        double elapsed, double seconds);
    void removeOblivionParticleShader(osg::Group& model, std::string_view identity);
    void clearOblivionParticleShaders(osg::Group& model);

    class OblivionActorShader
    {
    public:
        virtual ~OblivionActorShader() = default;
        virtual void attach(osg::Node& part) = 0;
        virtual void advance(osg::Group& model, double seconds) = 0;
        virtual void refreshSurface(osg::Group& model) = 0;
    };

    std::shared_ptr<OblivionActorShader> createOblivionActorShader(
        const ESM4::EffectShader& shader, float actorAlpha, Resource::ResourceSystem& resources);

    struct OblivionParticleShaderStats
    {
        unsigned int mInstances = 0;
        int mParticles = 0;
        std::size_t mSurfaceTriangles = 0;
    };
    OblivionParticleShaderStats inspectOblivionParticleShader(const osg::Group& model, std::string_view identity);
}

#endif
