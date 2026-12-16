#include <apps/openmw/mwworld/worldmodel.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <games/oblivion/classes/esm4interactive.hpp>
#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <apps/openmw/mwrender/objects.hpp>
#include <apps/openmw/mwrender/vismask.hpp>
#include <components/esm4/loadweap.hpp>
#include <games/oblivion/rules/dropplacement.hpp>
#include <components/esm4/loadachr.hpp>
#include <components/esm3/readerscache.hpp>
#include <memory>
#include <components/esm4/loadcell.hpp>
#include <components/esm4/common.hpp>
#include <components/nifbullet/actorragdollphysics.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/resource/scenemanager.hpp>
#include <components/shader/shadermanager.hpp>
#include <components/sceneutil/lightmanager.hpp>
#include <components/sceneutil/shadow.hpp>
#include <components/sceneutil/unrefqueue.hpp>
#include <components/sceneutil/positionattitudetransform.hpp>
#include <components/testing/util.hpp>
#include <components/vfs/manager.hpp>
#include <gtest/gtest.h>
#include <osg/Geode>
#include <osg/ShapeDrawable>
#include <osgDB/Registry>
#include <osgDB/ReaderWriter>
#include <bit>
#include <functional>
#include <new>
#include <limits>
#include <sstream>

namespace
{
    class LooseWeaponRoot : public osg::Group
    {
    public:
        enum class Failure { None, Reject, InsertThrow };
        Failure mFailure = Failure::None;
        std::function<void()> mAfterInsert;
        bool addChild(osg::Node* node) override
        {
            if (mFailure == Failure::Reject) return false;
            const auto result = osg::Group::addChild(node);
            if (mAfterInsert) mAfterInsert();
            if (mFailure == Failure::InsertThrow) throw std::runtime_error("injected loose weapon scene failure");
            return result;
        }
    };

    struct LooseWeaponAdmissionTest : testing::Test
    {
        // Native Cell resolves its optional World record through Environment.
        // Keep this real store context alive beyond cells and scene owners.
        MWBase::Environment mEnvironment;
        static std::string modelBytes()
        {
            osg::ref_ptr<osg::Group> node = new osg::Group;
            node->setName("Test owned native weapon model");
            std::ostringstream out;
            auto* writer = osgDB::Registry::instance()->getReaderWriterForExtension("osgt");
            if (!writer || !writer->writeNode(*node, out).success())
                throw std::runtime_error("cannot write owned weapon model");
            return out.str();
        }
        TestingOpenMW::VFSTestFile mFile{modelBytes()};
        std::unique_ptr<VFS::Manager> mVfs = TestingOpenMW::createTestVFS({
            {VFS::Path::NormalizedView("weapon.osgt"), &mFile}});
        Resource::ResourceSystem mResources{mVfs.get(), 0., nullptr};
        SceneUtil::UnrefQueue mUnref;
        osg::ref_ptr<LooseWeaponRoot> mRoot = new LooseWeaponRoot;
        osg::ref_ptr<osg::Group> mPhysicsRoot = new osg::Group;
        MWWorld::ESMStore mStore;
        ESM::ReadersCache mReaders;
        std::unique_ptr<MWWorld::WorldModel> mWorld = std::make_unique<MWWorld::WorldModel>(mStore, mReaders);
        const ESM::FormKey mBaseKey = ESM::FormKey::content("owned.esm", 0x940);
        const ESM::FormKey mCellKey = ESM::FormKey::content("owned.esm", 1);
        MWWorld::CellStore* mCell = nullptr;
        const ESM4::Weapon* mBase = nullptr;
        std::unique_ptr<MWRender::Objects> mObjects;
        std::unique_ptr<MWPhysics::PhysicsSystem> mPhysics;
        NifBullet::ActorRagdollDefinition mDefinition;
        std::array<btTransform, 1> mPoses{btTransform(btQuaternion::getIdentity(), btVector3(0, 0, 2))};
        LooseWeaponAdmissionTest()
        {
            MWClass::ESM4Takeable<ESM4::Weapon>::registerSelf();
            mEnvironment.setESMStore(mStore);
            mEnvironment.setWorldModel(*mWorld);
            mEnvironment.setResourceSystem(mResources);
            ESM4::Cell cell{}; cell.mId = ESM::RefId(ESM::FormId{1, 0}); cell.mFormKey = mCellKey;
            cell.mCellFlags = ESM4::CELL_Interior; cell.mEditorId = "LooseWeaponAdmissionCell";
            mStore.getWritable<ESM4::Cell>().insertStatic(cell, mCellKey);
            mCell = &mWorld->getCell(cell.mId);
            ESM4::Weapon base{}; base.mId = {0x940, 0}; base.mData.type = 5;
            base.mData.health = 100; base.mModel = "weapon.osgt";
            base.mEnchantment = {0x950, 0}; base.mEnchantmentPoints = 20;
            mStore.getWritable<ESM4::Weapon>().insertStatic(base, mBaseKey);
            mBase = mStore.get<ESM4::Weapon>().find(base.mId);
            NifBullet::RagdollBodyDefinition body{};
            body.mRecord = 12; body.mMass = 2; body.mInertia = {1,0,0,0,1,0,0,0,1};
            body.mShape = NifBullet::RagdollSphere{.5f};
            mDefinition.mBodies.push_back(body);
            mObjects = std::make_unique<MWRender::Objects>(&mResources, mRoot, mUnref);
            mPhysics = std::make_unique<MWPhysics::PhysicsSystem>(&mResources, mPhysicsRoot);
        }
        MWWorld::LiveCellRef<ESM4::Weapon> source(std::uint64_t serial = 1)
        {
            ESM4::Reference placed{};
            placed.mFormKey = ESM::FormKey::dynamic("owned-loose-weapon", serial);
            placed.mBaseObj = mBase->mId; placed.mBaseKey = mBaseKey;
            placed.mParent = mCell->getCell()->getId(); placed.mParentKey = mCellKey;
            placed.mPos.pos[2] = 2;
            placed.mOwner = {0x960, 0};
            MWWorld::LiveCellRef<ESM4::Weapon> result(placed, mBase);
            result.mRef.setNativeItemCondition(-0.f);
            result.mRef.setEnchantmentCharge(7.25f);
            return result;
        }
        auto prepare(const MWWorld::LiveCellRef<ESM4::Weapon>& value)
        {
            return mWorld->prepareLooseWeaponAdmission(*mCell, value, *mObjects, *mPhysics,
                "weapon.osgt", osg::Quat(), MWRender::Mask_Object, mDefinition, 1.f, mPoses, 1, -1);
        }
        void emptyPublication()
        {
            EXPECT_EQ(mCell->count(), 0u);
            EXPECT_EQ(mRoot->getNumChildren(), 0u);
            EXPECT_TRUE(mPhysics->looseObjectOwners().empty());
            EXPECT_EQ(mUnref.getSize(), 0u);
            EXPECT_EQ(mWorld->getPtrRegistryView().begin(), mWorld->getPtrRegistryView().end());
        }
    };

