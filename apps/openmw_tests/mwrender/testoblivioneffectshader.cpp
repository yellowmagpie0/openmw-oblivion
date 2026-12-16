#include <games/oblivion/scene/oblivioneffectshader.hpp>
#include <apps/openmw/mwrender/util.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include "../mwworld/oblivionworldfixture.hpp"
#include <components/esm4/loadefsh.hpp>
#include <components/nifosg/matrixtransform.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/resource/scenemanager.hpp>
#include <components/sceneutil/lightmanager.hpp>
#include <components/sceneutil/morphgeometry.hpp>
#include <components/sceneutil/nifscenetraversal.hpp>
#include <components/sceneutil/riggeometry.hpp>
#include <components/sceneutil/shadow.hpp>
#include <components/sceneutil/skeleton.hpp>
#include <components/shader/shadermanager.hpp>
#include <components/vfs/filesystemarchive.hpp>
#include <components/vfs/manager.hpp>

#include <gtest/gtest.h>
#include <osg/ColorMaski>
#include <osg/Geometry>
#include <osg/MatrixTransform>
#include <osgParticle/ParticleSystem>
#include <osgUtil/UpdateVisitor>
#include <limits>

namespace
{
    ESM4::EffectShader fire()
    {
        // Original0852fe, independently decoded in the real-master receipt.
        ESM4::EffectShader shader;
        shader.mParticleTexture = "Fire/FireFlameParticle.dds";
        shader.mData.emplace(); shader.mData->mFlags = 0x11;
        auto& p = shader.mData->mParticles.emplace();
        p.mSourceBlend = 5; p.mBlendOperation = 1; p.mZTest = 4; p.mDestinationBlend = 2;
        p.mBirthFullTime = .6; p.mBirthRampDown = .1;
        p.mBirthFullRatio = 1; p.mBirthPersistentRatio = .9;
        p.mLifetime = .5; p.mLifetimeVariation = .3;
        p.mNormalSpeed = 30; p.mNormalAcceleration = -15; p.mVelocity = {0,0,10};
        p.mScale = {30,36}; p.mScaleTime = {.1,.75};
        p.mColor = {{{255,255,255,0},{255,255,255,0},{173,164,143,0}}};
        p.mAlpha = {1,1,.7}; p.mColorTime = {.01,.5,.8};
        return shader;
    }

    struct FindParticles : osg::NodeVisitor
    {
        osgParticle::ParticleSystem* mSystem = nullptr;
        FindParticles() : osg::NodeVisitor(TRAVERSE_ALL_CHILDREN) {}
        void apply(osg::Drawable& drawable) override
        {
            if (auto* system = dynamic_cast<osgParticle::ParticleSystem*>(&drawable)) mSystem = system;
        }
    };

