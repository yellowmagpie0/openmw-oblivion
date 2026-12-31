#include <games/oblivion/world/dropdistance.hpp>
#include <components/esm4/weapontype.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include "oblivionweapondrop.hpp"
#include <components/esm4/loadcrea.hpp>
#include <components/esm3/loadnpc.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <games/oblivion/world/oblivioninteraction.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include "oblivionownership.hpp"
#include "oblivionprofileservices.hpp"
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/luamanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <games/oblivion/mechanics/oblivionmelee.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <games/oblivion/scene/oblivionnpcanimation.hpp>
#include <apps/openmw/mwrender/looseobjectscenebinding.hpp>
#include <apps/openmw/mwrender/objects.hpp>
#include <apps/openmw/mwrender/renderingmanager.hpp>
#include <apps/openmw/mwrender/vismask.hpp>
#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <apps/openmw/mwphysics/collisiontype.hpp>
#include <games/oblivion/rules/dropplacement.hpp>
#include <components/esm/exteriorcelllocation.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadbook.hpp>
#include <games/oblivion/rules/bipedmodel.hpp>
#include <games/oblivion/rules/crimerules.hpp>
#include <apps/openmw/mwclass/esm4base.hpp>
#include <variant>
#include <components/esm4/loadcell.hpp>
#include <components/esm4/loadfact.hpp>
#include <components/esm4/loadglob.hpp>
#include <components/misc/convert.hpp>
#include <components/misc/resourcehelpers.hpp>
#include <components/resource/niffilemanager.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/nifbullet/actorragdollphysics.hpp>
#include <components/nifbullet/ragdollbonepose.hpp>
#include <components/sceneutil/positionattitudetransform.hpp>
#include <components/sceneutil/actorragdollpose.hpp>
#include <bit>
#include <cmath>
#include <set>
#include <functional>
#include <stdexcept>
#include <type_traits>
#include <array>
#include <tuple>

namespace MWWorld
{
    namespace
    {
        const void* looseEquipmentBase(const ConstPtr& ptr)
        {
            if (ptr.isEmpty()) return nullptr;
            if (ptr.getType() == ESM::REC_WEAP4) return ptr.get<ESM4::Weapon>()->mBase;
            if (ptr.getType() == ESM::REC_MISC4) return ptr.get<ESM4::MiscItem>()->mBase;
            if (ptr.getType() == ESM::REC_CLOT4) return ptr.get<ESM4::Clothing>()->mBase;
            if (ptr.getType() == ESM::REC_AMMO4) return ptr.get<ESM4::Ammunition>()->mBase;
            if (ptr.getType() == ESM::REC_KEYM4) return ptr.get<ESM4::Key>()->mBase;
            if (ptr.getType() == ESM::REC_LIGH4) return ptr.get<ESM4::Light>()->mBase;
            if (ptr.getType() == ESM::REC_INGR4) return ptr.get<ESM4::Ingredient>()->mBase;
            if (ptr.getType() == ESM::REC_APPA4) return ptr.get<ESM4::Apparatus>()->mBase;
            if (ptr.getType() == ESM::REC_BOOK4) return ptr.get<ESM4::Book>()->mBase;
            if (ptr.getType() == ESM::REC_ARMO4) return ptr.get<ESM4::Armor>()->mBase;
            return nullptr;
        }

        std::optional<ESM::FormKey> looseEquipmentBaseKey(const ESMStore& store, const ConstPtr& ptr)
        {
            if (!looseEquipmentBase(ptr)) return std::nullopt;
            if (ptr.getType() == ESM::REC_WEAP4)
            {
                const auto* base = ptr.get<ESM4::Weapon>()->mBase;
                return store.get<ESM4::Weapon>().search(base->mId) == base
                    ? store.get<ESM4::Weapon>().findFormKey(base->mId) : std::nullopt;
            }
            if (ptr.getType() == ESM::REC_MISC4)
            {
                const auto* base = ptr.get<ESM4::MiscItem>()->mBase;
                return store.get<ESM4::MiscItem>().search(base->mId) == base
                    ? store.get<ESM4::MiscItem>().findFormKey(base->mId) : std::nullopt;
            }
            if (ptr.getType() == ESM::REC_CLOT4)
            {
                const auto* base = ptr.get<ESM4::Clothing>()->mBase;
                return store.get<ESM4::Clothing>().search(base->mId) == base
                    ? store.get<ESM4::Clothing>().findFormKey(base->mId) : std::nullopt;
            }
            if (ptr.getType() == ESM::REC_AMMO4)
            {
                const auto* base = ptr.get<ESM4::Ammunition>()->mBase;
                return store.get<ESM4::Ammunition>().search(base->mId) == base
                    ? store.get<ESM4::Ammunition>().findFormKey(base->mId) : std::nullopt;
            }
            if (ptr.getType() == ESM::REC_KEYM4)
            {
                const auto* base = ptr.get<ESM4::Key>()->mBase;
                return store.get<ESM4::Key>().search(base->mId) == base
                    ? store.get<ESM4::Key>().findFormKey(base->mId) : std::nullopt;
            }
            if (ptr.getType() == ESM::REC_LIGH4)
            {
                const auto* base = ptr.get<ESM4::Light>()->mBase;
                return store.get<ESM4::Light>().search(base->mId) == base
                    ? store.get<ESM4::Light>().findFormKey(base->mId) : std::nullopt;
            }
            if (ptr.getType() == ESM::REC_INGR4)
            {
                const auto* base = ptr.get<ESM4::Ingredient>()->mBase;
                return store.get<ESM4::Ingredient>().search(base->mId) == base
                    ? store.get<ESM4::Ingredient>().findFormKey(base->mId) : std::nullopt;
            }
            if (ptr.getType() == ESM::REC_APPA4)
            {
                const auto* base = ptr.get<ESM4::Apparatus>()->mBase;
                return store.get<ESM4::Apparatus>().search(base->mId) == base
                    ? store.get<ESM4::Apparatus>().findFormKey(base->mId) : std::nullopt;
            }
            if (ptr.getType() == ESM::REC_BOOK4)
            {
                const auto* base = ptr.get<ESM4::Book>()->mBase;
                return store.get<ESM4::Book>().search(base->mId) == base
                    ? store.get<ESM4::Book>().findFormKey(base->mId) : std::nullopt;
            }
            const auto* base = ptr.get<ESM4::Armor>()->mBase;
            return store.get<ESM4::Armor>().search(base->mId) == base
                ? store.get<ESM4::Armor>().findFormKey(base->mId) : std::nullopt;
        }
    }

    void World::Game::validateLooseWeaponState(const World& gameWorld, const ESM4::RuntimeState& state)
    {
        const ESM::FormKeyResolver resolver(gameWorld.mContentFiles);
        std::map<ESM::FormKey,const ESM4::RuntimeReferenceState*> references;
        for (const auto& reference : state.mReferences) references.emplace(reference.mKey,&reference);
        for (const auto& [key, snapshot] : state.mNativeLooseWeapons)
        {
            const auto* weapon = gameWorld.mStore.get<ESM4::Weapon>().search(snapshot.mBase);
            const auto* armor = gameWorld.mStore.get<ESM4::Armor>().search(snapshot.mBase);
            const auto* misc = gameWorld.mStore.get<ESM4::MiscItem>().search(snapshot.mBase);
            const auto* clothing = gameWorld.mStore.get<ESM4::Clothing>().search(snapshot.mBase);
            const auto* ammunition = gameWorld.mStore.get<ESM4::Ammunition>().search(snapshot.mBase);
            const auto* keyItem = gameWorld.mStore.get<ESM4::Key>().search(snapshot.mBase);
            const auto* light = gameWorld.mStore.get<ESM4::Light>().search(snapshot.mBase);
            const auto* ingredient = gameWorld.mStore.get<ESM4::Ingredient>().search(snapshot.mBase);
            const auto* apparatus = gameWorld.mStore.get<ESM4::Apparatus>().search(snapshot.mBase);
            const auto* book = gameWorld.mStore.get<ESM4::Book>().search(snapshot.mBase);
            if (int(weapon != nullptr) + int(armor != nullptr) + int(misc != nullptr)
                + int(clothing != nullptr) + int(ammunition != nullptr) + int(keyItem != nullptr)
                + int(light != nullptr) + int(ingredient != nullptr) + int(apparatus != nullptr)
                + int(book != nullptr) > 1)
                throw std::runtime_error("loose equipment base has ambiguous native types");
            const ESM::Path* selected = nullptr;
            if (weapon) selected = &weapon->mModel;
            else if (misc) selected = &misc->mModel;
            else if (ammunition) selected = &ammunition->mModel;
            else if (keyItem) selected = &keyItem->mModel;
            else if (light) selected = &light->mModel;
            else if (ingredient) selected = &ingredient->mModel;
            else if (apparatus) selected = &apparatus->mModel;
            else if (book) selected = &book->mModel;
            else if (clothing || armor)
            {
                const auto found = references.find(key);
                if (found == references.end() || found->second->mBase != snapshot.mBase)
                    throw std::runtime_error("loose shield snapshot has no matching native reference");
                const auto& reference = *found->second;
                std::array<ESM4::OwnershipLayer,3> layers{};
                layers[0].mOwner = reference.mOwner.value_or(ESM::FormKey{});
                if (const auto* placed = gameWorld.mStore.get<ESM4::Reference>().search(key);
                    layers[0].mOwner.isNull() && placed && !placed->mDoor.destDoor.isZeroOrUnset())
                {
                    const auto* destination = gameWorld.mStore.get<ESM4::Reference>().search(placed->mDoor.destDoor);
                    if (!destination) throw std::runtime_error("loose shield teleport destination is unresolved");
                    if (const auto saved = references.find(destination->mFormKey); saved != references.end())
                        layers[1].mOwner = saved->second->mOwner.value_or(ESM::FormKey{});
                    else layers[1].mOwner = resolver.toFormKey(destination->mOwner);
                }
                if (layers[0].mOwner.isNull() && layers[1].mOwner.isNull())
                {
                    const auto* cell = gameWorld.mStore.get<ESM4::Cell>().search(reference.mCell);
                    if (!cell) throw std::runtime_error("loose shield CELL owner is unresolved");
                    const auto owner = state.mCellOwners.find(cell->mFormKey);
                    layers[2].mOwner = owner != state.mCellOwners.end()
                        ? owner->second : resolver.toFormKey(cell->mOwner);
                }
                const auto owner = ESM4::resolveOwnership(ESM4::OwnershipReferenceKind::Other,layers).mOwner;
                if (!owner.isNull())
                {
                    const auto ownerId = resolver.toFormId(owner);
                    if (!ownerId || !gameWorld.mStore.hasEsm4ContentRecord(ESM::RefId(*ownerId)))
                        throw std::runtime_error("loose shield owner is unresolved");
                }
                const auto* npc = gameWorld.mStore.get<ESM4::Npc>().search(owner);
                selected = &ESM4::bipedModelForSex(
                    clothing ? clothing->mModelMaleWorld : armor->mModelMaleWorld,
                    clothing ? clothing->mModelFemaleWorld : armor->mModelFemaleWorld,
                    npc && (npc->mBaseConfig.tes4.flags & ESM4::Npc::TES4_Female));
            }
            if (!selected || selected->empty()
                || MWClass::ESM4Impl::isMarkerModel(selected->getNormalized().value())
                || MWClass::ESM4Impl::isLodModel(selected->getNormalized().value())
                || Misc::ResourceHelpers::correctMeshPath(selected->getNormalized()).value() != snapshot.mModel)
                throw std::runtime_error("native loose equipment snapshot does not match its winning base/world model");
        }
    }

