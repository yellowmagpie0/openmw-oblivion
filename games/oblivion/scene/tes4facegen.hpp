#ifndef OPENMW_MWRENDER_TES4FACEGEN_H
#define OPENMW_MWRENDER_TES4FACEGEN_H

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include <osg/Geometry>
#include <osg/Image>
#include <osg/Matrixf>
#include <osg/Quat>

namespace ESM4
{
    struct FaceGenEgm;
    struct FaceGenEgt;
    struct Npc;
    struct Race;
}

namespace Resource
{
    class ResourceSystem;
}

namespace MWRender
{
    struct Tes4FaceMorph
    {
        osg::observer_ptr<osg::Geometry> mGeometry;
        osg::ref_ptr<osg::Vec3Array> mBaseVertices;
        std::vector<osg::ref_ptr<osg::Vec3Array>> mOffsets;
        std::vector<std::string> mNames;
    };

    // SceneManager instances intentionally share ordinary osg::Geometry
    // drawables. TES4 actor parts are subsequently changed per actor by
    // texture overrides and FaceGen, so their descendant geometry must first
    // be made actor-private.
    std::size_t isolateTes4ActorGeometry(osg::Node& node);
    bool shouldCorrectTes4HeadPartOrientation(std::size_t partIndex, const osg::Vec3f& centre = {});
    bool shouldCorrectTes4HeadPartOrientation(
        std::size_t partIndex, std::string_view model, Resource::ResourceSystem& resources);
    void configureTes4HeadPartLighting(osg::Node& node, std::size_t partIndex);
    osg::Quat getTes4HeadPartCorrection(const osg::Matrixf& headBindMatrix);
    osg::ref_ptr<osg::Image> applyTes4FaceGenEgt(const osg::Image& base, const ESM4::FaceGenEgt& egt,
        const std::vector<float>& raceCoefficients, const std::vector<float>& npcCoefficients);
    bool applyTes4FaceGenEgm(osg::Geometry& geometry, const ESM4::FaceGenEgm& egm,
        const std::vector<float>& symmetric, const std::vector<float>& asymmetric);
    void applyTes4FaceAgeDetail(osg::Image& complexion, const osg::Image& detail);
    enum class Tes4FaceGenPart { None, Body, Head, Other };
    void applyTes4FaceGen(std::string_view model, osg::Node& node, const ESM4::Npc& traits,
        const ESM4::Race& race, bool isFemale, std::string_view texture, Tes4FaceGenPart part,
        Resource::ResourceSystem* resourceSystem, std::vector<Tes4FaceMorph>& morphs);
    // Replace only body skin embedded in worn meshes. The resolver supplies an
    // actor's race texture with EGT colour applied; cloth and companion maps retain
    // their authored state. Call after isolateTes4ActorGeometry.
    std::size_t replaceTes4ClothingSkin(osg::Node& node, const ESM4::Race& race, bool female,
        const std::function<osg::ref_ptr<osg::Image>(std::size_t)>& resolve);
    void applyTes4ClothingSkin(osg::Node& node, const ESM4::Npc& traits,
        const ESM4::Race& race, bool female, Resource::ResourceSystem& resources);
    float getTes4FaceMorphWeight(std::string_view name, std::string_view active, std::string_view next,
        float visemeBlend, float speechWeight, float blink);
    float persuasionWeight(std::string_view channel, int reaction);
    void animateTes4FaceGen(std::vector<Tes4FaceMorph>& morphs, float faceTime, bool speaking,
        bool hasLipCompanion, float loudness, float speechTime, int reaction = 0);
}

#endif