    TEST_F(LooseWeaponAdmissionTest, CancellationAndSuccessfulPublicationOwnTheSameNativeInstance)
    {
        auto value = source();
        const auto revision = mWorld->getPtrRegistryRevision();
        const auto last = mWorld->getLastGeneratedRefNum();
        {
            auto cancelled = prepare(value);
            ASSERT_TRUE(cancelled->isValid());
            emptyPublication();
            EXPECT_EQ(mWorld->getLastGeneratedRefNum(), last);
            EXPECT_EQ(mWorld->getPtrRegistryRevision(), revision);
            EXPECT_FALSE(value.mRef.getRefNum().isSet());
        }
        emptyPublication();
        auto prepared = prepare(value);
        const auto ptr = prepared->commit();
        ASSERT_FALSE(ptr.isEmpty());
        EXPECT_EQ(mCell->count(), 1u);
        EXPECT_EQ(ptr.getCellRef().getFormKey(), value.mRef.getFormKey());
        EXPECT_EQ(ptr.getCellRef().getRefId(), ESM::RefId(mBase->mId));
        EXPECT_EQ(ptr.getCellRef().getOwner(), ESM::RefId(ESM::FormId{0x960, 0}));
        EXPECT_EQ(std::bit_cast<std::uint32_t>(*ptr.getCellRef().getNativeItemCondition()), 0x80000000u);
        EXPECT_FLOAT_EQ(ptr.getCellRef().getEnchantmentCharge(), 7.25f);
        EXPECT_EQ(mWorld->getPtr(ptr.getCellRef().getRefNum()), ptr);
        EXPECT_NE(mObjects->getAnimation(ptr), nullptr);
        EXPECT_NE(ptr.getRefData().getBaseNode(), nullptr);
        ASSERT_TRUE(mPhysics->hasLooseObject(ptr));
        EXPECT_EQ(mPhysics->captureLooseObject(ptr).size(), 1u);
        EXPECT_FALSE(mPhysics->captureLooseObjectSceneBinding(ptr));
        EXPECT_FALSE(prepared->isValid());
        EXPECT_TRUE(prepared->commit().isEmpty());
        prepared.reset();
        EXPECT_EQ(mCell->count(), 1u);
        EXPECT_TRUE(mPhysics->hasLooseObject(ptr));
        EXPECT_NE(mObjects->getAnimation(ptr), nullptr);
        EXPECT_THROW(prepare(value), std::invalid_argument);
    }

    TEST_F(LooseWeaponAdmissionTest, InvalidNativeIdentityExtrasAndBodyNeverPublish)
    {
        for (int field = 0; field < 11; ++field)
        {
            auto value = source();
            if (field == 0) value.mRef.setCount(2);
            if (field == 1) value.mRef.setScale(.125f);
            if (field == 2) value.mRef.setNativeItemCondition(101);
            if (field == 3) value.mRef.setEnchantmentCharge(21);
            if (field == 4)
            {
                ESM4::Reference placed = *value.mRef.getNativeReference(); placed.mBaseKey = mCellKey;
                value = MWWorld::LiveCellRef<ESM4::Weapon>(placed, mBase);
            }
            if (field == 5)
            {
                ESM4::Reference placed = *value.mRef.getNativeReference(); placed.mParentKey = mBaseKey;
                value = MWWorld::LiveCellRef<ESM4::Weapon>(placed, mBase);
            }
            if (field >= 7)
            {
                ESM4::Reference placed = *value.mRef.getNativeReference();
                if (field == 7) placed.mFormKey.mNamespace.clear();
                if (field == 8) placed.mFormKey.mNamespace = "bad:namespace";
                if (field == 9) placed.mFlags = ESM4::Rec_Disabled;
                if (field == 10) placed.mFlags = ESM4::Rec_Deleted;
                value = MWWorld::LiveCellRef<ESM4::Weapon>(placed, mBase);
            }
            // Test malformed reference fields independently of the body guard.
            mDefinition.mBodies.resize(1);
            if (field == 6) mDefinition.mBodies.push_back(mDefinition.mBodies.front());
            EXPECT_THROW(prepare(value), std::invalid_argument);
            emptyPublication();
        }
        mDefinition.mBodies.resize(1);
        mPoses[0].setOrigin(btVector3(std::numeric_limits<float>::quiet_NaN(), 0, 2));
        EXPECT_THROW(prepare(source()), std::invalid_argument);
        emptyPublication();
    }

    TEST_F(LooseWeaponAdmissionTest, SceneFailuresRollBackBeforeAnyRegistryCellOrPhysicsPublication)
    {
        for (auto failure : {LooseWeaponRoot::Failure::Reject, LooseWeaponRoot::Failure::InsertThrow})
        {
            auto prepared = prepare(source());
            const auto revision = mWorld->getPtrRegistryRevision();
            const auto last = mWorld->getLastGeneratedRefNum();
            mRoot->mFailure = failure;
            EXPECT_THROW(prepared->commit(), std::runtime_error);
            emptyPublication();
            EXPECT_EQ(mWorld->getPtrRegistryRevision(), revision);
            EXPECT_EQ(mWorld->getLastGeneratedRefNum(), last);
            EXPECT_FALSE(prepared->isValid());
            mRoot->mFailure = LooseWeaponRoot::Failure::None;
        }
        auto fresh = prepare(source());
        ASSERT_FALSE(fresh->commit().isEmpty());
    }