    void World::Game::captureLooseWeaponState(const World& gameWorld, ESM4::RuntimeState& state)
    {
        state.mNativeLooseWeapons = gameWorld.runtimeStorage()->mOblivionLooseWeaponStates ? *gameWorld.runtimeStorage()->mOblivionLooseWeaponStates : NativeLooseWeaponStates{};
        if (!gameWorld.mPhysics) return;
        for (const auto& ptr : gameWorld.mPhysics->looseObjectOwners())
        {
            const auto binding = gameWorld.mPhysics->captureLooseObjectSceneBinding(ptr);
            // Generic low-level admissions have no native scene authority.
            // They remain separate from production native weapon publication.
            if (!binding) continue;
            const auto key = ptr.getCellRef().getFormKey();
            if (ptr.getCellRef().getCount() <= 0 || ptr.mRef->isDeleted())
            {
                state.mNativeLooseWeapons.erase(key);
                continue;
            }
            if (!looseEquipmentBase(ptr) || !ptr.isInCell() || key.isNull()
                || !ptr.getCellRef().getNativeReference()
                || gameWorld.mWorldModel.getPtr(ptr.getCellRef().getRefNum()) != ptr)
                throw std::logic_error("native loose weapon save has no live registered WEAP reference");
            const auto baseKey = looseEquipmentBaseKey(gameWorld.mStore,ptr);
            const auto model = ptr.getClass().getCorrectedModel(ptr);
            if (!baseKey || model.empty())
                throw std::runtime_error("native loose weapon save cannot resolve its winning base/model");
            const auto file = gameWorld.mResourceSystem->getNifFileManager()->get(model);
            const auto definition = NifBullet::loadWeaponReferenceRagdollDefinition(*file);
            if (!binding->matches(definition))
                throw std::runtime_error("native loose weapon save asset does not match its scene binding");
            state.mNativeLooseWeapons[key] = gameWorld.mPhysics->captureLooseObjectSnapshot(ptr, *baseKey, model.value());
        }
    }