    struct Fixture
    {
        VFS::FileSystemArchiveFile mTexture{OPENMW_PROJECT_SOURCE_DIR "/files/data/textures/omw_menu_icon_active.dds"};
        VFS::Manager mVfs;
        Resource::ResourceSystem mResources{&mVfs, 0., nullptr};
        osg::ref_ptr<osg::MatrixTransform> mRoot = new osg::MatrixTransform;
        ESM4::EffectShader mShader = fire();
        unsigned int mFrame = 0;
        Fixture()
        {
            mResources.getSceneManager()->setShaderPath(OPENMW_PROJECT_SOURCE_DIR "/files/shaders");
            auto defines = Shader::getDefaultDefines();
            for (const auto& [name,value] : SceneUtil::ShadowManager::getShadowsDisabledDefines())
                defines[name] = value;
            osg::ref_ptr<SceneUtil::LightManager> lights
                = new SceneUtil::LightManager(SceneUtil::LightSettings{}, &mResources);
            for (const auto& [name,value] : lights->getLightDefines()) defines[name] = value;
            mResources.getSceneManager()->getShaderManager().setGlobalDefines(defines);
            mShader.mParticleTexture = "particle.dds";
            mVfs.addArchive(std::make_unique<TestingOpenMW::VFSTestData>(VFS::FileMap{
                {VFS::Path::Normalized("textures/particle.dds"), &mTexture}}));
            mVfs.buildIndex();
            osg::ref_ptr<osg::Geometry> geometry = new osg::Geometry;
            auto vertices = new osg::Vec3Array;
            vertices->push_back({0,0,0}); vertices->push_back({100,0,0}); vertices->push_back({0,100,0});
            geometry->setVertexArray(vertices);
            geometry->addPrimitiveSet(new osg::DrawArrays(GL_TRIANGLES,0,3));
            osg::ref_ptr<osg::MatrixTransform> local = new osg::MatrixTransform;
            local->setMatrix(osg::Matrix::translate(10,20,30));
            local->addChild(geometry); mRoot->addChild(local);
            mRoot->setMatrix(osg::Matrix::rotate(osg::PI, osg::Vec3(1,0,0))
                * osg::Matrix::translate(1000,2000,3000));
        }
        void advance(double age, double dt)
        {
            MWRender::advanceOblivionParticleShader(*mRoot,"fire",mShader,mResources,age,dt);
            update();
        }
        void update()
        {
            osg::ref_ptr<osg::FrameStamp> stamp = new osg::FrameStamp;
            stamp->setFrameNumber(++mFrame); stamp->setSimulationTime(mFrame * .01);
            osgUtil::UpdateVisitor visitor; visitor.setFrameStamp(stamp);
            mRoot->accept(visitor);
        }
        osgParticle::ParticleSystem* system()
        {
            FindParticles visitor; mRoot->accept(visitor); return visitor.mSystem;
        }
    };

    TEST(EffectRenderState, OverridesLeaveOtherInstancesAndTheirAttributesIntact)
    {
        VFS::Manager vfs;
        Resource::ResourceSystem resources(&vfs, 0., nullptr);
        auto& scenes = *resources.getSceneManager();
        scenes.setSupportsNormalsRT(true);

        osg::ref_ptr<osg::Group> model = new osg::Group;
        osg::ref_ptr<osg::StateSet> state = model->getOrCreateStateSet();
        scenes.setUpNormalsRTForStateSet(state, true);
        const auto* normals = state->getAttribute(osg::StateAttribute::COLORMASK, 1);
        ASSERT_NE(normals, nullptr);
        const osg::Vec4 ambient(0.2f, 0.3f, 0.4f, 1.f);
        SceneUtil::configureSunAmbientOverride(ambient, state);
        auto effect = scenes.getInstance(model);
        const auto otherEffect = scenes.getInstance(model);
        ASSERT_EQ(effect->getStateSet(), state.get());
        ASSERT_EQ(otherEffect->getStateSet(), state.get());

        MWRender::configureEffectState(*effect, scenes, true);

        EXPECT_NE(effect->getStateSet(), state.get());
        EXPECT_EQ(otherEffect->getStateSet()->getAttribute(osg::StateAttribute::COLORMASK, 1), normals);
        const auto* effectNormals = dynamic_cast<const osg::ColorMaski*>(
            effect->getStateSet()->getAttribute(osg::StateAttribute::COLORMASK, 1));
        ASSERT_NE(effectNormals, nullptr);
        EXPECT_FALSE(effectNormals->getRedMask());
        osg::Vec4 value;
        ASSERT_TRUE(otherEffect->getStateSet()->getUniform("sun.ambient")->get(value));
        EXPECT_EQ(value, ambient);
        ASSERT_TRUE(effect->getStateSet()->getUniform("sun.ambient")->get(value));
        EXPECT_EQ(value, osg::Vec4(1.f, 1.f, 1.f, 1.f));
    }