    TEST_F(LooseWeaponAdmissionTest, LateRegistryChangesRollBackActualPublishedModel)
    {
        auto prepared = prepare(source());
        auto existing = source(2);
        const MWWorld::Ptr unrelated(mCell->insert(&existing), mCell);
        mRoot->mAfterInsert = [&] { mWorld->registerPtr(unrelated); };
        EXPECT_THROW(prepared->commit(), std::logic_error);
        EXPECT_EQ(mCell->count(), 1u);
        EXPECT_EQ(mWorld->getPtr(unrelated.getCellRef().getRefNum()), unrelated);
        EXPECT_EQ(mRoot->getNumChildren(), 0u);
        EXPECT_TRUE(mPhysics->looseObjectOwners().empty());
        EXPECT_EQ(mUnref.getSize(), 0u);
        EXPECT_FALSE(prepared->isValid());
        mRoot->mAfterInsert = {};
        auto fresh = prepare(source());
        ASSERT_FALSE(fresh->commit().isEmpty());
        EXPECT_EQ(mCell->count(), 2u);
    }

    TEST_F(LooseWeaponAdmissionTest, RetiredWorldAndExternalOwnersRejectBeforeTheirBorrowedData)
    {
        auto prepared = prepare(source());
        mWorld->clear();
        EXPECT_FALSE(prepared->isValid());
        EXPECT_TRUE(prepared->commit().isEmpty());
        prepared.reset();
        mCell = &mWorld->getCell(ESM::RefId(ESM::FormId{1, 0}));
        prepared = prepare(source());
        mObjects.reset();
        EXPECT_FALSE(prepared->isValid());
        EXPECT_TRUE(prepared->commit().isEmpty());
        prepared.reset();
        mObjects = std::make_unique<MWRender::Objects>(&mResources, mRoot, mUnref);
        prepared = prepare(source());
        mPhysics.reset();
        EXPECT_FALSE(prepared->isValid());
        EXPECT_TRUE(prepared->commit().isEmpty());
        prepared.reset();
        mPhysics = std::make_unique<MWPhysics::PhysicsSystem>(&mResources, mPhysicsRoot);
        prepared = prepare(source());
        mWorld.reset();
        EXPECT_FALSE(prepared->isValid());
        EXPECT_TRUE(prepared->commit().isEmpty());
        prepared.reset();
    }

    TEST_F(LooseWeaponAdmissionTest, SceneCallbackClearingManagedCellsRollsBackBeforeBorrowedCellAccess)
    {
        auto prepared = prepare(source());
        mRoot->mAfterInsert = [&] { mWorld->clear(); };
        EXPECT_THROW(prepared->commit(), std::logic_error);
        EXPECT_EQ(mRoot->getNumChildren(), 0u);
        EXPECT_TRUE(mPhysics->looseObjectOwners().empty());
        EXPECT_EQ(mUnref.getSize(), 0u);
        EXPECT_FALSE(prepared->isValid());
        EXPECT_TRUE(prepared->commit().isEmpty());
        prepared.reset();
        mRoot->mAfterInsert = {};
        mCell = &mWorld->getCell(ESM::RefId(ESM::FormId{1, 0}));
        emptyPublication();
        auto fresh = prepare(source());
        ASSERT_FALSE(fresh->commit().isEmpty());
    }

    TEST_F(LooseWeaponAdmissionTest, RegistryLifetimeGuardSurvivesAddressReuseAndDeletedReference)
    {
        alignas(MWWorld::WorldModel) std::byte storage[sizeof(MWWorld::WorldModel)];
        auto* owner = new (storage) MWWorld::WorldModel(mStore, mReaders);
        auto value = std::make_unique<MWWorld::LiveCellRef<ESM4::Weapon>>(source());
        const std::array<MWWorld::Ptr, 1> inserted{MWWorld::Ptr(value.get(), mCell)};
        auto pending = owner->preparePtrReplacement({}, inserted);
        ASSERT_TRUE(pending.isValid());
        std::destroy_at(owner);
        value.reset();
        owner = new (storage) MWWorld::WorldModel(mStore, mReaders);
        EXPECT_FALSE(pending.isValid());
        EXPECT_THROW(pending.commit(), std::logic_error);
        std::destroy_at(owner);
    }
}

TEST(CellRefNativeCondition, SwapsOnlySupportedConditionStorageAcrossItemVariants)
{
    ESM::CellRef projectedRecord{};
    projectedRecord.mOwner = ESM::RefId(ESM::FormId{0x801, 0});
    projectedRecord.mEnchantmentCharge = 7.25f;
    ESM4::Reference placedRecord{};
    placedRecord.mOwner = {0x802, 0};
    placedRecord.mFormKey = ESM::FormKey::dynamic("condition-swap", 1);
    MWWorld::CellRef projected(projectedRecord), placed(placedRecord);
    placed.setNativeItemCondition(-0.f);
    placed.setEnchantmentCharge(6.5f);
    ASSERT_TRUE(projected.supportsNativeItemCondition());
    ASSERT_TRUE(placed.supportsNativeItemCondition());
    ASSERT_TRUE(projected.swapNativeItemCondition(placed));
    EXPECT_EQ(std::bit_cast<std::uint32_t>(*projected.getNativeItemCondition()), 0x80000000u);
    EXPECT_FALSE(placed.getNativeItemCondition());
    EXPECT_FLOAT_EQ(projected.getEnchantmentCharge(), 7.25f);
    EXPECT_FLOAT_EQ(placed.getEnchantmentCharge(), 6.5f);
    EXPECT_EQ(projected.getOwner(), projectedRecord.mOwner);
    EXPECT_EQ(placed.getOwner(), ESM::RefId(placedRecord.mOwner));
    EXPECT_EQ(placed.getFormKey(), placedRecord.mFormKey);
    ESM4::ActorCharacter actorRecord{};
    MWWorld::CellRef actor(actorRecord);
    EXPECT_FALSE(actor.supportsNativeItemCondition());
    EXPECT_FALSE(projected.swapNativeItemCondition(actor));
    EXPECT_FALSE(actor.swapNativeItemCondition(projected));
    EXPECT_EQ(std::bit_cast<std::uint32_t>(*projected.getNativeItemCondition()), 0x80000000u);
    ASSERT_TRUE(projected.swapNativeItemCondition(placed));
    EXPECT_FALSE(projected.getNativeItemCondition());
    EXPECT_EQ(std::bit_cast<std::uint32_t>(*placed.getNativeItemCondition()), 0x80000000u);
}