    bool World::Game::restoreLooseWeaponScene(const World& gameWorld, const Ptr& ptr, MWRender::Objects& objects,
        MWPhysics::PhysicsSystem& physics, const VFS::Path::Normalized& model, const osg::Quat& rotation)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !looseEquipmentBase(ptr))
            return false;
        const auto key = ptr.getCellRef().getFormKey();
        const auto retained = gameWorld.runtimeStorage()->mOblivionLooseWeaponStates;
        const ESM4::RuntimeLooseWeapon* saved = nullptr;
        if (retained)
            if (const auto found = retained->find(key); found != retained->end()) saved = &found->second;
        // Old saves have identity/extras but no recoverable physical history.
        // A declared drop starts at its saved reference pose with zero velocity.
        const bool legacyDrop = !saved && ptr.getCellRef().getNativeDropRelations().mDropper.has_value();
        if (!saved && !legacyDrop) return false;
        if (gameWorld.mPhysics.get() != &physics || !ptr.isInCell() || !ptr.getCellRef().getNativeReference()
            || ptr.getCellRef().getCount() <= 0 || !ptr.getRefData().isEnabled()
            || ptr.getRefData().getBaseNode() || key.isNull()
            || gameWorld.mWorldModel.getPtr(ptr.getCellRef().getRefNum()) != ptr)
            throw std::invalid_argument("native loose weapon load requires its current registered reference and physics");
        const auto* base = looseEquipmentBase(ptr);
        const auto baseKey = looseEquipmentBaseKey(gameWorld.mStore,ptr);
        if (!baseKey
            || model.empty() || ptr.getClass().getCorrectedModel(ptr) != model)
            throw std::invalid_argument("native loose weapon load cannot resolve its winning base/model");
        const auto position = ptr.getRefData().getPosition();
        const float scale = ptr.getCellRef().getScale();
        const std::weak_ptr<const char> identity = gameWorld.mWorldLifetime;
        const auto generation = gameWorld.mClearGeneration;
        const auto revision = gameWorld.mWorldModel.getPtrRegistryRevision();
        const auto number = ptr.getCellRef().getRefNum();
        const auto referenceValid = [&gameWorld, identity, generation, number, key, ptr] {
            if (identity.expired() || gameWorld.mClearGeneration != generation) return false;
            const auto current = gameWorld.mWorldModel.getPtr(number);
            return !current.isEmpty() && current == ptr && current.getCellRef().getFormKey() == key;
        };
        const auto current = [&] {
            // Check World/cache/registry ownership before touching a borrowed
            // reference that a scene callback might have retired.
            return !identity.expired() && gameWorld.mClearGeneration == generation
                && gameWorld.runtimeStorage()->mOblivionLooseWeaponStates == retained && gameWorld.mPhysics.get() == &physics
                && gameWorld.mWorldModel.getPtrRegistryRevision() == revision
                && referenceValid()
                && looseEquipmentBase(ptr) == base && looseEquipmentBaseKey(gameWorld.mStore,ptr) == baseKey
                && ptr.getClass().getCorrectedModel(ptr) == model;
        };
        const auto file = gameWorld.mResourceSystem->getNifFileManager()->get(model);
        const auto definition = NifBullet::loadWeaponReferenceRagdollDefinition(*file);
        if (!current()) throw std::runtime_error("native loose weapon source changed during load");
        auto view = objects.prepareModel(ptr, std::string(model.value()), rotation, MWRender::Mask_Object,
            &definition, referenceValid);
        if (!current()) throw std::runtime_error("native loose weapon source changed during model preparation");
        std::unique_ptr<MWPhysics::PreparedLooseObject> body;
        if (saved)
            body = physics.prepareLooseObjectSnapshot(ptr, definition, *saved, *baseKey, model.value(),
                MWPhysics::CollisionType_World | MWPhysics::CollisionType_LooseObject,
                MWPhysics::CollisionType_AnyPhysical, view->looseSceneBinding());
        else
        {
            const auto scaled = NifBullet::ragdollDefinitionWithNativeScaledProperties(definition, scale);
            const auto root = osg::Matrixf::rotate(rotation) * osg::Matrixf::translate(position.asVec3());
            std::vector<NifBullet::RagdollBoneWorldPose> bones;
            for (const auto& item : scaled.mBodies)
            {
                auto bind = item.mBoneBind;
                bind.setTrans(bind.getTrans() * scale);
                bones.push_back({item.mNodeRecord, bind * root});
            }
            const auto poses = NifBullet::ragdollBodyWorldPoses(scaled, bones);
            body = physics.prepareLooseObject(ptr, scaled, NifBullet::RagdollNativeLengthScale, poses,
                MWPhysics::CollisionType_World | MWPhysics::CollisionType_LooseObject,
                MWPhysics::CollisionType_AnyPhysical, view->looseSceneBinding());
        }
        bool modelPublished = false, bodyPublished = false;
        try
        {
            if (!current() || !objects.validatePreparedModel(*view) || !physics.validatePreparedLooseObject(*body)
                || !objects.commitModel(*view))
                throw std::runtime_error("native loose weapon scene admission changed before publication");
            modelPublished = true;
            if (!current() || !objects.validatePublishedModel(*view) || !physics.commitLooseObject(*body))
                throw std::runtime_error("native loose weapon body admission changed before publication");
            bodyPublished = true;
            if (!current() || !objects.validatePublishedModel(*view) || !physics.hasLooseObject(ptr))
                throw std::runtime_error("native loose weapon ownership changed during publication");
            return true;
        }
        catch (...)
        {
            if (bodyPublished && body->hasLiveOwner()) physics.removeLooseObject(ptr);
            if (modelPublished && view->hasLiveOwner()) objects.rollbackModelAdmission(*view);
            throw;
        }
    }

    void synchronizeLooseWeaponPoses(World& world, MWPhysics::PhysicsSystem& physics)
    {
        if (world.getGameProfile() != ESM::GameProfile::Oblivion) return;
        if (world.getRayCasting() != &physics)
            throw std::invalid_argument("loose weapon synchronization requires the current World physics owner");
        struct Pose
        {
            Ptr mPtr;
            NifBullet::RagdollBonePoseWriteback mFrame;
            osg::Matrixf mRoot;
            ESM::Position mPosition;
            std::shared_ptr<const MWRender::LooseObjectSceneBinding> mBinding;
            osg::ref_ptr<MWRender::ObjectAnimation> mAnimation;
            std::vector<NifBullet::RagdollBoneWorldPose> mBones;
        };
        std::vector<Pose> poses;
        const auto owners = physics.looseObjectOwners();
        poses.reserve(owners.size());
        // Validate every borrowed reference and captured rigid root before
        // publishing a prefix of a frame. Capture waits for physics workers.
        for (const auto& ptr : owners)
        {
            if (!looseEquipmentBase(ptr) || !ptr.isInCell()
                || !ptr.getCellRef().getNativeReference()
                || world.getWorldModel().getPtr(ptr.getCellRef().getRefNum()) != ptr)
                throw std::logic_error("loose weapon pose has no live native world reference");
            const auto binding = physics.captureLooseObjectSceneBinding(ptr);
            auto animation = binding ? binding->lockAnimation(ptr) : osg::ref_ptr<MWRender::ObjectAnimation>{};
            if (binding && !animation)
                throw std::logic_error("loose weapon pose has no current published scene binding");
            const auto* node = ptr.getRefData().getBaseNode();
            const auto initial = node
                ? osg::Matrixf::rotate(node->getAttitude()) * osg::Matrixf::translate(node->getPosition())
                : osg::Matrixf::rotate(Misc::Convert::makeOsgQuat(ptr.getRefData().getPosition()))
                    * osg::Matrixf::translate(ptr.getRefData().getPosition().asVec3());
            const auto frame = physics.captureLooseObjectRootFrame(ptr, initial);
            auto root = frame.mWorld.mRotation.toOsgMatrix();
            root.setTrans(frame.mWorld.mTranslation);
            std::array<float,9> rotation;
            for (unsigned row=0;row<3;++row)
                for (unsigned column=0;column<3;++column)
                    rotation[row*3+column]=root(column,row);
            const osg::Vec3f translation(root.getTrans());
            const auto placement=ESM4::physicalDroppedItemPlacement(rotation,
                {translation.x(),translation.y(),translation.z()});
            auto position = ptr.getRefData().getPosition();
            for (unsigned axis = 0; axis < 3; ++axis)
            {
                if (frame.mWorldChangeMask & 1) position.pos[axis] = placement.mPosition.pos[axis];
                if (frame.mWorldChangeMask & 2) position.rot[axis] = placement.mPosition.rot[axis];
            }
            poses.push_back({ptr,frame,root,position,binding,std::move(animation),
                physics.captureLooseObjectWorldBones(ptr)});
        }
        // Advance retained locals only after every reference/frame is valid,
        // before cell migration can dispatch any external observers.
        for (const auto& pose : poses)
            physics.commitLooseObjectRootFrame(pose.mPtr, pose.mFrame);
        for (const auto& pose : poses)
        {
            auto ptr=pose.mPtr;
            if (pose.mBinding && !pose.mBinding->isValidFor(ptr, true))
                throw std::logic_error("loose weapon scene binding retired before pose publication");
            if (pose.mFrame.mWorldChangeMask)
                ptr.getRefData().setPosition(pose.mPosition);
            const auto* cell=ptr.getCell()->getCell();
            if ((pose.mFrame.mWorldChangeMask & 1) && cell->isExterior())
            {
                const auto location=ESM::positionToExteriorCellLocation(
                    pose.mPosition.pos[0],pose.mPosition.pos[1],cell->getWorldSpace());
                if (location != cell->getExteriorCellLocation())
                    ptr=world.moveObject(ptr,pose.mPosition.asVec3(),false);
            }
            if (auto* node=ptr.getRefData().getBaseNode())
            {
                // Keep the physical rotation, independently of its approximate
                // Euler projection. Reference scale remains on this node.
                node->setPosition(pose.mFrame.mWorld.mTranslation);
                node->setAttitude(pose.mRoot.getRotate());
            }
            if (!pose.mBones.empty())
            {
                if (!pose.mAnimation || !pose.mAnimation->getLoosePhysicalPose())
                    throw std::logic_error("articulated loose graph has no current renderer binding");
                pose.mAnimation->getLoosePhysicalPose()->applyWorldBones(pose.mBones, pose.mFrame.mWorld);
            }
        }
    }

    namespace
    {
        bool sameFloat(std::optional<float> a, std::optional<float> b) noexcept
        {
            return a.has_value() == b.has_value()
                && (!a || std::bit_cast<std::uint32_t>(*a) == std::bit_cast<std::uint32_t>(*b));
        }
        ESM::FormId nativeOwner(const ESM::RefId& id)
        {
            if (id.empty()) return {};
            const auto* native = id.getIf<ESM::FormId>();
            if (!native) throw std::invalid_argument("weapon drop requires native ownership identities");
            return *native;
        }
    }

    struct PreparedEquippedWeaponDrops::Data
    {
        struct Entry
        {
            Ptr mActor, mItem;
            CellStore* mCell;
            MWRender::ESM4EquipmentAnimation* mAnimation;
            std::optional<MWRender::ESM4EquipmentAnimation::CarriedWeaponDrop> mCarried;
            CellRef mSource, mSourceAfter, mActorBefore, mActorAfter, mDestination;
            bool mHasWear, mHasEnchantmentCharge;
            const ESM4::Npc* mNpc;
            const ESM4::Weapon* mWeapon;
            const ESM4::Cell* mCellBase;
            const ESM4::Npc* mCellNpcOwner;
            const ESM4::Faction* mCellFactionOwner;
            const ESM4::GlobalVariable* mGlobal;
            ESM::FormId mGlobalId;
            ESM::FormId mCellOwner;
            std::optional<std::int32_t> mCellRank;
            std::vector<std::pair<std::uint32_t, std::int8_t>> mFactions;
            std::string mWeaponModel;
            ESM::RefId mNpcId, mWeaponId, mCellId, mItemId;
            bool mActorEnabled;
            std::uint32_t mWeaponFlags, mWeaponType, mWeaponHealth;
            ESM::FormId mEnchantment;
            std::uint32_t mEnchantmentPoints;
            std::shared_ptr<InventoryStore::PreparedEquippedWeaponRemoval> mRemoval;
            std::unique_ptr<World::Game::PreparedOblivionEquipmentNotification> mNotification;
            const ESM4::Creature* mCreature = nullptr;
            bool mPlayerDefault = false;
            std::shared_ptr<const NifBullet::ActorRagdollDefinition> mReferenceDefinition;
            const ESM4::Armor* mArmor = nullptr;
            std::optional<MWRender::ESM4EquipmentAnimation::CarriedShieldPose> mShieldPose{};
            std::string mWorldModel{}, mMaleWorldModel{}, mFemaleWorldModel{};
            ESM::FormId mWorldOwner{};
            const ESM4::Npc* mWorldNpcOwner = nullptr;
            const ESM4::Faction* mWorldFactionOwner = nullptr;
            std::uint32_t mWorldOwnerFlags = 0;
            struct SelectionDefinition
            {
                ESM::RefId mId;
                const ESM4::Weapon* mRecord;
                std::uint32_t mType, mDamage, mHealth;
                float mSpeed;
            };
            std::vector<SelectionDefinition> mSelectionDefinitions;

            std::span<const ESM4::ActorFaction> factions() const
            {
                return mCreature ? mCreature->mFactions : mNpc->mFactions;
            }

            bool actorBaseCurrent(const ESMStore& store) const
            {
                if (mPlayerDefault)
                    return mActor.getType() == ESM::NPC::sRecordId
                        && mActor.getCellRef().getRefId() == ESM::RefId::stringRefId("Player")
                        && store.get<ESM4::Npc>().search(mNpcId) == mNpc;
                if (mCreature)
                    return mActor.getType() == ESM::REC_CREA4
                        && mActor.get<ESM4::Creature>()->mBase == mCreature
                        && store.get<ESM4::Creature>().search(mNpcId) == mCreature;
                return mActor.getType() == ESM::REC_NPC_4
                    && mActor.get<ESM4::Npc>()->mBase == mNpc
                    && store.get<ESM4::Npc>().search(mNpcId) == mNpc;
            }

            bool selectionDefinitionsCurrent(const ESMStore& store) const
            {
                for (const auto& before : mSelectionDefinitions)
                {
                    const auto* weapon = store.get<ESM4::Weapon>().search(before.mId);
                    if (weapon != before.mRecord || (weapon && (weapon->mData.type != before.mType
                        || weapon->mData.damage != before.mDamage || weapon->mData.health != before.mHealth
                        || !sameFloat(weapon->mData.speed, before.mSpeed)))) return false;
                }
                return true;
            }

            bool destinationBaseCurrent(const Ptr& reference) const
            {
                return mArmor ? reference.getType() == ESM::REC_ARMO4
                        && reference.get<ESM4::Armor>()->mBase == mArmor
                    : reference.getType() == ESM::REC_WEAP4
                        && reference.get<ESM4::Weapon>()->mBase == mWeapon;
            }

            std::optional<ESM::Position> mDefaultPlacementSource = std::nullopt;

            bool baseCurrent(const ESMStore& store) const
            {
                if (!mArmor)
                    return store.get<ESM4::Weapon>().search(mWeaponId) == mWeapon
                        && mWeapon->mModel.getOriginal() == mWeaponModel && mWeapon->mFlags == mWeaponFlags
                        && mWeapon->mData.type == mWeaponType && mWeapon->mData.health == mWeaponHealth
                        && mWeapon->mEnchantment == mEnchantment && mWeapon->mEnchantmentPoints == mEnchantmentPoints;
                // New dropped REFRs have no teleport. Direct/CELL owner fields
                // are guarded by current(); retain both roles and raw NPC sex
                // so final validation requires no model/path allocation.
                const auto* owner = store.get<ESM4::Npc>().search(ESM::RefId(mWorldOwner));
                return store.get<ESM4::Armor>().search(mWeaponId) == mArmor
                    && mArmor->mFlags == mWeaponFlags && mArmor->mArmorFlags == mWeaponType
                    && mArmor->mData.health == mWeaponHealth && mArmor->mEnchantment == mEnchantment
                    && mArmor->mEnchantmentPoints == mEnchantmentPoints
                    && mArmor->mModelMaleWorld.getOriginal() == mMaleWorldModel
                    && mArmor->mModelFemaleWorld.getOriginal() == mFemaleWorldModel
                    && owner == mWorldNpcOwner && (!owner || owner->mBaseConfig.tes4.flags == mWorldOwnerFlags)
                    && store.get<ESM4::Faction>().search(ESM::RefId(mWorldOwner)) == mWorldFactionOwner;
            }

            bool carriedCurrent(const ESMStore& store) const
            {
                // Player default drops depend on the winning world model and
                // reference placement, independently of either view's hand pose.
                if (mPlayerDefault) return true;
                if (!mCarried) return false;
                if (!mShieldPose) return mAnimation->isCurrentCarriedWeaponDrop(*mCarried, store);
                const auto placement = MWRender::resolveOblivionActorDropPlacement(mActor, store);
                return placement && mAnimation->isCurrentCarriedShieldPose(*mShieldPose)
                    && mCarried->mBody.mDefinition
                    && mCarried->mBody.mDefinition->mSourceHash == mShieldPose->mAttachment.mSourceHash
                    && mCarried->mAnchor.matchesCurrentScene(*placement);
            }
        };
        World* mWorld;
        MWPhysics::PhysicsSystem* mPhysics;
        std::unique_ptr<World::Game::PreparedOblivionDynamicReferenceKey> mKeys;
        std::vector<Entry> mEntries;
        std::unique_ptr<WorldModel::PreparedLooseWeaponAdmission> mAdmission;
        std::unique_ptr<MWBase::LuaManager::PreparedSceneAdditions> mLua;
        bool mConsumed = false;
        WorldModel::LooseWeaponPublicationHooks mHooks;

        bool current() const noexcept
        {
            if (mConsumed || !mKeys->isValid() || mWorld->getRayCasting() != mPhysics || !mLua->isValid()) return false;
            const auto& store = mWorld->getStore();
            if (mAdmission->references().size() != mEntries.size()) return false;
            for (std::size_t index = 0; index < mEntries.size(); ++index)
            {
                const auto& e = mEntries[index];
                // Tokens must be checked before any borrowed actor, item,
                // cell or animation can be dereferenced after external work.
                if (!e.mRemoval->isValid() || !e.mNotification->isValid()
                    || (!e.mPlayerDefault && (!e.mCarried || e.mCarried->mBody.mPose.mBindingIdentity.expired()))) return false;
                const auto& source = e.mItem.getCellRef();
                if (e.mDefaultPlacementSource)
                {
                    const auto& current = e.mActor.getRefData().getPosition();
                    for (unsigned axis = 0; axis < 3; ++axis)
                        if (std::bit_cast<std::uint32_t>(current.pos[axis])
                                != std::bit_cast<std::uint32_t>(e.mDefaultPlacementSource->pos[axis])
                            || std::bit_cast<std::uint32_t>(current.rot[axis])
                                != std::bit_cast<std::uint32_t>(e.mDefaultPlacementSource->rot[axis])) return false;
                }
                const auto& destination = mAdmission->references()[index].getCellRef();
                const auto* placed = destination.getNativeReference();
                const auto* expected = e.mDestination.getNativeReference();
                if (!e.destinationBaseCurrent(mAdmission->references()[index])
                    || mAdmission->references()[index].getCell() != e.mCell
                    || !placed || placed->mId != expected->mId || placed->mFormKey != expected->mFormKey
                    || placed->mBaseObj != expected->mBaseObj || placed->mBaseKey != expected->mBaseKey
                    || placed->mParent != expected->mParent || placed->mParentKey != expected->mParentKey
                    || placed->mFlags != expected->mFlags || placed->mOwner != expected->mOwner
                    || placed->mGlobal != expected->mGlobal || placed->mFactionRank != expected->mFactionRank
                    || placed->mDoor.destDoor != expected->mDoor.destDoor
                    || !sameFloat(placed->mScale, expected->mScale)
                    || !sameFloat(destination.getNativeItemCondition(), e.mDestination.getNativeItemCondition())
                    || !sameFloat(destination.getEnchantmentCharge(), e.mDestination.getEnchantmentCharge())
                    || destination.getNativeDropRelations() != e.mDestination.getNativeDropRelations()) return false;
                for (unsigned axis = 0; axis < 3; ++axis)
                    if (!sameFloat(placed->mPos.pos[axis], expected->mPos.pos[axis])
                        || !sameFloat(placed->mPos.rot[axis], expected->mPos.rot[axis])) return false;
                if (e.mPlayerDefault)
                {
                    const auto* combat = MWMechanics::combatService(*mWorld);
                    const auto* values = combat ? combat->findActorValues(ESM::FormKey::dynamic("player", 1)) : nullptr;
                    if (!values || values->mActor != ESM::FormKey::dynamic("player", 1)) return false;
                }
                const auto* actor = e.mActor.getCellRef().getNativeActor();
                const auto* before = e.mActorBefore.getNativeActor();
                const bool identity = e.mPlayerDefault ? e.mActor == mWorld->getPlayerPtr()
                    : actor && before && actor->mFormKey == before->mFormKey && actor->mBaseObj == before->mBaseObj
                        && actor->mFlags == before->mFlags
                        && mWorld->getWorldModel().getPtr(e.mActor.getCellRef().getRefNum()) == e.mActor;
                if (!identity || e.mActor.getCell() != e.mCell
                    || !e.actorBaseCurrent(store)
                    || !e.baseCurrent(store) || !e.selectionDefinitionsCurrent(store)
                    || store.get<ESM4::Cell>().search(e.mCellId) != e.mCellBase
                    || MWWorld::Game::getCellOwner(*mWorld, *e.mCellBase) != e.mCellOwner
                    || e.mCellBase->mOwnershipRank != e.mCellRank
                    || store.get<ESM4::Npc>().search(ESM::RefId(e.mCellOwner)) != e.mCellNpcOwner
                    || store.get<ESM4::Faction>().search(ESM::RefId(e.mCellOwner)) != e.mCellFactionOwner
                    || store.get<ESM4::GlobalVariable>().search(ESM::RefId(e.mGlobalId)) != e.mGlobal
                    || e.factions().size() != e.mFactions.size()
                    || source.getRefId() != e.mItemId
                    || e.mActor.getCellRef().getCount(false) != e.mActorBefore.getCount(false)
                    || e.mActor.getRefData().isEnabled() != e.mActorEnabled
                    || source.getOwner() != e.mSource.getOwner()
                    || source.getNativeOwnershipRank() != e.mSource.getNativeOwnershipRank()
                    || source.getNativeOwnershipGlobal() != e.mSource.getNativeOwnershipGlobal()
                    || !sameFloat(source.getNativeItemCondition(), e.mSource.getNativeItemCondition())
                    || source.getCharge() != e.mSource.getCharge()
                    || !sameFloat(source.getChargeIntRemainder(), e.mSource.getChargeIntRemainder())
                    || !sameFloat(source.getEnchantmentCharge(), e.mSource.getEnchantmentCharge())
                    || !source.hasNativeItemScale(e.mSource.getNativeItemScale())
                    || e.mActor.getCellRef().getNativeDropRelations() != e.mActorBefore.getNativeDropRelations()
                    || !e.carriedCurrent(store)) return false;
                for (std::size_t i = 0; i < e.mFactions.size(); ++i)
                    if (e.factions()[i].faction != e.mFactions[i].first
                        || e.factions()[i].rank != e.mFactions[i].second) return false;
            }
            return true;
        }
        static bool validate(void* context) noexcept
        {
            auto& d = *static_cast<Data*>(context);
            return d.current() && (!d.mHooks.mValidate || d.mHooks.mValidate(d.mHooks.mContext)) && d.current();
        }
        static void publish(void* context) noexcept
        {
            auto& d = *static_cast<Data*>(context);
            if (d.mHooks.mPublish) d.mHooks.mPublish(d.mHooks.mContext);
            for (auto& e : d.mEntries)
            {
                if ((e.mHasWear && !e.mItem.getCellRef().swapNativeItemCondition(e.mSourceAfter))
                    || (e.mHasEnchantmentCharge && !e.mItem.getCellRef().swapNativeEnchantmentCharge(e.mSourceAfter))
                    || !e.mRemoval->commit() || !e.mActor.getCellRef().swapNativeDropRelations(e.mActorAfter))
                    std::terminate(); // Validated participants cannot fail in this callback-free interval.
            }
            if (!d.mLua->commit() || !d.mKeys->commit()) std::terminate();
            for (auto& e : d.mEntries)
                if (!e.mNotification->commit()) std::terminate();
        }
    };

    PreparedEquippedWeaponDrops::PreparedEquippedWeaponDrops(std::unique_ptr<Data> data) : mData(std::move(data)) {}
    PreparedEquippedWeaponDrops::~PreparedEquippedWeaponDrops() = default;
    bool PreparedEquippedWeaponDrops::isValid() const
    { return mData && mData->current() && mData->mAdmission->isValid(); }
    std::span<const Ptr> PreparedEquippedWeaponDrops::references() const noexcept
    { return mData ? mData->mAdmission->references() : std::span<const Ptr>{}; }
    Ptr PreparedEquippedWeaponDrops::commit(const WorldModel::LooseWeaponPublicationHooks& hooks)
    {
        if (bool(hooks.mValidate) != bool(hooks.mPublish))
            throw std::invalid_argument("equipped weapon drop requires both compound hooks");
        if (!isValid()) return {};
        mData->mHooks = hooks;
        const Ptr result = mData->mAdmission->commit({mData.get(), Data::validate, Data::publish});
        mData->mConsumed = true;
        return result;
    }

    std::optional<Ptr> World::Game::dropInventoryLooseItem(World& gameWorld,
        const Ptr& actor, const Ptr& item, size_t count, float cursorX, float cursorY)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || item.isEmpty()) return std::nullopt;
        const ESM::RefId sourceId = item.getCellRef().getRefId();
        const auto admit = [&]<class Record>(const Record* baseDefinition) -> std::optional<Ptr> {
            constexpr bool isWeapon = std::is_same_v<Record, ESM4::Weapon>;
            constexpr bool isArmor = std::is_same_v<Record, ESM4::Armor>;
            constexpr bool isClothing = std::is_same_v<Record, ESM4::Clothing>;
            constexpr bool isAmmunition = std::is_same_v<Record, ESM4::Ammunition>;
            constexpr bool isKey = std::is_same_v<Record, ESM4::Key>;
            constexpr bool isLight = std::is_same_v<Record, ESM4::Light>;
            constexpr bool isIngredient = std::is_same_v<Record, ESM4::Ingredient>;
            constexpr bool isApparatus = std::is_same_v<Record, ESM4::Apparatus>;
            constexpr bool isBook = std::is_same_v<Record, ESM4::Book>;
            constexpr bool isStackable = isAmmunition || isLight || isBook || std::is_same_v<Record, ESM4::MiscItem>;
            constexpr auto nativeType = isWeapon ? ESM4::REC_WEAP
                : isClothing ? ESM4::REC_CLOT : isAmmunition ? ESM4::REC_AMMO
                : isKey ? ESM4::REC_KEYM : isLight ? ESM4::REC_LIGH
                : isArmor ? ESM4::REC_ARMO : isIngredient ? ESM4::REC_INGR
                : isApparatus ? ESM4::REC_APPA : isBook ? ESM4::REC_BOOK : ESM4::REC_MISC;
            if (!baseDefinition) return std::nullopt;
            if constexpr (isIngredient || isApparatus)
                if (count != 1 || item.getCellRef().getCount() != 1) return std::nullopt;
            if constexpr (isApparatus)
                if (!ESM4::WeaponType::melee(baseDefinition->mData.type)
                    || !std::isfinite(baseDefinition->mData.quality) || baseDefinition->mData.quality < 0
                    || !std::isfinite(baseDefinition->mData.weight) || baseDefinition->mData.weight < 0)
                    return std::nullopt;
            // Takeable books use one counted world reference. Skill awards
            // belong to the player's book-base history, not the dropped reference.
            // Scrolls retain their own enchantment policy.
            if constexpr (isBook)
                if (baseDefinition->mData.flags != 0
                    || baseDefinition->mData.bookSkill < ESM4::Book::BookSkill_None
                    || baseDefinition->mData.bookSkill > ESM4::Book::BookSkill_Speechcraft
                    || !std::isfinite(baseDefinition->mData.weight) || baseDefinition->mData.weight < 0)
                    return std::nullopt;
            const auto lightProfile = [&] {
                if constexpr (isLight) return std::array{baseDefinition->mData.time, baseDefinition->mData.flags};
                else return std::array{0, 0};
            };
            if constexpr (isLight)
            {
                // Drop an inactive instance with its own remaining fuel.
                constexpr int required = ESM4::Light::Carryable | ESM4::Light::OffDefault;
                const float remaining = item.getClass().getRemainingUsageTime(item);
                if ((baseDefinition->mData.flags & required) != required || baseDefinition->mData.time <= 0
                    || count != 1 || !std::isfinite(remaining) || remaining <= 0
                    || remaining > float(baseDefinition->mData.time))
                    return std::nullopt;
            }
            const auto health = [&] {
                if constexpr (isWeapon || isArmor) return baseDefinition->mData.health;
                else return std::uint32_t(0);
            };
            const auto enchantment = [&] {
                if constexpr (isWeapon || isArmor || isClothing || isAmmunition || isBook) return baseDefinition->mEnchantment;
                else return ESM::FormId{};
            };
            const auto script = [&] {
                if constexpr (isAmmunition) return baseDefinition->mScript;
                else return baseDefinition->mScriptId;
            };
            // Inventory drops and combat disarms share the native loose-body owner.
            // Ammunition and plain miscellaneous items may transfer a positive
            // part of an unequipped stack; fresh inactive lights transfer one.
            // Other records retain singleton admission; equipment, scripts and
            // associated bound/enchantment effects retain their own policies.
            const auto base = gameWorld.mStore.get<Record>().findFormKey(sourceId);
            const bool transferMiscScript = std::is_same_v<Record, ESM4::MiscItem> && base
                && !item.getCellRef().getNativeScriptOwner().isNull() && MWWorld::scriptHost(gameWorld)
                && MWWorld::scriptHost(gameWorld)->hasInventoryAddEvent(*base);
            const bool transferScript = transferMiscScript
                || ((isArmor || isClothing || isWeapon || isBook) && !script().isZeroOrUnset() && base
                    && MWWorld::scriptHost(gameWorld) && MWWorld::scriptHost(gameWorld)->hasStatelessInventoryEvents(*base));
            const auto questItem = [&] {
                if constexpr (isWeapon || isAmmunition || std::is_same_v<Record, ESM4::MiscItem>)
                    return isOblivionQuestInventoryItem(gameWorld, *baseDefinition);
                else if constexpr (isBook) return MWWorld::Game::isQuestBook(gameWorld, *baseDefinition);
                else if constexpr (isKey) return MWWorld::Game::isQuestKey(gameWorld, *baseDefinition);
                else return (baseDefinition->mFlags & ESM4::Rec_Persistent) != 0;
            };
            // An unequipped armor enchantment belongs to the winning base. It
            // carries no per-instance charge and imposes no extra transfer on
            // the loose reference. Keep the instance checks below.
            if ((!script().isZeroOrUnset() && !transferScript)
                || (!isArmor && !enchantment().isZeroOrUnset()) || questItem())
                return std::nullopt;
            if (!base || !base->isContent() || (baseDefinition->mFlags & ESM4::Rec_Deleted))
                throw std::invalid_argument("native inventory loose item drop has no winning base");
            if (const auto* winner = gameWorld.mStore.getFormKeyIndex().winner(*base);
                winner && (winner->mDeleted || winner->mRecordType != nativeType))
                throw std::invalid_argument("native inventory loose item drop has no winning record");
            const int sourceCount = item.getCellRef().getCount();
            if (actor != gameWorld.getPlayerPtr() || !actor.isInCell() || sourceCount <= 0
                || count == 0 || count > static_cast<size_t>(sourceCount)
                || ((!isStackable || transferScript) && (count != 1 || sourceCount != 1))
                || item.getCellRef().getNativeBoundSource()
                || (!transferScript && !item.getCellRef().getNativeScriptOwner().isNull())
                || item.getCellRef().getNativeItemScale() || item.getCellRef().getEnchantmentCharge() >= 0)
                throw std::invalid_argument("native inventory loose item drop requires an ordinary supported quantity");
            auto& inventory = actor.getClass().getInventoryStore(actor);
            if (item.getContainerStore() != &inventory)
                throw std::invalid_argument("native inventory loose item drop has a different source owner");
            if constexpr (isStackable)
                if (inventory.isEquipped(item))
                    throw std::invalid_argument("native stack drop requires an unequipped source");
            const int dropCount = static_cast<int>(count); // Bounded by the positive source count above.
            auto removal = inventory.prepareItemRemoval(item, dropCount);
            if (removal->getCount() != dropCount || removal->depletesEquipment())
                throw std::invalid_argument("native inventory loose item drop requires an unequipped source");
            auto keys = MWWorld::Game::prepareDynamicReferenceKey(gameWorld);
            const std::weak_ptr<const char> identity = gameWorld.runtimeStorage()->mOblivionDynamicReferenceIdentity;
            const CellRef sourceBefore = item.getCellRef();
            std::unique_ptr<OblivionScriptManager::PreparedItemScriptTransfer> scriptTransfer;
            if (transferScript)
                scriptTransfer = MWWorld::scriptHost(gameWorld)->prepareItemScriptTransfer(*base,
                    sourceBefore.getNativeScriptOwner(), keys->key(), sourceBefore.getNativeScriptOwner().isNull());
            if constexpr (!isWeapon && !isArmor)
                if (sourceBefore.getNativeItemCondition() || (!isLight && sourceBefore.getCharge() >= 0))
                    throw std::invalid_argument("native miscellaneous prop cannot have durability");
            const CellRef actorBefore = actor.getCellRef();
            CellRef actorAfter = actorBefore;
            auto droppedItems = actorAfter.getNativeDropRelations();
            if (!droppedItems.mItems) droppedItems.mItems.emplace();
            droppedItems.mItems->insert(droppedItems.mItems->begin(), keys->key());
            actorAfter.setNativeDropRelations(std::move(droppedItems));
            CellStore* actorCell = actor.getCell();
            const auto modelState = [&] {
                std::array<std::string, 3> paths{baseDefinition->mModel.getOriginal(), {}, {}};
                if constexpr (isClothing || isArmor)
                {
                    paths[1] = baseDefinition->mModelMaleWorld.getOriginal();
                    paths[2] = baseDefinition->mModelFemaleWorld.getOriginal();
                }
                return paths;
            };
            const auto modelBefore = modelState();
            const auto flagsBefore = baseDefinition->mFlags;
            const auto healthBefore = health();
            const auto scriptBefore = script();
            const auto enchantmentBefore = enchantment();
            const auto lightBefore = lightProfile();
            const auto armorProfile = [&] {
                if constexpr (isArmor) return std::array{baseDefinition->mArmorFlags, baseDefinition->mGeneralFlags};
                else return std::array{0u, 0u};
            };
            const auto armorBefore = armorProfile();
            const auto apparatusProfile = [&] {
                if constexpr (isApparatus) return std::tuple{baseDefinition->mData.type,
                    baseDefinition->mData.value, baseDefinition->mData.weight, baseDefinition->mData.quality};
                else return std::tuple<std::uint8_t, std::uint32_t, float, float>{};
            };
            const auto apparatusBefore = apparatusProfile();
            const auto bookProfile = [&] {
                if constexpr (isBook) return std::tuple{baseDefinition->mData.flags, baseDefinition->mData.bookSkill,
                    baseDefinition->mData.value, baseDefinition->mData.weight, baseDefinition->mText};
                else return std::tuple<std::uint8_t, std::int8_t, std::uint32_t, float, std::string>{};
            };
            const auto bookBefore = bookProfile();
            const auto current = [&] {
                // The removal token owns the inventory epoch. Test it before any
                // borrowed item dereference after a model/resource callback.
                if (!keys->isValid() || gameWorld.getPlayerPtr() != actor || actor.getCell() != actorCell
                    || !removal->isValid() || (scriptTransfer && !scriptTransfer->isValid())
                    || gameWorld.mStore.get<Record>().search(sourceId) != baseDefinition || questItem()) return false;
                const auto& live = item.getCellRef();
                return modelState() == modelBefore && baseDefinition->mFlags == flagsBefore
                    && health() == healthBefore && script() == scriptBefore
                    && enchantment() == enchantmentBefore && lightProfile() == lightBefore
                    && armorProfile() == armorBefore && apparatusProfile() == apparatusBefore
                    && bookProfile() == bookBefore
                    && live.getOwner() == sourceBefore.getOwner()
                    && live.getNativeOwnershipRank() == sourceBefore.getNativeOwnershipRank()
                    && live.getNativeOwnershipGlobal() == sourceBefore.getNativeOwnershipGlobal()
                    && live.getNativeItemCondition() == sourceBefore.getNativeItemCondition()
                    && live.getCharge() == sourceBefore.getCharge()
                    && live.getChargeIntRemainder() == sourceBefore.getChargeIntRemainder()
                    && live.getEnchantmentCharge() == sourceBefore.getEnchantmentCharge()
                    && live.hasNativeItemScale(sourceBefore.getNativeItemScale())
                    && !live.getNativeBoundSource()
                    && live.getNativeScriptOwner() == sourceBefore.getNativeScriptOwner()
                    && live.getNativeWeaponPoison() == sourceBefore.getNativeWeaponPoison()
                    && actor.getCellRef().getNativeDropRelations() == actorBefore.getNativeDropRelations();
            };
            auto position = actor.getRefData().getPosition();
            const auto hit = gameWorld.mRendering->castCameraToViewportRay(
                cursorX, cursorY, Oblivion::MaxCursorDropDistance, true, true, false);
            osg::Vec3f normal(0.f, 0.f, 1.f);
            if (hit.mHit)
            {
                normal = hit.mHitNormalWorld;
                if (!std::isfinite(normal.length2()) || normal.normalize() == 0)
                    throw std::invalid_argument("native loose item drop has no finite surface normal");
                for (unsigned axis = 0; axis < 3; ++axis) position.pos[axis] = hit.mHitPointWorld[axis];
            }
            else
            {
                // Release the item in front of the player when there is no pointed surface.
                const osg::Vec3f release = position.asVec3() + osg::Vec3f(0.f, 0.f, 64.f);
                const float yaw = position.rot[2];
                const osg::Vec3f ahead = release + osg::Vec3f(std::sin(yaw), std::cos(yaw), 0.f) * 64.f;
                const auto obstruction = gameWorld.mPhysics->castRay(release, ahead,
                    MWPhysics::CollisionType_World | MWPhysics::CollisionType_Door);
                const osg::Vec3f origin = obstruction.mHit ? release : ahead;
                for (unsigned axis = 0; axis < 3; ++axis) position.pos[axis] = origin[axis];
            }
            position.rot[0] = position.rot[1] = 0;
            CellStore* cell = actorCell;
            if (cell->isExterior())
                cell = &gameWorld.mWorldModel.getExterior(ESM::positionToExteriorCellLocation(
                    position.pos[0], position.pos[1], cell->getCell()->getWorldSpace()));
            if (!current()) throw std::invalid_argument("native loose item source changed during cell preparation");
            const auto* cellDefinition = gameWorld.mStore.get<ESM4::Cell>().search(cell->getCell()->getId());
            const auto cellKey = gameWorld.mStore.get<ESM4::Cell>().findFormKey(cell->getCell()->getId());
            if (!cellDefinition || !cellKey || !cellKey->isContent())
                throw std::invalid_argument("native loose item drop has no content cell owner");
            ESM4::Reference placed{};
            placed.mFormKey = keys->key(); placed.mBaseKey = *base; placed.mBaseObj = baseDefinition->mId;
            placed.mParentKey = *cellKey; placed.mParent = cellDefinition->mId; placed.mPos = position;
            const ESM::RefId owner = sourceBefore.getOwner();
            if (const auto* id = owner.getIf<ESM::FormId>()) placed.mOwner = *id;
            else if (!owner.empty()) throw std::invalid_argument("native loose item drop has a nonnative owner");
            const ESM::RefId global = sourceBefore.getNativeOwnershipGlobal();
            if (const auto* id = global.getIf<ESM::FormId>()) placed.mGlobal = *id;
            else if (!global.empty()) throw std::invalid_argument("native loose item drop has a nonnative ownership global");
            placed.mFactionRank = sourceBefore.getNativeOwnershipRank();
            LiveCellRef<Record> reference(placed, baseDefinition);
            reference.mRef.setCount(dropCount);
            const Ptr preview(&reference, cell);
            auto condition = sourceBefore.getNativeItemCondition();
            // Shared inventory lights store fuel in the charge field, not durability.
            if (!isLight && !condition && sourceBefore.getCharge() >= 0)
                condition = static_cast<float>(double(sourceBefore.getCharge()) + sourceBefore.getChargeIntRemainder());
            if (condition) reference.mRef.setNativeItemCondition(*condition);
            reference.mRef.setEnchantmentCharge(sourceBefore.getEnchantmentCharge());
            reference.mRef.setNativeWeaponPoison(sourceBefore.getNativeWeaponPoison());
            if constexpr (isLight)
                preview.getClass().setRemainingUsageTime(preview, item.getClass().getRemainingUsageTime(item));
            ESM4::DropRelations relations;
            relations.mDropper = ESM::FormKey::dynamic("player", 1);
            reference.mRef.setNativeDropRelations(std::move(relations));
            const auto model = preview.getClass().getCorrectedModel(preview);
            const auto file = gameWorld.mResourceSystem->getNifFileManager()->get(VFS::Path::Normalized(model));
            const auto selectedDefinition = [&]() -> std::optional<NifBullet::ActorRagdollDefinition> {
                if constexpr (isIngredient || isApparatus || isBook)
                {
                    // Unsupported models keep their prior path: native static
                    // ingredients or legacy apparatus/books. Do not debit inventory.
                    try { return NifBullet::loadWeaponReferenceRagdollDefinition(*file); }
                    catch (const std::runtime_error&)
                    {
                        if (!current()) throw;
                        return std::nullopt;
                    }
                }
                else return NifBullet::loadWeaponReferenceRagdollDefinition(*file);
            }();
            if (!selectedDefinition) return std::nullopt;
            const auto& definition = *selectedDefinition;
            if constexpr (isIngredient || isApparatus || isBook)
            {
                if (!current()) throw std::invalid_argument("native singleton source changed during asset preparation");
                if (definition.mBodies.size() != 1 || !definition.mJoints.empty()
                    || definition.mBodies.front().mFixed || !std::isfinite(definition.mBodies.front().mMass)
                    || definition.mBodies.front().mMass <= 0 || !definition.mReferenceRoot)
                    return std::nullopt;
            }
            // A singleton miscellaneous prop owns its whole authored rig, just
            // like articulated clothing. Counted drops retain the single-body
            // policy until their multi-instance physical representation is defined.
            if constexpr (std::is_same_v<Record, ESM4::MiscItem>)
                if (definition.mBodies.empty()
                    || (dropCount != 1 && (definition.mBodies.size() != 1 || !definition.mJoints.empty())))
                    return std::nullopt;
            if (definition.mBodies.empty() || !definition.mReferenceRoot || definition.mSourceHash != file->mHash)
                throw std::invalid_argument("native inventory loose item drop has no identified world body");
            if (!current()) throw std::invalid_argument("native loose item source changed during asset preparation");
            auto& objects = gameWorld.mRendering->getObjects();
            const auto rotation = Misc::Convert::makeOsgQuat(position);
            {
                auto view = objects.prepareModel(preview, model, rotation, MWRender::Mask_Object, &definition, current);
                if (!current()) throw std::invalid_argument("native loose item source changed during model preparation");
                const auto center = view->worldBoundCenter();
                const float radius = view->worldBoundRadius();
                if (!std::isfinite(radius) || radius <= 0)
                    throw std::invalid_argument("native loose item drop has no finite model extent");
                // Clear the placement surface using the actual world-model bound,
                // then let the authored rigid body fall and settle normally.
                for (unsigned axis = 0; axis < 3; ++axis)
                {
                    position.pos[axis] += position.pos[axis] - center[axis] + normal[axis] * (radius + 1.f);
                    if (!std::isfinite(position.pos[axis])) throw std::invalid_argument("nonfinite native weapon placement");
                }
            }
            reference.mRef.setPosition(position);
            preview.getRefData().setPosition(position);
            const auto scaled = NifBullet::ragdollDefinitionWithNativeScaledProperties(definition, placed.mScale);
            const osg::Matrixf root = osg::Matrixf::rotate(rotation) * osg::Matrixf::translate(position.asVec3());
            std::vector<NifBullet::RagdollBoneWorldPose> bones;
            for (const auto& body : scaled.mBodies)
            {
                auto bind = body.mBoneBind;
                bind.setTrans(bind.getTrans() * placed.mScale);
                bones.push_back({body.mNodeRecord, bind * root});
            }
            const auto poses = NifBullet::ragdollBodyWorldPoses(scaled, bones);
            const std::array admissions{ WorldModel::LooseWeaponAdmission{
                *cell, std::cref(reference), objects, *gameWorld.mPhysics, model, rotation, MWRender::Mask_Object,
                definition, NifBullet::RagdollNativeLengthScale, poses,
                MWPhysics::CollisionType_World | MWPhysics::CollisionType_LooseObject,
                MWPhysics::CollisionType_AnyPhysical } };
            auto admission = gameWorld.mWorldModel.prepareLooseWeaponAdmissions(admissions);
            auto lua = MWBase::Environment::get().getLuaManager()->prepareSceneAdditions(admission->references());
            struct Hooks { std::function<bool()> mCurrent; std::function<void()> mPublish; } hooks;
            hooks.mCurrent = [&] { return current() && lua->isValid(); };
            hooks.mPublish = [&] {
                if ((scriptTransfer && !scriptTransfer->commit())
                    || !removal->commit() || !actor.getCellRef().swapNativeDropRelations(actorAfter)
                    || !lua->commit() || !keys->commit()) std::terminate();
            };
            const Ptr dropped = admission->commit({&hooks,
                [](void* context) noexcept { return static_cast<Hooks*>(context)->mCurrent(); },
                [](void* context) noexcept { static_cast<Hooks*>(context)->mPublish(); }});
            if (dropped.isEmpty()) throw std::logic_error("validated native inventory weapon admission rejected");
            Log(Debug::Info) << (isWeapon ? "TES4 inventory weapon dropped: base="
                                        : isArmor ? "TES4 inventory armor dropped: base="
                                        : isClothing ? "TES4 inventory clothing dropped: base="
                                        : isAmmunition ? "TES4 inventory ammunition dropped: base="
                                        : isKey ? "TES4 inventory key dropped: base="
                                        : isLight ? "TES4 inventory light dropped: base="
                                        : isIngredient ? "TES4 inventory ingredient dropped: base="
                                        : isApparatus ? "TES4 inventory apparatus dropped: base="
                                        : isBook ? "TES4 inventory book dropped: base="
                                                       : "TES4 inventory misc dropped: base=") << base->serialize()
                << " reference=" << keys->key().serialize() << " condition=" << condition.value_or(-1.f)
                << " count=" << dropCount;
            removal->notify();
            if (identity.expired() || gameWorld.getPlayerPtr() != actor) return dropped;
            gameWorld.breakInvisibility(actor);
            if (identity.expired() || gameWorld.getPlayerPtr() != actor) return dropped;
            if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull()) windows->inventoryUpdated(actor);
            if (identity.expired() || gameWorld.getPlayerPtr() != actor) return dropped;
            if (activeSnapshot(gameWorld)) activeSnapshot(gameWorld)->mPlayer.mInventory = MWWorld::Game::captureInventory(gameWorld, actor);
            if (transferMiscScript)
                MWWorld::scriptHost(gameWorld)->dispatchObjectEvent(dropped, "ondrop", actor);
            if (identity.expired() || gameWorld.getPlayerPtr() != actor) return dropped;
            MWBase::Environment::get().getLuaManager()->objectPlaced(dropped, actor, position.asVec3(), rotation);
            return dropped;
        };
        if (item.getType() == ESM::REC_WEAP)
        {
            // Shared inventory projects native ammunition as legacy arrows.
            if (const auto* ammunition = gameWorld.mStore.get<ESM4::Ammunition>().search(sourceId))
                return admit(ammunition);
            return admit(gameWorld.mStore.get<ESM4::Weapon>().search(sourceId));
        }
        // The original Lockpick is native MISC, projected as a shared tool.
        if (item.getType() == ESM::REC_MISC || item.getType() == ESM::REC_LOCK)
        {
            if (const auto* miscellaneous = gameWorld.mStore.get<ESM4::MiscItem>().search(sourceId))
                return admit(miscellaneous);
            // Shared inventory projects native KEYM as miscellaneous keys.
            return admit(gameWorld.mStore.get<ESM4::Key>().search(sourceId));
        }
        if (item.getType() == ESM::REC_CLOT)
            return admit(gameWorld.mStore.get<ESM4::Clothing>().search(sourceId));
        if (item.getType() == ESM::REC_LIGH)
            return admit(gameWorld.mStore.get<ESM4::Light>().search(sourceId));
        if (item.getType() == ESM::REC_ARMO)
            return admit(gameWorld.mStore.get<ESM4::Armor>().search(sourceId));
        if (item.getType() == ESM::REC_INGR)
            return admit(gameWorld.mStore.get<ESM4::Ingredient>().search(sourceId));
        if (item.getType() == ESM::REC_APPA)
            return admit(gameWorld.mStore.get<ESM4::Apparatus>().search(sourceId));
        if (item.getType() == ESM::REC_BOOK)
            return admit(gameWorld.mStore.get<ESM4::Book>().search(sourceId));
        return std::nullopt;
    }

    std::unique_ptr<PreparedEquippedWeaponDrops> prepareEquippedWeaponDrops(
        World& world, MWRender::Objects& objects, MWPhysics::PhysicsSystem& physics,
        std::span<const EquippedWeaponDrop> drops)
    {
        if (world.getGameProfile() != ESM::GameProfile::Oblivion || drops.empty()
            || world.getRayCasting() != &physics)
            throw std::invalid_argument("equipped weapon drop requires native World physics and nonempty sources");
        auto data = std::make_unique<PreparedEquippedWeaponDrops::Data>();
        data->mWorld = &world; data->mPhysics = &physics;
        data->mKeys = MWWorld::Game::prepareDynamicReferenceKeys(world, drops.size());
        data->mEntries.reserve(drops.size());
        using Reference = std::variant<LiveCellRef<ESM4::Weapon>, LiveCellRef<ESM4::Armor>>;
        std::vector<Reference> references;
        std::vector<std::vector<btTransform>> poses;
        std::vector<osg::Quat> rotations;
        references.reserve(drops.size()); poses.reserve(drops.size()); rotations.reserve(drops.size());
        std::set<Ptr> actors;
        auto& store = world.getStore();
        for (std::size_t i = 0; i < drops.size(); ++i)
        {
            const auto& request = drops[i];
            const auto& actor = request.mActor;
            const auto& item = request.mItem;
            if (!item.isEmpty() && item.getCellRef().getNativeBoundSource())
                throw std::invalid_argument("bound equipment world drops require associated-effect ownership");
            const bool player = actor == world.getPlayerPtr();
            auto* equipmentAnimation = dynamic_cast<MWRender::ESM4EquipmentAnimation*>(&request.mAnimation);
            if (actor.isEmpty() || (!player && (actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4))
                || (!player && !actor.getCellRef().getNativeActor())
                || !actor.isInCell() || !world.getWorldModel().ownsCell(*actor.getCell())
                || (!player && world.getWorldModel().getPtr(actor.getCellRef().getRefNum()) != actor)
                || (!player && !equipmentAnimation)
                || !actors.insert(actor).second || request.mAnimation.getPtr() != actor)
                throw std::invalid_argument("weapon drop requires distinct admitted native actors and their animations");
            auto& inventory = actor.getClass().getInventoryStore(actor);
            const bool shield = !item.isEmpty() && item.getType() == ESM::REC_ARMO
                && item.get<ESM::Armor>()->mBase->mData.mType == ESM::Armor::Shield;
            if (player && (shield || !request.mUseDefaultPlacement))
                throw std::invalid_argument("Player equipped drop requires a default-position weapon disarm");
            const int slot = shield ? InventoryStore::Slot_CarriedLeft : InventoryStore::Slot_CarriedRight;
            const auto equipped = inventory.getSlot(slot);
            if (item.isEmpty() || (!shield && item.getType() != ESM::REC_WEAP)
                || equipped == inventory.end() || *equipped != item)
                throw std::invalid_argument("equipment drop requires the exact carried weapon or shield");
            const auto id = OblivionProfileServices::inventoryItemId(store, item.getCellRef().getRefId());
            const auto* weapon = shield ? nullptr : store.get<ESM4::Weapon>().search(id);
            const auto* armor = shield ? store.get<ESM4::Armor>().search(id) : nullptr;
            const auto baseKey = shield ? store.get<ESM4::Armor>().findFormKey(id)
                : store.get<ESM4::Weapon>().findFormKey(id);
            const auto* playerValues = player && MWMechanics::combatService(world)
                ? MWMechanics::combatService(world)->findActorValues(ESM::FormKey::dynamic("player", 1)) : nullptr;
            if (player && !playerValues) throw std::invalid_argument("Player drop has no native actor-value authority");
            const auto* npc = player ? &oblivionPlayerBase(store)
                : actor.getType() == ESM::REC_NPC_4 ? actor.get<ESM4::Npc>()->mBase : nullptr;
            const auto* creature = actor.getType() == ESM::REC_CREA4 ? actor.get<ESM4::Creature>()->mBase : nullptr;
            if (!npc && !creature) throw std::invalid_argument("drop actor has no native base authority");
            const auto actorBaseId = npc ? npc->mId : creature->mId;
            const auto* cell = store.get<ESM4::Cell>().search(actor.getCell()->getCell()->getId());
            const auto cellKey = store.get<ESM4::Cell>().findFormKey(actor.getCell()->getCell()->getId());
            std::optional<MWRender::ESM4EquipmentAnimation::CarriedWeaponDrop> carried;
            std::optional<MWRender::ESM4EquipmentAnimation::CarriedShieldPose> shieldPose;
            if (shield)
            {
                shieldPose = equipmentAnimation->captureCarriedShieldPose(item);
                const auto placement = MWRender::resolveOblivionActorDropPlacement(actor, store);
                if (shieldPose && placement)
                {
                    const auto anchor = MWRender::OblivionDroppedWeaponPose::capture(shieldPose->mDropAnchor,*placement);
                    const auto file = MWBase::Environment::get().getResourceSystem()->getNifFileManager()->get(
                        shieldPose->mAttachment.mModel);
                    if (anchor && file->mPath == shieldPose->mAttachment.mModel
                        && file->mHash == shieldPose->mAttachment.mSourceHash)
                    {
                        auto definition = std::make_shared<const NifBullet::ActorRagdollDefinition>(
                            NifBullet::loadActorRagdollDefinition(*file));
                        if (!definition->mBodies.empty())
                            carried.emplace(MWRender::ESM4EquipmentAnimation::CarriedWeaponDrop{
                                {shieldPose->mAttachment,std::move(definition)},*anchor,{}});
                    }
                }
            }
            else if (!player) carried = equipmentAnimation->captureCarriedWeaponDrop(item, store);
            auto referenceDefinition = carried ? carried->mReferenceDefinition
                : std::shared_ptr<const NifBullet::ActorRagdollDefinition>{};
            if ((!weapon && !armor) || (armor && !(armor->mArmorFlags & ESM4::Armor::TES4_Shield))
                || !baseKey || !baseKey->isContent() || (!npc && !creature) || !cell || !cellKey
                || !cellKey->isContent() || (!player && (!carried || !carried->mBody.mDefinition)))
                throw std::invalid_argument("equipment drop cannot resolve its winning records or bound carried NIF");
            const Ptr replacement = request.mUseDefaultPlacement && !shield && !player
                ? MWMechanics::selectOblivionDisarmReplacement(world, actor, item) : Ptr{};
            auto removal = std::shared_ptr<InventoryStore::PreparedEquippedWeaponRemoval>(
                inventory.prepareEquippedWeaponRemoval(slot, replacement));
            if (!removal || !removal->isValid())
                throw std::invalid_argument("weapon drop cannot prepare its exact source debit");
            auto notification = MWWorld::Game::prepareEquipmentNotification(world, [removal] { removal->notify(); });
            const CellRef& source = item.getCellRef();
            ESM4::Reference placed{};
            placed.mFormKey = data->mKeys->keys()[i]; placed.mBaseObj = armor ? armor->mId : weapon->mId; placed.mBaseKey = *baseKey;
            placed.mParent = cell->mId; placed.mParentKey = *cellKey;
            placed.mPos = player ? actor.getRefData().getPosition() : carried->mAnchor.getDropPlacement().mPosition;
            if (request.mUseDefaultPlacement)
            {
                const auto placement = ESM4::defaultDroppedItemPlacement(actor.getRefData().getPosition());
                if (!placement) throw std::invalid_argument("unsupported native default drop placement");
                placed.mPos = *placement;
            }
            placed.mScale = ESM4::droppedReferenceScale(source.getNativeItemScale());
            placed.mOwner = nativeOwner(source.getOwner());
            placed.mGlobal = nativeOwner(source.getNativeOwnershipGlobal());
            const auto* global = store.get<ESM4::GlobalVariable>().search(ESM::RefId(placed.mGlobal));
            const auto globalKey = store.get<ESM4::GlobalVariable>().findFormKey(ESM::RefId(placed.mGlobal));
            if (!placed.mGlobal.isZeroOrUnset() && (!global || !globalKey || !globalKey->isContent()))
                throw std::invalid_argument("weapon drop has an unresolved native ownership global");
            placed.mFactionRank = source.getNativeOwnershipRank();
            if (placed.mFactionRank == -1) placed.mFactionRank.reset();
            const auto cellOwner = MWWorld::Game::getCellOwner(world, *cell);
            if (placed.mOwner.isZeroOrUnset() && !cellOwner.isZeroOrUnset()
                && !oblivionActorHasCellOwnershipClaim(world, actor, *actor.getCell())) placed.mOwner = actorBaseId;
            if (armor) references.emplace_back(LiveCellRef<ESM4::Armor>(placed,armor));
            else references.emplace_back(LiveCellRef<ESM4::Weapon>(placed,weapon));
            CellRef& reference = std::visit([](auto& value) -> CellRef& { return value.mRef; },references.back());
            auto condition = request.mConditionAfterWear ? request.mConditionAfterWear : source.getNativeItemCondition();
            if (!condition && source.getCharge() >= 0)
                condition = static_cast<float>(double(source.getCharge()) + source.getChargeIntRemainder());
            if (condition) reference.setNativeItemCondition(*condition);
            if (request.mEnchantmentChargeAfter
                && (!std::isfinite(*request.mEnchantmentChargeAfter) || *request.mEnchantmentChargeAfter < 0))
                throw std::invalid_argument("invalid dropped weapon enchantment charge");
            reference.setEnchantmentCharge(request.mEnchantmentChargeAfter.value_or(source.getEnchantmentCharge()));
            reference.setNativeWeaponPoison(source.getNativeWeaponPoison());
            ESM::FormId worldOwner;
            const ESM4::Npc* worldNpcOwner = nullptr;
            std::string worldModel, rawWorldModel;
            if (armor)
            {
                const Ptr preview(std::get_if<LiveCellRef<ESM4::Armor>>(&references.back()),actor.getCell());
                worldOwner = oblivionBipedReferenceOwner(world,preview);
                worldNpcOwner = store.get<ESM4::Npc>().search(ESM::RefId(worldOwner));
                const bool female = worldNpcOwner && (worldNpcOwner->mBaseConfig.tes4.flags & ESM4::Npc::TES4_Female);
                rawWorldModel = ESM4::bipedModelForSex(armor->mModelMaleWorld,armor->mModelFemaleWorld,female).getOriginal();
                worldModel = preview.getClass().getCorrectedModel(preview);
                if (worldModel.empty()) throw std::invalid_argument("shield drop has no native world model");
                const auto file = MWBase::Environment::get().getResourceSystem()->getNifFileManager()->get(
                    VFS::Path::Normalized(worldModel));
                carried->mReferenceDefinition = std::make_shared<const NifBullet::ActorRagdollDefinition>(
                    NifBullet::loadWeaponReferenceRagdollDefinition(*file));
                if (carried->mReferenceDefinition->mBodies.empty() || !carried->mReferenceDefinition->mReferenceRoot
                    || carried->mReferenceDefinition->mSourceHash != file->mHash)
                    throw std::invalid_argument("shield drop has no identified native world body");
            }
            else
            {
                rawWorldModel = weapon->mModel.getOriginal();
                if (player)
                {
                    const Ptr preview(std::get_if<LiveCellRef<ESM4::Weapon>>(&references.back()), actor.getCell());
                    worldModel = preview.getClass().getCorrectedModel(preview);
                    const auto file = MWBase::Environment::get().getResourceSystem()->getNifFileManager()->get(
                        VFS::Path::Normalized(worldModel));
                    referenceDefinition = std::make_shared<const NifBullet::ActorRagdollDefinition>(
                        NifBullet::loadWeaponReferenceRagdollDefinition(*file));
                    if (referenceDefinition->mBodies.empty() || !referenceDefinition->mReferenceRoot
                        || referenceDefinition->mSourceHash != file->mHash)
                        throw std::invalid_argument("Player disarm has no identified world weapon body");
                    // Center the dropped model on the requested position after removing its scabbard.
                    const auto rotation = Misc::Convert::makeOsgQuat(placed.mPos);
                    auto model = objects.prepareModel(preview, worldModel, rotation, MWRender::Mask_Object,
                        referenceDefinition.get());
                    const auto center = model->worldBoundCenter();
                    for (unsigned axis = 0; axis < 3; ++axis)
                    {
                        placed.mPos.pos[axis] += placed.mPos.pos[axis] - center[axis];
                        if (!std::isfinite(placed.mPos.pos[axis]))
                            throw std::invalid_argument("nonfinite Player disarm bound centering");
                    }
                    reference.setPosition(placed.mPos);
                    preview.getRefData().setPosition(placed.mPos);
                }
                else worldModel = carried->mBody.mPose.mModel.value();
            }
            if (carried) referenceDefinition = carried->mReferenceDefinition;
            CellRef sourceAfter = source;
            if (request.mConditionAfterWear) sourceAfter.setNativeItemCondition(*request.mConditionAfterWear);
            if (request.mEnchantmentChargeAfter) sourceAfter.setEnchantmentCharge(*request.mEnchantmentChargeAfter);
            CellRef actorAfter = actor.getCellRef();
            if (!((armor ? armor->mFlags : weapon->mFlags) & 0x400))
            {
                auto relations = actorAfter.getNativeDropRelations();
                if (!relations.mItems) relations.mItems.emplace();
                relations.mItems->insert(relations.mItems->begin(), placed.mFormKey);
                actorAfter.setNativeDropRelations(std::move(relations));
                ESM4::DropRelations dropped;
                dropped.mDropper = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
                reference.setNativeDropRelations(std::move(dropped));
            }
            rotations.push_back(Misc::Convert::makeOsgQuat(placed.mPos));
            const osg::Matrixf root = osg::Matrixf::rotate(rotations.back()) * osg::Matrixf::translate(placed.mPos.asVec3());
            const auto scaled = NifBullet::ragdollDefinitionWithNativeScaledProperties(*referenceDefinition, placed.mScale);
            std::vector<NifBullet::RagdollBoneWorldPose> bones;
            for (const auto& body : scaled.mBodies)
            {
                auto bind = body.mBoneBind;
                bind.setTrans(bind.getTrans() * placed.mScale);
                bones.push_back({body.mNodeRecord, bind * root});
            }
            poses.push_back(NifBullet::ragdollBodyWorldPoses(scaled, bones));
            PreparedEquippedWeaponDrops::Data::Entry entry{
                actor, item, actor.getCell(), equipmentAnimation, std::move(carried), source, std::move(sourceAfter),
                actor.getCellRef(), std::move(actorAfter), reference, request.mConditionAfterWear.has_value(),
                request.mEnchantmentChargeAfter.has_value(), npc, weapon, cell,
                store.get<ESM4::Npc>().search(ESM::RefId(cellOwner)),
                store.get<ESM4::Faction>().search(ESM::RefId(cellOwner)), global, placed.mGlobal, cellOwner, cell->mOwnershipRank,
                {}, std::move(rawWorldModel), ESM::RefId(actorBaseId), ESM::RefId(placed.mBaseObj), cell->mId,
                source.getRefId(), actor.getRefData().isEnabled(), armor ? armor->mFlags : weapon->mFlags,
                armor ? armor->mArmorFlags : weapon->mData.type, armor ? armor->mData.health : weapon->mData.health,
                armor ? armor->mEnchantment : weapon->mEnchantment,
                armor ? armor->mEnchantmentPoints : weapon->mEnchantmentPoints, std::move(removal), std::move(notification)};
            entry.mCreature = creature; entry.mPlayerDefault = player;
            entry.mReferenceDefinition = std::move(referenceDefinition); entry.mArmor = armor; entry.mShieldPose = std::move(shieldPose); entry.mWorldModel = std::move(worldModel);
            if (request.mUseDefaultPlacement) entry.mDefaultPlacementSource = actor.getRefData().getPosition();
            entry.mWorldOwner = worldOwner; entry.mWorldNpcOwner = worldNpcOwner;
            entry.mWorldFactionOwner = store.get<ESM4::Faction>().search(ESM::RefId(worldOwner));
            entry.mWorldOwnerFlags = worldNpcOwner ? worldNpcOwner->mBaseConfig.tes4.flags : 0;
            if (armor)
            {
                entry.mMaleWorldModel = armor->mModelMaleWorld.getOriginal();
                entry.mFemaleWorldModel = armor->mModelFemaleWorld.getOriginal();
            }
            if (request.mUseDefaultPlacement && !shield && !player)
                for (auto candidate = inventory.begin(ContainerStore::Type_Weapon); candidate != inventory.end(); ++candidate)
                {
                    const auto native = OblivionProfileServices::inventoryItemId(store, candidate->getCellRef().getRefId());
                    const auto* definition = store.get<ESM4::Weapon>().search(native);
                    entry.mSelectionDefinitions.push_back({native, definition,
                        definition ? definition->mData.type : 0,
                        static_cast<std::uint32_t>(definition ? definition->mData.damage : 0),
                        definition ? definition->mData.health : 0, definition ? definition->mData.speed : 0});
                }
            for (const auto& faction : entry.factions()) entry.mFactions.emplace_back(faction.faction, faction.rank);
            data->mEntries.push_back(std::move(entry));
        }
        std::vector<WorldModel::LooseWeaponAdmission> admissions;
        for (std::size_t i = 0; i < drops.size(); ++i)
        {
            const auto& e = data->mEntries[i];
            const auto borrowed = std::visit([](const auto& value) -> WorldModel::LooseEquipmentReference {
                return std::cref(value);
            },references[i]);
            admissions.push_back({*e.mCell, borrowed, objects, physics, e.mWorldModel,
                rotations[i], MWRender::Mask_Object, *e.mReferenceDefinition,
                NifBullet::RagdollNativeLengthScale, poses[i],
                MWPhysics::CollisionType_World | MWPhysics::CollisionType_LooseObject,
                MWPhysics::CollisionType_AnyPhysical});
        }
        std::vector<Ptr> inventoryInsertions;
        for (const auto& entry : data->mEntries)
            if (const auto remainder = entry.mRemoval->replacementRemainder(); !remainder.isEmpty())
                inventoryInsertions.push_back(remainder);
        data->mAdmission = world.getWorldModel().prepareLooseWeaponAdmissions(admissions, inventoryInsertions);
        // Native REFR.mId is also the engine-local RefNum. The registry
        // reservation assigns it on the private nodes, independently of the
        // stable dynamic key; guard that assigned identity from this point.
        for (std::size_t i = 0; i < data->mEntries.size(); ++i)
            data->mEntries[i].mDestination.setRefNum(data->mAdmission->references()[i].getCellRef().getRefNum());
        data->mLua = MWBase::Environment::get().getLuaManager()->prepareSceneAdditions(data->mAdmission->references());
        return std::unique_ptr<PreparedEquippedWeaponDrops>(new PreparedEquippedWeaponDrops(std::move(data)));
    }
}