    TEST(OblivionEffectShader, WorldSimulationControlsPauseAndOneEmitterPerIdentity)
    {
        Fixture f; f.advance(.3,.3);
        auto* system = f.system(); ASSERT_NE(system,nullptr);
        ASSERT_GT(system->numParticles() - system->numDeadParticles(),0);
        // Keep the original variable lifetime. Follow a particle that will
        // survive the resumed .1s step; an expired pool slot can be reused by
        // a new particle, whose age correctly restarts at zero.
        int sample = 0;
        while (sample < system->numParticles()
            && (!system->getParticle(sample)->isAlive()
                || system->getParticle(sample)->getLifeTime() - system->getParticle(sample)->getAge() <= .15))
            ++sample;
        ASSERT_LT(sample,system->numParticles());
        const auto position = system->getParticle(sample)->getPosition();
        const auto age = system->getParticle(sample)->getAge();
        for (int i=0; i<5; ++i) f.update(); // Render clock advances, world time does not.
        EXPECT_EQ(system->getParticle(sample)->getPosition(),position);
        EXPECT_EQ(system->getParticle(sample)->getAge(),age);
        f.advance(.4,.1);
        EXPECT_EQ(f.system(),system);
        EXPECT_EQ(f.mRoot->getNumChildren(),2u);
        EXPECT_GT(system->getParticle(sample)->getAge(),age);
    }

    TEST(OblivionEffectShader, SamplesActualSurfaceWithRootAndChildTransformsExactlyOnce)
    {
        Fixture f;
        auto& p = *f.mShader.mData->mParticles;
        p.mVelocity = {}; p.mAcceleration = {}; p.mNormalSpeed = p.mNormalAcceleration = 0;
        f.advance(.3,.3);
        auto* system = f.system(); ASSERT_NE(system,nullptr); ASSERT_GT(system->numParticles(),0);
        int colorMode = 0;
        ASSERT_TRUE(system->getStateSet()->getUniform("colorMode"));
        ASSERT_TRUE(system->getStateSet()->getUniform("colorMode")->get(colorMode));
        EXPECT_EQ(colorMode,2); // GPU path must use particle RGB and separate alpha.
        for (int i=0; i<system->numParticles(); ++i)
        {
            const auto& position = system->getParticle(i)->getPosition();
            EXPECT_NEAR(position.z(),2970,1e-3);
            EXPECT_GE(position.x(),1010); EXPECT_LE(position.x(),1110);
            EXPECT_LE(position.y(),1980); EXPECT_GE(position.y(),1880);
            EXPECT_LE((position.x()-1010) + (1980-position.y()),100.001);
            EXPECT_GT(system->getParticle(i)->getCurrentAlpha(),0); // Raw byte3 is zero.
        }
    }

    TEST(OblivionEffectShader, EmitsFromModelsWithRiggedOrMorphedGeometry)
    {
        for (const bool rigged : {true, false})
        {
            SCOPED_TRACE(rigged ? "rigged" : "morphed");
            Fixture f;
            auto* local = f.mRoot->getChild(0)->asGroup();
            osg::ref_ptr<osg::Geometry> geometry = local->getChild(0)->asGeometry();
            if (rigged)
            {
                auto* skeleton = new SceneUtil::Skeleton;
                auto* bone = new osg::MatrixTransform;
                bone->setName("Emitter bone");
                skeleton->addChild(bone);
                skeleton->addChild(local);
                f.mRoot->setChild(0, skeleton);
                auto* drawable = new SceneUtil::RigGeometry;
                drawable->setSourceGeometry(geometry);
                drawable->setBoneInfo({{"Emitter bone", osg::BoundingSpheref(osg::Vec3f{}, 100), osg::Matrixf{}}});
                drawable->setInfluences({{{0, 1.f}}, {{0, 1.f}}, {{0, 1.f}}});
                local->setChild(0, drawable);
            }
            else
            {
                auto* drawable = new SceneUtil::MorphGeometry;
                drawable->setSourceGeometry(geometry);
                local->setChild(0, drawable);
            }
            f.advance(.3, .3);
            const auto stats = MWRender::inspectOblivionParticleShader(*f.mRoot, "fire");
            EXPECT_EQ(stats.mInstances, 1);
            EXPECT_EQ(stats.mSurfaceTriangles, 1);
            EXPECT_GT(stats.mParticles, 0);
        }
    }