TEST_F(LooseWeaponAdmissionTest, CompoundHooksRejectIncompletePairsAndStaleResourcesBeforeLogicalPublication)
{
    struct Context
    {
        LooseWeaponAdmissionTest* fixture;
        unsigned validations = 0, publications = 0;
        bool rejectInitially = false;
        static bool validate(void* opaque) noexcept
        {
            auto& c = *static_cast<Context*>(opaque);
            ++c.validations;
            if (c.validations == 2)
            {
                EXPECT_EQ(c.fixture->mRoot->getNumChildren(), 1u);
                EXPECT_EQ(c.fixture->mPhysics->looseObjectOwners().size(), 1u);
                EXPECT_EQ(c.fixture->mCell->count(), 0u);
            }
            return !c.rejectInitially && c.validations != 2;
        }
        static void publish(void* opaque) noexcept
        { ++static_cast<Context*>(opaque)->publications; }
    } context{this};
    auto prepared = prepare(source());
    MWWorld::WorldModel::LooseWeaponPublicationHooks incomplete{&context, Context::validate, nullptr};
    EXPECT_THROW(prepared->commit(incomplete), std::invalid_argument);
    EXPECT_EQ(context.validations, 0u);
    emptyPublication();
    MWWorld::WorldModel::LooseWeaponPublicationHooks hooks{&context, Context::validate, Context::publish};
    context.rejectInitially = true;
    EXPECT_TRUE(prepared->commit(hooks).isEmpty());
    EXPECT_EQ(context.validations, 1u);
    EXPECT_EQ(context.publications, 0u);
    emptyPublication();
    context.rejectInitially = false;
    context.validations = 0;
    EXPECT_THROW(prepared->commit(hooks), std::logic_error);
    EXPECT_EQ(context.validations, 2u);
    EXPECT_EQ(context.publications, 0u);
    emptyPublication();
    EXPECT_FALSE(prepared->isValid());
}

TEST_F(LooseWeaponAdmissionTest, CompoundPublicationHookRunsOnceAfterFallibleAdmissionsBeforeCellSplice)
{
    struct Context
    {
        LooseWeaponAdmissionTest* fixture;
        unsigned validations = 0, publications = 0;
        static bool validate(void* opaque) noexcept
        { ++static_cast<Context*>(opaque)->validations; return true; }
        static void publish(void* opaque) noexcept
        {
            auto& c = *static_cast<Context*>(opaque);
            ++c.publications;
            EXPECT_EQ(c.fixture->mRoot->getNumChildren(), 1u);
            EXPECT_EQ(c.fixture->mCell->count(), 0u);
        }
    } context{this};
    MWWorld::WorldModel::LooseWeaponPublicationHooks hooks{&context, Context::validate, Context::publish};
    auto prepared = prepare(source());
    const auto published = prepared->commit(hooks);
    ASSERT_FALSE(published.isEmpty());
    EXPECT_EQ(context.validations, 2u);
    EXPECT_EQ(context.publications, 1u);
    EXPECT_EQ(mCell->count(), 1u);
    EXPECT_EQ(mWorld->getPtr(published.getCellRef().getRefNum()), published);
    EXPECT_TRUE(prepared->commit(hooks).isEmpty());
    EXPECT_EQ(context.publications, 1u);
}

namespace
{
    TEST_F(LooseWeaponAdmissionTest, NativePhysicalRootPoseMatchesManagedWeaponPlacementWithoutLogicalMutation)
    {
        auto value = source();
        mDefinition.mBodies.front().mNodeRecord = 0;
        mDefinition.mBodies.front().mBoneBind = osg::Matrixf::identity();
        const auto rotation = osg::Quat(osg::PI_2, osg::Vec3f(0, 0, 1));
        auto position = value.mRef.getPosition();
        position.rot[2] = -osg::PI_2f;
        value.mRef.setPosition(position);
        value.mData.setPosition(position);
        const auto expected = osg::Matrixf::rotate(rotation) * osg::Matrixf::translate(0, 0, 2);
        const std::array<NifBullet::RagdollBoneWorldPose, 1> bones{{{0, expected}}};
        const auto poses = NifBullet::ragdollBodyWorldPoses(mDefinition, bones);
        auto prepared = mWorld->prepareLooseWeaponAdmission(*mCell, value, *mObjects, *mPhysics,
            "weapon.osgt", rotation, MWRender::Mask_Object, mDefinition,
            NifBullet::RagdollNativeLengthScale, poses, 1, -1);
        const auto ptr = prepared->commit();
        ASSERT_FALSE(ptr.isEmpty());
        const auto reference = *ptr.getCellRef().getNativeReference();
        const auto number = ptr.getCellRef().getRefNum();
        const auto revision = mWorld->getPtrRegistryRevision();
        const auto root = mPhysics->captureLooseObjectRootPose(ptr);
        for (unsigned i = 0; i < 16; ++i)
            EXPECT_NEAR(root.ptr()[i], expected.ptr()[i], .0003f) << i;
        EXPECT_EQ(ptr.getCellRef().getFormKey(), reference.mFormKey);
        EXPECT_EQ(ptr.getCellRef().getRefNum(), number);
        EXPECT_EQ(mWorld->getPtrRegistryRevision(), revision);
        EXPECT_EQ(mCell->count(), 1u);
        ASSERT_TRUE(ptr.getCellRef().getNativeItemCondition());
        EXPECT_EQ(std::bit_cast<std::uint32_t>(*ptr.getCellRef().getNativeItemCondition()), 0x80000000u);
        EXPECT_FLOAT_EQ(ptr.getCellRef().getEnchantmentCharge(), 7.25f);
        ASSERT_NE(ptr.getRefData().getBaseNode(), nullptr);
        const auto* node = ptr.getRefData().getBaseNode();
        const auto scene = osg::Matrixf::rotate(node->getAttitude())
            * osg::Matrixf::translate(node->getPosition());
        for (unsigned i = 0; i < 16; ++i)
            EXPECT_NEAR(root.ptr()[i], scene.ptr()[i], .0003f) << i;
    }
}

