#include <apps/openmw/mwrender/skyutil.hpp>
#include <components/resource/imagemanager.hpp>

#include <gtest/gtest.h>
#include <osg/Group>
#include <osgUtil/UpdateVisitor>

namespace
{
    TEST(NightSky, StarMaterialOverrideStaysOnTheSkyInstance)
    {
        Resource::ImageManager images(nullptr, 0);
        osg::ref_ptr<osg::Group> stars = new osg::Group;
        osg::ref_ptr<osg::Group> actor = new osg::Group;
        auto* shared = actor->getOrCreateStateSet();
        stars->setStateSet(shared);
        osg::ref_ptr<MWRender::AtmosphereNightUpdater> updater = new MWRender::AtmosphereNightUpdater(&images);
        stars->addUpdateCallback(updater);

        osgUtil::UpdateVisitor visitor;
        for (unsigned int frame = 0; frame < 3; ++frame)
        {
            const float fade = 0.25f * frame;
            updater->setFade(fade);
            visitor.setTraversalNumber(frame);
            stars->accept(visitor);

            const auto* state = stars->getStateSet();
            ASSERT_NE(state, shared);
            const auto* attribute = state->getAttributePair(osg::StateAttribute::MATERIAL);
            ASSERT_NE(attribute, nullptr);
            EXPECT_TRUE(attribute->second & osg::StateAttribute::OVERRIDE);
            const auto& material = static_cast<const osg::Material&>(*attribute->first);
            EXPECT_EQ(material.getColorMode(), osg::Material::DIFFUSE);
            EXPECT_EQ(material.getEmission(osg::Material::FRONT), osg::Vec4f(1, 1, 1, 1));
            float opacity = -1;
            ASSERT_NE(state->getUniform("opacity"), nullptr);
            ASSERT_TRUE(state->getUniform("opacity")->get(opacity));
            EXPECT_FLOAT_EQ(opacity, fade);
            EXPECT_EQ(actor->getStateSet(), shared);
            EXPECT_EQ(shared->getAttribute(osg::StateAttribute::MATERIAL), nullptr);
            EXPECT_EQ(shared->getUniform("opacity"), nullptr);
        }
    }
}