    TEST(OblivionEffectShader, ColdModelReconstructsActiveCloudAndStopRemovesOnlyItsEffect)
    {
        Fixture f; f.advance(30,0); // Saved indefinite effect, no repeated script initializer.
        ASSERT_NE(f.system(),nullptr);
        EXPECT_GT(f.system()->numParticles() - f.system()->numDeadParticles(),0);
        MWRender::removeOblivionParticleShader(*f.mRoot,"different");
        EXPECT_EQ(f.mRoot->getNumChildren(),2u);
        MWRender::removeOblivionParticleShader(*f.mRoot,"fire");
        EXPECT_EQ(f.system(),nullptr); EXPECT_EQ(f.mRoot->getNumChildren(),1u);
        f.advance(31,0);
        ASSERT_NE(f.system(),nullptr); EXPECT_EQ(f.mRoot->getNumChildren(),2u);
        MWRender::clearOblivionParticleShaders(*f.mRoot);
        EXPECT_EQ(f.system(),nullptr); EXPECT_EQ(f.mRoot->getNumChildren(),1u);
    }

    TEST(OblivionEffectShader, WorldSpaceDrawableCancelsFullNonunitScaleAndRotation)
    {
        Fixture f;
        f.mRoot->setMatrix(osg::Matrix::scale(2,2,2) * f.mRoot->getMatrix());
        f.advance(.2,.2);
        auto* system = f.system(); ASSERT_NE(system,nullptr);
        const auto matrices = system->getWorldMatrices(); ASSERT_EQ(matrices.size(),1u);
        const osg::Vec3 point(123,456,789);
        EXPECT_LT((point * matrices[0] - point).length(),1e-3);
    }

    TEST(OblivionEffectShader, PersistentActorMembraneKeepsOneCloudAcrossUpdatesAndEquipmentRefresh)
    {
        Fixture f;
        auto& shader = f.mShader;
        shader.mFormKey = ESM::FormKey::content("headless.esm", 0x920);
        shader.mFillTexture = shader.mParticleTexture;
        auto& data = *shader.mData;
        data.mFlags = 0;
        data.mSourceBlend = 5;
        data.mDestinationBlend = 2;
        data.mBlendOperation = 1;
        data.mZTest = 3;
        const auto visual = MWRender::createOblivionActorShader(shader, .01f, f.mResources);
        ASSERT_TRUE(visual);
        const auto placement = Nif::NiTransform::getIdentity();
        osg::ref_ptr<NifOsg::MatrixTransform> root = new NifOsg::MatrixTransform(placement);
        osg::ref_ptr<NifOsg::MatrixTransform> part = new NifOsg::MatrixTransform(placement);
        part->addChild(f.mRoot->getChild(0)->asGroup()->getChild(0));
        root->addChild(part);
        f.mRoot = root;
        SceneUtil::NifSceneTraversal traversal(*root, placement);
        ASSERT_TRUE(traversal.isValid());
        visual->attach(*part);
        EXPECT_NE(part->getCullCallback(), nullptr);
        visual->advance(*f.mRoot, .2);
        f.update();
        ASSERT_NE(f.system(), nullptr);
        EXPECT_TRUE(traversal.isValid());
        visual->advance(*f.mRoot, .2);
        EXPECT_EQ(f.mRoot->getNumChildren(), 2u);
        visual->refreshSurface(*f.mRoot);
        EXPECT_EQ(f.system(), nullptr);
        EXPECT_TRUE(traversal.isValid());
        visual->advance(*f.mRoot, .2);
        EXPECT_EQ(f.mRoot->getNumChildren(), 2u);
        EXPECT_TRUE(traversal.isValid());
    }