TEST_F(LooseWeaponAdmissionTest, PreparedPickupResourceCancellationPreservesRenderingAndLooseCollision)
{
    auto admission = prepare(source());
    const auto ptr = admission->commit();
    ASSERT_FALSE(ptr.isEmpty());
    const auto node = osg::ref_ptr<osg::Node>(ptr.getRefData().getBaseNode());
    const auto pose = mPhysics->captureLooseObject(ptr);
    {
        auto rendering = mObjects->prepareModelRemoval(ptr);
        auto physics = mPhysics->prepareObjectRemoval(ptr);
        ASSERT_TRUE(rendering->isValid());
        ASSERT_TRUE(physics->isValid());
    }
    EXPECT_EQ(ptr.getRefData().getBaseNode(), node);
    EXPECT_NE(mObjects->getAnimation(ptr), nullptr);
    EXPECT_TRUE(mPhysics->hasLooseObject(ptr));
    EXPECT_EQ(mPhysics->captureLooseObject(ptr)[0].mPose, pose[0].mPose);
    EXPECT_EQ(mUnref.getSize(), 0u);
    EXPECT_EQ(ptr.getCellRef().getCount(), 1);
}

TEST_F(LooseWeaponAdmissionTest, PreparedPickupResourceCommitDetachesModelAndLooseBodyWithoutDeletingReference)
{
    auto admission = prepare(source());
    const auto ptr = admission->commit();
    ASSERT_FALSE(ptr.isEmpty());
    const auto node = osg::ref_ptr<osg::Node>(ptr.getRefData().getBaseNode());
    {
        auto rendering = mObjects->prepareModelRemoval(ptr);
        auto physics = mPhysics->prepareObjectRemoval(ptr);
        ASSERT_TRUE(rendering->isValid());
        ASSERT_TRUE(physics->isValid());
        ASSERT_TRUE(rendering->commit());
        ASSERT_TRUE(physics->commit());
        EXPECT_FALSE(rendering->commit());
        EXPECT_FALSE(physics->commit());
    }
    EXPECT_EQ(node->getNumParents(), 0u);
    EXPECT_EQ(ptr.getRefData().getBaseNode(), nullptr);
    EXPECT_EQ(mObjects->getAnimation(ptr), nullptr);
    EXPECT_FALSE(mPhysics->hasLooseObject(ptr));
    EXPECT_EQ(mUnref.getSize(), 1u);
    EXPECT_EQ(ptr.getCellRef().getCount(), 1);
    EXPECT_EQ(mWorld->getPtr(ptr.getCellRef().getRefNum()), ptr);
}

TEST_F(LooseWeaponAdmissionTest, PreparedPickupResourceStaleCountRejectsWithoutDetaching)
{
    auto admission = prepare(source());
    const auto ptr = admission->commit();
    ASSERT_FALSE(ptr.isEmpty());
    {
        auto rendering = mObjects->prepareModelRemoval(ptr);
        auto physics = mPhysics->prepareObjectRemoval(ptr);
        ptr.getCellRef().setCount(2);
        EXPECT_FALSE(rendering->commit());
        EXPECT_FALSE(physics->commit());
    }
    EXPECT_NE(ptr.getRefData().getBaseNode(), nullptr);
    EXPECT_NE(mObjects->getAnimation(ptr), nullptr);
    EXPECT_TRUE(mPhysics->hasLooseObject(ptr));
    EXPECT_EQ(mUnref.getSize(), 0u);
    ptr.getCellRef().setCount(1);
}

TEST_F(LooseWeaponAdmissionTest, PreparedPickupResourceStaticCollisionCancelsAndCommitsWithoutDestructorRelock)
{
    osg::ref_ptr<osg::Geode> geode = new osg::Geode;
    geode->addDrawable(new osg::ShapeDrawable(new osg::Box(osg::Vec3f(), 2.f)));
    std::ostringstream data;
    auto* writer = osgDB::Registry::instance()->getReaderWriterForExtension("osgt");
    ASSERT_TRUE(writer && writer->writeNode(*geode, data).success());
    TestingOpenMW::VFSTestFile file{data.str()};
    auto vfs = TestingOpenMW::createTestVFS({{VFS::Path::NormalizedView("static.osgt"), &file}});
    Resource::ResourceSystem resources(vfs.get(), 0., nullptr);
    auto* scene = resources.getSceneManager();
    scene->setShaderPath(std::filesystem::path(OPENMW_PROJECT_SOURCE_DIR) / "files/shaders");
    auto defines = Shader::getDefaultDefines();
    for (const auto& [name, value] : SceneUtil::ShadowManager::getShadowsDisabledDefines())
        defines[name] = value;
    osg::ref_ptr<SceneUtil::LightManager> lights = new SceneUtil::LightManager(SceneUtil::LightSettings{}, &resources);
    for (const auto& [name, value] : lights->getLightDefines())
        defines[name] = value;
    scene->getShaderManager().setGlobalDefines(defines);
    MWPhysics::PhysicsSystem physics(&resources, mPhysicsRoot);
    auto value = source();
    const MWWorld::Ptr ptr(mCell->insert(&value), mCell);
    mWorld->registerPtr(ptr);
    physics.addObject(ptr, VFS::Path::NormalizedView("static.osgt"), osg::Quat());
    ASSERT_NE(physics.getObject(ptr), nullptr);
    const auto* original = physics.getObject(ptr);
    {
        auto cancelled = physics.prepareObjectRemoval(ptr);
        ASSERT_TRUE(cancelled->isValid());
    }
    EXPECT_EQ(physics.getObject(ptr), original);
    {
        auto removal = physics.prepareObjectRemoval(ptr);
        ASSERT_TRUE(removal->commit());
        EXPECT_FALSE(removal->commit());
    }
    EXPECT_EQ(physics.getObject(ptr), nullptr);
    EXPECT_EQ(ptr.getCellRef().getCount(), 1);
    EXPECT_EQ(mWorld->getPtr(ptr.getCellRef().getRefNum()), ptr);
}

TEST_F(LooseWeaponAdmissionTest, ResolvedScaleKeepsSceneCollisionAndRigidRootInAgreement)
{
    unsigned serial = 1;
    for (const float scale : {.01f, .13f, 2.f, 10.f})
    for (const bool bodyT : {false, true})
    {
        SCOPED_TRACE(scale);
        SCOPED_TRACE(bodyT);
        auto value = source(serial++);
        value.mRef.setScale(scale);
        auto& body = mDefinition.mBodies.front();
        body.mNodeRecord = 0;
        body.mBoneBind = osg::Matrixf::translate(3,-4,5);
        body.mUsesRigidBodyTransform = bodyT;
        body.mTranslation = {.05f,-.1f,.2f};
        body.mRotation = osg::Quat(.3, osg::Vec3f(1,0,0));
        const osg::Quat rotation(osg::PI_2, osg::Vec3f(0,0,1));
        const auto expected = osg::Matrixf::rotate(rotation) * osg::Matrixf::translate(0,0,2);
        // A rigid physical bone keeps scaled translation and unit rotation.
        // Its renderer counterpart retains scale on the reference node.
        const auto boneWorld = osg::Matrixf::translate(3*scale,-4*scale,5*scale) * expected;
        const std::array<NifBullet::RagdollBoneWorldPose, 1> bones{{{0,boneWorld}}};
        const auto scaled = NifBullet::ragdollDefinitionWithNativeScaledProperties(mDefinition, scale);
        const auto poses = NifBullet::ragdollBodyWorldPoses(scaled, bones);
        auto position = value.mRef.getPosition(); position.rot[2] = -osg::PI_2f;
        value.mRef.setPosition(position); value.mData.setPosition(position);
        auto prepared = mWorld->prepareLooseWeaponAdmission(*mCell, value, *mObjects, *mPhysics,
            "weapon.osgt", rotation, MWRender::Mask_Object, mDefinition,
            NifBullet::RagdollNativeLengthScale, poses, 1, -1);
        ASSERT_TRUE(prepared->isValid());
        const auto ptr = prepared->commit(); ASSERT_FALSE(ptr.isEmpty());
        EXPECT_EQ(ptr.getCellRef().getScale(), scale);
        EXPECT_EQ(ptr.getRefData().getBaseNode()->getScale(), osg::Vec3f(scale,scale,scale));
        const auto root = mPhysics->captureLooseObjectRootPose(ptr);
        for (unsigned i=0; i<16; ++i) EXPECT_NEAR(root.ptr()[i], expected.ptr()[i], .0003f) << i;
        const auto states = mPhysics->captureLooseObject(ptr);
        const auto center = states[0].mPose.getOrigin();
        const float radius = .5f * scale * NifBullet::RagdollNativeLengthScale;
        const osg::Vec3f to(center.x(),center.y(),center.z());
        const auto hit = mPhysics->castRay(to + osg::Vec3f(radius+100,0,0), to, {}, {}, -1, -1);
        ASSERT_TRUE(hit.mHit); EXPECT_EQ(hit.mHitObject, ptr);
        EXPECT_NEAR(hit.mHitPos.x(), to.x()+radius, .003f);
        auto packed = mPhysics->captureLooseObjectPackedVelocities(ptr);
        packed[0].mVelocities.mLinear = {.125f,-.25f,.5f,7.f};
        packed[0].mVelocities.mAngular = {.1f,.2f,-.3f,-0.f};
        mPhysics->restoreLooseObject(ptr, states, packed);
        const auto restored = mPhysics->captureLooseObject(ptr);
        for (unsigned axis=0; axis<3; ++axis)
            EXPECT_NEAR(restored[0].mLinearVelocity[axis],
                double(packed[0].mVelocities.mLinear[axis])*NifBullet::RagdollNativeLengthScale, 1e-6);
        EXPECT_EQ(mPhysics->captureLooseObjectPackedVelocities(ptr)[0].mVelocities, packed[0].mVelocities);
        ptr.getCellRef().setScale(1);
        EXPECT_THROW(mPhysics->captureLooseObjectRootPose(ptr), std::invalid_argument);
        ptr.getCellRef().setScale(scale);
        EXPECT_NO_THROW(mPhysics->captureLooseObjectRootPose(ptr));
        // Rebuild the physical owner from its saved pose/velocity payload.
        // Scene/reference scale stays authoritative across readmission.
        mPhysics->removeLooseObject(ptr);
        auto resumed = mPhysics->prepareLooseObject(ptr,scaled,
            NifBullet::RagdollNativeLengthScale,poses,1,-1);
        ASSERT_TRUE(mPhysics->commitLooseObject(*resumed));
        mPhysics->restoreLooseObject(ptr,restored,packed);
        EXPECT_EQ(mPhysics->captureLooseObjectPackedVelocities(ptr)[0].mVelocities,packed[0].mVelocities);
        const auto resumedRoot = mPhysics->captureLooseObjectRootPose(ptr);
        for (unsigned i=0; i<16; ++i) EXPECT_NEAR(resumedRoot.ptr()[i],expected.ptr()[i],.0003f) << i;
        mPhysics->removeLooseObject(ptr); mObjects->removeObject(ptr);
    }
}