    TEST(OblivionEffectShader, PlayerSkipsMembraneWithoutParticleTextureButValidatesEmitters)
    {
        auto shader = fire();
        shader.mData->mFlags = 0;
        EXPECT_TRUE(MWRender::validateOblivionPlayerParticles(shader));
        shader.mParticleTexture.clear();
        EXPECT_FALSE(MWRender::validateOblivionPlayerParticles(shader));
        EXPECT_THROW(MWRender::validateOblivionParticleShader(shader), std::invalid_argument);
        shader.mData->mFlags = ESM4::EffectShaderData::NoMembrane;
        EXPECT_THROW((void)MWRender::validateOblivionPlayerParticles(shader), std::invalid_argument);

        shader = fire();
        shader.mData->mFlags = 0;
        shader.mData->mParticles->mLifetime = 0;
        EXPECT_THROW((void)MWRender::validateOblivionPlayerParticles(shader), std::invalid_argument);
        shader.mData->mParticles.reset();
        EXPECT_FALSE(MWRender::validateOblivionPlayerParticles(shader));
    }

    TEST(OblivionEffectShader, RejectsUnsupportedVisualsAndInvalidNumericalDataBeforeAttachment)
    {
        auto shader = fire(); EXPECT_NO_THROW(MWRender::validateOblivionParticleShader(shader));
        shader.mData->mFlags = 0;
        EXPECT_THROW(MWRender::validateOblivionParticleShader(shader),std::invalid_argument);
        shader = fire(); shader.mData->mParticles->mLifetime = std::numeric_limits<float>::quiet_NaN();
        EXPECT_THROW(MWRender::validateOblivionParticleShader(shader),std::invalid_argument);
        shader = fire(); shader.mData->mParticles->mSourceBlend = 99;
        EXPECT_THROW(MWRender::validateOblivionParticleShader(shader),std::invalid_argument);
    }

    TEST(OblivionEffectShader, RestoreValidatesPairedStableIdentityAndDurationBeforeReplacingRuntime)
    {
        TestingOpenMW::NativeWorldFixture fixture;
        auto shader = fire();
        shader.mId = ESM::FormId{0x900,0};
        shader.mFormKey = ESM::FormKey::content("headless.esm",0x900);
        fixture.mWorld.getStore().getWritable<ESM4::EffectShader>().insertStatic(shader,shader.mFormKey);
        MWWorld::OblivionScriptManager host(fixture.mWorld,fixture.mWorld.getStore(),{"headless.esm"});
        ESM4::RuntimeState saved;
        saved.mScriptEventSequence = 37;
        ESM4::RuntimeReferenceState reference;
        reference.mKey = ESM::FormKey::content("headless.esm",0xa00);
        const auto age = "obscript.shader.age." + shader.mFormKey.serialize();
        const auto duration = "obscript.shader.duration." + shader.mFormKey.serialize();
        reference.mCustomState[age] = 27.5;
        reference.mCustomState[duration] = -1.0;
        saved.mReferences.push_back(reference);
        auto accepted = host.prepareRestore(saved); ASSERT_TRUE(accepted.commit());
        const auto unchanged = [&] {
            ESM4::RuntimeState result; host.capture(result); EXPECT_EQ(result.mScriptEventSequence,37u);
        };
        for (const ESM4::RuntimeValue& invalid : {ESM4::RuntimeValue(-2.0), ESM4::RuntimeValue(true),
                 ESM4::RuntimeValue(std::numeric_limits<double>::infinity())})
        {
            auto bad = saved; bad.mScriptEventSequence = 99;
            bad.mReferences[0].mCustomState[duration] = invalid;
            EXPECT_THROW(host.prepareRestore(bad),std::invalid_argument); unchanged();
        }
        auto orphan = saved; orphan.mReferences[0].mCustomState.erase(age);
        EXPECT_THROW(host.prepareRestore(orphan),std::invalid_argument); unchanged();
        auto missing = saved;
        missing.mReferences[0].mCustomState["obscript.shader.age.content:missing.esm:000900"] = 0.0;
        EXPECT_THROW(host.prepareRestore(missing),std::invalid_argument); unchanged();
        auto finite = saved; finite.mReferences[0].mCustomState[duration] = .5;
        EXPECT_NO_THROW(host.prepareRestore(finite));
    }
}