TEST_F(LooseWeaponAdmissionTest, AdmissionScalesOriginalBodyOffsetBeforeReferenceRelocation)
{
    unsigned serial = 1;
    for (const bool plain : {false, true})
    for (const float scale : {.63f, 2.f})
    {
        SCOPED_TRACE(plain);
        SCOPED_TRACE(scale);
        auto value = source(serial++);
        value.mRef.setScale(scale);
        auto& body = mDefinition.mBodies.front();
        body.mNodeRecord = 0;
        body.mBoneBind = osg::Matrixf::identity();
        const float q = std::bit_cast<float>(0x3f3504f3u);
        body.mUsesRigidBodyTransform = !plain;
        body.mTranslation = {.25f, -.5f, .125f};
        body.mRotation = osg::Quat(q, 0, 0, q);
        const osg::Matrixf child(0,-1,0,0, 1,0,0,0, 0,0,1,0, 3,4,5,1);
        mDefinition.mReferenceRoot = 0;
        mDefinition.mReferenceCollisionSource = NifBullet::ActorRagdollDefinition::ReferenceCollisionSource{
            1, "child", body.mRecord, child, body.mUsesRigidBodyTransform, body.mTranslation, body.mRotation};
        const auto relocated = NifBullet::ragdollNativeRelocatedBodyOffset(
            child, body, Nif::NativeTransformPrecision::Single);
        body.mUsesRigidBodyTransform = true;
        body.mTranslation = relocated.mPosition;
        body.mRotation = osg::Quat(relocated.mRotation[0], relocated.mRotation[1],
            relocated.mRotation[2], relocated.mRotation[3]);
        // Independent original clone+registration results, not the scaler under
        // test. Admission must use the same offset when recovering the root.
        const std::array<unsigned, 3> position = plain
            ? std::array<unsigned, 3>{1054569834u, 1058164295u, 1060561369u}
            : scale == .63f ? std::array<unsigned, 3>{1051927422u, 1053588484u, 3201562808u}
                           : std::array<unsigned, 3>{1043786456u, 3197254732u, 3180491326u};
        const std::array<unsigned, 4> rotation = plain
            ? std::array<unsigned, 4>{0, 0, 3207922931u, 1060439283u}
            : std::array<unsigned, 4>{1056964607u, 1056964607u, 3204448255u, 1056964607u};
        const auto f = [](unsigned bits) { return std::bit_cast<float>(bits); };
        const float length = NifBullet::RagdollNativeLengthScale;
        const std::array<btTransform, 1> poses{{btTransform(
            btQuaternion(f(rotation[0]), f(rotation[1]), f(rotation[2]), f(rotation[3])),
            btVector3(double(f(position[0])) * length, double(f(position[1])) * length,
                double(f(position[2])) * length + 2))}};
        auto prepared = mWorld->prepareLooseWeaponAdmission(*mCell, value, *mObjects, *mPhysics,
            "weapon.osgt", osg::Quat(), MWRender::Mask_Object, mDefinition, length, poses, 1, -1);
        ASSERT_TRUE(prepared->isValid());
        const auto ptr = prepared->commit();
        ASSERT_FALSE(ptr.isEmpty());
        const auto root = mPhysics->captureLooseObjectRootPose(ptr);
        const auto expected = osg::Matrixf::translate(0, 0, 2);
        for (unsigned i = 0; i < 16; ++i)
            EXPECT_NEAR(root.ptr()[i], expected.ptr()[i], 1e-5f) << i;
        EXPECT_EQ(mDefinition.mReferenceCollisionSource->mBodyTranslation, osg::Vec3f(.25f,-.5f,.125f));
        EXPECT_EQ(ptr.getRefData().getBaseNode()->getScale(), osg::Vec3f(scale,scale,scale));
        mPhysics->removeLooseObject(ptr);
        mObjects->removeObject(ptr);
    }
}

TEST_F(LooseWeaponAdmissionTest, UnresolvedOrNonfiniteReferenceScalesNeverPublish)
{
    for (const float scale : {-2.f,0.f,.005f,.125f,10.01f,
            std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()})
    {
        auto value = source(); value.mRef.setScale(scale);
        EXPECT_THROW(prepare(value), std::invalid_argument);
        emptyPublication();
    }
}

TEST_F(LooseWeaponAdmissionTest, PreparedCollisionRejectsChangedReferenceScale)
{
    auto value = source();
    const MWWorld::Ptr ptr(&value,mCell);
    auto prepared = mPhysics->prepareLooseObject(ptr,mDefinition,1.f,mPoses,1,-1);
    ASSERT_TRUE(mPhysics->validatePreparedLooseObject(*prepared));
    value.mRef.setScale(2);
    EXPECT_FALSE(mPhysics->validatePreparedLooseObject(*prepared));
    EXPECT_FALSE(mPhysics->commitLooseObject(*prepared));
    EXPECT_FALSE(mPhysics->hasLooseObject(ptr));
    value.mRef.setScale(1);
    ASSERT_TRUE(mPhysics->commitLooseObject(*prepared));
    mPhysics->removeLooseObject(ptr);
}

namespace
{
    using Admission = MWWorld::WorldModel::LooseWeaponAdmission;

    TEST_F(LooseWeaponAdmissionTest, GroupSharesNewCellRootAndPublishesDistinctStableReferencesTogether)
    {
        const std::array values{source(1),source(2)};
        const std::array<Admission,2> requests{{
            {*mCell,values[0],*mObjects,*mPhysics,"weapon.osgt",osg::Quat(),MWRender::Mask_Object,mDefinition,1,mPoses,1,-1},
            {*mCell,values[1],*mObjects,*mPhysics,"weapon.osgt",osg::Quat(),MWRender::Mask_Object,mDefinition,1,mPoses,1,-1}}};
        const auto last = mWorld->getLastGeneratedRefNum();
        auto prepared = mWorld->prepareLooseWeaponAdmissions(requests);
        ASSERT_EQ(prepared->references().size(),2u);
        const auto first = prepared->references()[0], second = prepared->references()[1];
        EXPECT_NE(first.getCellRef().getRefNum(),second.getCellRef().getRefNum());
        EXPECT_EQ(mWorld->getLastGeneratedRefNum(),last);
        emptyPublication();
        ASSERT_EQ(prepared->commit(),first);
        EXPECT_EQ(mCell->count(),2u);
        ASSERT_EQ(mRoot->getNumChildren(),1u);
        EXPECT_EQ(mRoot->getChild(0)->asGroup()->getNumChildren(),2u);
        EXPECT_EQ(mWorld->getDynamicNativePtr(values[0].mRef.getFormKey()),first);
        EXPECT_EQ(mWorld->getDynamicNativePtr(values[1].mRef.getFormKey()),second);
        EXPECT_TRUE(mPhysics->hasLooseObject(first)); EXPECT_TRUE(mPhysics->hasLooseObject(second));
        EXPECT_EQ(mPhysics->looseObjectOwners().size(),2u);
        EXPECT_FALSE(values[0].mRef.getRefNum().isSet()); EXPECT_FALSE(values[1].mRef.getRefNum().isSet());
        EXPECT_FALSE(prepared->isValid()); EXPECT_TRUE(prepared->commit().isEmpty());
        prepared.reset();
        EXPECT_TRUE(mPhysics->hasLooseObject(first)); EXPECT_TRUE(mPhysics->hasLooseObject(second));
    }

    TEST_F(LooseWeaponAdmissionTest, GroupCancellationAndMalformedSecondMemberPreservePublicIdentities)
    {
        std::array values{source(1),source(2)};
        const std::array<Admission,2> requests{{
            {*mCell,values[0],*mObjects,*mPhysics,"weapon.osgt",osg::Quat(),MWRender::Mask_Object,mDefinition,1,mPoses,1,-1},
            {*mCell,values[1],*mObjects,*mPhysics,"weapon.osgt",osg::Quat(),MWRender::Mask_Object,mDefinition,1,mPoses,1,-1}}};
        const auto last = mWorld->getLastGeneratedRefNum();
        const auto revision = mWorld->getPtrRegistryRevision();
        { auto cancelled = mWorld->prepareLooseWeaponAdmissions(requests); EXPECT_TRUE(cancelled->isValid()); }
        emptyPublication();
        EXPECT_THROW(mWorld->prepareLooseWeaponAdmissions({}),std::invalid_argument);
        values[1].mRef.setScale(.125f);
        EXPECT_THROW(mWorld->prepareLooseWeaponAdmissions(requests),std::invalid_argument);
        values[1] = source(1);
        EXPECT_THROW(mWorld->prepareLooseWeaponAdmissions(requests),std::invalid_argument);
        emptyPublication();
        EXPECT_EQ(mWorld->getLastGeneratedRefNum(),last); EXPECT_EQ(mWorld->getPtrRegistryRevision(),revision);
        EXPECT_FALSE(values[0].mRef.getRefNum().isSet()); EXPECT_FALSE(values[1].mRef.getRefNum().isSet());
    }

    TEST_F(LooseWeaponAdmissionTest, SecondCellSceneFailureRollsBackEveryEarlierGroupMember)
    {
        ESM4::Cell cell{}; cell.mId = ESM::RefId(ESM::FormId{2,0});
        cell.mFormKey = ESM::FormKey::content("owned.esm",2); cell.mCellFlags = ESM4::CELL_Interior;
        cell.mEditorId = "SecondLooseWeaponAdmissionCell";
        mStore.getWritable<ESM4::Cell>().insertStatic(cell,cell.mFormKey);
        auto& secondCell = mWorld->getCell(cell.mId);
        const auto first = source(1);
        auto placed = *source(2).mRef.getNativeReference();
        placed.mParent = cell.mId; placed.mParentKey = cell.mFormKey;
        MWWorld::LiveCellRef<ESM4::Weapon> second(placed,mBase);
        const std::array<Admission,2> requests{{
            {*mCell,first,*mObjects,*mPhysics,"weapon.osgt",osg::Quat(),MWRender::Mask_Object,mDefinition,1,mPoses,1,-1},
            {secondCell,second,*mObjects,*mPhysics,"weapon.osgt",osg::Quat(),MWRender::Mask_Object,mDefinition,1,mPoses,1,-1}}};
        for (int outcome = 0; outcome < 4; ++outcome)
        {
            SCOPED_TRACE(outcome);
            const auto failure = outcome == 0 ? LooseWeaponRoot::Failure::Reject
                : outcome == 1 ? LooseWeaponRoot::Failure::InsertThrow : LooseWeaponRoot::Failure::None;
            unsigned calls = 0;
            mRoot->mFailure = LooseWeaponRoot::Failure::None;
            auto prepared = mWorld->prepareLooseWeaponAdmissions(requests);
            mRoot->mAfterInsert = [&] {
                ++calls;
                if (failure == LooseWeaponRoot::Failure::Reject || calls == 2) mRoot->mFailure = failure;
                if (outcome == 2 && calls == 2)
                {
                    const auto ptr = prepared->references()[0];
                    auto position = ptr.getRefData().getPosition(); position.pos[0] = 1;
                    ptr.getRefData().setPosition(position);
                }
                if (outcome == 3 && calls == 2)
                    prepared->references()[0].getRefData().getBaseNode()->setAttitude(
                        osg::Quat(.5,osg::Vec3f(0,0,1)));
            };
            EXPECT_ANY_THROW(prepared->commit());
            EXPECT_FALSE(prepared->isValid());
            emptyPublication(); EXPECT_EQ(secondCell.count(),0u);
        }
        mRoot->mAfterInsert = {}; mRoot->mFailure = LooseWeaponRoot::Failure::None;
    }

    TEST_F(LooseWeaponAdmissionTest, FinalGroupGuardSeesBothPhysicalOwnersBeforeRollingBackWithoutSourcePublication)
    {
        const std::array values{source(1),source(2)};
        const std::array<Admission,2> requests{{
            {*mCell,values[0],*mObjects,*mPhysics,"weapon.osgt",osg::Quat(),MWRender::Mask_Object,mDefinition,1,mPoses,1,-1},
            {*mCell,values[1],*mObjects,*mPhysics,"weapon.osgt",osg::Quat(),MWRender::Mask_Object,mDefinition,1,mPoses,1,-1}}};
        auto prepared = mWorld->prepareLooseWeaponAdmissions(requests);
        struct Context
        {
            LooseWeaponAdmissionTest* mFixture;
            MWWorld::WorldModel::PreparedLooseWeaponAdmission* mPrepared;
            unsigned mGuards = 0, mPublications = 0;
            static bool validate(void* opaque) noexcept
            {
                auto& context = *static_cast<Context*>(opaque);
                if (++context.mGuards == 1) return true;
                for (const auto& ptr : context.mPrepared->references())
                    EXPECT_TRUE(context.mFixture->mPhysics->hasLooseObject(ptr));
                EXPECT_EQ(context.mFixture->mCell->count(),0u);
                EXPECT_EQ(context.mFixture->mWorld->getPtrRegistryView().begin(),
                    context.mFixture->mWorld->getPtrRegistryView().end());
                return false;
            }
            static void publish(void* opaque) noexcept { ++static_cast<Context*>(opaque)->mPublications; }
        } context{this,prepared.get()};
        MWWorld::WorldModel::LooseWeaponPublicationHooks hooks{&context,Context::validate,Context::publish};
        EXPECT_ANY_THROW(prepared->commit(hooks));
        EXPECT_EQ(context.mGuards,2u); EXPECT_EQ(context.mPublications,0u);
        emptyPublication();
    }
}
